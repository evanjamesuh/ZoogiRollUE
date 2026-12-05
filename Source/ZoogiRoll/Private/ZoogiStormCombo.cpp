// b435: Chapter 7 storm combos + the Dark Bolt boss - see ZoogiStormCombo.h
#include "ZoogiStormCombo.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiFX.h"
#include "ZoogiFabFX.h"
#include "ZoogiTypes.h"
#include "ZoogiHaptics.h"
#include "ZoogiFilm.h"
#include "ZoogiStory.h"
#include "ZoogiBanter.h"
#include "ZoogiP5Style.h"
#include "ZoogiFlags.h"
#include "ZoogiWallCine.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Containers/Ticker.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void ZoogiFunCanvasText(UCanvas* C, const FString& S, float X, float Y, float Px, const FLinearColor& Col, int32 Align, int32 Which);
void ZoogiFunCanvasBubble(UCanvas* C, float Wd, float Ht, float U, UTexture2D* Face, const FString& Name, const FString& Line, const FLinearColor& Col, float Age, float Life, int32 Slot);

namespace ZoogiStormCombo
{
	namespace
	{
		const FLinearColor ColBlue(0.25f, 0.78f, 1.f), ColVex(1.f, 0.38f, 0.22f), ColDark(0.62f, 0.3f, 1.f), ColBolt(1.f, 0.84f, 0.15f), ColSteam(0.93f, 0.96f, 1.f);
		const FVector Up(0.f, 0.f, 1.f);
		float Ease(float x) { x = FMath::Clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
		float Seg(float t, float a, float b) { return FMath::Clamp((t - a) / FMath::Max(0.001f, b - a), 0.f, 1.f); }
		const TCHAR* VFX(const TCHAR* N) { static TMap<FString, FString> M; FString& P = M.FindOrAdd(N); if (P.IsEmpty()) P = FString::Printf(TEXT("/Game/StylizedToonVFX3/Effects/%s.%s"), N, N); return *P; }
		const TCHAR* SFX(const TCHAR* N) { static TMap<FString, FString> M; FString& P = M.FindOrAdd(N); if (P.IsEmpty()) P = FString::Printf(TEXT("/Game/StylizedToonVFX3/Audio/Cues/%s_Cue.%s_Cue"), N, N); return *P; }
		const TCHAR* ComboName(int32 K) { return K == 1 ? TEXT("GEYSER FLARE") : K == 2 ? TEXT("TYPHOON INFERNO") : TEXT("STEAM BURST"); }

		// ---- the stop's state
		struct FMs
		{
			int32 Mode = 0; TWeakObjectPtr<AZoogiGameMode> G; int32 Hp = 300, MaxHp = 300, Done = 0, Pending = -1, TestTurn = -1;
			bool bIntro = false, bFreed = false; float AuraT = 0.f, TauntCd = 0.f, Flash = 0.f; int32 LastDmg = 0;
		};
		FMs M;
		// ---- the combo shot
		struct FFrz { TWeakObjectPtr<AZoogiBall> B; FVector Lin = FVector::ZeroVector, Ang = FVector::ZeroVector; bool bSim = false; };
		struct FLn { float At; FString Who, Face, Text; FLinearColor Col; };
		struct FCine
		{
			bool bOn = false, bHit = false; int32 Kind = 0, Ev = 0; double T0 = 0.0; float Len = 4.6f, HitT = 2.4f, Shake = 0.f, LastT = 0.f, FxT = 0.f;
			TWeakObjectPtr<ACameraActor> Cam; TWeakObjectPtr<AActor> OldView; TArray<FFrz> Frz; TArray<TPair<TWeakObjectPtr<UUserWidget>, ESlateVisibility>> Wids;
			TWeakObjectPtr<AZoogiBall> Hero, Fire, Tgt; FVector HeroP, FireP, TgtP, TgtP0, Dir, Sd, Ctr; float Rk = 2000.f;
			TArray<FLn> Lines; TArray<TWeakObjectPtr<AActor>> Mine, Hid; TWeakObjectPtr<AActor> TwF, TwW, Column, FireBall;
		};
		FCine C;

		bool Off() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoStormCombo")); return b; }
		int32 WantMode()
		{
			static int32 Tst = -1; if (Tst < 0) { Tst = 0; FParse::Value(FCommandLine::Get(), TEXT("ZoogiStormTest="), Tst); }
			if (Tst > 0) return Tst;
			if (!ZoogiStory::InMission()) return 0;
			const FString Id = ZoogiStory::MissionId();
			return Id == TEXT("c7_m1") ? 1 : Id == TEXT("c7_m2") ? 2 : 0;
		}
		AZoogiBall* FindBall(AZoogiGameMode* G, const TCHAR* Id, int32 Fallback)
		{
			for (AZoogiBall* B : G->Balls) if (B && (B->Def.Id == FName(Id) || B->Def.Name.Equals(Id, ESearchCase::IgnoreCase))) return B;
			return G->Balls.IsValidIndex(Fallback) ? G->Balls[Fallback].Get() : nullptr;
		}
		AZoogiBall* Boss(AZoogiGameMode* G) { return M.Mode == 2 ? FindBall(G, TEXT("bolt"), 1) : nullptr; }
		void Say(const TCHAR* Who, const FString& Text, const FLinearColor& Col, float Delay, float Life = 3.2f) { ZoogiBanter::Script(Who, Text, Col, Delay, Life); }

		AActor* Twister(UWorld* W, const FVector& P, float HeightCm, const FLinearColor& Core, const FLinearColor& Outer)
		{	// SM_Tornado, two layers (core + outer funnel), tinted
			UStaticMesh* Tm = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/VFX/KriptoFX/Effect11/Meshes/SM_Tornado.SM_Tornado"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			UMaterialInterface* Tmat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/KriptoFX/Effect11/Materials/MI_KFX_Effect11_StaticblendTornadomat.MI_KFX_Effect11_StaticblendTornadomat"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Tm) return nullptr;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(P), Sp); if (!A) return nullptr;
			USceneComponent* Root = NewObject<USceneComponent>(A); Root->SetMobility(EComponentMobility::Movable); A->SetRootComponent(Root); Root->RegisterComponent();
			const FBox Bx = Tm->GetBoundingBox(); const float H = HeightCm / FMath::Max(1.f, (float)Bx.GetSize().Z);
			for (int32 L = 0; L < 2; ++L)
			{
				UStaticMeshComponent* Mc = NewObject<UStaticMeshComponent>(A); Mc->SetStaticMesh(Tm); Mc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mc->SetCastShadow(false);
				Mc->SetupAttachment(Root); Mc->RegisterComponent();
				Mc->SetRelativeScale3D(FVector(H * (L ? 1.3f : 0.85f), H * (L ? 1.3f : 0.85f), H)); Mc->SetRelativeLocation(FVector(0.f, 0.f, -(float)Bx.Min.Z * H));
				if (Tmat) { UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Tmat, Mc); Md->SetVectorParameterValue(TEXT("Tint"), L ? Outer : Core); Mc->SetMaterial(0, Md); }
			}
			A->SetActorLocation(P);
			return A;
		}
		void TintTwister(AActor* A, const FLinearColor& Core, const FLinearColor& Outer)
		{
			if (!A) return; TInlineComponentArray<UStaticMeshComponent*> Ms(A); int32 i = 0;
			for (UStaticMeshComponent* Mc : Ms) if (UMaterialInstanceDynamic* Md = Cast<UMaterialInstanceDynamic>(Mc->GetMaterial(0))) Md->SetVectorParameterValue(TEXT("Tint"), (i++ == 0) ? Core : Outer);
		}
		AStaticMeshActor* Glow(UWorld* W, const TCHAR* Shape, const FLinearColor& Col, float Str)
		{
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FVector(0, 0, -5000.f)), Sp); if (!A) return nullptr;
			A->SetMobility(EComponentMobility::Movable);
			UStaticMeshComponent* Mc = A->GetStaticMeshComponent(); Mc->SetStaticMesh(ZoogiUtil::BasicShape(Shape)); Mc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mc->SetCastShadow(false);
			Mc->SetMaterial(0, ZoogiUtil::GlowMID(A, Col, Str));
			return A;
		}
		void Steam(UWorld* W, const FVector& P, float K)
		{	// a white steam blast: soft expanding clouds, a ring, the water burst
			for (int32 i = 0; i < 6; ++i) AZoogiFX::Spawn(W, P + FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(0.f, 1.2f)) * 200.f * K, ColSteam, FMath::FRandRange(110.f, 190.f) * K, FMath::FRandRange(0.8f, 1.3f), false, 2.f);
			AZoogiFX::Spawn(W, P - FVector(0, 0, 60.f), ColSteam, 700.f * K, 0.7f, true, 5.f);
			AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_hit")), P - FVector(0, 0, 60.f), 1.3f * K, 3.f);
			AZoogiFX::Stylized(W, TEXT("Mid_Explosion_v2"), P, 0.6f * K);
			AZoogiFabFX::Sound(W, SFX(TEXT("S_Water_cannon_hit")), P, 1.f);
			ZoogiUtil::PlaySfx(W, TEXT("CritBoom"), 1.f, 0.85f);
			ZoogiUtil::PlaySfx(W, TEXT("EpicBig"), 0.8f, 1.f);
		}

		void Line(float At, const TCHAR* Who, const TCHAR* Face, const FString& Text, const FLinearColor& Col) { FLn L; L.At = At; L.Who = Who; L.Face = Face; L.Text = Text; L.Col = Col; C.Lines.Add(L); }
		void Script(int32 K)
		{	// the comic lines of each shot
			C.Lines.Reset();
			const bool bBoss = M.Mode == 2;
			if (K == 0)
			{
				Line(0.1f, TEXT("Blue"), TEXT("Blue"), TEXT("Water - charging!"), ColBlue);
				Line(0.9f, TEXT("Vex"), TEXT("Vex"), bBoss ? TEXT("Fire from the sky - NOW!") : TEXT("Fire coming in hot!"), ColVex);
				Line(2.5f, bBoss ? TEXT("Dark Bolt") : TEXT("Vex"), bBoss ? TEXT("Bolt") : TEXT("Vex"), bBoss ? TEXT("GAAH! Too... steamy!") : TEXT("Fire + water = STEAM. Told you."), bBoss ? ColDark : ColVex);
				Line(3.4f, TEXT("Blue"), TEXT("Blue"), bBoss ? TEXT("Bolt! Can you hear me?!") : TEXT("We made a cloud! I'm a genius!"), ColBlue);
			}
			else if (K == 1)
			{
				Line(0.1f, bBoss ? TEXT("Dark Bolt") : TEXT("Vex"), bBoss ? TEXT("Bolt") : TEXT("Vex"), bBoss ? TEXT("The Shadow doesn't get wet!") : TEXT("Again - but UP this time."), bBoss ? ColDark : ColVex);
				Line(0.9f, TEXT("Blue"), TEXT("Blue"), TEXT("Then fly, Shadow! GEYSER!"), ColBlue);
				Line(1.9f, TEXT("Vex"), TEXT("Vex"), TEXT("And here's the flare!"), ColVex);
				Line(3.2f, bBoss ? TEXT("Dark Bolt") : TEXT("Blue"), bBoss ? TEXT("Bolt") : TEXT("Blue"), bBoss ? TEXT("Okay... that one tickled. A LOT.") : TEXT("Did the orbs just rain?!"), bBoss ? ColDark : ColBlue);
			}
			else
			{
				Line(0.1f, TEXT("Vex"), TEXT("Vex"), TEXT("Together, or not at all!"), ColVex);
				Line(1.1f, TEXT("Blue"), TEXT("Blue"), TEXT("Fire storm left - water storm right!"), ColBlue);
				Line(2.4f, TEXT("Dark Bolt"), TEXT("Bolt"), TEXT("No - NO! This body is MINE -"), ColDark);
				Line(4.3f, TEXT("Blue"), TEXT("Blue"), TEXT("Get OUT of my friend!"), ColBlue);
				Line(5.2f, TEXT("Bolt"), TEXT("Bolt"), TEXT("...Why am I wet AND crispy?"), ColBolt);
			}
		}

		void Frame(ACameraActor* Cam, const FVector& E, const FVector& L, float Fov, float Dt, bool bSnap)
		{
			if (!Cam) return;
			FVector P = bSnap ? E : FMath::VInterpTo(Cam->GetActorLocation(), E, Dt, 5.f);
			if (C.Shake > 0.f) P += FMath::VRand() * 26.f * C.Shake;
			Cam->SetActorLocationAndRotation(P, (L - P).Rotation());
			Cam->GetCameraComponent()->SetFieldOfView(Fov);
		}
		bool Once(int32 Id) { if (C.Ev & (1 << Id)) return false; C.Ev |= (1 << Id); return true; }

		void End()
		{
			AZoogiGameMode* G = M.G.Get(); UWorld* W = G ? G->GetWorld() : nullptr;
			for (const FFrz& F : C.Frz) if (AZoogiBall* B = F.B.Get()) if (B->Sphere && F.bSim) { B->Sphere->SetSimulatePhysics(true); B->Sphere->SetPhysicsLinearVelocity(F.Lin); B->Sphere->SetPhysicsAngularVelocityInRadians(F.Ang); }
			AZoogiBall* T = C.Tgt.Get();
			if (T && T->Sphere && W)
			{
				if (C.Kind == 2 && M.Mode == 2)
				{	// THE FINISH: thrown out over the nearest edge (the stop's goal - smash him over the edge)
					FVector Out = (T->BallLocation() - C.Ctr).GetSafeNormal2D(); if (Out.IsNearlyZero()) Out = C.Dir;
					const FVector P = C.Ctr + Out * (C.Rk + 220.f); T->SetActorLocation(FVector(P.X, P.Y, C.TgtP0.Z), false, nullptr, ETeleportType::TeleportPhysics);
					T->SetPlanarVelocity(Out * 1800.f, 0.f);
					if (C.Hero.IsValid()) T->LastHitPlayer = C.Hero->PlayerIndex;
				}
				else
				{	// thrown back from where it was hit, never off the court
					T->SetActorLocation(FVector(C.TgtP0.X, C.TgtP0.Y, C.TgtP0.Z), false, nullptr, ETeleportType::TeleportPhysics);
					FVector Aw = C.Dir; const float Room = G && G->Arena ? G->Arena->DistanceToEdge(FVector2D(C.TgtP0), FVector2D(Aw.X, Aw.Y)) : 1000.f;
					T->SetPlanarVelocity(Aw * FMath::Clamp(Room * 1.2f, 0.f, 1100.f), 80.f);
				}
			}
			if (W && (M.Mode == 1))
			{	// the steam blast throws the orbs round it outward (they score for the hero if they go off)
				for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut && O->Sphere && FVector::Dist2D(O->OrbLocation(), C.TgtP0) < 1000.f)
				{
					FVector Aw = (O->OrbLocation() - C.TgtP0).GetSafeNormal2D(); if (Aw.IsNearlyZero()) Aw = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
					O->Sphere->SetPhysicsLinearVelocity(Aw * FMath::FRandRange(900.f, 1700.f) + Up * 120.f);
					if (C.Hero.IsValid()) O->LastHitBy = C.Hero->PlayerIndex;
				}
			}
			for (const TWeakObjectPtr<AActor>& X : C.Mine) if (AActor* A = X.Get()) A->Destroy();
			for (const auto& Wv : C.Wids) if (UUserWidget* Uw = Wv.Key.Get()) Uw->SetVisibility(Wv.Value);
			ZoogiFlags::SetHidden(false);
			for (const TWeakObjectPtr<AActor>& X : C.Hid) if (AActor* A = X.Get()) A->SetActorHiddenInGame(false);
			if (W) if (APlayerController* Pc = W->GetFirstPlayerController()) if (AActor* Ov = C.OldView.Get()) Pc->SetViewTargetWithBlend(Ov, 0.4f);
			if (ACameraActor* Cm = C.Cam.Get()) Cm->SetLifeSpan(0.6f);
			if (G && M.Mode == 2 && C.Kind == 2) { M.bFreed = true; Say(TEXT("Bolt"), TEXT("Thanks, guys. Now... can someone dry me off?"), ColBolt, 1.6f); }
			else if (G && C.Kind == 0) Say(TEXT("Vex"), M.Mode == 2 ? TEXT("It's working! Keep hitting him!") : TEXT("Score more - I've got one more trick."), ColVex, 0.6f);
			UE_LOG(LogZoogi, Log, TEXT("STORM COMBO %d %s done"), C.Kind + 1, ComboName(C.Kind));
			C.bOn = false; C.Frz.Reset(); C.Wids.Reset(); C.Mine.Reset(); C.Hid.Reset();
			M.Done = FMath::Max(M.Done, C.Kind + 1);
		}

		bool CineTick(float)
		{
			if (!C.bOn) return false;
			AZoogiGameMode* G = M.G.Get(); UWorld* W = G ? G->GetWorld() : nullptr; ACameraActor* Cam = C.Cam.Get();
			if (!G || !W || !Cam) { End(); return false; }
			const float t = (float)(FPlatformTime::Seconds() - C.T0), Dt = FMath::Clamp(t - C.LastT, 0.f, 0.1f); C.LastT = t;
			C.Shake = FMath::Max(0.f, C.Shake - Dt * 1.6f); C.FxT -= Dt;
			AZoogiBall* T = C.Tgt.Get();
			const FVector Tp = T ? T->BallLocation() : C.TgtP;
			const bool bSnap = t < 0.05f;
			if (C.Kind == 0)
			{	// ---- STEAM BURST: fire meteors + water cannon on one spot
				if (t < 0.9f)
				{
					if (C.FxT <= 0.f) { C.FxT = 0.14f; AZoogiFX::Spawn(W, C.HeroP, ColBlue, 150.f, 0.4f, true, 9.f); }
					if (Once(0)) { ZoogiUtil::PlaySfx(G, TEXT("Inhale"), 0.8f, 1.1f); ZoogiUtil::PlaySfx(G, TEXT("AwakenCharge"), 0.6f, 1.2f); }
					Frame(Cam, C.HeroP - C.Dir * 420.f + C.Sd * 150.f + Up * 170.f, FMath::Lerp(C.HeroP, C.TgtP, 0.5f), 62.f, Dt, bSnap);
				}
				else if (t < 1.6f)
				{
					if (Once(1)) { AZoogiFabFX::Play(W, VFX(TEXT("NS_Fire_meteors")), C.TgtP, 1.1f, 3.f); AZoogiFabFX::Sound(W, SFX(TEXT("S_Fire_meteors")), C.TgtP, 1.f); C.Shake = 0.3f; ZoogiFilm::Mark(TEXT("storm_fire")); }
					Frame(Cam, C.TgtP - C.Dir * 1000.f + C.Sd * 650.f + Up * 900.f, C.TgtP, 62.f, Dt, false);
				}
				else
				{
					if (Once(2)) { AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_cannon")), C.HeroP + Up * 40.f, 0.7f, 1.8f, nullptr, FVector::ZeroVector, C.Dir.Rotation() + FRotator(0.f, 90.f, 0.f)); AZoogiFabFX::Sound(W, SFX(TEXT("S_Water_cannon")), C.HeroP, 1.f); ZoogiFilm::Mark(TEXT("storm_water")); }
					const float u = Seg(t, 1.6f, C.Len);
					const FVector Od = FRotator(0.f, -40.f + 80.f * u, 0.f).RotateVector(-C.Dir);
					Frame(Cam, C.TgtP + Od * (t < C.HitT ? 900.f : 1100.f) + C.Sd * 200.f + Up * (360.f + 140.f * u), C.TgtP + Up * 120.f, 66.f, Dt, false);
				}
				if (t >= C.HitT && Once(3)) { Steam(W, C.TgtP + Up * 60.f, 1.f); C.Shake = 1.2f; ZoogiHaptics::Rumble(0.5f, 1.f, W, TEXT("storm_combo")); ZoogiFilm::Mark(TEXT("storm_steam_burst")); }
			}
			else if (C.Kind == 1)
			{	// ---- GEYSER FLARE: a water spout throws the target up, a fire meteor meets it in the air
				const float tUp0 = 0.8f, tUp1 = 1.7f, tHit = C.HitT, tDown = tHit + 0.7f;
				FVector Bp = C.TgtP0;
				if (t < tUp0)
				{
					if (C.FxT <= 0.f) { C.FxT = 0.18f; AZoogiFX::Spawn(W, C.TgtP0 - Up * 50.f, ColBlue, 260.f, 0.5f, true, 7.f); }
					if (Once(0)) { ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.9f, 1.1f); C.Shake = 0.35f; }
					Frame(Cam, C.TgtP0 - C.Dir * 700.f + C.Sd * 300.f + Up * 120.f, C.TgtP0 + Up * 80.f, 60.f, Dt, bSnap);
				}
				else
				{
					if (Once(1))
					{
						AZoogiFabFX::Sound(W, SFX(TEXT("S_Water_cannon")), C.TgtP0, 1.f); ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 0.7f);
						if (AStaticMeshActor* Col = Glow(W, TEXT("Cylinder"), ColBlue, 3.f)) { C.Column = Col; C.Mine.Add(Col); }
						ZoogiFilm::Mark(TEXT("storm_geyser"));
					}
					const float k = Ease(Seg(t, tUp0, tUp1)), d = Ease(Seg(t, tHit + 0.05f, tDown));
					const float Hgt = 760.f * k * (1.f - d) + 30.f * FMath::Sin(t * 9.f) * (t < tHit ? 1.f : 0.f);
					Bp = C.TgtP0 + Up * Hgt;
					if (AActor* Colm = C.Column.Get()) { const float Ch = FMath::Max(10.f, (t < tHit ? Hgt + 120.f : FMath::Max(0.f, (1.f - Seg(t, tHit, tHit + 0.5f))) * 880.f)); Colm->SetActorLocation(C.TgtP0 + Up * (Ch * 0.5f - 60.f)); Colm->SetActorScale3D(FVector(1.6f, 1.6f, Ch / 100.f)); Colm->SetActorHiddenInGame(Ch < 15.f); }
					if (t < tHit && C.FxT <= 0.f) { C.FxT = 0.1f; AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_hit")), C.TgtP0 + Up * FMath::FRandRange(0.f, Hgt), 0.6f, 1.5f); }
					// the flare: a fireball from the sky
					if (t >= tUp1 - 0.3f && t < tHit)
					{
						if (Once(2)) { if (AStaticMeshActor* Fb = Glow(W, TEXT("Sphere"), FLinearColor(1.f, 0.45f, 0.1f), 6.f)) { C.FireBall = Fb; C.Mine.Add(Fb); Fb->SetActorScale3D(FVector(1.4f)); } AZoogiFabFX::Sound(W, SFX(TEXT("S_Fire_meteors")), Bp, 1.f); }
						const FVector From = C.TgtP0 + Up * 2600.f + C.Sd * 1300.f - C.Dir * 400.f; const float kf = FMath::Square(Seg(t, tUp1 - 0.3f, tHit));
						const FVector Fp = FMath::Lerp(From, Bp, kf);
						if (AActor* Fb = C.FireBall.Get()) Fb->SetActorLocation(Fp);
						if (C.FxT <= 0.f) { C.FxT = 0.05f; AZoogiFX::Stylized(W, TEXT("Fire_v2"), Fp, 0.25f); }
					}
					if (t < tHit) Frame(Cam, C.TgtP0 - C.Dir * 1100.f + C.Sd * 500.f + Up * (200.f + 0.6f * Hgt), Bp + Up * 100.f, 64.f, Dt, false);
					else Frame(Cam, C.TgtP0 - C.Dir * 1250.f - C.Sd * 450.f + Up * 520.f, FMath::Lerp(Bp, C.TgtP0, 0.4f) + Up * 100.f, 66.f, Dt, false);
				}
				if (t >= tHit && Once(3)) { if (AActor* Fb = C.FireBall.Get()) Fb->SetActorHiddenInGame(true); Steam(W, Bp, 1.15f); AZoogiFabFX::Play(W, VFX(TEXT("NS_Meteor_hit")), Bp, 1.1f, 2.5f); C.Shake = 1.2f; ZoogiHaptics::Rumble(0.5f, 1.f, W, TEXT("storm_combo")); ZoogiFilm::Mark(TEXT("storm_geyser_flare")); }
				if (t >= tDown && Once(4)) { AZoogiFabFX::Play(W, VFX(TEXT("NS_Meteor_hit_2")), C.TgtP0, 0.9f, 2.5f); AZoogiFX::Niagara(W, TEXT("NS_Dust"), C.TgtP0, FRotator::ZeroRotator, 1.6f); ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 1.f, 0.85f); ZoogiUtil::PlaySfx(G, TEXT("Debris"), 0.8f, 1.f); C.Shake = 1.f; }
				if (T) T->SetActorLocation(Bp, false, nullptr, ETeleportType::TeleportPhysics);
			}
			else
			{	// ---- TYPHOON INFERNO: a fire tornado and a water tornado meet on him, become one steam typhoon, rip the Shadow out
				const float tMeet = 2.2f, tHit = C.HitT;
				if (Once(0))
				{
					C.TwF = Twister(W, C.TgtP0 + C.Sd * 1500.f, 1100.f, FLinearColor(1.f, 0.35f, 0.05f, 0.9f), FLinearColor(1.f, 0.55f, 0.15f, 0.5f));
					C.TwW = Twister(W, C.TgtP0 - C.Sd * 1500.f, 1100.f, FLinearColor(0.15f, 0.55f, 1.f, 0.9f), FLinearColor(0.5f, 0.85f, 1.f, 0.5f));
					C.Mine.Add(C.TwF); C.Mine.Add(C.TwW);
					ZoogiUtil::PlaySfx(G, TEXT("StingStorm"), 1.f, 1.f);
					if (USoundBase* Ts = LoadObject<USoundBase>(nullptr, TEXT("/Game/VFX/KriptoFX/Effect11/Audio/S_Tornado.S_Tornado"), nullptr, LOAD_NoWarn | LOAD_Quiet)) UGameplayStatics::PlaySound2D(W, Ts, 0.8f * ZoogiUtil::GetSfxVolume(), 0.8f);
					ZoogiFilm::Mark(TEXT("storm_tornadoes"));
				}
				const float km = Ease(Seg(t, 0.2f, tMeet));
				const float Spin = 420.f * t;
				if (t < tMeet && C.FxT <= 0.f) { C.FxT = 0.12f; if (AActor* A = C.TwF.Get()) AZoogiFX::Stylized(W, TEXT("Fire_v2"), A->GetActorLocation() + Up * FMath::FRandRange(80.f, 800.f), 0.35f); if (AActor* A = C.TwW.Get()) AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_hit")), A->GetActorLocation() + Up * FMath::FRandRange(80.f, 700.f), 0.6f, 1.2f); }
				if (AActor* A = C.TwF.Get()) { A->SetActorLocationAndRotation(C.TgtP0 + C.Sd * (1500.f * (1.f - km)) + FRotator(0.f, Spin, 0.f).Vector() * 80.f * km, FRotator(0.f, Spin, 0.f)); }
				if (AActor* A = C.TwW.Get()) { A->SetActorLocationAndRotation(C.TgtP0 - C.Sd * (1500.f * (1.f - km)) - FRotator(0.f, Spin, 0.f).Vector() * 80.f * km, FRotator(0.f, -Spin, 0.f)); }
				if (t >= tMeet && Once(1))
				{	// they meet: one white steam typhoon
					TintTwister(C.TwF.Get(), FLinearColor(0.92f, 0.95f, 1.f, 0.85f), FLinearColor(1.f, 1.f, 1.f, 0.45f)); TintTwister(C.TwW.Get(), FLinearColor(0.85f, 0.9f, 1.f, 0.6f), FLinearColor(0.95f, 0.97f, 1.f, 0.35f));
					if (AActor* A = C.TwF.Get()) A->SetActorScale3D(FVector(1.35f)); if (AActor* A = C.TwW.Get()) A->SetActorScale3D(FVector(1.6f));
					Steam(W, C.TgtP0 + Up * 200.f, 0.8f); C.Shake = 0.8f; ZoogiFilm::Mark(TEXT("storm_typhoon"));
				}
				FVector Bp = C.TgtP0;
				if (t >= tMeet)
				{	// lifted in the spiral, the Shadow torn out in purple smoke
					const float k = Ease(Seg(t, tMeet, tHit));
					Bp = C.TgtP0 + Up * (900.f * k) + FRotator(0.f, Spin * 1.3f, 0.f).Vector() * (160.f * k);
					if (C.FxT <= 0.f && t < tHit) { C.FxT = 0.3f; AZoogiFX::Spawn(W, Bp + FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-0.5f, 0.5f)) * 90.f, ColDark, 70.f, 0.6f, false, 8.f); AZoogiFX::Spawn(W, Bp, ColDark, 90.f, 0.4f, false, 6.f); }
				}
				if (t >= tHit)
				{
					if (Once(2))
					{	// the Shadow is ripped out: a purple blast flying off, the white flash
						Steam(W, Bp, 1.1f); AZoogiFX::Spawn(W, Bp, ColDark, 600.f, 0.8f, true, 10.f);
						for (int32 i = 0; i < 8; ++i) AZoogiFX::Spawn(W, Bp + FRotator(0.f, 45.f * i, 0.f).Vector() * 260.f + Up * FMath::FRandRange(-60.f, 160.f), ColDark, 110.f, 1.f, false, 9.f); // the Shadow shreds into purple wisps
						AZoogiFX::Stylized(W, TEXT("ElectricShock"), Bp, 0.6f);
						ZoogiUtil::PlaySfx(G, TEXT("StingVoid"), 1.f, 0.9f); C.Shake = 1.6f; ZoogiHaptics::Rumble(0.8f, 1.f, W, TEXT("storm_finale")); ZoogiFilm::Mark(TEXT("storm_shadow_out"));
					}
					const float k = Seg(t, tHit, tHit + 1.2f);
					const float Hgt = 900.f * (1.f - k * k);
					Bp = C.TgtP0 + Up * Hgt;
					for (AActor* A : { C.TwF.Get(), C.TwW.Get() }) if (A) { const float s = FMath::Max(0.05f, 1.f - Seg(t, tHit, tHit + 0.8f)); A->SetActorScale3D(FVector(1.5f * s, 1.5f * s, 1.5f)); }
				}
				if (T) T->SetActorLocation(Bp, false, nullptr, ETeleportType::TeleportPhysics);
				if (t < tMeet) Frame(Cam, C.TgtP0 - C.Dir * 2300.f + Up * 900.f, C.TgtP0 + Up * 300.f, 70.f, Dt, bSnap);
				else if (t < tHit) Frame(Cam, C.TgtP0 - C.Dir * 1500.f + C.Sd * 400.f + Up * (300.f + 500.f * Seg(t, tMeet, tHit)), Bp, 66.f, Dt, false);
				else Frame(Cam, C.TgtP0 - C.Dir * 1600.f - C.Sd * 500.f + Up * 700.f, Bp + Up * 100.f, 68.f, Dt, false);
			}
			if (t >= C.Len) { End(); return false; }
			return true;
		}

		void Start(AZoogiGameMode* G, int32 Kind)
		{
			UWorld* W = G->GetWorld(); if (!W || !G->Arena || C.bOn) return;
			AZoogiBall* Hero = G->Balls.IsValidIndex(0) ? G->Balls[0].Get() : nullptr; if (!Hero || Hero->bOut) return;
			C = FCine(); C.bOn = true; C.Kind = Kind; C.T0 = FPlatformTime::Seconds();
			C.Len = Kind == 0 ? 4.6f : Kind == 1 ? 5.0f : 6.6f; C.HitT = Kind == 0 ? 2.4f : Kind == 1 ? 2.9f : 4.2f;
			C.Hero = Hero; C.HeroP = Hero->BallLocation(); C.Ctr = G->Arena->GetActorLocation(); C.Rk = G->Arena->GetKnockoffRadius();
			if (M.Mode == 2) { C.Tgt = Boss(G); }
			FVector Tp;
			if (AZoogiBall* T = C.Tgt.Get()) Tp = T->BallLocation();
			else
			{	// stop 1: the middle of the orbs (where the storm sprites guard them)
				FVector Sum = FVector::ZeroVector; int32 N = 0; for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut) { Sum += O->OrbLocation(); ++N; }
				Tp = N ? Sum / N : C.Ctr + FVector(0, 0, C.HeroP.Z - C.Ctr.Z);
			}
			C.TgtP = C.TgtP0 = Tp;
			C.Dir = (Tp - C.HeroP).GetSafeNormal2D(); if (C.Dir.IsNearlyZero()) C.Dir = (C.Ctr - C.HeroP).GetSafeNormal2D(); if (C.Dir.IsNearlyZero()) C.Dir = FVector(1, 0, 0);
			C.Sd = FVector::CrossProduct(Up, C.Dir).GetSafeNormal();
			for (AZoogiBall* B : G->Balls) if (B)
			{
				FFrz F; F.B = B;
				if (B->Sphere) { F.bSim = B->Sphere->IsSimulatingPhysics(); if (F.bSim) { F.Lin = B->Sphere->GetPhysicsLinearVelocity(); F.Ang = B->Sphere->GetPhysicsAngularVelocityInRadians(); B->Sphere->SetSimulatePhysics(false); } }
				C.Frz.Add(F);
				if (B != Hero && B != C.Tgt.Get() && !B->IsHidden()) { B->SetActorHiddenInGame(true); C.Hid.Add(B); } // only the two stars of the shot
			}
			{	// the HUD steps aside
				TArray<UUserWidget*> Ws; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W, Ws, UUserWidget::StaticClass(), true);
				for (UUserWidget* Uw : Ws) if (Uw && Uw->IsInViewport()) { const ESlateVisibility Vz = Uw->GetVisibility(); if (Vz == ESlateVisibility::Hidden || Vz == ESlateVisibility::Collapsed) continue; C.Wids.Add(TPair<TWeakObjectPtr<UUserWidget>, ESlateVisibility>(Uw, Vz)); Uw->SetVisibility(ESlateVisibility::Hidden); }
			}
			ZoogiFlags::SetHidden(true);
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ACameraActor* Ca = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(C.HeroP - C.Dir * 500.f + Up * 200.f), Sp)) { Ca->GetCameraComponent()->SetFieldOfView(62.f); Ca->GetCameraComponent()->bConstrainAspectRatio = false; C.Cam = Ca; }
			if (APlayerController* Pc = W->GetFirstPlayerController()) { C.OldView = Pc->GetViewTarget(); if (C.Cam.IsValid()) Pc->SetViewTarget(C.Cam.Get()); }
			Script(Kind);
			ZoogiFilm::Begin(FString::Printf(TEXT("storm_combo_%d"), Kind + 1), C.Len + 0.6f);
			UE_LOG(LogZoogi, Log, TEXT("STORM COMBO %d %s starts (stop %d)"), Kind + 1, ComboName(Kind), M.Mode);
			CineTick(0.f);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt) -> bool { return CineTick(Dt); }));
		}
	}

	bool Active() { return C.bOn; }
	bool Holds(const AZoogiBall* B) { return B && C.bOn && C.Tgt.Get() == B; }

	void ChainCombination(AZoogiGameMode* G, int32 K)
	{	// b436: the real combination in a REACTION chain plays its storm combo (stop 1) / hits Dark Bolt hard (stop 2)
		if (Off() || !G || M.G.Get() != G || C.bOn) return;
		if (M.Mode == 1) { UE_LOG(LogZoogi, Log, TEXT("STORM chain combination -> combo %d"), K + 1); Start(G, K); return; }
		if (M.Mode != 2 || M.bFreed) return;
		AZoogiBall* Bs = Boss(G); if (!Bs || Bs->bOut) return;
		const int32 Dmg = 60, Before = M.Hp; M.Hp = FMath::Max(0, M.Hp - Dmg); M.LastDmg = Dmg; M.Flash = 0.6f;
		G->PublicPopup(FString::Printf(TEXT("-%d COMBINATION"), Dmg), Bs->BallLocation() + Up * 220.f, ColDark);
		AZoogiFX::Spawn(G->GetWorld(), Bs->BallLocation(), ColDark, 320.f, 0.5f, true, 10.f);
		UE_LOG(LogZoogi, Log, TEXT("DARK BOLT combination hit: %d (%d / %d)"), Dmg, M.Hp, M.MaxHp);
		const int32 T1 = M.MaxHp * 2 / 3, T2 = M.MaxHp / 3;
		int32 Kind = -1;
		if (M.Hp <= 0 && M.Done < 3) Kind = 2; else if (Before > T2 && M.Hp <= T2 && M.Done < 2) Kind = 1; else if (Before > T1 && M.Hp <= T1 && M.Done < 1) Kind = 0;
		if (Kind >= 0) Start(G, Kind);
		else Say(TEXT("Dark Bolt"), TEXT("Hey! Two powers at once is CHEATING!"), ColDark, 0.4f, 2.6f);
	}

	void OnContact(AZoogiGameMode* G, AZoogiBall* Shooter, AZoogiBall* Victim, float ShotSpeed)
	{
		if (Off() || !G || M.Mode != 2 || M.G.Get() != G || M.bFreed || C.bOn || !Shooter || !Victim || Shooter == Victim) return;
		AZoogiBall* Bs = Boss(G); if (Victim != Bs) return;
		static TWeakObjectPtr<AZoogiBall> LastS; static double LastT = 0.0; const double Now = FPlatformTime::Seconds();
		if (LastS.Get() == Shooter && Now - LastT < 0.5) return; // one hit per contact
		LastS = Shooter; LastT = Now;
		const int32 Dmg = FMath::Clamp(FMath::RoundToInt(12.f + ShotSpeed / 110.f), 12, 45);
		const int32 Before = M.Hp; M.Hp = FMath::Max(0, M.Hp - Dmg); M.LastDmg = Dmg; M.Flash = 0.5f;
		UWorld* W = G->GetWorld();
		const FVector P = Victim->BallLocation();
		G->PublicPopup(FString::Printf(TEXT("-%d"), Dmg), P + Up * 200.f, ColDark);
		AZoogiFX::Spawn(W, P, ColDark, 220.f, 0.4f, true, 10.f); AZoogiFX::Spawn(W, P + Up * 30.f, ColDark, 90.f, 0.35f, false, 9.f);
		ZoogiUtil::PlaySfx(G, TEXT("HitCrush"), 1.f, 0.9f);
		UE_LOG(LogZoogi, Log, TEXT("DARK BOLT hit by P%d for %d (%d / %d)"), Shooter->PlayerIndex + 1, Dmg, M.Hp, M.MaxHp);
		const int32 T1 = M.MaxHp * 2 / 3, T2 = M.MaxHp / 3;
		if (Before > T1 && M.Hp <= T1 && M.Done < 1) M.Pending = 0;
		else if (Before > T2 && M.Hp <= T2 && M.Done < 2) M.Pending = FMath::Max(M.Pending, 1);
		if (M.Hp <= 0 && M.Done < 3) M.Pending = 2;
		if (M.Pending < 0 && M.TauntCd <= 0.f)
		{	// he talks back
			M.TauntCd = 5.f;
			static const TCHAR* Ts[] = { TEXT("Ow! ...I mean, that tickled."), TEXT("The Shadow says hi!"), TEXT("You hit like a raindrop, Blue."), TEXT("Bolt can't hear you. Leave a message."), TEXT("Is that all the storm you've got?") };
			static int32 Ti = 0; Say(TEXT("Dark Bolt"), Ts[(Ti++) % UE_ARRAY_COUNT(Ts)], ColDark, 0.f, 2.6f);
		}
	}

	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (Off() || !G) return;
		const int32 Want = WantMode();
		if (!Want || G->Phase == EZoogiPhase::Menu) { if (M.Mode) M = FMs(); return; }
		if (M.G.Get() != G || M.Mode != Want) { M = FMs(); M.G = G; M.Mode = Want; UE_LOG(LogZoogi, Log, TEXT("STORM stop %d rules on"), Want); }
		if (C.bOn) return;
		UWorld* W = G->GetWorld();
		M.TauntCd -= RealDt; M.Flash = FMath::Max(0.f, M.Flash - RealDt);
		const bool bAim = G->Phase == EZoogiPhase::Aiming;
		if (!M.bIntro && bAim && G->PhaseTime > 0.8f)
		{	// the comic opening
			M.bIntro = true;
			if (M.Mode == 1)
			{
				Say(TEXT("Vex"), TEXT("Fire alone? Fizzles. Water alone? Splashes."), ColVex, 0.f);
				Say(TEXT("Blue"), TEXT("And together... soup?"), ColBlue, 2.9f);
				Say(TEXT("Vex"), TEXT("STEAM, genius. Score 100 and I'll show you."), ColVex, 5.8f);
			}
			else
			{
				Say(TEXT("Dark Bolt"), TEXT("Bolt's not home right now. Leave a message."), ColDark, 0.f);
				Say(TEXT("Blue"), TEXT("Bolt! It's me! Snap out of it!"), ColBlue, 2.9f);
				Say(TEXT("Vex"), TEXT("Every hit cracks the Shadow. Hit him HARD!"), ColVex, 5.8f);
			}
		}
		// the test: one combo per P1 turn
		static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("ZoogiStormComboTest"));
		if (bTest && bAim && G->ActivePlayer == 0 && G->PhaseTime > 1.4f && G->TurnCounter != M.TestTurn && M.Done < (M.Mode == 2 ? 3 : 2) && M.Pending < 0)
		{
			M.TestTurn = G->TurnCounter; M.Pending = M.Done;
			if (M.Mode == 2) M.Hp = M.Pending == 0 ? M.MaxHp * 2 / 3 : M.Pending == 1 ? M.MaxHp / 3 : 0;
		}
		if (M.Mode == 1 && M.Pending < 0 && G->Balls.IsValidIndex(0) && G->Balls[0])
		{
			const int32 Sc = G->Balls[0]->Score;
			if (M.Done == 0 && Sc >= 100) M.Pending = 0;
			else if (M.Done == 1 && Sc >= 250) { M.Pending = 1; Say(TEXT("Vex"), TEXT("250! Time for the big one."), ColVex, 0.f, 2.2f); }
		}
		if (M.Mode == 2)
		{	// Dark Bolt's shadow aura
			if (AZoogiBall* Bs = Boss(G)) if (!Bs->bOut && !M.bFreed && (M.AuraT -= RealDt) <= 0.f)
			{
				M.AuraT = 0.45f; const FVector P = Bs->BallLocation();
				AZoogiFX::Spawn(W, P - Up * 40.f, ColDark, 150.f, 0.6f, true, 7.f);
				if (FMath::FRand() < 0.5f) AZoogiFX::Spawn(W, P + Up * FMath::FRandRange(20.f, 90.f) + FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f) * 40.f, ColDark, 45.f, 0.7f, false, 7.f); // small purple wisps
			}
		}
		if (M.Pending >= 0 && bAim && G->PhaseTime > 1.8f && !ZoogiWallCine::BannerUp())
		{
			const int32 K = M.Pending; M.Pending = -1;
			Start(G, K);
		}
	}

	void DrawHud(UCanvas* Cv)
	{
		if (!C.bOn || !Cv) return;
		const float Wd = Cv->ClipX, Ht = Cv->ClipY, U = FMath::Min(Wd, Ht) / 1080.f;
		const float t = (float)(FPlatformTime::Seconds() - C.T0);
		const float Bar = Ht * 0.09f * Ease(Seg(t, 0.f, 0.25f)) * (1.f - Ease(Seg(t, C.Len - 0.25f, C.Len)));
		{ FCanvasTileItem Tb(FVector2D(0, 0), FVector2D(Wd, Bar), FLinearColor::Black); Cv->DrawItem(Tb); FCanvasTileItem Bb(FVector2D(0, Ht - Bar), FVector2D(Wd, Bar), FLinearColor::Black); Cv->DrawItem(Bb); }
		const int32 Of = M.Mode == 2 ? 3 : 2;
		ZoogiFunCanvasText(Cv, FString::Printf(TEXT("COMBO %d / %d   FIRE + WATER"), C.Kind + 1, Of), Wd * 0.5f, Bar * 0.5f + 6.f * U, 30.f * U, ColSteam, 1, 0);
		if (t >= C.HitT && t < C.HitT + 1.9f)
		{	// the title slams in
			const float a = Seg(t, C.HitT, C.HitT + 0.18f), Pp = 1.f + 0.5f * (1.f - Ease(a));
			ZoogiFunCanvasText(Cv, FString(ComboName(C.Kind)) + TEXT("!"), Wd * 0.5f, Ht * 0.3f, 96.f * U * Pp, C.Kind == 2 ? ColSteam : FLinearColor(1.f, 0.85f, 0.35f), 1, 0);
		}
		int32 Slot = 0;
		for (int32 Li = C.Lines.Num() - 1; Li >= 0; --Li)
		{
			const FLn& L = C.Lines[Li];
			const float Age = t - L.At; if (Age < 0.f || Age > 2.4f) continue;
			ZoogiFunCanvasBubble(Cv, Wd, Ht, U, ZoogiP5::Portrait(L.Face), L.Who.ToUpper(), L.Text, L.Col, Age, 2.4f, Slot);
			if (++Slot >= 2) break;
		}
	}

	void DrawBar(AZoogiGameMode* G, UCanvas* Cv)
	{
		if (Off() || !G || !Cv || M.Mode != 2 || M.G.Get() != G || C.bOn || G->Phase == EZoogiPhase::Menu) return;
		const float Wd = Cv->ClipX, Ht = Cv->ClipY, U = FMath::Min(Wd, Ht) / 1080.f;
		const float Bw = FMath::Min(Wd * 0.46f, 860.f * U), Bh = 26.f * U, X0 = (Wd - Bw) * 0.5f, Y0 = Ht * 0.155f;
		const float F = M.bFreed ? 0.f : (float)M.Hp / FMath::Max(1, M.MaxHp);
		FCanvasTileItem Bg(FVector2D(X0 - 4.f * U, Y0 - 4.f * U), FVector2D(Bw + 8.f * U, Bh + 8.f * U), FLinearColor(0.f, 0.f, 0.f, 0.75f)); Bg.BlendMode = SE_BLEND_Translucent; Cv->DrawItem(Bg);
		const FLinearColor Fill = FLinearColor::LerpUsingHSV(ColDark, FLinearColor(1.f, 0.3f, 0.6f), M.Flash * 2.f);
		FCanvasTileItem Hp(FVector2D(X0, Y0), FVector2D(Bw * F, Bh), Fill); Cv->DrawItem(Hp);
		static const TCHAR* Names[] = { TEXT("STEAM"), TEXT("GEYSER"), TEXT("TYPHOON") };
		for (int32 i = 0; i < 3; ++i)
		{	// where each combo triggers
			const float At = i == 0 ? 2.f / 3.f : i == 1 ? 1.f / 3.f : 0.f;
			const float X = X0 + Bw * At;
			FCanvasTileItem Tk(FVector2D(X - 2.f * U, Y0 - 6.f * U), FVector2D(4.f * U, Bh + 12.f * U), M.Done > i ? FLinearColor(0.4f, 1.f, 0.5f) : ColSteam); Cv->DrawItem(Tk);
			ZoogiFunCanvasText(Cv, Names[i], X, Y0 + Bh + 18.f * U, 18.f * U, M.Done > i ? FLinearColor(0.4f, 1.f, 0.5f) : ColSteam, 1, 0);
		}
		ZoogiFunCanvasText(Cv, M.bFreed ? FString(TEXT("BOLT IS FREE!")) : FString::Printf(TEXT("DARK BOLT   %d / %d"), M.Hp, M.MaxHp), Wd * 0.5f, Y0 - 22.f * U, 26.f * U, M.bFreed ? ColBolt : ColDark, 1, 0);
	}
}
