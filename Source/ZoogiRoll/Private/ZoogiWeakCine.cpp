// b433: three action shots for a WEAK POINT hit - see ZoogiWeakCine.h
#include "ZoogiWeakCine.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiFlags.h"
#include "ZoogiGolemBoss.h"
#include "ZoogiFX.h"
#include "ZoogiTypes.h"
#include "ZoogiHaptics.h"
#include "ZoogiFilm.h"
#include "ZoogiCosmosBoss.h"
#include "ZoogiScreenSmash.h"
#include "ZoogiWallCine.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Blueprint/UserWidget.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

namespace ZoogiWeakCine
{
	namespace
	{
		struct FFrz { TWeakObjectPtr<AZoogiBall> B; FVector Lin = FVector::ZeroVector, Ang = FVector::ZeroVector; bool bSim = false; };
		struct FSt
		{
			bool bOn = false, bHit = false, bBanked = false, bHid = false, bHead = false, bNamed = false;
			int32 Kind = 0, Next = 0, LastTurn = -99;
			double T0 = 0.0; float Len = 3.f, HitT = 1.f, FxT = 0.f, Shake = 0.f, LastT = 0.f;
			TWeakObjectPtr<AZoogiGameMode> G; TWeakObjectPtr<AZoogiBall> B; TWeakObjectPtr<AActor> Fly, OldView; TWeakObjectPtr<ACameraActor> Cam;
			TArray<FFrz> Frz;
			TArray<TWeakObjectPtr<AActor>> HidOrbs; // things right in front of the lens (orbs, rocks: they filled the frame)
			TArray<TWeakObjectPtr<AActor>> Near; // what may need to step aside
			TArray<TPair<TWeakObjectPtr<UUserWidget>, ESlateVisibility>> Wids; // the HUD widgets hidden for the shot
			FVector P0 = FVector::ZeroVector, Hp = FVector::ZeroVector, A = FVector(1, 0, 0), Sd = FVector(0, 1, 0), Back = FVector::ZeroVector,
				Bank = FVector::ZeroVector, Apex = FVector::ZeroVector, Ctr = FVector::ZeroVector, Head = FVector::ZeroVector, InDir = FVector(1, 0, 0), LastF = FVector::ZeroVector;
		};
		FSt S;
		const FVector Up(0.f, 0.f, 1.f);
		const TCHAR* KindName(int32 K) { return K == 1 ? TEXT("BANK SHOT!") : K == 2 ? TEXT("SKY SMASH!") : TEXT("WEAK POINT ATTACK!"); }
		const TCHAR* KindId(int32 K) { return K == 1 ? TEXT("weak_bank") : K == 2 ? TEXT("weak_skysmash") : TEXT("weak_attack"); }
		float Ease(float x) { x = FMath::Clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
		float Seg(float t, float a, float b) { return FMath::Clamp((t - a) / FMath::Max(0.001f, b - a), 0.f, 1.f); }

		AActor* Clone(UWorld* W, AZoogiBall* B)
		{	// a stand-in that looks like the Zoogi (its own meshes and materials), free to fly
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* F = W->SpawnActor<AActor>(AActor::StaticClass(), B->GetActorTransform(), Sp);
			if (!F) return nullptr;
			USceneComponent* Root = NewObject<USceneComponent>(F); Root->SetMobility(EComponentMobility::Movable); F->SetRootComponent(Root); Root->RegisterComponent();
			F->SetActorTransform(B->GetActorTransform());
			int32 N = 0;
			TInlineComponentArray<UStaticMeshComponent*> Sms(B);
			for (UStaticMeshComponent* Smc : Sms)
			{
				if (!Smc || Smc == B->Ring.Get() || !Smc->GetStaticMesh() || !Smc->IsVisible()) continue;
				UStaticMeshComponent* Nc = NewObject<UStaticMeshComponent>(F);
				Nc->SetStaticMesh(Smc->GetStaticMesh()); Nc->SetMobility(EComponentMobility::Movable); Nc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				for (int32 m = 0; m < Smc->GetNumMaterials(); ++m) Nc->SetMaterial(m, Smc->GetMaterial(m));
				Nc->SetupAttachment(Root); Nc->SetRelativeTransform(Smc->GetComponentTransform().GetRelativeTransform(B->GetActorTransform())); Nc->RegisterComponent();
				++N;
			}
			if (!N)
			{
				UStaticMeshComponent* Nc = NewObject<UStaticMeshComponent>(F);
				Nc->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Sphere"))); Nc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Nc->SetMaterial(0, ZoogiUtil::GlowMID(W, ZoogiUtil::PlayerColor(B->PlayerIndex), 3.f));
				Nc->SetupAttachment(Root); Nc->RegisterComponent();
			}
			return F;
		}

		void Impact(UWorld* W, AZoogiGameMode* G)
		{
			AZoogiBall* B = S.B.Get();
			const FLinearColor PC = B ? ZoogiUtil::PlayerColor(B->PlayerIndex) : FLinearColor(1.f, 0.8f, 0.3f), Gold(1.f, 0.82f, 0.25f);
			const float K = S.Kind == 2 ? 1.5f : S.Kind == 1 ? 1.15f : 1.f;
			AZoogiFX::Spawn(W, S.Hp, FLinearColor(1.f, 0.97f, 0.9f), 150.f * K, 0.18f, false, 10.f);
			AZoogiFX::Spawn(W, S.Hp - FVector(0, 0, 80.f), PC, 420.f * K, 0.6f, true, 8.f);
			AZoogiFX::Spawn(W, S.Hp - FVector(0, 0, 80.f), Gold, 280.f * K, 0.45f, true, 7.f);
			if (S.Kind == 2) { AZoogiFX::Spawn(W, S.Hp - FVector(0, 0, 70.f), FLinearColor(1.f, 0.5f, 0.15f), 1100.f, 1.0f, true, 9.f); AZoogiFX::Spawn(W, S.Hp - FVector(0, 0, 70.f), Gold, 1500.f, 1.3f, true, 6.f); }
			AZoogiFX::Stylized(W, TEXT("Mid_Explosion_v2"), S.Hp, 0.75f * K);
			AZoogiFX::Niagara(W, TEXT("NS_Burst_Red"), S.Hp, FRotator::ZeroRotator, 1.1f * K);
			ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 1.f, S.Kind == 2 ? 0.75f : 0.9f);
			ZoogiUtil::PlaySfx(G, TEXT("HitCrush"), 1.f, 0.8f);
			ZoogiHaptics::Rumble(0.45f, 1.f, W, TEXT("weak_point_smash"));
			G->PublicPopup(TEXT("CRITICAL!"), S.Hp + FVector(0, 0, 260.f), Gold);
			S.Shake = 1.f; S.bHit = true;
			ZoogiGolem::FaceHit(); // b433: the Volcanic lava titan behind the weak point takes it in the face
			ZoogiFilm::Mark(TEXT("weak_point_impact"));
			UE_LOG(LogZoogi, Log, TEXT("WEAK CINE: impact (%s)"), KindName(S.Kind));
		}

