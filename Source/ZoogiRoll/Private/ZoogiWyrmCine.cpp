// b421: the Dune Wyrm WATER CANNON finisher; b422: every raid boss with that stop's own skill - see ZoogiWyrmCine.h
#include "ZoogiWyrmCine.h"
#include "ZoogiSnakeRig.h"
#include "ZoogiWyrmRing.h" // b437
#include "ZoogiHaptics.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiTypes.h"
#include "ZoogiFX.h"
#include "ZoogiFabFX.h"
#include "ZoogiFilm.h"
#include "ZoogiRaid.h"
#include "ZoogiCosmosBoss.h"
#include "ZoogiStory.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "EngineUtils.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

namespace ZoogiWyrmCine
{
	namespace
	{
		struct FFrozen { TWeakObjectPtr<AZoogiBall> B; FVector Lin = FVector::ZeroVector, Ang = FVector::ZeroVector; bool bSim = false; };
		struct FWid { TWeakObjectPtr<UUserWidget> Wd; ESlateVisibility Vis = ESlateVisibility::Visible; };
		typedef TWeakObjectPtr<AStaticMeshActor> FPartPtr;
		struct FCine
		{
			bool bOn = false; int32 Opt = 1; double Last = 0.0; float Tl = 0.f; int32 Ev = 0;
			TWeakObjectPtr<AZoogiGameMode> G; TWeakObjectPtr<AZoogiBall> Hero;
			TWeakObjectPtr<ACameraActor> Cam; TWeakObjectPtr<AActor> OldView;
			FVector Ctr = FVector::ZeroVector, D = FVector(1, 0, 0), S = FVector(0, 1, 0), Base = FVector::ZeroVector, HeroP = FVector::ZeroVector;
			float FloorZ = 0.f, Shake = 0.f, Recoil = 0.f, BossHp = 1.f;
			TArray<FPartPtr> Body, Bands, Hump, HumpBands, Fangs;
			FPartPtr Head, Mouth, Core, EyeL, EyeR, Beam, JawU, JawL;
			FVector HeadPos = FVector::ZeroVector, HeadFwd = FVector(-1, 0, 0), CorePos = FVector::ZeroVector, Muzzle = FVector::ZeroVector, BeamFront = FVector::ZeroVector;
			TArray<FFrozen> Frozen; TArray<TWeakObjectPtr<AActor>> Hidden; TArray<FWid> Wids;
			double NextFx = 0.0;
			bool bLive = false, bTapped = true; float WaitT = 0.f, Hp0 = 1.f, Hp1 = 0.38f; int32 Dmg = 62;
			// b422: every raid boss, with that stop's own skill
			int32 Fx = 0; bool bWorm = true; FString Skill = TEXT("WATER CANNON"), Sub = TEXT("FINISHER  -  INTO THE CORE"), BossName = TEXT("DUNE WYRM"); FLinearColor Col = FLinearColor(0.1f, 0.55f, 0.95f);
			FVector Target = FVector::ZeroVector, HeroHome = FVector::ZeroVector; bool bMovedHero = false;
			TArray<FPartPtr> Extra, AllyBeams; TArray<TWeakObjectPtr<AZoogiBall>> Allies; FPartPtr Wave, Ramp, Pillar;
			TWeakObjectPtr<AActor> Snake; // b437: Evan's golden snake, bent along the spine
		};
		struct FBossCfg { const TCHAR* Mission; const TCHAR* Skill; const TCHAR* Sub; const TCHAR* Ready; int32 Fx; const TCHAR* Hex; };
		// Fx: 0 water beam (the built wyrm), 1 ice wall ramp ride, 2 fire meteors, 3 energy shockwave, 4 awaken beam, 5 showtime rainbow
		const FBossCfg GCfg[] = {
			{ TEXT("c3_m4"), TEXT("WATER CANNON"), TEXT("FINISHER  -  INTO THE CORE"), TEXT("WATER CANNON READY - THE CORE IS OPEN!"), 0, TEXT("#1A8CF2") },
			{ TEXT("c2_m4"), TEXT("ICE WALL"), TEXT("FINISHER  -  RIDE THE WALL TO ITS HEART"), TEXT("ICE WALL READY - MAKE THE WALL YOUR ROAD!"), 1, TEXT("#38C8F0") },
			{ TEXT("c4_m4"), TEXT("FIRE METEORS"), TEXT("FINISHER  -  BRING THE SKY DOWN"), TEXT("FIRE METEORS READY - BRING THE SKY DOWN!"), 2, TEXT("#F05A14") },
			{ TEXT("c5_m4"), TEXT("AWAKEN"), TEXT("FINISHER  -  TRUE FORM"), TEXT("AWAKEN READY - CALL YOUR TRUE FORM!"), 4, TEXT("#E8B020") },
			{ TEXT("c8_m3"), TEXT("ENERGY SHOCKWAVE"), TEXT("FINISHER  -  EVERYBODY, ON MY SIGNAL"), TEXT("ENERGY SHOCKWAVE READY - ON YOUR SIGNAL!"), 3, TEXT("#8C46E6") },
			{ TEXT("c9_m3"), TEXT("SHOWTIME"), TEXT("FINISHER  -  THE WHOLE RING BELIEVES"), TEXT("SHOWTIME READY - THE WHOLE RING BELIEVES!"), 5, TEXT("#F0C828") } };
		bool GArabRaid = false; // b439: a Raid-mode match on Arabian Nights = the Dune Wyrm raid (set by BossWanted)
		const FBossCfg* CfgFor(const FString& Mi)
		{
			static FString Force; static bool bF = false; if (!bF) { bF = true; FParse::Value(FCommandLine::Get(), TEXT("ZoogiBossCineMission="), Force); }
			const FString Id = !Force.IsEmpty() ? Force : (Mi.IsEmpty() && GArabRaid && ZoogiRaid::Active()) ? FString(TEXT("c3_m4")) : Mi;
			for (const FBossCfg& Cf : GCfg) if (Id == Cf.Mission) return &Cf;
			return nullptr;
		}
		FCine C;
		const float Len = 7.0f, tMenu = 1.6f, tRise = 2.5f, tFire = 3.1f, tHit = 3.5f, tEnd = 4.6f;
		const int32 NBody = 22, NHump = 12;

