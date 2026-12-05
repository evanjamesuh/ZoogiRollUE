#include "ZoogiArenaShowcase.h"
#include "ZoogiAncientLayout.h"
#include "ZoogiRoll.h"
#include "ZoogiArena.h"
#include "ZoogiFrozenLayout.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace
{
	bool GShowcaseStarted = false;
	constexpr float FreezeDilation = 0.0001f;
}

AZoogiArenaShowcase::AZoogiArenaShowcase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void AZoogiArenaShowcase::MaybeStart(UWorld* World, const FString& ArenaSlug)
{
	if (GShowcaseStarted || !World || !FParse::Param(FCommandLine::Get(), TEXT("ZoogiArenaShots"))) return;
	FString ShotDir;
	if (!FParse::Value(FCommandLine::Get(), TEXT("ZoogiShots="), ShotDir)) return;
	GShowcaseStarted = true;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZoogiArenaShowcase* S = World->SpawnActor<AZoogiArenaShowcase>(AZoogiArenaShowcase::StaticClass(), FTransform::Identity, SP);
	if (!S) return;
	S->Slug = ArenaSlug;
	S->Dir = ShotDir;
	S->StartReal = FPlatformTime::Seconds();
	// Name, look-at, yaw (camera sits at -yaw direction from the look point), pitch (down), boom, FOV.
	S->Poses = {
		{ TEXT("aerial"),    FVector(0, 0, 0),     0.f, 83.f, 4000.f, 80.f },  // End aerial
		{ TEXT("tactical"),  FVector(0, 0, 0),     0.f, 55.f, 3600.f, 80.f },  // Tactical
		{ TEXT("standby"),   FVector(0, 0, 0),    35.f, 66.f, 3500.f, 78.f },  // Standby overview
		{ TEXT("hero"),      FVector(0, 0, 120),  20.f, 16.f, 3500.f, 70.f },  // backdrop / sky
		{ TEXT("low34"),     FVector(0, 0, 0),   140.f, 32.f, 2600.f, 75.f },  // low three-quarter
		{ TEXT("rim"),       FVector(1130, 700, 40), 32.f, 30.f, 900.f, 70.f }, // rim rock at 32 deg + edge
		{ TEXT("hub"),       FVector(0, 0, 120), 250.f, 24.f, 1500.f, 70.f },  // hub + pillars / centre orbs
	};
	if (ArenaSlug.Contains(TEXT("meadow")))
	{
		// r5: Buzzy Meadow compositions in the art orientation (screen up = -Y): top-down, 3/4, hero, ramp close-ups.
		S->Poses.Insert(FPose{ TEXT("buzzy_spiral"), FVector(0, -60, 40),     270.f, 42.f, 1700.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_lips"),   FVector(0, 1250, 40),     270.f, 30.f, 1900.f, 75.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_ramps"),  FVector(0, -1450, 120),   270.f, 20.f, 2300.f, 72.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_hero"),   FVector(0, -900, 300),    270.f, 15.f, 5200.f, 62.f }, 0); // r23: lower, horizon + sky like v4
		S->Poses.Insert(FPose{ TEXT("match55"),      FVector(0, -100, 0),      270.f, 55.f, 4300.f, 62.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_34"),     FVector(0, -300, -100),   270.f, 29.f, 4400.f, 80.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_top"),    FVector(0, 0, 0),         270.f, 86.f, 5400.f, 62.f }, 0);
	}
	if (ArenaSlug.Contains(TEXT("neon")) || ArenaSlug.Contains(TEXT("night")) || FParse::Param(FCommandLine::Get(), TEXT("ZoogiStandShots")))
	{	// b372: crowd / stands review (pods at r ~2950 z 300, the stand ring beyond)
		S->Poses.Insert(FPose{ TEXT("stand_pod"),    FVector(-2416.f, -1692.f, 320.f), 215.f, 14.f, 1300.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("stand_pod_hi"), FVector(-2416.f, -1692.f, 320.f), 215.f, 40.f, 1600.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("stand_ring"),   FVector(2700.f, 2700.f, 400.f), 45.f, 12.f, 2600.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("stand_ring_side"), FVector(3600.f, 0.f, 400.f), 90.f, 10.f, 1800.f, 75.f }, 0);
	}
	if (ArenaSlug.Contains(TEXT("ice")) || ArenaSlug.Contains(TEXT("frozen")))
	{
		// Buzzy Frozen Ring compositions (screen up = -Y, the art orientation): top-down, 3/4, hero, hub, plus a damaged top.
		S->Poses.Insert(FPose{ TEXT("ref_aerial"),  FVector(0, 150, 1235),  270.f, 12.f, 7000.f, 62.f }, 0); // polish r6: frozen_zones_aerial framing (flatter ellipse like the art, horizon + sky band in frame; r1 was pitch 30)
		S->Poses.Insert(FPose{ TEXT("buzzy_hub"),   FVector(0, -40, 110),   270.f, 22.f, 1900.f, 75.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_hero"),  FVector(0, -250, -250), 270.f, 16.f, 5300.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_34"),    FVector(0, 0, 0),       270.f, 50.f, 6000.f, 62.f }, 0);
		S->Poses.Insert(FPose{ TEXT("buzzy_top"),   FVector(0, 0, 0),       270.f, 64.f, 5800.f, 62.f }, 0);
		// Stands / bleachers review (symmetric layout: islets at 0/45/135/180/225/315, all d2750).
		auto IsletLook = [](float Yaw, float D, float Z) { const float R = FMath::DegreesToRadians(Yaw); return FVector(FMath::Cos(R) * D, FMath::Sin(R) * D, Z); };
		S->Poses.Insert(FPose{ TEXT("stands_side_W"),  IsletLook(180.f, 2750.f, 120.f), 270.f, 20.f, 1700.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("stands_mid_SW"),  IsletLook(135.f, 2750.f, 120.f), 135.f, 28.f, 2300.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("stands_mid_SE"),  IsletLook(45.f, 2750.f, 120.f),   45.f, 28.f, 2300.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("stands_close_E"), IsletLook(0.f, 2750.f, 140.f),   0.f, 16.f, 1250.f, 70.f }, 0);
		S->Poses.Insert(FPose{ TEXT("stands_close_W"), IsletLook(180.f, 2750.f, 140.f), 180.f, 16.f, 1250.f, 70.f }, 0);
	}
	if (!ArenaSlug.Contains(TEXT("meadow"))) // Oct 14: Evan's map-target framing (pack *match55* renders: camera on +Y, 55 deg)
	{
		S->Poses.Insert(FPose{ TEXT("match55"),  FVector(0, -100, 0), 270.f, 55.f, 5600.f, 62.f }, 0);
		S->Poses.Insert(FPose{ TEXT("match55w"), FVector(0, -100, 0), 270.f, 55.f, 7800.f, 62.f }, 0);
	}
	if (ArenaSlug.Contains(TEXT("teaser"))) // Oct 23: teaser frame matches (f_018 ~55 deg, f_017 ~35 deg overview) + straight down
	{
		S->Poses.Insert(FPose{ TEXT("teaser_top"),  FVector(0, 0, 0),     270.f, 88.f, 6400.f, 62.f }, 0);
		S->Poses.Insert(FPose{ TEXT("teaser_35"),   FVector(0, -250, 0),  270.f, 35.f, 6200.f, 55.f }, 0);
		S->Poses.Insert(FPose{ TEXT("teaser_55"),   FVector(0, -150, 0),  270.f, 55.f, 5600.f, 55.f }, 0);
		// Phase 3: the teaser's own closer, lower framings (elevator side) for the v2 side-by-sides
		S->Poses.Insert(FPose{ TEXT("teaser_f024"), FVector(700, -200, 0), 250.f, 30.f, 3600.f, 60.f }, 0);
		S->Poses.Insert(FPose{ TEXT("teaser_f017"), FVector(0, -500, 0),  270.f, 24.f, 4600.f, 60.f }, 0);
		S->Poses.Insert(FPose{ TEXT("teaser_f018"), FVector(0, -300, 0),  270.f, 40.f, 4200.f, 60.f }, 0);
	}
	if ((ArenaSlug.Contains(TEXT("ice")) || ArenaSlug.Contains(TEXT("frozen"))) && ZoogiFrozen::Ring2On())
	{
		// Oct 15 Ring 2 review: the whole outer ring + one view per plan element (camera inward of the look point = yaw outward)
		auto RP = [](float R, float Yaw, float Z) { const float A = FMath::DegreesToRadians(Yaw); return FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, Z); };
		const FPose R2[] = {
			{ TEXT("r2_top"),        FVector(0, 0, 0),           270.f, 88.f, 7600.f, 62.f },
			{ TEXT("r2_34"),         FVector(0, -150, 0),        270.f, 48.f, 7400.f, 62.f },
			{ TEXT("r2_bankwall"),   RP(2000.f, 120.f, -30.f),   120.f, 28.f, 1200.f, 70.f },
			{ TEXT("r2_ramp"),       RP(1640.f, 67.5f, -10.f),   247.5f, 26.f, 1100.f, 70.f },
			{ TEXT("r2_pocket_orb"), RP(2140.f, 90.f, -30.f),    90.f, 34.f, 1000.f, 70.f },
			{ TEXT("r2_bumpers"),    RP(1905.f, 90.f, -30.f),    90.f, 40.f, 1500.f, 70.f },
			{ TEXT("r2_deflectors"), RP(1990.f, 0.f, -30.f),     0.f, 42.f, 1200.f, 70.f },
			{ TEXT("r2_slidelane"),  RP(1900.f, 180.f, -30.f),   180.f, 36.f, 1700.f, 70.f },
			{ TEXT("r2_halo"),       RP(1905.f, 270.f, 140.f),   270.f, 14.f, 1300.f, 70.f },
			{ TEXT("r2_crevasse"),   RP(1620.f, 90.f, -40.f),    90.f, 34.f, 1300.f, 70.f },
			{ TEXT("r2_bridge"),     RP(1910.f, 45.f, -30.f),    135.f, 24.f, 1700.f, 70.f },
		};
		for (int32 i = UE_ARRAY_COUNT(R2) - 1; i >= 0; --i) S->Poses.Insert(R2[i], 0);
	}
	if (ArenaSlug.Contains(TEXT("meadow")))
		for (FPose& P : S->Poses) { P.Look *= 1.3f; P.Dist *= 1.3f; } // r19: Meadow is built 1.3x larger
	if (ArenaSlug.Contains(TEXT("volcan")))
	{
		// Nov 1: the Inferno World island beside the court (ZoogiArenaInferno.cpp, InfernoAt 2600,-6900)
		S->Poses.Insert(FPose{ TEXT("inferno_close"), FVector(2600, -6900, 500), 300.f, 18.f, 4600.f, 60.f }, 0);
		S->Poses.Insert(FPose{ TEXT("inferno_side"), FVector(1800, -5600, 300), 270.f, 14.f, 8200.f, 55.f }, 0);
	}
	if (ArenaSlug.Contains(TEXT("ancient")))
	{
		// Oct 31 Ancient Collision Meadows: the three reference framings (C:\dev\art\ancient_meadows ref1/2/3) + tactical top + region close-ups
		const FPose Anc[] = {
			{ TEXT("meadow_ref"),     FVector(0, 1845, 790),      270.f, 13.f, 7600.f, 55.f },   // Nov 1: v2 reference framing (meadow2\\meadow_ref.png; camera 0,8250,4000)
			{ TEXT("meadow_ref_b"),   FVector(0, 1164, 216),      270.f, 21.f, 10000.f, 50.f },  // wider: the front islands in the corners
			{ TEXT("meadow_ref_c"),   FVector(0, -300, 600),      270.f, 18.f, 7000.f, 70.f },
			{ TEXT("royale_ref"),     FVector(0, -800, 900),      275.f, 10.f, 6500.f, 80.f },   // Oct 31: the Battle Royale reference (royale_ref.png)
			{ TEXT("royale_rolling"), FVector(0, -400, 700),      270.f, 4.f, 2600.f, 85.f },    // low behind a Zoogi toward the volcano (royale_rolling.png)
			{ TEXT("ref1_overhead"),  FVector(0, 300, -200),      270.f, 50.f, 15500.f, 55.f },  // master layout: whole world from the south, ~50 deg
			{ TEXT("tactical_top"),   FVector(0, 0, 0),           270.f, 88.f, 17000.f, 55.f },  // Camera A
			{ TEXT("ref3_elevated"),  FVector(600, -1600, 150),   307.f, 11.f, 7400.f, 72.f },   // from above Emerald toward the spire / Citadel
			{ TEXT("ref2_rolling"),   FVector(3400, 1500, 150),   270.f, 6.f, 1500.f, 80.f },    // low on the Sunstone foot of the momentum ramp, up to the Citadel
			{ TEXT("hub_34"),         FVector(0, 0, 200),         250.f, 30.f, 5200.f, 65.f },
			{ TEXT("north_terrace"),  FVector(-4000, -3600, 400), 300.f, 28.f, 3200.f, 65.f },
			{ TEXT("recovery_s"),     FVector(0, 2500, -250),     270.f, 22.f, 3000.f, 65.f },
			{ TEXT("high_bridge"),    FVector(-800, -4000, 450),  0.f,   14.f, 3800.f, 70.f },
		};
		S->Poses.Reset();
		for (const FPose& P : Anc) S->Poses.Add(P);
		if (ZoogiAncient::V14()) // Nov 1: Grok's v14 diorama (plaza on the origin, volcano at y -37 m)
			S->Poses = {
				FPose{ TEXT("v14_front"), FVector(0, -1600, 300), 270.f, 24.f, 10500.f, 55.f },   // = renders_v14/render_front.png
				FPose{ TEXT("v14_plaza"), FVector(0, -300, 100), 270.f, 32.f, 4800.f, 60.f },
				FPose{ TEXT("v14_left"), FVector(-1500, -1600, 300), 0.f, 22.f, 9000.f, 55.f },
				FPose{ TEXT("v14_top"), FVector(0, -1500, 0), 270.f, 88.f, 15000.f, 55.f },
				FPose{ TEXT("v14_player"), FVector(0, -900, 150), 270.f, 9.f, 2400.f, 75.f } };
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("ZoogiMapShot")))
	{
		// Oct 15 map-select previews: one straight-down view of the built arena (art orientation, screen up = -Y), framed on the
		// play area of the map as built now (world radius: Frozen Ring 2 out circle, else the scaled knockoff radius) so the
		// 16:9 shot's height spans ~1.2 x that radius; the square tile crop is made from its centre.
		const float R = AZoogiArena::OuterOutR > 0.f ? AZoogiArena::OuterOutR : AZoogiArena::ActiveKnockoffR;
		S->Poses = { FPose{ TEXT("map_top"), FVector(0, 0, 0), 270.f, 88.f, 3.6f * R, 62.f } };
		UE_LOG(LogZoogi, Log, TEXT("Arena showcase: map shot R=%.0f dist=%.0f"), R, 3.6f * R);
	}
	UE_LOG(LogZoogi, Log, TEXT("Arena showcase: %d views for %s -> %s"), S->Poses.Num(), *ArenaSlug, *ShotDir);
}