		void End()
		{
			AZoogiGameMode* G = S.G.Get();
			for (const FFrz& F : S.Frz)
				if (AZoogiBall* Bf = F.B.Get()) if (Bf->Sphere && F.bSim) { Bf->Sphere->SetSimulatePhysics(true); Bf->Sphere->SetPhysicsLinearVelocity(F.Lin); Bf->Sphere->SetPhysicsAngularVelocityInRadians(F.Ang); }
			if (AZoogiBall* B = S.B.Get())
			{	// back where it hit, bouncing off the weak point
				if (!S.bHid) B->SetActorHiddenInGame(false);
				const FVector At = S.Hp - S.InDir * (150.f + ZoogiConst::ZoogiRadius + 40.f);
				B->SetActorLocation(FVector(At.X, At.Y, S.P0.Z), false, nullptr, ETeleportType::TeleportPhysics);
				if (B->Sphere && B->Sphere->IsSimulatingPhysics()) B->SetPlanarVelocity(-S.InDir * 500.f, 0.f);
			}
			if (AActor* Fl = S.Fly.Get()) Fl->Destroy();
			for (const TWeakObjectPtr<AActor>& Ho : S.HidOrbs) if (AActor* Oa = Ho.Get()) Oa->SetActorHiddenInGame(false);
			S.HidOrbs.Reset();
			ZoogiFlags::SetHidden(false);
			for (const auto& Wv : S.Wids) if (UUserWidget* Uw = Wv.Key.Get()) Uw->SetVisibility(Wv.Value);
			S.Wids.Reset();
			if (G) if (UWorld* W = G->GetWorld()) if (APlayerController* Pc = W->GetFirstPlayerController()) if (AActor* Ov = S.OldView.Get()) Pc->SetViewTargetWithBlend(Ov, 0.35f);
			if (ACameraActor* Cm = S.Cam.Get()) Cm->SetLifeSpan(0.6f);
			S.bOn = false; S.Frz.Reset();
			UE_LOG(LogZoogi, Log, TEXT("WEAK CINE: done (%s)"), KindName(S.Kind));
		}