		float Ease(float x) { x = FMath::Clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
		float Seg(float t, float a, float b) { return FMath::Clamp((t - a) / FMath::Max(0.001f, b - a), 0.f, 1.f); }
		void Once(int32 Id, TFunctionRef<void()> Fn) { if (!(C.Ev & (1 << Id))) { C.Ev |= (1 << Id); Fn(); } }
		const TCHAR* VFX(const TCHAR* N) { static TMap<FString, FString> M; FString& P = M.FindOrAdd(N); if (P.IsEmpty()) P = FString::Printf(TEXT("/Game/StylizedToonVFX3/Effects/%s.%s"), N, N); return *P; }
		const TCHAR* SFX(const TCHAR* N) { static TMap<FString, FString> M; FString& P = M.FindOrAdd(N); if (P.IsEmpty()) P = FString::Printf(TEXT("/Game/StylizedToonVFX3/Audio/Cues/%s_Cue.%s_Cue"), N, N); return *P; }

		UStaticMesh* Shape(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet); }
		AStaticMeshActor* Part(UWorld* W, const TCHAR* Sh, UMaterialInterface* Mt, bool bShadow = true)
		{
			UStaticMesh* Mesh = Shape(Sh); if (!Mesh) return nullptr;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FVector(0, 0, -5000.f)), Sp);
			if (!A) return nullptr;
			A->SetMobility(EComponentMobility::Movable); A->Tags.Add(TEXT("WyrmCine"));
			UStaticMeshComponent* Smc = A->GetStaticMeshComponent();
			Smc->SetStaticMesh(Mesh); Smc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Smc->SetCastShadow(bShadow);
			if (Mt) Smc->SetMaterial(0, Mt);
			return A;
		}
		// BasicShapes: Cylinder 100 tall / 50 radius, Sphere 100 across, Cone 100 tall / 50 radius - all centred on the pivot
		void Tube(AStaticMeshActor* A, const FVector& P0, const FVector& P1, float R)
		{
			if (!A) return; const FVector Ax = P1 - P0; const float L = FMath::Max(1.f, (float)Ax.Size());
			A->SetActorLocationAndRotation((P0 + P1) * 0.5f, FRotationMatrix::MakeFromZ(Ax / L).Rotator());
			A->SetActorScale3D(FVector(R / 50.f, R / 50.f, L / 100.f));
		}
		void Blob(AStaticMeshActor* A, const FVector& P, const FVector& Fwd, const FVector& Size)
		{
			if (!A) return; A->SetActorLocationAndRotation(P, FRotationMatrix::MakeFromX(Fwd.GetSafeNormal()).Rotator()); A->SetActorScale3D(Size / 100.f);
		}
		void Spike(AStaticMeshActor* A, const FVector& Root, const FVector& Dir, float R, float L)
		{
			if (!A) return; A->SetActorLocationAndRotation(Root + Dir * L * 0.5f, FRotationMatrix::MakeFromZ(Dir).Rotator()); A->SetActorScale3D(FVector(R / 50.f, R / 50.f, L / 100.f));
		}

		float Rear(float t) { return t < tMenu ? 0.f : Ease(Seg(t, tMenu, tRise)); }
		// the wyrm's spine: s 0 = under the sand, 1 = the neck under its head
		FVector Spine(float s, float t)
		{
			const float R = Rear(t), Rc = C.Recoil;
			const float Hh = -700.f + 1950.f * R;
			FVector P = C.Base + FVector(0, 0, -260.f + (Hh + 260.f) * FMath::Sin(s * HALF_PI));
			P += -C.D * (460.f * s * s * R) + C.D * (Rc * 300.f * s * s) + FVector(0, 0, Rc * 140.f * s * s);
			P += C.S * (80.f * FMath::Sin(t * 1.5f + s * 4.f) * s);

			return P;
		}
		FVector HumpAt(float u, float t)
		{	// a second coil arching out of the dunes beside it (scale)
			const FVector H0 = C.Base + C.S * 620.f - C.D * 60.f, H1 = C.Base + C.S * 1550.f + C.D * 320.f;
			const float R = Rear(t);
			FVector P = FMath::Lerp(H0, H1, u); P.Z = C.FloorZ - 260.f + (60.f + 420.f * Ease(Seg(t, tMenu + 0.3f, tRise + 0.3f))) * FMath::Sin(u * PI) + 25.f * FMath::Sin(t * 2.f + u * 6.f);
			return P;
		}

		void HideWidgets(UWorld* W)
		{
			TArray<UUserWidget*> Ws; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W, Ws, UUserWidget::StaticClass(), true);
			for (UUserWidget* Uw : Ws)
			{
				if (!Uw || !Uw->IsInViewport()) continue;
				const ESlateVisibility Vz = Uw->GetVisibility();
				if (Vz == ESlateVisibility::Hidden || Vz == ESlateVisibility::Collapsed) continue;
				if (!C.Wids.ContainsByPredicate([Uw](const FWid& X) { return X.Wd.Get() == Uw; })) { FWid F; F.Wd = Uw; F.Vis = Vz; C.Wids.Add(F); }
				Uw->SetVisibility(ESlateVisibility::Hidden);
			}
		}
		void Look(const FVector& Eye, const FVector& At)
		{
			ACameraActor* Cm = C.Cam.Get(); if (!Cm) return;
			const FVector J = C.Shake > 0.f ? FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * 16.f * C.Shake : FVector::ZeroVector;
			Cm->SetActorLocationAndRotation(Eye + J, (At - Eye).Rotation());
		}
		void Mine(AActor* A) { if (A) A->Tags.Add(TEXT("WyrmCine")); }
		void Fov(float F) { if (ACameraActor* Cm = C.Cam.Get()) Cm->GetCameraComponent()->SetFieldOfView(F); }

		void Finish()
		{
			for (const FFrozen& F : C.Frozen)
				if (AZoogiBall* B = F.B.Get()) if (B->Sphere && F.bSim && !B->bOut) { B->Sphere->SetSimulatePhysics(true); B->Sphere->SetPhysicsLinearVelocity(F.Lin); B->Sphere->SetPhysicsAngularVelocityInRadians(F.Ang); }
			if (C.bLive && C.Dmg > 0) if (AZoogiGameMode* Gd = C.G.Get()) if (AZoogiBall* Hd = C.Hero.Get()) ZoogiRaid::BonusDamage(Gd, Hd->PlayerIndex, C.Dmg, *C.Skill);
			if (C.bMovedHero) if (AZoogiBall* Hm = C.Hero.Get()) { Hm->SetActorLocation(C.HeroHome, false, nullptr, ETeleportType::TeleportPhysics); Hm->SetActorEnableCollision(true); }
			for (const TWeakObjectPtr<AActor>& H : C.Hidden) if (AActor* A = H.Get()) A->SetActorHiddenInGame(false);
			for (const FWid& Fw : C.Wids) if (UUserWidget* Uw = Fw.Wd.Get()) Uw->SetVisibility(Fw.Vis);
			if (AZoogiGameMode* G = C.G.Get()) if (UWorld* W = G->GetWorld())
			{
				if (APlayerController* Pc = W->GetFirstPlayerController()) if (AActor* Ov = C.OldView.Get()) Pc->SetViewTargetWithBlend(Ov, 0.3f);
				for (TActorIterator<AStaticMeshActor> It(W); It; ++It) if (*It && It->Tags.Contains(TEXT("WyrmCine"))) It->Destroy();
			}
			if (ACameraActor* Cm = C.Cam.Get()) Cm->SetLifeSpan(0.6f);
			if (AActor* Sn = C.Snake.Get()) Sn->Destroy();
			UE_LOG(LogZoogi, Log, TEXT("WYRM CINE done (option %d)"), C.Opt);
			C.bOn = false; C.Frozen.Reset(); C.Hidden.Reset(); C.Wids.Reset();
		}
	}

	bool Active() { return C.bOn; }
	void Tap() { if (C.bOn && !C.bTapped && C.Tl < tMenu) { C.bTapped = true; UE_LOG(LogZoogi, Log, TEXT("WYRM CINE plate tapped")); } }

	bool Play(AZoogiGameMode* G, int32 CamOption) { return PlayAs(G, CamOption, false, nullptr); }

	bool PlayAs(AZoogiGameMode* G, int32 CamOption, bool bLive, AZoogiBall* Shooter)
	{
		if (C.bOn || !G || !G->GetWorld() || !G->Arena) return false;
		AZoogiBall* Hb = Shooter;
		if (!Hb) for (AZoogiBall* B : G->Balls) if (B && !B->bOut && !B->bCPU) { Hb = B; break; }
		if (!Hb) for (AZoogiBall* B : G->Balls) if (B && !B->bOut) { Hb = B; break; }
		if (!Hb) return false;
		UWorld* W = G->GetWorld();
		const FCine Fresh; C = Fresh;
		C.G = G; C.Hero = Hb; C.Opt = FMath::Clamp(CamOption, 1, 4);
		if (const FBossCfg* Cf = CfgFor(ZoogiStory::MissionId())) { C.Fx = Cf->Fx; C.Skill = Cf->Skill; C.Sub = Cf->Sub; C.Col = ZoogiUtil::Hex(Cf->Hex); }
		C.bWorm = C.Fx == 0; C.BossName = C.bWorm ? FString(TEXT("DUNE WYRM")) : ZoogiCosmosBoss::Name();
		C.bLive = bLive; C.bTapped = !bLive; C.WaitT = 0.f;
		if (bLive && ZoogiRaid::MaxHP() > 0)
		{	// the real hit: 15% of the wyrm's health (never the last point - the raid ends on a roll, not in the cinematic)
			const int32 Mx = ZoogiRaid::MaxHP(), Hp = ZoogiRaid::HPLeft();
			C.Dmg = FMath::Clamp(FMath::CeilToInt(Mx * 0.15f), 0, FMath::Max(0, Hp - 1));
			C.Hp0 = (float)Hp / Mx; C.Hp1 = (float)(Hp - C.Dmg) / Mx;
		}
		C.Ctr = G->Arena->GetActorLocation(); C.HeroP = Hb->BallLocation(); C.FloorZ = C.HeroP.Z - ZoogiConst::ZoogiRadius;
		C.D = FVector(C.Ctr.X - C.HeroP.X, C.Ctr.Y - C.HeroP.Y, 0.f).GetSafeNormal(); if (C.D.IsNearlyZero()) C.D = FVector(1, 0, 0);
		C.S = FVector(-C.D.Y, C.D.X, 0.f);
		static float WormOff = -9999.f; if (WormOff < -9000.f) { WormOff = 800.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiWyrmOff="), WormOff); }
		C.Base = C.Ctr + C.D * WormOff + C.S * 450.f; C.Base.Z = C.FloorZ; // off the centre tower // it bursts out of the court, just past the middle
		if (!C.bWorm)
		{	// the raid's own boss (dragon / golem / titan): aim at its head
			FVector Hp3; float Hh3 = 0.f;
			if (ZoogiCosmosBoss::HeadPoint(Hp3)) C.Target = Hp3;
			else if (ZoogiCosmosBoss::TitanFocus(Hp3, Hh3)) C.Target = Hp3 + FVector(0, 0, Hh3);
			else C.Target = C.Ctr + C.D * 1900.f + FVector(0, 0, C.FloorZ - C.Ctr.Z + 700.f);
			C.D = FVector(C.Target.X - C.HeroP.X, C.Target.Y - C.HeroP.Y, 0.f).GetSafeNormal(); if (C.D.IsNearlyZero()) C.D = FVector(1, 0, 0);
			C.S = FVector(-C.D.Y, C.D.X, 0.f);
			C.Base = FVector(C.Target.X, C.Target.Y, C.FloorZ);
			C.HeadPos = C.CorePos = C.Target; C.HeadFwd = (C.HeroP - C.Target).GetSafeNormal();
		}
		C.HeroHome = Hb->GetActorLocation();
		// freeze the court (the allies stay in view), clear the orbs
		for (AZoogiBall* B : G->Balls) if (B)
		{
			FFrozen F; F.B = B;
			if (B->Sphere) { F.bSim = B->Sphere->IsSimulatingPhysics(); if (F.bSim) { F.Lin = B->Sphere->GetPhysicsLinearVelocity(); F.Ang = B->Sphere->GetPhysicsAngularVelocityInRadians(); B->Sphere->SetSimulatePhysics(false); } }
			C.Frozen.Add(F);
		}
		for (AZoogiOrb* O : G->Orbs) if (O && !O->IsHidden()) { O->SetActorHiddenInGame(true); C.Hidden.Add(O); }
		// the raid's own titan, the centre tower, the sweep zones and every prop on the court step aside for the shot
		int32 NHid = 0; FString HidNames;
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			AActor* Ac = *It;
			if (!Ac || Ac == G->Arena || Ac->IsHidden() || Ac->IsA<AZoogiBall>() || Ac->IsA<AZoogiOrb>() || Ac->IsA<ACameraActor>() || Ac->IsA<APlayerController>() || Ac->FindComponentByClass<ULightComponent>()) continue;
			if (Ac->Tags.Contains(TEXT("WyrmCine"))) continue;
			FVector Org, Ext; Ac->GetActorBounds(false, Org, Ext);
			if (Ext.IsNearlyZero()) continue;
			bool bBig = Ac->FindComponentByClass<USkeletalMeshComponent>() && Ext.Z > 250.f; // the titan / mech
			if (!C.bWorm) { if (bBig || Ext.Z > 450.f || FVector::Dist2D(Org, C.Target) < 1100.f) continue; bBig = false; } // the real boss stays
			const float Er = FMath::Max(Ext.X, Ext.Y);
			const FString Cn = Ac->GetClass()->GetName();
			if (!bBig && (Cn.Contains(TEXT("Crowd")) || Cn.Contains(TEXT("Stand")) || Cn.Contains(TEXT("Sky")) || Cn.Contains(TEXT("Fog")) || Cn.Contains(TEXT("PostProcess")))) continue;
			const bool bCourt = Er < 1700.f && FVector::Dist2D(Org, C.Ctr) < 2300.f && Org.Z + Ext.Z > C.FloorZ + 20.f;
			if (!bBig && !bCourt) continue;
			Ac->SetActorHiddenInGame(true); C.Hidden.Add(Ac); ++NHid; if (HidNames.Len() < 600) HidNames += Cn + TEXT(" ");
		}
		// build the wyrm
		UMaterialInstanceDynamic* Gold = ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#FFC64A")), 0.2f, ZoogiUtil::Hex(TEXT("#8A4A06")), 0.6f, 0.35f);
		UMaterialInstanceDynamic* Band = ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#1E1004")), 0.6f);
		UMaterialInstanceDynamic* MouthM = ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#3E0C0C")), 0.7f);
		UMaterialInstanceDynamic* FangM = ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#F3EEDC")), 0.4f);
		UMaterialInstanceDynamic* CoreM = ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(TEXT("#FF8A1A")), 30.f);
		UMaterialInstanceDynamic* EyeM = ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(TEXT("#FFB830")), 35.f);
		UMaterialInstanceDynamic* BeamM = ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(TEXT("#3FC8FF")), 3.f);
		const int32 NB = C.bWorm ? NBody : 0, NH = C.bWorm ? NHump : 0;
		for (int32 i = 0; i < NB; ++i) { C.Body.Add(Part(W, TEXT("Cylinder"), Gold)); C.Bands.Add(Part(W, TEXT("Cylinder"), Band)); }
		for (int32 i = 0; i < NH; ++i) { C.Hump.Add(Part(W, TEXT("Cylinder"), Gold)); C.HumpBands.Add(Part(W, TEXT("Cylinder"), Band)); }
		if (C.bWorm)
		{
			C.JawU = Part(W, TEXT("Sphere"), Gold); C.JawL = Part(W, TEXT("Sphere"), Gold);
			C.Head = Part(W, TEXT("Sphere"), Gold); C.Mouth = Part(W, TEXT("Sphere"), MouthM); C.Core = Part(W, TEXT("Sphere"), CoreM, false);
			C.EyeL = Part(W, TEXT("Sphere"), EyeM, false); C.EyeR = Part(W, TEXT("Sphere"), EyeM, false);
			for (int32 i = 0; i < 6; ++i) C.Fangs.Add(Part(W, TEXT("Cone"), FangM));
			if (AActor* Sn = ZoogiSnakeRig::Spawn(W, TEXT("WyrmCine")))
			{	// b437 (Evan: "Ensure the golden snake is animated"): the Tripo golden snake takes the shape wyrm's place, bent along its spine
				C.Snake = Sn;
				for (const TArray<FPartPtr>* L : { &C.Body, &C.Bands, &C.Hump, &C.HumpBands, &C.Fangs }) for (const FPartPtr& P : *L) if (AStaticMeshActor* A = P.Get()) A->SetActorHiddenInGame(true);
				for (const FPartPtr* P : { &C.Head, &C.JawU, &C.JawL, &C.Mouth, &C.EyeL, &C.EyeR }) if (AStaticMeshActor* A = P->Get()) A->SetActorHiddenInGame(true);
				UE_LOG(LogZoogi, Log, TEXT("WYRM CINE: the golden snake (rigged) replaces the shape wyrm"));
			}
		}
		{	// the skill's own pieces
			const FLinearColor Bc = C.Fx == 4 ? ZoogiUtil::Hex(TEXT("#FFE7A0")) : C.Fx == 5 ? ZoogiUtil::Hex(TEXT("#FFFFFF")) : ZoogiUtil::Hex(TEXT("#3FC8FF"));
			C.Beam = Part(W, TEXT("Cylinder"), C.Fx == 0 ? BeamM : ZoogiUtil::GlowMID(W, Bc, C.Fx == 5 ? 4.f : 3.f), false); if (AStaticMeshActor* Bm = C.Beam.Get()) Bm->SetActorHiddenInGame(true);
			if (C.Fx == 1) { C.Ramp = Part(W, TEXT("Cube"), ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#BFEFFF")), 0.15f, ZoogiUtil::Hex(TEXT("#40B8F0")), 1.2f, 0.f)); if (AStaticMeshActor* Ra = C.Ramp.Get()) Ra->SetActorHiddenInGame(true); }
			if (C.Fx == 2) for (int32 i = 0; i < 7; ++i) { AStaticMeshActor* Me = Part(W, TEXT("Sphere"), ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(i % 2 ? TEXT("#FF7A1A") : TEXT("#FFB030")), 25.f), false); if (Me) Me->SetActorHiddenInGame(true); C.Extra.Add(Me); }
			if (C.Fx == 3) { C.Wave = Part(W, TEXT("Sphere"), ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(TEXT("#B98CFF")), 4.f), false); if (AStaticMeshActor* Wa = C.Wave.Get()) Wa->SetActorHiddenInGame(true); }
			if (C.Fx == 4) { C.Pillar = Part(W, TEXT("Cylinder"), ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(TEXT("#FFE07A")), 3.f), false); if (AStaticMeshActor* Pl = C.Pillar.Get()) Pl->SetActorHiddenInGame(true); }
			if (C.Fx == 5)
			{
				static const TCHAR* Rb[] = { TEXT("#FF3A3A"), TEXT("#3AFF6A"), TEXT("#3A8CFF") };
				for (int32 i = 0; i < 3; ++i) { AStaticMeshActor* Rp = Part(W, TEXT("Cylinder"), ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(Rb[i]), 6.f), false); if (Rp) Rp->SetActorHiddenInGame(true); C.Extra.Add(Rp); }
				static const TCHAR* Ac2[] = { TEXT("#FFC81E"), TEXT("#FF5A14"), TEXT("#5AD25A"), TEXT("#B48CFF") };
				int32 k = 0;
				for (AZoogiBall* B : G->Balls) if (B && B != Hb && !B->bOut && k < 4) { C.Allies.Add(B); AStaticMeshActor* Ab = Part(W, TEXT("Cylinder"), ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(Ac2[k]), 5.f), false); if (Ab) Ab->SetActorHiddenInGame(true); C.AllyBeams.Add(Ab); ++k; }
			}
		}
		// the camera
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACameraActor* Ca = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(C.HeroP + FVector(0, 0, 400.f)), Sp))
		{
			Ca->GetCameraComponent()->SetFieldOfView(70.f); Ca->GetCameraComponent()->bConstrainAspectRatio = false; C.Cam = Ca;
		}
		if (APlayerController* Pc = W->GetFirstPlayerController()) { C.OldView = Pc->GetViewTarget(); if (C.Cam.IsValid()) Pc->SetViewTarget(C.Cam.Get()); }
		C.bOn = true; C.Last = FPlatformTime::Seconds(); C.Tl = 0.f;
		HideWidgets(W);
		ZoogiUtil::PlaySfx(G, TEXT("UiConfirm"), 0.6f, 0.8f);
		UE_LOG(LogZoogi, Log, TEXT("WYRM CINE hid %d: %s"), NHid, *HidNames);
		UE_LOG(LogZoogi, Log, TEXT("WYRM CINE option %d: P%d at (%.0f, %.0f), wyrm at (%.0f, %.0f)"), C.Opt, Hb->PlayerIndex + 1, C.HeroP.X, C.HeroP.Y, C.Base.X, C.Base.Y);
		return true;
	}

	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (!G || !G->GetWorld()) return;
		UWorld* W = G->GetWorld();
		const double Tn = FPlatformTime::Seconds();
		{	// previews: -ZoogiWyrmCineTest=N (one option) / -ZoogiWyrmCineTour (1..4), each filmed wyrm_<n>
			static int32 TestOpt = -1; static bool bTour = false;
			if (TestOpt < 0) { TestOpt = 0; FParse::Value(FCommandLine::Get(), TEXT("ZoogiWyrmCineTest="), TestOpt); bTour = FParse::Param(FCommandLine::Get(), TEXT("ZoogiWyrmCineTour")); }
			static int32 Next = 1; static double Gap = 0.0;
			const int32 Last = bTour ? 4 : (TestOpt > 0 ? TestOpt : 0);
			if (!bTour && TestOpt > 0 && Next == 1) Next = TestOpt;
			if (Last > 0 && !C.bOn && Next <= Last && Tn >= Gap && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.6f)
				if (Play(G, Next)) { ZoogiFilm::Begin(FString::Printf(TEXT("wyrm_%d"), Next), Len + 0.4f); ++Next; }
			if (C.bOn) Gap = Tn + 1.5;
		}
		{	// b421 live: the Dune Wyrm raid - every 25% of its health lost unlocks one WATER CANNON finisher; it opens on the
			// player's next aim (one plate - tap it), the four cameras take turns (1 shoulder, 2 orbit, 3 beam ride, 4 wyrm's-eye)
			static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoWyrmCine"));
			static const bool bLiveTest = FParse::Param(FCommandLine::Get(), TEXT("ZoogiWyrmCineLiveTest")); // unlocked from the start, the team's P1 counts as the player
			static TWeakObjectPtr<AZoogiGameMode> MG; static int32 Unlocked = 0, Used = 0, Plays = 0;
			if (MG.Get() != G) { MG = G; Unlocked = Used = 0; }
			const FBossCfg* Cfg = CfgFor(ZoogiStory::MissionId());
			if (!bOff && !C.bOn && Cfg && ZoogiRaid::Active() && ZoogiRaid::MaxHP() > 0)
			{
				const int32 Mx = ZoogiRaid::MaxHP(), Hp = ZoogiRaid::HPLeft();
				const float Lost = 1.f - (float)Hp / Mx;
				static const float Steps[3] = { 0.25f, 0.5f, 0.75f };
				while (Unlocked < 3 && (bLiveTest || Lost >= Steps[Unlocked]))
				{
					++Unlocked; ZoogiRaid::Ticker(Cfg->Ready, ZoogiUtil::Hex(Cfg->Hex));
					UE_LOG(LogZoogi, Log, TEXT("WYRM CINE unlocked %d (wyrm %d / %d)"), Unlocked, Hp, Mx);
				}
				AZoogiBall* Ab = G->GetActiveBall();
				if (Used < Unlocked && Hp > 1 && Ab && !Ab->bOut && (!Ab->bCPU || (bLiveTest && Ab->PlayerIndex == 0)) && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.5f)
					if (PlayAs(G, (Plays % 4) + 1, true, Ab)) { ++Used; ++Plays; ZoogiFilm::Begin(FString::Printf(TEXT("wyrm_live_%d"), Plays), Len + 6.5f); }
			}
		}
		if (!C.bOn || C.G.Get() != G) return;
		const float Dt = FMath::Clamp((float)(Tn - C.Last), 0.f, 0.1f); C.Last = Tn;
		if (!C.bTapped && C.Tl >= tMenu - 0.5f)
		{	// the plate waits for the tap (auto after 6 s; 1.5 s in the live test)
			static const bool bLt = FParse::Param(FCommandLine::Get(), TEXT("ZoogiWyrmCineLiveTest"));
			C.WaitT += Dt; C.Tl = tMenu - 0.5f;
			if (C.WaitT > (bLt ? 1.5f : 6.f)) C.bTapped = true;
			if (C.bTapped) UE_LOG(LogZoogi, Log, TEXT("WYRM CINE plate: auto-tapped"));
		}
		const bool bHitStop = C.Tl > tHit && C.Tl < tHit + 0.3f;
		C.Tl += Dt * (bHitStop ? 0.3f : 1.f);
		const float t = C.Tl;
		C.Shake = FMath::Max(0.f, C.Shake - Dt * 2.f);
		if (APlayerController* Pc = W->GetFirstPlayerController()) if (C.Cam.IsValid() && Pc->GetViewTarget() != C.Cam.Get()) Pc->SetViewTarget(C.Cam.Get());
		HideWidgets(W);
		for (TActorIterator<AZoogiFX> It(W); It; ++It) if (*It && !It->IsHidden() && !It->Tags.Contains(TEXT("WyrmCine"))) It->SetActorHiddenInGame(true); // the raid's red zones stay off the shot
		// ---- events
		if (t >= tMenu) Once(0, [&]()
		{	// the plate is tapped: the sand erupts, the wyrm bursts out (the other bosses: the skill gathers)
			ZoogiUtil::PlaySfx(G, TEXT("UiConfirm"), 0.9f, 1.f); ZoogiUtil::PlaySfx(G, TEXT("EpicRiser"), 0.6f, 1.f);
			if (!C.bWorm) { Mine(AZoogiFX::Spawn(W, FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ + 4.f), C.Col, 420.f, 0.8f, true, 9.f)); C.Shake = 0.5f; return; }
			AZoogiFX::Stylized(W, TEXT("Mid_Explosion"), C.Base + FVector(0, 0, 40.f), 0.5f, FRotator::ZeroRotator);
			Mine(AZoogiFX::Spawn(W, C.Base + FVector(0, 0, 10.f), FLinearColor(0.85f, 0.65f, 0.35f), 700.f, 0.9f, true, 7.f));
			C.Shake = 1.2f; ZoogiFilm::Mark(TEXT("wyrm_rises")); ZoogiHaptics::Rumble(0.4f, 0.8f, W, TEXT("wyrm_rises")); // b428: vibration on the shot's impacts
		});
		if (t >= tMenu + 0.5f && C.bWorm) Once(1, [&]() { ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 0.9f, 0.6f); ZoogiUtil::PlaySfx(G, TEXT("EpicBig"), 0.6f, 0.8f); C.Shake = FMath::Max(C.Shake, 0.8f); });
		if (t >= tFire) Once(2, [&]()
		{
			if (C.Fx != 0)
			{	// the skill goes off
				switch (C.Fx)
				{
				case 1: ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 0.8f); break;
				case 2: ZoogiUtil::PlaySfx(G, TEXT("EpicBig"), 0.8f, 0.9f); AZoogiFX::Stylized(W, TEXT("Fire_v2"), C.HeroP, 0.25f, FRotator::ZeroRotator); break;
				case 3: ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 0.9f, 0.7f); break;
				case 4: ZoogiUtil::PlaySfx(G, TEXT("AurexIn"), 1.f, 1.f); AZoogiFX::Stylized(W, TEXT("Mid_Explosion"), C.HeroP + FVector(0, 0, 60.f), 0.3f, FRotator::ZeroRotator); break;
				default: ZoogiUtil::PlaySfx(G, TEXT("EpicBig"), 1.f, 1.1f); break;
				}
				Mine(AZoogiFX::Spawn(W, FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ + 4.f), C.Col, 360.f, 0.5f, true, 9.f));
				C.Shake = FMath::Max(C.Shake, 0.6f); ZoogiFilm::Mark(TEXT("skill_fire")); ZoogiHaptics::Kick(0.6f, W, TEXT("skill_fire"));
				return;
			}
			const FVector Dir = (C.CorePos - C.Muzzle).GetSafeNormal();
			AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_cannon")), C.Muzzle, 0.55f, 1.8f, nullptr, FVector::ZeroVector, Dir.Rotation() + FRotator(0.f, 90.f, 0.f));
			AZoogiFabFX::Sound(W, SFX(TEXT("S_Water_cannon")), C.HeroP, 1.f);
			Mine(AZoogiFX::Spawn(W, FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ + 4.f), FLinearColor(0.45f, 0.9f, 1.f), 320.f, 0.5f, true, 8.f));
			C.Shake = FMath::Max(C.Shake, 0.5f); ZoogiFilm::Mark(TEXT("water_cannon")); ZoogiHaptics::Kick(0.6f, W, TEXT("skill_fire"));
		});
		if (t >= tHit) Once(3, [&]()
		{
			UE_LOG(LogZoogi, Log, TEXT("WYRM CINE %s hits for %d (option %d)"), *C.Skill, C.Dmg, C.Opt); // the raid damage lands as the cinematic closes (the bosses' own hit blasts stay off the shot)
			if (!C.bWorm) ZoogiCosmosBoss::Flinch();
			if (C.Fx == 0) { AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_hit")), C.CorePos - FVector(0, 0, 60.f), 1.1f, 3.f); AZoogiFabFX::Sound(W, SFX(TEXT("S_Water_cannon_hit")), C.CorePos, 1.f); }
			else if (C.Fx == 2) { AZoogiFabFX::Play(W, VFX(TEXT("NS_Meteor_hit")), C.CorePos, 1.2f, 3.f); AZoogiFX::Stylized(W, TEXT("Fire_v2"), C.CorePos, 0.4f, FRotator::ZeroRotator); }
			else if (C.Fx == 1) { AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_hit")), C.CorePos - FVector(0, 0, 60.f), 1.2f, 3.f); Mine(AZoogiFX::Spawn(W, C.CorePos, ZoogiUtil::Hex(TEXT("#BFEFFF")), 380.f, 0.5f, true, 10.f)); ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 0.9f, 1.2f); }
			else { AZoogiFX::Stylized(W, TEXT("Mid_Explosion"), C.CorePos, 0.28f, FRotator::ZeroRotator); Mine(AZoogiFX::Spawn(W, C.CorePos, C.Col, 420.f, 0.5f, true, 10.f)); }
			AZoogiFX::Stylized(W, TEXT("Mid_Explosion_v2"), C.CorePos, 0.45f, FRotator::ZeroRotator);

			ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 1.f, 0.9f); ZoogiUtil::PlaySfx(G, TEXT("EpicBig"), 0.8f, 1.f);
			C.Shake = 1.6f; ZoogiFilm::Mark(TEXT("core_hit")); ZoogiHaptics::Rumble(0.55f, 1.f, W, TEXT("core_hit"));
		});
		if (t >= tEnd + 0.4f) Once(4, [&]() { ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 0.8f, 0.7f); Mine(AZoogiFX::Spawn(W, C.Base + FVector(0, 0, 10.f), FLinearColor(0.85f, 0.65f, 0.35f), 500.f, 0.7f, true, 6.f)); });
		// ---- the wyrm
		C.Recoil = t < tHit ? 0.f : (t < tHit + 0.35f ? Ease(Seg(t, tHit, tHit + 0.35f)) : 1.f - 0.6f * Ease(Seg(t, tHit + 0.35f, Len)));
		C.BossHp = t < tHit ? C.Hp0 : FMath::Lerp(C.Hp0, C.Hp1, Ease(Seg(t, tHit, tHit + 0.8f)));
		if (!C.bWorm)
		{	// the real boss: follow its head while it moves
			FVector Hp4; if (ZoogiCosmosBoss::HeadPoint(Hp4)) C.Target = Hp4;
			C.HeadPos = C.CorePos = C.Target; C.HeadFwd = (C.HeroP - C.Target).GetSafeNormal();
		}
		else
		{
		const float BodyR = 200.f;
		for (int32 i = 0; i < NBody; ++i)
		{
			const float s0 = (float)i / NBody, s1 = (float)(i + 1) / NBody;
			const FVector P0 = Spine(s0, t), P1 = Spine(s1, t), Tg = (P1 - P0).GetSafeNormal();
			const float Rr = BodyR * (0.8f + 0.2f * s1);
			Tube(C.Body[i].Get(), P0 - Tg * 6.f, P1 + Tg * 6.f, Rr);
			Tube(C.Bands[i].Get(), P1 - Tg * 22.f, P1 + Tg * 22.f, Rr * 1.08f);
		}
		for (int32 i = 0; i < NHump; ++i)
		{
			const float u0 = (float)i / NHump, u1 = (float)(i + 1) / NHump;
			const FVector P0 = HumpAt(u0, t), P1 = HumpAt(u1, t), Tg = (P1 - P0).GetSafeNormal();
			Tube(C.Hump[i].Get(), P0 - Tg * 6.f, P1 + Tg * 6.f, 165.f);
			Tube(C.HumpBands[i].Get(), P1 - Tg * 20.f, P1 + Tg * 20.f, 178.f);
		}
		{	// the head looks down at Frosti (and is thrown back by the hit)
			const FVector Neck = Spine(1.f, t), Tg = (Neck - Spine(0.93f, t)).GetSafeNormal();
			FVector Fwd = ((C.HeroP + FVector(0, 0, 60.f) - Neck).GetSafeNormal() * 0.7f + Tg * 0.3f).GetSafeNormal();
			Fwd = (Fwd + FVector(0, 0, 1.3f * C.Recoil) + C.D * 0.6f * C.Recoil).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(FVector(0, 0, 1), Fwd).GetSafeNormal(), Up = FVector::CrossProduct(Fwd, Side).GetSafeNormal();
			C.HeadFwd = Fwd; C.HeadPos = Neck + Fwd * 200.f;
			const float Roar = (t > tMenu + 0.4f && t < tHit + 0.6f) ? 1.f : 0.45f;
			Blob(C.Head.Get(), C.HeadPos, Fwd, FVector(620.f, 560.f, 500.f));
			// the open jaws (the reference: a hooded cobra head, the jaw wide, the core glowing in the throat)
			const FVector Ju = C.HeadPos + Fwd * 250.f + Up * (70.f + 60.f * Roar), Jl = C.HeadPos + Fwd * 200.f - Up * (90.f + 150.f * Roar);
			Blob(C.JawU.Get(), Ju, (Fwd - Up * 0.25f * Roar).GetSafeNormal(), FVector(480.f, 470.f, 190.f));
			Blob(C.JawL.Get(), Jl, (Fwd + Up * 0.45f * Roar).GetSafeNormal(), FVector(400.f, 400.f, 150.f));
			Blob(C.Mouth.Get(), C.HeadPos + Fwd * 200.f - Up * 20.f, Fwd, FVector(260.f, 360.f, 120.f + 220.f * Roar));
			C.CorePos = C.HeadPos + Fwd * 250.f - Up * 25.f;
			const float Pulse = 1.f + 0.12f * FMath::Sin(t * 14.f) + (t >= tHit && t < tHit + 0.5f ? 0.6f * (1.f - Seg(t, tHit, tHit + 0.5f)) : 0.f);
			if (AActor* Sn = C.Snake.Get())
			{	// b437: the snake along the spine (out of the sand to the neck, then the head), slithering harder as it rears, the mouth = the core
				TArray<FVector> Path; for (int32 i = 0; i <= 24; ++i) Path.Add(Spine((float)i / 24.f, t));
				Path.Add(C.HeadPos);
				FVector Mo;
				const float Wig = 0.5f + 0.5f * Rear(t) - 0.4f * C.Recoil;
				if (ZoogiSnakeRig::Pose(Sn, Path, Fwd, 16.f, Wig, t, &Mo)) C.CorePos = Mo + Fwd * 30.f;
				Blob(C.Core.Get(), C.CorePos, Fwd, FVector(95.f * Pulse));
			}
			else
			Blob(C.Core.Get(), C.CorePos, Fwd, FVector(150.f * Pulse));
			Blob(C.EyeL.Get(), C.HeadPos + Fwd * 170.f + Up * 190.f + Side * 190.f, Fwd, FVector(110.f, 90.f, 60.f));
			Blob(C.EyeR.Get(), C.HeadPos + Fwd * 170.f + Up * 190.f - Side * 190.f, Fwd, FVector(110.f, 90.f, 60.f));
			const float FangX[3] = { -140.f, 0.f, 140.f };
			for (int32 i = 0; i < 3; ++i)
			{
				Spike(C.Fangs[i].Get(), Ju + Fwd * (190.f - FMath::Abs(FangX[i]) * 0.4f) - Up * 60.f + Side * FangX[i], -Up, 30.f, 120.f);
				Spike(C.Fangs[i + 3].Get(), Jl + Fwd * (160.f - FMath::Abs(FangX[i]) * 0.4f) + Up * 50.f + Side * FangX[i] * 0.8f, Up, 24.f, 90.f);
			}
		}
		}
		// ---- Frosti charges (water swirls) and fires the beam
		C.Muzzle = C.HeroP + FVector(0, 0, 25.f) + (C.CorePos - C.HeroP).GetSafeNormal() * 60.f;
		if (C.Fx == 0)
		{
		if (t > tRise - 0.4f && t < tFire && Tn >= C.NextFx)
		{
			C.NextFx = Tn + 0.07;
			C.NextFx = Tn + 0.22;
			Mine(AZoogiFX::Spawn(W, FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ + 4.f), FLinearColor(0.3f, 0.8f, 1.f), 170.f, 0.4f, true, 8.f));
		}
		if (AStaticMeshActor* Bm = C.Beam.Get())
		{
			if (t >= tFire && t < tEnd)
			{
				const float Grow = Ease(Seg(t, tFire, tHit)), Tail = Ease(Seg(t, tEnd - 0.35f, tEnd));
				const FVector A0 = FMath::Lerp(C.Muzzle, C.CorePos, Tail), A1 = FMath::Lerp(C.Muzzle, C.CorePos, Grow);
				C.BeamFront = A1;
				const float Wob = 1.f + 0.12f * FMath::Sin(t * 40.f);
				Bm->SetActorHiddenInGame(FVector::Dist(A0, A1) < 5.f);
				Tube(Bm, A0, A1, 40.f * Wob);
				if (t > tHit + 0.3f && Tn >= C.NextFx) { C.NextFx = Tn + 0.28; AZoogiFabFX::Play(W, VFX(TEXT("NS_Water_hit")), C.CorePos - FVector(0, 0, 60.f) + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0.f), 0.8f, 2.f); }
			}
			else { Bm->SetActorHiddenInGame(true); C.BeamFront = C.Muzzle; }
		}
		}
		// ---- the other skills (b422)
		if (C.Fx == 1)
		{	// ICE WALL: a ramp of ice rises toward the boss, Frosti rolls up it and flies into its heart
			const FVector Dn = (C.CorePos - C.HeroP).GetSafeNormal2D();
			const float RampL = FMath::Clamp(FVector::Dist2D(C.CorePos, C.HeroP) * 0.45f, 400.f, 1100.f), RampH = FMath::Min(420.f, (C.CorePos.Z - C.FloorZ) * 0.5f + 120.f);
			const FVector R0 = FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ) + Dn * 120.f, R1 = R0 + Dn * RampL + FVector(0, 0, RampH);
			if (AStaticMeshActor* Ra = C.Ramp.Get())
			{
				const float Up = Ease(Seg(t, tMenu, tRise));
				Ra->SetActorHiddenInGame(Up <= 0.f || t > Len - 0.3f);
				const FVector Ax = (R1 - R0); const float L = Ax.Size();
				Ra->SetActorLocationAndRotation((R0 + R1) * 0.5f - FVector(0, 0, 40.f * (1.f - Up)), FRotationMatrix::MakeFromXZ(Ax / L, FVector(0, 0, 1)).Rotator());
				Ra->SetActorScale3D(FVector(L / 100.f, 2.4f, FMath::Max(0.05f, 0.5f * Up)));
			}
			if (AZoogiBall* Hb = C.Hero.Get()) if (t >= tFire - 0.5f && t < Len)
			{
				if (!C.bMovedHero) Hb->SetActorEnableCollision(false); // the ride must not set off the game's own impact on the boss
				C.bMovedHero = true;
				FVector P;
				if (t < tFire) P = FMath::Lerp(C.HeroP, R0 + FVector(0, 0, ZoogiConst::ZoogiRadius), Ease(Seg(t, tFire - 0.5f, tFire)));
				else if (t < tFire + 0.25f) P = FMath::Lerp(R0, R1, Seg(t, tFire, tFire + 0.25f)) + FVector(0, 0, ZoogiConst::ZoogiRadius + 40.f);
				else if (t < tHit) { const float k = Seg(t, tFire + 0.25f, tHit); P = FMath::Lerp(R1, C.CorePos - Dn * 220.f, k) + FVector(0, 0, 260.f * FMath::Sin(k * PI) + ZoogiConst::ZoogiRadius); }
				else { const float k = Ease(Seg(t, tHit, tHit + 1.2f)); P = FMath::Lerp(C.CorePos - Dn * 150.f, C.HeroP, k) + FVector(0, 0, 300.f * FMath::Sin(k * PI)); }
				Hb->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
				C.BeamFront = P;
				if (t > tFire && t < tHit && Tn >= C.NextFx) { C.NextFx = Tn + 0.06; Mine(AZoogiFX::Spawn(W, P, ZoogiUtil::Hex(TEXT("#BFEFFF")), 60.f, 0.35f, false, 6.f)); }
			}
		}
		else if (C.Fx == 2)
		{	// FIRE METEORS: seven meteors fall out of the sky onto the boss
			for (int32 i = 0; i < C.Extra.Num(); ++i) if (AStaticMeshActor* Me = C.Extra[i].Get())
			{
				const float t0 = tFire - 0.3f + i * 0.13f, t1 = t0 + 0.55f;
				const FVector Off = FVector(FMath::Cos(i * 2.1f), FMath::Sin(i * 2.1f), 0.f) * (60.f + 40.f * i);
				const FVector From = C.CorePos + Off * 2.f + FVector(0, 0, 2600.f) - C.D * 600.f, To = C.CorePos + Off;
				const bool bVis = t >= t0 && t < t1;
				Me->SetActorHiddenInGame(!bVis);
				if (bVis) { const FVector P = FMath::Lerp(From, To, Seg(t, t0, t1)); Blob(Me, P, (To - From), FVector(260.f, 160.f, 160.f)); if (Tn >= C.NextFx) { C.NextFx = Tn + 0.04; AZoogiFX::Stylized(W, TEXT("Fire_v2"), P, 0.12f, FRotator::ZeroRotator); } }
				if (t >= t1) Once(8 + i, [&]() { AZoogiFabFX::Play(W, VFX(TEXT("NS_Meteor_hit")), To, 0.8f, 2.5f); C.Shake = FMath::Max(C.Shake, 0.7f); ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 0.7f, 1.1f); });
			}
			C.BeamFront = C.CorePos;
		}
		else if (C.Fx == 3)
		{	// ENERGY SHOCKWAVE: a ring of energy bursts out of Frosti and rolls across the court into the boss
			if (AStaticMeshActor* Wa = C.Wave.Get())
			{
				const bool bVis = t >= tFire && t < tHit + 0.5f;
				Wa->SetActorHiddenInGame(!bVis);
				const float R = FMath::Max(60.f, FVector::Dist(C.HeroP, C.CorePos) * Ease(Seg(t, tFire, tHit)));
				Blob(Wa, C.HeroP, FVector(1, 0, 0), FVector(R * 2.f, R * 2.f, FMath::Min(R * 2.f, 260.f + R * 0.35f)) * (t > tHit ? 1.f - Seg(t, tHit, tHit + 0.5f) * 0.7f : 1.f));
				if (bVis && Tn >= C.NextFx) { C.NextFx = Tn + 0.1; Mine(AZoogiFX::Spawn(W, FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ + 6.f), C.Col, R, 0.4f, true, 10.f)); }
			}
			C.BeamFront = C.CorePos;
		}
		else if (C.Fx == 4 || C.Fx == 5)
		{	// AWAKEN: a pillar of light, then a golden beam; SHOWTIME: the allies' beams pour into Frosti, then a rainbow beam
			const FVector Mz = C.HeroP + FVector(0, 0, 30.f) + (C.CorePos - C.HeroP).GetSafeNormal() * 60.f;
			if (AStaticMeshActor* Pl = C.Pillar.Get())
			{
				const float a = Seg(t, tMenu + 0.2f, tRise) * (1.f - Seg(t, tFire, tFire + 0.4f));
				Pl->SetActorHiddenInGame(a <= 0.01f);
				Tube(Pl, FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ), FVector(C.HeroP.X, C.HeroP.Y, C.FloorZ + 3000.f * a), 34.f + 10.f * FMath::Sin(t * 20.f));
			}
			for (int32 i = 0; i < C.AllyBeams.Num(); ++i) if (AStaticMeshActor* Ab = C.AllyBeams[i].Get())
			{
				AZoogiBall* Al = C.Allies.IsValidIndex(i) ? C.Allies[i].Get() : nullptr;
				const bool bVis = Al && t >= tMenu + 0.3f && t < tFire + 0.2f;
				Ab->SetActorHiddenInGame(!bVis);
				if (bVis) { const FVector P0 = Al->BallLocation() + FVector(0, 0, 30.f); Tube(Ab, P0, FMath::Lerp(P0, C.HeroP + FVector(0, 0, 30.f), Ease(Seg(t, tMenu + 0.3f + i * 0.15f, tRise + i * 0.15f))), 9.f); }
			}
			if (t >= tFire && t < tEnd)
			{
				const float Grow = Ease(Seg(t, tFire, tHit)), Tail = Ease(Seg(t, tEnd - 0.35f, tEnd));
				const FVector A0 = FMath::Lerp(Mz, C.CorePos, Tail), A1 = FMath::Lerp(Mz, C.CorePos, Grow);
				C.BeamFront = A1;
				if (AStaticMeshActor* Bm = C.Beam.Get()) { Bm->SetActorHiddenInGame(FVector::Dist(A0, A1) < 5.f); Tube(Bm, A0, A1, (C.Fx == 5 ? 30.f : 55.f) * (1.f + 0.1f * FMath::Sin(t * 40.f))); }
				const FVector Bd = (C.CorePos - Mz).GetSafeNormal(), B1 = FVector::CrossProduct(Bd, FVector(0, 0, 1)).GetSafeNormal(), B2 = FVector::CrossProduct(Bd, B1);
				for (int32 i = 0; i < 3 && C.Fx == 5; ++i) if (AStaticMeshActor* Rp = C.Extra[i].Get())
				{
					const float Ph = t * 9.f + i * 2.094f; const FVector O = (B1 * FMath::Cos(Ph) + B2 * FMath::Sin(Ph)) * 55.f;
					Rp->SetActorHiddenInGame(FVector::Dist(A0, A1) < 5.f); Tube(Rp, A0 + O, A1 + O * 0.4f, 26.f);
				}
			}
			else
			{
				if (AStaticMeshActor* Bm = C.Beam.Get()) Bm->SetActorHiddenInGame(true);
				for (int32 i = 0; i < 3 && C.Fx == 5; ++i) if (AStaticMeshActor* Rp = C.Extra[i].Get()) Rp->SetActorHiddenInGame(true);
				C.BeamFront = Mz;
			}
		}
		// ---- camera
		const FVector Hero = C.HeroP, Head = C.HeadPos, Up(0, 0, 1);
		const FVector ToHead = (Head - Hero).GetSafeNormal();
		if (t < tMenu)
		{	// the choice: a high three-quarter view, the dunes stirring behind
			Fov(65.f);
			Look(Hero - C.D * 520.f + C.S * 260.f + Up * 420.f, FMath::Lerp(Hero + C.D * 600.f, C.Base + Up * 120.f, 0.5f));
		}
		else if (C.Opt == 1)
		{	// 1 OVER THE SHOULDER: low behind Frosti, the wyrm towering ahead; a slow push, a held wide on the hit
			Fov(72.f);
			const float k = Ease(Seg(t, tMenu, tFire));
			const FVector E0 = Hero - C.D * 520.f - C.S * 230.f + Up * 150.f, E1 = Hero - C.D * 330.f - C.S * 150.f + Up * 110.f;
			FVector E = FMath::Lerp(E0, E1, k);
			if (t > tHit) E += -C.D * 200.f * Ease(Seg(t, tHit, Len)) + Up * 80.f * Ease(Seg(t, tHit, Len));
			Look(E, FMath::Lerp(Hero + C.D * 700.f + Up * 200.f, FMath::Lerp(Hero, Head, 0.62f), Ease(Seg(t, tMenu, tRise + 0.2f))));
		}
		else if (C.Opt == 2)
		{	// 2 HERO ORBIT: the camera circles Frosti while the water gathers, ends behind her and pulls up wide on the shot
			const float k = Ease(Seg(t, tMenu, tFire));
			const float Ang = FMath::DegreesToRadians(FMath::Lerp(150.f, 8.f, k));
			const FVector Around = (-C.D * FMath::Cos(Ang) + C.S * FMath::Sin(Ang)) * FMath::Lerp(230.f, 300.f, k);
			FVector E = Hero + Around + Up * FMath::Lerp(45.f, 75.f, k);
			FVector L = Hero + Up * 40.f + ToHead * 60.f * k;
			Fov(FMath::Lerp(55.f, 70.f, k));
			if (t > tFire)
			{
				const float p = Ease(Seg(t, tFire, tHit + 0.5f));
				E = FMath::Lerp(E, Hero - C.D * 760.f + C.S * 420.f + Up * 460.f, p);
				L = FMath::Lerp(L, (Hero + Head) * 0.5f + Up * 120.f, p);
				Fov(FMath::Lerp(70.f, 78.f, p));
			}
			Look(E, L);
		}
		else if (C.Opt == 3)
		{	// 3 BEAM RIDE: a hero close-up from the front, then the camera rides the water all the way into the core, then a side wide
			if (t < tFire)
			{
				Fov(50.f);
				const float k = Ease(Seg(t, tMenu, tFire));
				Look(Hero + C.D * FMath::Lerp(260.f, 200.f, k) + C.S * 80.f + Up * 30.f, Hero + Up * 25.f);
			}
			else if (t < tHit + 0.05f)
			{
				Fov(85.f);
				const FVector Bd = (C.CorePos - C.Muzzle).GetSafeNormal(), Bs = FVector::CrossProduct(Up, Bd).GetSafeNormal();
				Look(C.BeamFront - Bd * 260.f + Bs * 70.f + Up * 60.f, C.BeamFront + Bd * 500.f);
			}
			else
			{
				Fov(70.f);
				const float k = Ease(Seg(t, tHit, Len));
				Look(C.CorePos - C.S * FMath::Lerp(1500.f, 1800.f, k) - C.D * 700.f + Up * FMath::Lerp(-250.f, -50.f, k), FMath::Lerp(C.CorePos, (C.CorePos + Hero) * 0.5f, 0.45f));
			}
		}
		else
		{	// 4 WYRM'S-EYE: beside the wyrm's head looking down at tiny Frosti, the water comes at us, then a crane up and out
			const FVector Hs = FVector::CrossProduct(Up, C.HeadFwd).GetSafeNormal();
			if (t < tHit)
			{
				Fov(68.f);
				Look(Head + Hs * 900.f - C.HeadFwd * 1100.f + Up * 450.f, FMath::Lerp(Hero + Up * 30.f, (Hero + Head) * 0.5f, t > tFire ? 0.35f * Ease(Seg(t, tFire, tHit)) : 0.f));
			}
			else
			{
				Fov(74.f);
				const float k = Ease(Seg(t, tHit + 0.2f, Len));
				Look(FMath::Lerp(Head + Hs * 900.f - C.HeadFwd * 1100.f + Up * 450.f, Head + Hs * 2000.f + C.D * 600.f + Up * 900.f, k), FMath::Lerp(C.CorePos, (Hero + Head) * 0.5f, k));
			}
		}
		if (!C.bWorm && t > tFire - 0.3f && C.Opt != 3)
		{	// b422: the real bosses can stand far off - the lens tightens on them for the hit
			const float Dist = FVector::Dist(C.HeroP, C.CorePos);
			if (Dist > 2200.f) if (ACameraActor* Cm = C.Cam.Get())
			{
				const float Want = FMath::Clamp(72.f * 2200.f / Dist, 32.f, 72.f), Cur = Cm->GetCameraComponent()->FieldOfView;
				Cm->GetCameraComponent()->SetFieldOfView(FMath::Lerp(Cur, Want, Ease(Seg(t, tFire - 0.3f, tHit))));
				Cm->SetActorRotation(FMath::Lerp(Cm->GetActorRotation(), (C.CorePos - Cm->GetActorLocation()).Rotation(), Ease(Seg(t, tFire - 0.3f, tHit)) * 0.85f));
			}
		}
		if (!C.bWorm && t > tHit - 0.1f) if (ACameraActor* Cm = C.Cam.Get())
		{	// b422: the hit bursts are big on the real bosses - the camera keeps its distance from the impact
			const FVector Away = Cm->GetActorLocation() - C.CorePos; const float Dd = Away.Size();
			if (Dd < 1500.f && Dd > 1.f) { Cm->SetActorLocation(C.CorePos + Away / Dd * 1500.f + FVector(0, 0, 150.f)); Cm->SetActorRotation((C.CorePos - Cm->GetActorLocation()).Rotation()); Cm->GetCameraComponent()->SetFieldOfView(70.f); }
		}
		if (t > Len) Finish();
	}

	void DrawHud(UCanvas* Cv, TFunctionRef<void(const FString&, float, float, float, const FLinearColor&)> Text)
	{
		if (!C.bOn || !Cv) return;
		const float Wd = Cv->ClipX, Ht = Cv->ClipY, U = FMath::Min(Wd, Ht) / 1080.f, t = C.Tl;
		const FTexture* WhiteT = Cv->DefaultTexture ? Cv->DefaultTexture->GetResource() : nullptr;
		auto Quad = [&](FVector2D A, FVector2D B, FVector2D Cc, FVector2D Dd, const FLinearColor& Col)
		{
			TArray<FCanvasUVTri> Tris; FCanvasUVTri T1, T2;
			T1.V0_Pos = A; T1.V1_Pos = B; T1.V2_Pos = Cc; T2.V0_Pos = A; T2.V1_Pos = Cc; T2.V2_Pos = Dd;
			T1.V0_Color = T1.V1_Color = T1.V2_Color = Col; T2.V0_Color = T2.V1_Color = T2.V2_Color = Col;
			Tris.Add(T1); Tris.Add(T2); FCanvasTriangleItem Ti(Tris, WhiteT); Ti.BlendMode = SE_BLEND_Translucent; Cv->DrawItem(Ti);
		};
		auto Plate = [&](float Cx, float Cy, float Pw, float Ph, float Skew, const FLinearColor& Col)
		{
			Quad(FVector2D(Cx - Pw * 0.5f + Skew, Cy - Ph * 0.5f), FVector2D(Cx + Pw * 0.5f + Skew, Cy - Ph * 0.5f - Ph * 0.12f), FVector2D(Cx + Pw * 0.5f - Skew, Cy + Ph * 0.5f - Ph * 0.12f), FVector2D(Cx - Pw * 0.5f - Skew, Cy + Ph * 0.5f), Col);
		};
		if (t < tMenu + 0.25f)
		{	// the duel action list - one plate: WATER CANNON
			const float In = Ease(Seg(t, 0.f, 0.3f)), Out = Ease(Seg(t, tMenu, tMenu + 0.25f));
			const float Cx = Wd + 120.f * U - (520.f * U) * In + 900.f * U * Out, Cy = Ht * 0.56f;
			Quad(FVector2D(0, 0), FVector2D(Wd, 0), FVector2D(Wd, Ht), FVector2D(0, Ht), FLinearColor(0.f, 0.f, 0.05f, 0.35f * In * (1.f - Out)));
			Text(TEXT("P1 BLUE IS CHOOSING"), Cx - 40.f * U, Cy - 150.f * U, 34.f * U, FLinearColor(0.55f, 0.85f, 1.f));
			const bool bTap = t > tMenu - 0.45f;
			const float Pop = bTap ? 1.f + 0.12f * (1.f - Seg(t, tMenu - 0.45f, tMenu - 0.2f)) : 1.f + 0.03f * FMath::Sin(t * 9.f);
			Plate(Cx + 14.f * U, Cy + 14.f * U, 470.f * U * Pop, 120.f * U * Pop, 22.f * U, FLinearColor(0.f, 0.f, 0.f, 0.9f));
			Plate(Cx, Cy, 470.f * U * Pop, 120.f * U * Pop, 22.f * U, bTap && FMath::Fmod(t * 12.f, 2.f) < 1.f ? FLinearColor(1.f, 1.f, 1.f, 1.f) : C.Col);
			Text(C.Skill, Cx, Cy - 16.f * U, (C.Skill.Len() > 12 ? 46.f : 60.f) * U * Pop, bTap && FMath::Fmod(t * 12.f, 2.f) < 1.f ? FLinearColor(0.1f, 0.4f, 0.8f) : FLinearColor::White);
			Text(C.Sub, Cx, Cy + 34.f * U, 24.f * U, FLinearColor(1.f, 0.9f, 0.4f));
			if (!bTap && FMath::Fmod(t, 0.7f) < 0.45f) Text(TEXT("TAP!"), Cx - 230.f * U, Cy + 90.f * U, 48.f * U, FLinearColor(1.f, 0.85f, 0.2f));
			if (t < tMenu) return;
		}
		// letterbox
		const float Bar = Ht * 0.1f * Ease(Seg(t, tMenu, tMenu + 0.25f)) * (1.f - Ease(Seg(t, Len - 0.25f, Len)));
		Quad(FVector2D(0, 0), FVector2D(Wd, 0), FVector2D(Wd, Bar), FVector2D(0, Bar), FLinearColor::Black);
		Quad(FVector2D(0, Ht - Bar), FVector2D(Wd, Ht - Bar), FVector2D(Wd, Ht), FVector2D(0, Ht), FLinearColor::Black);
		// the boss bar in the top bar
		{
			const float Bw = Wd * 0.42f, Bx = Wd * 0.5f - Bw * 0.5f, By = Bar * 0.55f;
			Text(C.BossName, Wd * 0.5f, Bar * 0.25f, 26.f * U, FLinearColor(1.f, 0.75f, 0.3f));
			Quad(FVector2D(Bx, By), FVector2D(Bx + Bw, By), FVector2D(Bx + Bw, By + 16.f * U), FVector2D(Bx, By + 16.f * U), FLinearColor(0.2f, 0.05f, 0.02f, 1.f));
			Quad(FVector2D(Bx, By), FVector2D(Bx + Bw * C.BossHp, By), FVector2D(Bx + Bw * C.BossHp, By + 16.f * U), FVector2D(Bx, By + 16.f * U), FLinearColor(1.f, 0.55f, 0.1f, 1.f));
		}
		if (t < tHit) { Text(TEXT("FROSTI  -  ") + C.Skill, Wd * 0.5f, Ht - Bar * 0.5f, 34.f * U, FLinearColor(0.75f, 0.93f, 1.f)); return; }
		// the hit: CRITICAL banner + damage
		const float a = Seg(t, tHit, tHit + 0.18f) * (1.f - Seg(t, tHit + 1.8f, tHit + 2.2f)), Sc = 1.f + 0.6f * (1.f - Ease(Seg(t, tHit, tHit + 0.18f)));
		const float Yb = Ht * 0.26f;
		Quad(FVector2D(0, Yb - 64.f * U), FVector2D(Wd, Yb - 64.f * U), FVector2D(Wd, Yb + 64.f * U), FVector2D(0, Yb + 64.f * U), FLinearColor(0.f, 0.f, 0.f, 0.55f * a));
		Quad(FVector2D(0, Yb + 58.f * U), FVector2D(Wd, Yb + 58.f * U), FVector2D(Wd, Yb + 64.f * U), FVector2D(0, Yb + 64.f * U), FLinearColor(0.3f, 0.85f, 1.f, a));
		if (a > 0.02f) Text(C.Skill + TEXT("!"), Wd * 0.5f, Yb, (C.Skill.Len() > 12 ? 80.f : 100.f) * U * Sc, FLinearColor(FMath::Lerp(C.Col.R, 1.f, 0.35f), FMath::Lerp(C.Col.G, 1.f, 0.35f), FMath::Lerp(C.Col.B, 1.f, 0.35f), a));
		const float Dm = Seg(t, tHit + 0.15f, tHit + 0.4f);
		if (Dm > 0.f && t < tHit + 2.2f) Text(FString::Printf(TEXT("CRITICAL  -%d"), C.Dmg), Wd * 0.68f, Ht * 0.45f - 40.f * U * Dm, 64.f * U * (1.f + 0.4f * (1.f - Dm)), FLinearColor(1.f, 0.85f, 0.2f));
		Text(C.bWorm ? FString(TEXT("THE CORE IS EXPOSED - STRIKE AGAIN!")) : C.BossName + TEXT(" IS REELING - STRIKE AGAIN!"), Wd * 0.5f, Ht - Bar * 0.5f, 32.f * U, FLinearColor::White);
	}

	// ---- b423 (Evan Dec 1 21:25: "Replace the raid boss from the robot to the dune wyrm for that arena. Just like the animation part of
	// the wyrm body and tail should be on the arena"): in the Dune Wyrm raid the Aurex mech is hidden (its puppet still steers - rim angle,
	// rise / dip) and the golden wyrm is the boss: its head over the rim where the titan peeks, the body arching in from beyond the arena,
	// and a coil + its tail lying on the court. -ZoogiWyrmBoss = on any raid (tests), -ZoogiNoWyrmBoss = off.
	namespace
	{
		struct FWB
		{
			TWeakObjectPtr<AZoogiGameMode> G; bool bInit = false, bHid = false; float T = 0.f, CoilAng = 0.f;
			TArray<FPartPtr> Body, Bands, Coil, CoilBands, Fangs; FPartPtr Head, JawU, JawL, Mouth, Core, EyeL, EyeR;
			FVector HeadP = FVector::ZeroVector; double HeadT = -100.0;
			TWeakObjectPtr<AActor> Snake; // b437
		};
		FWB WB;
		AStaticMeshActor* BPart(UWorld* W, const TCHAR* Sh, UMaterialInterface* Mt, bool bShadow = true)
		{
			AStaticMeshActor* A = Part(W, Sh, Mt, bShadow);
			if (A) { A->Tags.Remove(TEXT("WyrmCine")); A->Tags.Add(TEXT("WyrmBoss")); }
			return A;
		}
		void BossShow(bool bShow)
		{
			if (WB.bHid == !bShow) return; WB.bHid = !bShow;
			auto H = [bShow](const FPartPtr& P) { if (AStaticMeshActor* A = P.Get()) A->SetActorHiddenInGame(!bShow); };
			for (const TArray<FPartPtr>* L : { &WB.Body, &WB.Bands, &WB.Coil, &WB.CoilBands, &WB.Fangs }) for (const FPartPtr& P : *L) H(P);
			for (const FPartPtr* P : { &WB.Head, &WB.JawU, &WB.JawL, &WB.Mouth, &WB.Core, &WB.EyeL, &WB.EyeR }) H(*P);
			if (AActor* Sn = WB.Snake.Get())
			{	// b437: the golden snake instead of the shape body (only the glowing core stays)
				for (const TArray<FPartPtr>* L : { &WB.Body, &WB.Bands, &WB.Coil, &WB.CoilBands, &WB.Fangs }) for (const FPartPtr& P : *L) if (AStaticMeshActor* A = P.Get()) A->SetActorHiddenInGame(true);
				for (const FPartPtr* P : { &WB.Head, &WB.JawU, &WB.JawL, &WB.Mouth, &WB.EyeL, &WB.EyeR }) if (AStaticMeshActor* A = P->Get()) A->SetActorHiddenInGame(true);
				Sn->SetActorHiddenInGame(!bShow);
			}
		}
	}
	bool BossWanted(const AZoogiGameMode* G)
	{
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoWyrmBoss")), bAny = FParse::Param(FCommandLine::Get(), TEXT("ZoogiWyrmBoss"));
		if (bOff || !G) return false;
		// b439 (Evan: the Arabian raid boss is the Dune Wyrm - B423 "replace the raid boss ... for that arena"): every raid on Arabian Nights
		GArabRaid = G->Arena && G->Arena->GetTheme() == EZoogiArena::Arabian && ZoogiStory::MissionId().IsEmpty() && (ZoogiRaid::Armed() || ZoogiRaid::Active() || FParse::Param(FCommandLine::Get(), TEXT("ZoogiRaid")));
		return bAny || ZoogiStory::MissionId() == TEXT("c3_m4") || ((ZoogiRaid::Armed() || ZoogiRaid::Active() || FParse::Param(FCommandLine::Get(), TEXT("ZoogiRaid"))) && G->Arena && G->Arena->GetTheme() == EZoogiArena::Arabian);
	}
	bool BossHead(FVector& Out) { if (!WB.bInit || FPlatformTime::Seconds() - WB.HeadT > 0.5) return false; Out = WB.HeadP; return true; }
	void BossTick(AZoogiGameMode* G, float Dt)
	{
		if (!G || !G->GetWorld() || !G->Arena || !BossWanted(G) || !ZoogiCosmosBoss::Present(G)) return;
		UWorld* W = G->GetWorld();
		if (WB.G.Get() != G || !WB.bInit)
		{
			const FWB Fresh; WB = Fresh; WB.G = G; WB.bInit = true;
			UMaterialInstanceDynamic* Gold = ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#FFC64A")), 0.2f, ZoogiUtil::Hex(TEXT("#8A4A06")), 0.6f, 0.35f);
			UMaterialInstanceDynamic* Band = ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#1E1004")), 0.6f);
			for (int32 i = 0; i < NBody; ++i) { WB.Body.Add(BPart(W, TEXT("Cylinder"), Gold)); WB.Bands.Add(BPart(W, TEXT("Cylinder"), Band)); }
			for (int32 i = 0; i < 16; ++i) { WB.Coil.Add(BPart(W, TEXT("Cylinder"), Gold)); WB.CoilBands.Add(BPart(W, TEXT("Cylinder"), Band)); }
			WB.Head = BPart(W, TEXT("Sphere"), Gold); WB.JawU = BPart(W, TEXT("Sphere"), Gold); WB.JawL = BPart(W, TEXT("Sphere"), Gold);
			WB.Mouth = BPart(W, TEXT("Sphere"), ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#3E0C0C")), 0.7f));
			WB.Core = BPart(W, TEXT("Sphere"), ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(TEXT("#FF8A1A")), 30.f), false);
			UMaterialInstanceDynamic* EyeM = ZoogiUtil::GlowMID(W, ZoogiUtil::Hex(TEXT("#FFB830")), 35.f);
			WB.EyeL = BPart(W, TEXT("Sphere"), EyeM, false); WB.EyeR = BPart(W, TEXT("Sphere"), EyeM, false);
			UMaterialInstanceDynamic* FangM = ZoogiUtil::SurfaceMID(W, ZoogiUtil::Hex(TEXT("#F3EEDC")), 0.4f);
			for (int32 i = 0; i < 6; ++i) WB.Fangs.Add(BPart(W, TEXT("Cone"), FangM));
			WB.CoilAng = ZoogiCosmosBoss::Angle() + 60.f;
			if (AActor* Sn = ZoogiSnakeRig::Spawn(W, TEXT("WyrmBoss"))) { WB.Snake = Sn; WB.bHid = true; UE_LOG(LogZoogi, Log, TEXT("WYRM BOSS: the golden snake (rigged) is the body")); }
			UE_LOG(LogZoogi, Log, TEXT("WYRM BOSS: the Dune Wyrm replaces the titan (mech hidden, %d body parts)"), NBody * 2 + 32 + 13);
		}
		if (ZoogiWyrmRing::Available())
		{	// b440 (Evan Dec 5): Grok's v6 wyrm coiled round the rim as a wall - knockouts only through the gap between its tail and head
			BossShow(false);
			ZoogiWyrmRing::Show(!C.bOn); // the finisher brings its own wyrm out of the court
			if (C.bOn) return;
			WB.T += Dt;
			FVector Core;
			float WeakAng = ZoogiCosmosBoss::Angle();
	if (ZoogiRaid::Active() && G->Arena) if (AActor* Hn = ZoogiRaid::HandActor()) { const FVector D = Hn->GetActorLocation() - G->Arena->GetActorLocation(); WeakAng = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)); } // b441: the raid's weak point (moves when a stop clears)
	if (ZoogiWyrmRing::Tick(G, Dt, WeakAng, FMath::Clamp(ZoogiCosmosBoss::DipNow(), 0.f, 1.4f), Core)) { WB.HeadP = Core; WB.HeadT = FPlatformTime::Seconds(); }
			return;
		}
		BossShow(!C.bOn); // the finisher brings its own wyrm out of the court
		if (C.bOn) return;
		WB.T += Dt;
		const float t = WB.T;
		const FVector Ctr = G->Arena->GetActorLocation(), Up(0, 0, 1);
		float Floor = Ctr.Z; for (AZoogiBall* B : G->Balls) if (B && !B->bOut) { Floor = B->BallLocation().Z - ZoogiConst::ZoogiRadius; break; }
		const FVector C0(Ctr.X, Ctr.Y, Floor);
		const float ER = G->Arena->GetKnockoffRadius(), Ang = ZoogiCosmosBoss::Angle(), Dip = FMath::Clamp(ZoogiCosmosBoss::DipNow(), 0.f, 1.4f);
		const FVector Dir = FRotator(0.f, Ang, 0.f).Vector(), Sd = FVector(-Dir.Y, Dir.X, 0.f);
		// the head over the rim, looking into the court
		const FVector HeadPos = C0 + Dir * (ER + 280.f) + Up * (650.f - 850.f * FMath::Min(Dip, 1.f) + 45.f * FMath::Sin(t * 1.3f)) + Sd * (40.f * FMath::Sin(t * 0.7f));
		FVector Fwd = (C0 + Up * 120.f - HeadPos).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Up, Fwd).GetSafeNormal(), Hu = FVector::CrossProduct(Fwd, Side).GetSafeNormal();
		const FVector Neck = HeadPos - Fwd * 200.f;
		// the body: out of the sand beyond the arena, a high arch, down to the neck
		const FVector P0 = C0 + Dir * (ER + 1900.f) - Sd * 300.f - Up * 300.f, P1 = C0 + Dir * (ER + 1000.f) - Sd * 150.f + Up * (1500.f - 900.f * FMath::Min(Dip, 1.f));
		auto Bez = [&](float u) { const float v = 1.f - u; return P0 * v * v + P1 * 2.f * v * u + Neck * u * u; };
		for (int32 i = 0; i < NBody; ++i)
		{
			const float u0 = (float)i / NBody, u1 = (float)(i + 1) / NBody;
			const FVector A0 = Bez(u0), A1 = Bez(u1), Tg = (A1 - A0).GetSafeNormal(); const float Rr = 200.f * (0.85f + 0.15f * u1);
			Tube(WB.Body[i].Get(), A0 - Tg * 6.f, A1 + Tg * 6.f, Rr); Tube(WB.Bands[i].Get(), A1 - Tg * 22.f, A1 + Tg * 22.f, Rr * 1.08f);
		}
		// a coil and the tail lying on the court, along the rim beside the head (it drifts after the head slowly)
		WB.CoilAng += FMath::Clamp(FMath::FindDeltaAngleDegrees(WB.CoilAng, Ang + 60.f), -8.f * Dt, 8.f * Dt);
		auto CoilAt = [&](float u)
		{
			const float A2 = FMath::DegreesToRadians(WB.CoilAng - 30.f + 60.f * u);
			const float Rad = u < 0.25f ? FMath::Lerp(ER + 500.f, ER - 160.f, u / 0.25f) : ER - 160.f - 60.f * FMath::Sin((u - 0.25f) * PI);
			const float Z = u < 0.62f ? -170.f + 330.f * FMath::Sin(FMath::Min(u / 0.62f, 1.f) * PI) + 15.f * FMath::Sin(t * 1.6f + u * 5.f) : 40.f * (1.f - (u - 0.62f) / 0.38f) + 10.f;
			return C0 + FVector(FMath::Cos(A2), FMath::Sin(A2), 0.f) * Rad + Up * Z;
		};
		for (int32 i = 0; i < WB.Coil.Num(); ++i)
		{
			const float u0 = (float)i / WB.Coil.Num(), u1 = (float)(i + 1) / WB.Coil.Num();
			const FVector A0 = CoilAt(u0), A1 = CoilAt(u1), Tg = (A1 - A0).GetSafeNormal();
			const float Rr = u1 < 0.62f ? 165.f : FMath::Lerp(150.f, 35.f, (u1 - 0.62f) / 0.38f); // the tail tapers to a point
			Tube(WB.Coil[i].Get(), A0 - Tg * 6.f, A1 + Tg * 6.f, Rr); Tube(WB.CoilBands[i].Get(), A1 - Tg * 18.f, A1 + Tg * 18.f, Rr * 1.08f);
		}
		// the head (as in the finisher)
		const float Roar = 0.55f + 0.35f * FMath::Max(0.f, FMath::Sin(t * 0.9f));
		Blob(WB.Head.Get(), HeadPos, Fwd, FVector(620.f, 560.f, 500.f));
		const FVector Ju = HeadPos + Fwd * 250.f + Hu * (70.f + 60.f * Roar), Jl = HeadPos + Fwd * 200.f - Hu * (90.f + 150.f * Roar);
		Blob(WB.JawU.Get(), Ju, (Fwd - Hu * 0.25f * Roar).GetSafeNormal(), FVector(480.f, 470.f, 190.f));
		Blob(WB.JawL.Get(), Jl, (Fwd + Hu * 0.45f * Roar).GetSafeNormal(), FVector(400.f, 400.f, 150.f));
		Blob(WB.Mouth.Get(), HeadPos + Fwd * 200.f - Hu * 20.f, Fwd, FVector(260.f, 360.f, 120.f + 220.f * Roar));
		const FVector Core = HeadPos + Fwd * 250.f - Hu * 25.f;
		Blob(WB.Core.Get(), Core, Fwd, FVector(150.f * (1.f + 0.1f * FMath::Sin(t * 6.f))));
		Blob(WB.EyeL.Get(), HeadPos + Fwd * 170.f + Hu * 190.f + Side * 190.f, Fwd, FVector(110.f, 90.f, 60.f));
		Blob(WB.EyeR.Get(), HeadPos + Fwd * 170.f + Hu * 190.f - Side * 190.f, Fwd, FVector(110.f, 90.f, 60.f));
		const float FangX[3] = { -140.f, 0.f, 140.f };
		for (int32 i = 0; i < 3; ++i)
		{
			Spike(WB.Fangs[i].Get(), Ju + Fwd * (190.f - FMath::Abs(FangX[i]) * 0.4f) - Hu * 60.f + Side * FangX[i], -Hu, 30.f, 120.f);
			Spike(WB.Fangs[i + 3].Get(), Jl + Fwd * (160.f - FMath::Abs(FangX[i]) * 0.4f) + Hu * 50.f + Side * FangX[i] * 0.8f, Hu, 24.f, 90.f);
		}
		if (AActor* Sn = WB.Snake.Get())
		{	// b437: the snake from its tail on the court, along the coil, under the rim, up the arch to the head over the rim
			TArray<FVector> Path;
			for (int32 i = 16; i >= 0; --i) Path.Add(CoilAt((float)i / 16.f));
			for (int32 i = 0; i <= 22; ++i) Path.Add(Bez((float)i / 22.f));
			Path.Add(HeadPos);
			float PL = 0.f; for (int32 i = 1; i < Path.Num(); ++i) PL += (float)FVector::Dist(Path[i - 1], Path[i]);
			const float Sc = FMath::Clamp(PL / FMath::Max(1.f, ZoogiSnakeRig::RestLength()), 14.f, 24.f);
			FVector Mo;
			if (ZoogiSnakeRig::Pose(Sn, Path, Fwd, Sc, 0.8f, t, &Mo)) { Blob(WB.Core.Get(), Mo + Fwd * 30.f, Fwd, FVector(95.f * (1.f + 0.1f * FMath::Sin(t * 6.f)))); WB.HeadP = Mo + Fwd * 30.f; WB.HeadT = FPlatformTime::Seconds(); return; }
		}
		WB.HeadP = Core; WB.HeadT = FPlatformTime::Seconds();
	}
}