void AZoogiArenaShowcase::ApplyPose(int32 Index)
{
	const FPose& P = Poses[Index];
	const FRotator Heading(0.f, P.Yaw, 0.f);
	const float Pr = FMath::DegreesToRadians(P.Pitch);
	const FVector Loc = P.Look - Heading.Vector() * P.Dist * FMath::Cos(Pr) + FVector(0, 0, P.Dist * FMath::Sin(Pr));
	Cam->SetActorLocation(Loc);
	Cam->SetActorRotation((P.Look - Loc).Rotation());
	Cam->GetCameraComponent()->SetFieldOfView(P.Fov);
}

void AZoogiArenaShowcase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDone) return;
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	const double Now = FPlatformTime::Seconds();
	if (PoseIndex < 0)
	{
		// Let a stage-forming intro finish first (Frozen Ring): the views show the formed stage.
		for (TActorIterator<AZoogiArena> It(W); It; ++It)
		{
			if (It->IsForming()) { W->GetWorldSettings()->SetTimeDilation(1.f); CustomTimeDilation = 1.f; StartReal = FMath::Min(StartReal, Now - 2.0); return; }
		}
		// Freeze the match (stage machine, physics, CPU) while we frame the views; this actor runs on real time.
		W->GetWorldSettings()->SetTimeDilation(FreezeDilation);
		CustomTimeDilation = 1.f / FreezeDilation;
		bool bCompiling = false;
#if WITH_EDITOR
		bCompiling = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#endif
		const double Waited = Now - StartReal;
		static double MinWait = -1.0;
		if (MinWait < 0.0) { MinWait = 4.0; FParse::Value(FCommandLine::Get(), TEXT("ZoogiShowcaseWait="), MinWait); }
		if ((bCompiling && Waited < 240.0) || Waited < MinWait) return;
		UE_LOG(LogZoogi, Log, TEXT("Arena showcase: starting after %.1f s (compiling=%d)"), Waited, bCompiling ? 1 : 0);
		Cam = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		PrevView = PC->GetViewTarget();
		PC->SetViewTarget(Cam);
		PoseIndex = 0;
		PoseStart = Now;
		bShotTaken = false;
		ApplyPose(0);
		return;
	}
	PC->SetViewTarget(Cam); // something else (rock test cam, anime) may have taken the view
	ApplyPose(PoseIndex);
	const double T = Now - PoseStart;
	if (!bShotTaken && T > 1.6)
	{
		const FString Path = FPaths::Combine(Dir, FString::Printf(TEXT("arena_%s_%d_%s.png"), *Slug, PoseIndex, Poses[PoseIndex].Name));
		FScreenshotRequest::RequestScreenshot(Path, !FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoHUD")) && !Slug.Contains(TEXT("teaser")), false); // r15: -ZoogiNoHUD = viewport only; Phase 3: teaser shots never show the HUD
		UE_LOG(LogZoogi, Log, TEXT("Arena showcase screenshot: %s"), *Path);
		bShotTaken = true;
	}
	if (T > 2.4)
	{
		if (++PoseIndex >= Poses.Num()) { Finish(); return; }
		PoseStart = Now;
		bShotTaken = false;
		ApplyPose(PoseIndex);
	}
}

void AZoogiArenaShowcase::Finish()
{
	bDone = true;
	UWorld* W = GetWorld();
	if (W) W->GetWorldSettings()->SetTimeDilation(1.f);
	CustomTimeDilation = 1.f;
	if (APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr)
	{
		if (PrevView.IsValid()) PC->SetViewTarget(PrevView.Get());
	}
	if (Cam) Cam->Destroy();
	UE_LOG(LogZoogi, Log, TEXT("Arena showcase: done, match continues"));
	SetActorTickEnabled(false);
}