		bool Tick(float)
		{
			if (!S.bOn) return false;
			AZoogiGameMode* G = S.G.Get(); UWorld* W = G ? G->GetWorld() : nullptr;
			ACameraActor* Cam = S.Cam.Get(); AActor* Fl = S.Fly.Get();
			if (!G || !W || !Cam || !Fl) { End(); return false; }
			const float t = (float)(FPlatformTime::Seconds() - S.T0), Dt = FMath::Clamp(t - S.LastT, 0.f, 0.1f); S.LastT = t;
			FVector F, E, L; float Fov = 65.f; bool bMove = true;
			const float H = S.HitT;
			if (t >= H)
			{	// after the hit: it bounces back off the weak point, the camera holds on the impact (and the boss above it)
				const float k = Ease(Seg(t, H, H + 0.8f)), u = Seg(t, H, S.Len);
				F = S.Hp - S.InDir * (40.f + 150.f * k) + Up * (FMath::Sin(PI * k) * 110.f);
				{	// a slow orbit round the impact, high enough to see the court round it
					const float Ang = (S.Kind == 1 ? -35.f : 35.f) + (S.Kind == 1 ? 30.f : -30.f) * u;
					const FVector Od = FRotator(0.f, Ang, 0.f).RotateVector(-S.InDir);
					const float Fk = ZoogiGolem::FaceActive() ? 2.2f : 1.f; // a lava titan behind it: pull back to show its whole face over the hit
					E = S.Hp + Od * ((S.Kind == 2 ? 820.f : 700.f) * Fk) + Up * ((S.Kind == 2 ? 520.f + 160.f * u : 360.f + 80.f * u) + 150.f * (Fk - 1.f)); Fov = S.Kind == 2 ? 70.f : 66.f;
				}
				L = FMath::Lerp(S.Hp, F, 0.5f) + Up * (40.f + 80.f * Ease(Seg(t, H + 0.6f, S.Len)));
				if (ZoogiGolem::FaceActive()) { L = FMath::Lerp(L, ZoogiGolem::FaceLook(), 0.15f + 0.35f * Ease(Seg(t, H + 0.3f, S.Len))); Fov = 74.f; } // and the lava titan it hit, whole face over the impact
				bMove = t < H + 0.8f;
			}
			else if (S.Kind == 0)
			{	// ATTACK: wind-up, then the rocket charge
				if (t < 0.5f)
				{
					F = FMath::Lerp(S.P0, S.Back, Ease(t / 0.5f));
					E = S.P0 - S.A * 650.f + S.Sd * 260.f + Up * 300.f; L = FMath::Lerp(F, S.Hp, 0.35f); Fov = 62.f; bMove = false;
				}
				else
				{
					const float k = FMath::Square(Seg(t, 0.5f, H));
					F = FMath::Lerp(S.Back, S.Hp - S.A * 40.f, k);
					E = F - S.A * 420.f + Up * 190.f + S.Sd * 45.f; L = S.Hp + Up * 60.f; Fov = FMath::Lerp(70.f, 96.f, k);
				}
			}
			else if (S.Kind == 1)
			{	// BANK: off the rim, then into the weak point
				if (t < 0.9f)
				{
					const float k = Ease(t / 0.9f);
					F = FMath::Lerp(S.P0, S.Bank, k) + Up * FMath::Sin(PI * k) * 60.f;
					const FVector Mid = (S.P0 + S.Bank + S.Hp) / 3.f, Dm = (Mid - S.Ctr).GetSafeNormal2D();
					E = S.Ctr - Dm * 500.f + Up * 1150.f; L = FMath::Lerp(Mid, F, 0.6f); Fov = 60.f;
				}
				else
				{
					if (!S.bBanked)
					{	// the bank: sparks off the rim
						S.bBanked = true; const FLinearColor PC = S.B.IsValid() ? ZoogiUtil::PlayerColor(S.B->PlayerIndex) : FLinearColor::White;
						AZoogiFX::Spawn(W, S.Bank, FLinearColor(1.f, 0.95f, 0.8f), 110.f, 0.18f, false, 10.f); AZoogiFX::Spawn(W, S.Bank - FVector(0, 0, 70.f), PC, 300.f, 0.4f, true, 8.f);
						AZoogiFX::Stylized(W, TEXT("Mid_Explosion"), S.Bank, 0.4f);
						ZoogiUtil::PlaySfx(G, TEXT("GuardClang"), 1.f, 1.1f); ZoogiHaptics::Kick(0.4f, W, TEXT("weak_bank")); S.Shake = 0.5f;
						ZoogiFilm::Mark(TEXT("weak_point_bank"));
					}
					const float k = FMath::Pow(Seg(t, 0.9f, H), 1.6f);
					F = FMath::Lerp(S.Bank, S.Hp - S.InDir * 40.f, k);
					E = F - S.InDir * 430.f + Up * 200.f; L = S.Hp + Up * 60.f; Fov = FMath::Lerp(70.f, 92.f, k);
				}
			}
			else
			{	// FLY & SMASH: up into the sky, a beat at the top, then the dive
				if (t < 1.0f)
				{
					const float k = Ease(t);
					F = FMath::Lerp(S.P0, S.Apex, k) + S.Sd * FMath::Sin(PI * k) * 320.f;
					E = S.P0 - S.A * 560.f + Up * 160.f; L = F; Fov = 70.f;
				}
				else if (t < 1.4f)
				{
					F = S.Apex + Up * FMath::Sin(PI * Seg(t, 1.f, 1.4f)) * 40.f;
					E = S.Apex + S.Sd * 520.f - S.A * 160.f - Up * 60.f; L = F; Fov = 55.f; bMove = false;
					if (S.FxT <= 0.f) { const FLinearColor PC = S.B.IsValid() ? ZoogiUtil::PlayerColor(S.B->PlayerIndex) : FLinearColor::White; AZoogiFX::Spawn(W, F, PC, 260.f, 0.35f, true, 12.f); S.FxT = 0.2f; }
				}
				else
				{
					const float k = FMath::Square(Seg(t, 1.4f, H));
					F = FMath::Lerp(S.Apex, S.Hp - S.InDir * 30.f + Up * 20.f, k);
					E = F + (S.Apex - S.Hp).GetSafeNormal() * 460.f + S.Sd * 140.f; L = S.Hp; Fov = FMath::Lerp(66.f, 92.f, k);
				}
			}
			if (!S.bHit && t >= H) Impact(W, G);
			if (!S.bNamed) { S.bNamed = true; G->PublicPopup(KindName(S.Kind), F + Up * 240.f, FLinearColor(1.f, 0.82f, 0.25f)); }
			// the Zoogi: a speed trail while it flies, and it rolls along its path
			S.FxT -= Dt;
			if (bMove && S.FxT <= 0.f && S.B.IsValid() && (F - S.LastF).Size() > 4.f) { S.FxT = 0.03f; AZoogiFX::Spawn(W, F, ZoogiUtil::PlayerColor(S.B->PlayerIndex), 32.f, 0.22f, false, 5.f); }
			const FVector Mv = F - S.LastF; S.LastF = F;
			FQuat Q = Fl->GetActorQuat();
			if (Mv.Size2D() > 0.5f) { const FVector Ax = FVector::CrossProduct(Up, Mv.GetSafeNormal2D()); Q = FQuat(Ax, Mv.Size() / ZoogiConst::ZoogiRadius) * Q; }
			Fl->SetActorLocationAndRotation(F, Q);
			// the camera, with a hit shake
			S.Shake = FMath::Max(0.f, S.Shake - Dt * 1.8f);
			if (S.Shake > 0.f) E += FMath::VRand() * 28.f * S.Shake;
			Cam->SetActorLocationAndRotation(E, (L - E).Rotation());
			for (const TWeakObjectPtr<AActor>& Na : S.Near) if (AActor* X = Na.Get()) if (!X->IsHidden() && FVector::Dist(X->GetActorLocation(), E) < 600.f) { X->SetActorHiddenInGame(true); S.HidOrbs.Add(X); }
			Cam->GetCameraComponent()->SetFieldOfView(Fov);
			if (t >= S.Len) { End(); return false; }
			return true;
		}
	}

	bool Active() { return S.bOn; }

	bool Play(AZoogiGameMode* G, AZoogiBall* B, const FVector& Hp)
	{
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoWeakCine"));
		static int32 Force = [](){ int32 v = -1; FParse::Value(FCommandLine::Get(), TEXT("ZoogiWeakCine="), v); return v; }();
		if (bOff || S.bOn || !G || !B || !G->GetWorld() || !G->Arena || ZoogiScreenSmash::Active() || ZoogiWallCine::Active()) return false;
		if (S.G.Get() == G && S.LastTurn == G->TurnCounter) return false; // once per turn
		UWorld* W = G->GetWorld();
		S = FSt{ }; // fresh state
		static int32 GNext = 0;
		S.Kind = Force >= 0 ? FMath::Clamp(Force, 0, 2) : (GNext++ % 3);
		S.bOn = true; S.G = G; S.B = B; S.LastTurn = G->TurnCounter; S.T0 = FPlatformTime::Seconds();
		S.Ctr = G->Arena->GetActorLocation();
		S.Hp = Hp; S.P0 = B->BallLocation(); S.LastF = S.P0;
		S.A = (Hp - S.P0).GetSafeNormal2D(); if (S.A.IsNearlyZero()) S.A = (Hp - S.Ctr).GetSafeNormal2D();
		S.Sd = FVector::CrossProduct(Up, S.A).GetSafeNormal();
		if ((S.P0 - S.Ctr).Size2D() > 50.f && FVector::DotProduct(S.Sd, S.Ctr - S.P0) < 0.f) S.Sd = -S.Sd; // the side shots look in over the court
		S.Back = S.P0 - S.A * 260.f + Up * 50.f;
		S.Apex = Hp - S.A * 350.f + Up * 1500.f;
		{	// the bank point: on the rim, 55 deg round from the weak point (the side the Zoogi is on)
			const FVector Dh = (Hp - S.Ctr).GetSafeNormal2D(); const float Sgn = FVector::DotProduct(FVector::CrossProduct(Dh, (S.P0 - S.Ctr).GetSafeNormal2D()), Up) >= 0.f ? 1.f : -1.f;
			const FVector Db = FRotator(0.f, 55.f * Sgn, 0.f).RotateVector(Dh);
			S.Bank = S.Ctr + Db * (G->Arena->GetKnockoffRadius() - 140.f); S.Bank.Z = S.P0.Z;
		}
		S.InDir = S.Kind == 1 ? (Hp - S.Bank).GetSafeNormal2D() : S.A;
		S.HitT = S.Kind == 0 ? 1.1f : S.Kind == 1 ? 1.6f : 1.8f;
		S.Len = S.Kind == 0 ? 2.6f : S.Kind == 1 ? 3.0f : 3.3f;
		S.bHead = ZoogiCosmosBoss::HeadPoint(S.Head);
		// everything holds still; the real Zoogi hides, a stand-in flies
		for (AZoogiBall* Bb : G->Balls) if (Bb)
		{
			FFrz Fz; Fz.B = Bb;
			if (Bb->Sphere) { Fz.bSim = Bb->Sphere->IsSimulatingPhysics(); if (Fz.bSim) { Fz.Lin = Bb->Sphere->GetPhysicsLinearVelocity(); Fz.Ang = Bb->Sphere->GetPhysicsAngularVelocityInRadians(); Bb->Sphere->SetSimulatePhysics(false); } }
			S.Frz.Add(Fz);
		}
		S.bHid = B->IsHidden();
		S.Fly = Clone(W, B);
		B->SetActorHiddenInGame(true);
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACameraActor* Ca = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(S.P0 - S.A * 600.f + Up * 200.f), Sp)) { Ca->GetCameraComponent()->SetFieldOfView(65.f); Ca->GetCameraComponent()->bConstrainAspectRatio = false; S.Cam = Ca; }
		if (APlayerController* Pc = W->GetFirstPlayerController()) { S.OldView = Pc->GetViewTarget(); if (S.Cam.IsValid()) Pc->SetViewTarget(S.Cam.Get()); }
		{	// the HUD steps aside for the shot
			TArray<UUserWidget*> Ws; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W, Ws, UUserWidget::StaticClass(), true);
			for (UUserWidget* Uw : Ws) if (Uw && Uw->IsInViewport()) { const ESlateVisibility Vz = Uw->GetVisibility(); if (Vz == ESlateVisibility::Hidden || Vz == ESlateVisibility::Collapsed) continue; S.Wids.Add(TPair<TWeakObjectPtr<UUserWidget>, ESlateVisibility>(Uw, Vz)); Uw->SetVisibility(ESlateVisibility::Hidden); }
		}
		ZoogiFlags::SetHidden(true); // the Z flags stood in front of the lens
		for (AZoogiOrb* O : G->Orbs) if (O) S.Near.Add(O);
		for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
		{	// props near the weak point / the flight (the camera passes them): rocks, domes, crates - never the lava titan or a landmark
			AStaticMeshActor* X = *It; if (!X || X->IsHidden() || X->Tags.Contains(TEXT("LavaTitan")) || X->Tags.Contains(TEXT("ScreenSmash"))) continue;
			const FVector Xl = X->GetActorLocation();
			if (FVector::Dist2D(Xl, S.Hp) < 2600.f || FVector::Dist2D(Xl, S.P0) < 1500.f) S.Near.Add(X);
		}
		ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, S.Kind == 2 ? 0.7f : 0.9f);
		ZoogiFilm::Begin(KindId(S.Kind), S.Len + 0.6f);
		UE_LOG(LogZoogi, Log, TEXT("WEAK CINE: P%d %s - %s"), B->PlayerIndex + 1, *B->Def.Name, KindName(S.Kind));
		Tick(0.f);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt) -> bool { return Tick(Dt); }));
		return true;
	}

	void TestTick(AZoogiGameMode* G, const FVector& Hp)
	{	// -ZoogiWeakCineTest: on each of P1's first three turns, P1 is lined up 6 m in front of the weak point and fires at it (full power)
		static const bool bT = FParse::Param(FCommandLine::Get(), TEXT("ZoogiWeakCineTest")); if (!bT || !G || !G->Arena || S.bOn) return;
		static int32 Done = 0, Turn = -1; static double T0 = 0.0; static bool bPlaced = false;
		if (Done >= 3 || G->Phase != EZoogiPhase::Aiming || G->ActivePlayer != 0 || G->PhaseTime < 1.2f || !G->Balls.IsValidIndex(0) || !G->Balls[0]) return;
		AZoogiBall* B = G->Balls[0];
		if (Turn != G->TurnCounter) { Turn = G->TurnCounter; bPlaced = false; }
		const FVector C = G->Arena->GetActorLocation(), In = (C - Hp).GetSafeNormal2D();
		if (!bPlaced)
		{
			bPlaced = true; T0 = FPlatformTime::Seconds();
			const FVector P = Hp + In * 600.f;
			B->SetActorLocation(FVector(P.X, P.Y, B->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			if (B->Sphere && B->Sphere->IsSimulatingPhysics()) { B->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector); B->Sphere->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector); }
			UE_LOG(LogZoogi, Log, TEXT("WEAK CINE test: P1 lined up on the weak point (turn %d)"), G->TurnCounter);
		}
		else if (FPlatformTime::Seconds() - T0 > 0.6 && Done < 3 && G->PhaseTime > 1.8f)
		{
			++Done; S.LastTurn = -99;
			const FVector D = (Hp - B->BallLocation()).GetSafeNormal2D();
			G->SetAim(true, D * (ZoogiConst::FullPull / ZoogiConst::DragScale)); const bool bOk = G->ReleaseAim();
			UE_LOG(LogZoogi, Log, TEXT("WEAK CINE test: P1 fires at the weak point (%s)"), bOk ? TEXT("launched") : TEXT("refused"));
			bPlaced = false; Turn = G->TurnCounter;
		}
	}
}
