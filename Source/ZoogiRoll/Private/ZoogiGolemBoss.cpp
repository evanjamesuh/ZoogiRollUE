// b177g: the Stone Golem MAGMA TITAN, full body + hammer - see ZoogiGolemBoss.h
#include "ZoogiGolemBoss.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiBall.h" // b433
#include "ZoogiFX.h"
#include "ZoogiTypes.h"
#include "ZoogiHaptics.h"
#include "Animation/SkeletalMeshActor.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Containers/Ticker.h" // b433
#include "Engine/StaticMeshActor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ZoogiRaid.h"
#include "ZoogiFilm.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"

namespace ZoogiGolem
{
	namespace
	{
		struct FGo
		{
			TWeakObjectPtr<AActor> A; TWeakObjectPtr<USkeletalMeshComponent> Mc; TWeakObjectPtr<AZoogiGameMode> G;
			float H = 1400.f, T = 0.f, Yaw = 0.f, MeshOff = 0.f, OneLeft = 0.f, IdleT = 0.f, SwAng = 0.f; bool bOriented = false, bSweep = false, bDead = false;
			float WAng = 0.f, WTarget = 0.f, WWait = 3.f, SmashAt = -1.f; bool bWalking = false, bAngInit = false; // b177l: wanders the rim, smashing random spots
			FString Base, Cur; FVector Pos = FVector::ZeroVector, UpPos = FVector::ZeroVector; // UpPos = its spot standing on the rim (the cam frames that)
		};
		FGo D;
		UAnimSequence* Anim(const FString& N)
		{
			static TMap<FString, TWeakObjectPtr<UAnimSequence>> Cache;
			if (TWeakObjectPtr<UAnimSequence>* C = Cache.Find(N)) if (C->IsValid()) return C->Get();
			UAnimSequence* S = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/StoneGolem/Animations/AS_StoneGolem_%s.AS_StoneGolem_%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!S) UE_LOG(LogZoogi, Warning, TEXT("GOLEM: no anim %s"), *N);
			Cache.Add(N, S); return S;
		}
		void Loop(const TCHAR* N, float Rate = 1.f)
		{
			D.Base = N; D.OneLeft = 0.f;
			USkeletalMeshComponent* Mc = D.Mc.Get(); if (!Mc || D.Cur == N) return;
			if (UAnimSequence* S = Anim(N)) { Mc->PlayAnimation(S, true); Mc->SetPlayRate(Rate); D.Cur = N; }
		}
		void Once(const TCHAR* N, float Rate = 1.f)
		{
			USkeletalMeshComponent* Mc = D.Mc.Get(); if (!Mc) return;
			if (UAnimSequence* S = Anim(N)) { Mc->PlayAnimation(S, false); Mc->SetPlayRate(Rate); D.Cur = N; D.OneLeft = S->GetPlayLength() / FMath::Max(0.1f, Rate) - 0.05f; }
		}
		FVector Dir(float Ang) { return FRotator(0.f, Ang, 0.f).Vector(); }
	}

	bool Wanted(const AZoogiGameMode* G)
	{
		static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldMagmaBoss"));
		return !bOld && G && G->Arena && G->Arena->GetTheme() == EZoogiArena::Volcanic;
	}
	bool Active() { return D.A.IsValid() && D.Mc.IsValid(); }
	static bool GScenery = false; // b433: the background titan (no boss, no attacks)
	static bool GVeil = false; // b433: the golem runs the boss, the lava face is what you see
	static TWeakObjectPtr<AStaticMeshActor> GFaceKill;
	void ClearFace();
	void Clear() { if (AActor* A = D.A.Get()) A->Destroy(); D = FGo(); GScenery = false; GVeil = false; ClearFace(); }
	bool Scenery() { return GScenery && Active(); }

	bool Spawn(AZoogiGameMode* G)
	{
		Clear();
		UWorld* W = G ? G->GetWorld() : nullptr; if (!W || !G->Arena) return false;
		USkeletalMesh* SM = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/StoneGolem/Mesh/SKM_StoneGolem.SKM_StoneGolem"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!SM) return false;
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASkeletalMeshActor* A = W->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), FTransform(G->Arena->GetActorLocation() - FVector(0.f, 0.f, 5000.f)), SP);
		if (!A) return false;
		USkeletalMeshComponent* Mc = A->GetSkeletalMeshComponent();
		Mc->SetMobility(EComponentMobility::Movable); Mc->SetSkeletalMeshAsset(SM);
		Mc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mc->SetCastShadow(true); Mc->SetBoundsScale(3.f);
		Mc->bEnableUpdateRateOptimizations = false; Mc->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Mc->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		struct FW { const TCHAR* Mesh; const TCHAR* Sock; const TCHAR* Bone; };
		static const FW Ws[] = { { TEXT("SM_StoneGolem_Hammer"), TEXT("weapon_rSocket"), TEXT("weapon_r") }, { TEXT("SM_StoneGolem_Shield"), TEXT("weapon_lSocket"), TEXT("weapon_l") } };
		for (const FW& Wp : Ws)
			if (UStaticMesh* Wm = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/StoneGolem/Mesh/%s.%s"), Wp.Mesh, Wp.Mesh), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				UStaticMeshComponent* Wc = NewObject<UStaticMeshComponent>(A);
				Wc->SetStaticMesh(Wm); Wc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Wc->SetBoundsScale(3.f);
				Wc->SetupAttachment(Mc, Mc->DoesSocketExist(FName(Wp.Sock)) ? FName(Wp.Sock) : FName(Wp.Bone)); Wc->RegisterComponent();
			}
		D.A = A; D.Mc = Mc; D.G = G;
		const float Hm = FMath::Max(50.f, SM->GetBounds().BoxExtent.Z * 2.f);
		static float Want = -1.f; if (Want < 0.f) { Want = 0.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGolemSize="), Want); }
		D.H = Want > 0.f ? Want : 900.f; // b177n (Evan: "no taller than the flag"): was 6.2 m; b194 (Evan: "make the volcano titan bigger"): 9 m
		A->SetActorScale3D(FVector(D.H / Hm));
		Loop(TEXT("idle1"), 0.8f);
		UE_LOG(LogZoogi, Log, TEXT("GOLEM spawned: Stone Golem full body, %.0f cm model -> %.0f m tall, hammer + shield"), Hm, D.H / 100.f);
		return true;
	}

	void Tick(AZoogiGameMode* G, float Dt, const FVector& Ctr, float RimR, float RimZ, float Ang, float Dip, bool bDefeated)
	{
		AActor* A = D.A.Get(); USkeletalMeshComponent* Mc = D.Mc.Get(); if (!A || !Mc || !G) return;
		D.T += Dt;
		if (!D.bOriented)
		{	// b177h: a UE-mannequin rig faces +Y in mesh space (the hand-based guess read 137 deg); -ZoogiGolemYaw= overrides
			float Yo = -90.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGolemYaw="), Yo);
			D.MeshOff = Yo; D.bOriented = true;
		}
		if (D.OneLeft > 0.f) { D.OneLeft -= Dt; if (D.OneLeft <= 0.f) { const FString B = D.Base; D.Cur.Reset(); Loop(*B, 0.8f); } }
		if (bDefeated && !D.bDead) { D.bDead = true; Once(TEXT("death1"), 0.8f); D.Base = TEXT("death1"); }
		// b177l (Evan: "keep the volcano golem in view ... walks around the arena randomly hitting spots"): always up on the rim (no
		// dipping out of sight), wandering the rim inside the camera's view (+/-50 deg of the peek angle), hammering random spots
		if (!D.bAngInit) { D.bAngInit = true; D.WAng = D.WTarget = Ang; }
		float WantYaw = 0.f;
		if (D.bSweep) { D.WAng = FMath::FInterpTo(D.WAng, D.WAng + FMath::FindDeltaAngleDegrees(D.WAng, D.SwAng), Dt, 6.f); D.bWalking = false; }
		else if (!D.bDead)
		{
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(D.WTarget, Ang)) > 55.f) { D.WTarget = Ang + FMath::FRandRange(-30.f, 30.f); D.WWait = 0.f; } // the view turned: come back into it
			const float Dd = FMath::FindDeltaAngleDegrees(D.WAng, D.WTarget);
			if (FMath::Abs(Dd) > 1.5f && D.OneLeft <= 0.f)
			{	// walks along the rim (~2.4 m/s)
				const float Step = FMath::RadiansToDegrees(240.f / FMath::Max(500.f, RimR)) * Dt;
				D.WAng += FMath::Clamp(Dd, -Step, Step);
				if (!D.bWalking) { D.bWalking = true; Loop(TEXT("walkF"), 0.9f); }
			}
			else
			{
				if (D.bWalking) { D.bWalking = false; Loop(TEXT("idle1"), 0.8f); D.WWait = FMath::FRandRange(1.f, 2.5f); }
				if ((D.WWait -= Dt) <= 0.f && D.OneLeft <= 0.f)
				{	// a hammer smash on a spot in front of it, then off to the next spot
					Once(TEXT("attack1"), 0.85f); D.Base = TEXT("idle1"); D.SmashAt = 0.55f;
					D.WTarget = Ang + FMath::FRandRange(-50.f, 50.f); D.WWait = FMath::FRandRange(4.f, 7.f);
				}
			}
			if (D.SmashAt > 0.f && (D.SmashAt -= Dt) <= 0.f)
			{	// visual only: dust, rocks, a small shake - nothing on the court is pushed
				UWorld* W = G->GetWorld();
				const FVector Hit = FVector(Ctr.X, Ctr.Y, RimZ + 10.f) + Dir(D.WAng) * (RimR - D.H * 0.25f);
				AZoogiFX::Stylized(W, TEXT("Mid_Explosion_v2"), Hit, 0.7f);
				AZoogiFX::Niagara(W, TEXT("NS_Burst_Red"), Hit, FRotator::ZeroRotator, 0.9f);
				ZoogiUtil::PlaySfx(G, TEXT("RockCrack"), 0.8f, 0.6f);
				ZoogiHaptics::Kick(0.25f, W, TEXT("golem_smash"));
			}
		}
		const float A0 = D.WAng;
		// stands on the rim top, full body in view, a little in front of the wall
		const FVector Want = FVector(Ctr.X, Ctr.Y, RimZ) + Dir(A0) * (RimR + D.H * 0.12f);
		D.Pos = D.T < 0.2f ? Want : FMath::VInterpTo(D.Pos, Want, Dt, 6.f);
		D.UpPos = Want;
		WantYaw = A0 + 180.f; // faces the court
		if (D.bWalking) WantYaw = A0 + (FMath::FindDeltaAngleDegrees(D.WAng, D.WTarget) > 0.f ? 90.f : -90.f); // walks along the rim
		else if (!D.bSweep)
			if (APlayerController* Pc = G->GetWorld() ? G->GetWorld()->GetFirstPlayerController() : nullptr) if (Pc->PlayerCameraManager)
			{	// front, not side: turns its face to the viewer (within 70 deg of the court)
				const FVector Cl = Pc->PlayerCameraManager->GetCameraLocation();
				WantYaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(WantYaw, (FVector(Cl.X, Cl.Y, 0.f) - FVector(D.Pos.X, D.Pos.Y, 0.f)).Rotation().Yaw), -70.f, 70.f);
			}
		if (!D.bDead && !D.bWalking && D.OneLeft <= 0.f && (D.IdleT += Dt) > 9.f) { D.IdleT = 0.f; static int32 Ii = 0; const TCHAR* Ids[] = { TEXT("idle2"), TEXT("idle3"), TEXT("idle4") }; Once(Ids[(Ii++) % 3], 0.8f); }
		D.Yaw = FMath::FixedTurn(D.Yaw, WantYaw, 120.f * Dt);
		A->SetActorLocationAndRotation(D.Pos, FRotator(0.f, D.Yaw + D.MeshOff, 0.f));
		A->SetActorHiddenInGame(GVeil); (void)Dip; // b433: veiled behind the lava face
	}

	void Sweep(bool bOn, float AngDeg)
	{
		if (!Active()) return;
		if (bOn && !D.bSweep) { D.SwAng = AngDeg + 35.f; Once(TEXT("attack2"), 0.75f); D.Base = TEXT("idle1"); UE_LOG(LogZoogi, Log, TEXT("GOLEM HAMMER SWEEP at yaw %.0f"), D.SwAng); } // stands mid-slice and swings
		D.bSweep = bOn;
	}
	void GoTo(float AngDeg) { if (!Active() || GScenery) return; D.WAng = D.WTarget = AngDeg; D.bWalking = false; D.WWait = 5.f; }
	void Event(const TCHAR* What)
	{
		if (!Active() || D.bDead || GScenery) return;
		const FString E(What);
		if (E == TEXT("Slam")) { Once(TEXT("attack1"), 0.8f); D.bWalking = false; D.SmashAt = -1.f; }       // the overhead hammer smash
		else if (E == TEXT("Roar") || E == TEXT("Taunt")) Once(TEXT("attack4"), 0.7f);
		else if (E == TEXT("Threat")) Once(TEXT("attack3"), 0.8f);
		else if (E == TEXT("Hit")) Once(TEXT("gethit1"));
		D.Base = TEXT("idle1");
	}
	// b433 (Evan Dec 3: "Use the walking titan make him twice as big but placed in the back ground walking in the lava around the
	// arena just for dramatic effect"): on Volcanic (outside the story raid) the Stone Golem is scenery - twice the size, out in the
	// lava past the rim, walking round the arena for ever. No boss, no attacks, no hammer smashes, nothing on the court is touched.
	// -ZoogiTitanRing=<cm past the rim> (default 1.0 x its height), -ZoogiTitanZ=<cm below the court> (default 0.06 x its height).
	namespace
	{
		float GScR = 3000.f, GScZ = 0.f, GScDir = 1.f; FVector GScC = FVector::ZeroVector; double GScStep = 0.0;
		void SceneryTick(float Dt)
		{
			AActor* A = D.A.Get(); if (!A || !D.G.IsValid()) return;
			Dt = FMath::Min(Dt, 0.1f); D.T += Dt;
			if (!D.bOriented) { float Yo = -90.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGolemYaw="), Yo); D.MeshOff = Yo; D.bOriented = true; }
			if (!D.bWalking) { D.bWalking = true; Loop(TEXT("walkF"), 0.9f); }
			D.WAng = FMath::Fmod(D.WAng + GScDir * FMath::RadiansToDegrees(480.f / GScR) * Dt + 360.f, 360.f); // ~4.8 m/s: twice the stride of the rim walker
			D.Pos = GScC + FRotator(0.f, D.WAng, 0.f).Vector() * GScR; D.Pos.Z = GScZ; D.UpPos = D.Pos;
			D.Yaw = D.WAng + GScDir * 90.f; // along the circle
			A->SetActorLocationAndRotation(D.Pos, FRotator(0.f, D.Yaw + D.MeshOff, 0.f));
			A->SetActorHiddenInGame(false);
			static double GScLogT = 0.0; if (FPlatformTime::Seconds() - GScLogT > 5.0) { GScLogT = FPlatformTime::Seconds(); UE_LOG(LogZoogi, Log, TEXT("GOLEM scenery at (%.0f, %.0f, %.0f) yaw %.0f, hidden %d, anim %s"), D.Pos.X, D.Pos.Y, D.Pos.Z, D.WAng, A->IsHidden() ? 1 : 0, *D.Cur); }
			if ((GScStep += Dt) > 1.1)
			{	// a heavy step in the lava now and then (a splash at its feet, far away: no shake)
				GScStep = 0.0;
				if (UWorld* W = A->GetWorld()) AZoogiFX::Niagara(W, TEXT("NS_Burst_Red"), D.Pos + FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator, 1.2f);
			}
		}
	}
	bool SpawnScenery(AZoogiGameMode* G)
	{
		if (!G || !G->Arena || !Spawn(G)) return false;
		AActor* A = D.A.Get(); if (!A) return false;
		static float K = [](){ float v = 2.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiTitanScale="), v); return v; }();
		A->SetActorScale3D(A->GetActorScale3D() * K); D.H *= K;
		const float Rk = G->Arena->GetKnockoffRadius();
		float Ring = -1.f, Dz = -1.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiTitanRing="), Ring); FParse::Value(FCommandLine::Get(), TEXT("ZoogiTitanZ="), Dz);
		GScC = G->Arena->GetActorLocation();
		float Floor = GScC.Z; for (AZoogiBall* B : G->Balls) if (B) { Floor = B->BallLocation().Z - ZoogiConst::ZoogiRadius; break; }
		GScR = Rk + (Ring >= 0.f ? Ring : D.H * 0.6f);
		GScZ = Floor - (Dz >= 0.f ? Dz : D.H * 0.06f);
		GScDir = FMath::RandBool() ? 1.f : -1.f;
		D.WAng = FMath::FRandRange(0.f, 360.f);
		if (APlayerController* Pc = G->GetWorld()->GetFirstPlayerController()) if (Pc->PlayerCameraManager) D.WAng = Pc->PlayerCameraManager->GetCameraRotation().Yaw - 30.f * GScDir; // starts in view, walks across it
		GScenery = true; D.bWalking = false;
		SceneryTick(0.f);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt) -> bool { if (!GScenery || !D.A.IsValid()) return false; SceneryTick(Dt); return true; }));
		UE_LOG(LogZoogi, Log, TEXT("GOLEM scenery: %.0f m tall, walking the lava %.0f cm from the centre (rim %.0f, court floor z %.0f, feet z %.0f), %s"), D.H / 100.f, GScR, Rk, Floor, GScZ, GScDir > 0.f ? TEXT("anticlockwise") : TEXT("clockwise"));
		return true;
	}
	// b433 (Evan Dec 3 21:49, with his lava-face titan art and a shot of it on the rim: "On volcano arena make this like this and the weak
	// point point to it and clip are in this instead of previous boss monster"): the LAVA TITAN - the story's lava golem face (dark stone,
	// glowing lava cracks, fists on the rim) - rises out of the lava past the rim of the Volcanic arena, watching the match.
	// Raid / boss stop: the Stone Golem still runs the boss logic but is hidden (veiled); the face sits right behind the raid's weak point
	// (it follows it round the rim), the boss cameras frame the face, and a hit on the weak point jolts it. -ZoogiTitanScenery = the old
	// walking background titan instead, -ZoogiLavaFaceH=<cm> its height, -ZoogiLavaFaceDist=<x court radius> how far out.
	namespace
	{
		TWeakObjectPtr<AStaticMeshActor> GFace; TWeakObjectPtr<UPointLightComponent> GFaceL; TWeakObjectPtr<AZoogiGameMode> GFaceG;
		float GFH = 1700.f, GFSc = 1.f, GFAng = 0.f, GFCur = 0.f, GFYaw = 0.f, GFJolt = 0.f, GFDist = 1.3f; FVector GFCtr = FVector::ZeroVector; float GFZ = 0.f, GFCZ = 0.f; bool GFFollow = false, GFPlaced = false;
		float AwayFromLandmark(float Ang) { float La = 0.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiScreenAng="), La); return FMath::Abs(FMath::FindDeltaAngleDegrees(Ang, La)) < 70.f ? La + (FMath::FindDeltaAngleDegrees(La, Ang) >= 0.f ? 75.f : -75.f) : Ang; }
		void FaceTick(float Dt)
		{
			AStaticMeshActor* A = GFace.Get(); AZoogiGameMode* G = GFaceG.Get(); if (!A || !G || !G->Arena) return;
			Dt = FMath::Min(Dt, 0.1f);
			if (!GFPlaced && !GFFollow && G->Balls.Num() > 0 && G->Balls[0])
			{	// across the court from P1's start: straight ahead when you aim at the middle (as in Evan's shot)
				GFPlaced = true; const FVector Sp = ((AZoogiBall*)G->Balls[0])->SpawnLocation - GFCtr;
				if (Sp.Size2D() > 50.f) { GFAng = AwayFromLandmark(FMath::RadiansToDegrees(FMath::Atan2(-Sp.Y, -Sp.X))); GFCur = GFAng; GFYaw = GFAng + 180.f; UE_LOG(LogZoogi, Log, TEXT("LAVA TITAN: placed across from P1 at yaw %.0f"), GFAng); }
			}
			float Want = GFAng;
			if (GFFollow)
			{	// right behind the weak point (else where the hidden golem stands)
				if (AActor* H = ZoogiRaid::HandActor())
				{
					const FVector Hd = H->GetActorLocation() - GFCtr; if (Hd.Size2D() > 10.f) { Want = FMath::RadiansToDegrees(FMath::Atan2(Hd.Y, Hd.X)); if (!GFPlaced) { GFPlaced = true; GFCur = Want; GFYaw = Want + 180.f; } }
					if (!MinionActive()) SpawnMinion(G, FaceHomeFor(H->GetActorLocation())); // b433: its minion boulder takes the field
				}
				else if (Active()) Want = D.WAng;
			}
			GFCur += FMath::Clamp(FMath::FindDeltaAngleDegrees(GFCur, Want), -40.f * Dt, 40.f * Dt);
			const FVector Dr = FRotator(0.f, GFCur, 0.f).Vector();
			GFJolt = FMath::Max(0.f, GFJolt - Dt * 2.5f);
			const float Rk = G->Arena->GetKnockoffRadius();
			FVector P = GFCtr + Dr * (Rk * GFDist + 120.f * GFJolt); P.Z = GFZ + FMath::Sin(GFJolt * 30.f) * 25.f * GFJolt;
			// faces the court, turning (a little) toward whoever is rolling
			float Yw = (-Dr).Rotation().Yaw;
			AZoogiBall* Lk = G->Balls.IsValidIndex(G->ActivePlayer) ? (AZoogiBall*)G->Balls[G->ActivePlayer] : nullptr;
			(void)Lk; // b433 (Evan 22:18): the titan does not move - it stares at the court
			GFYaw = GFYaw + FMath::Clamp(FRotator::NormalizeAxis(Yw - GFYaw), -45.f * Dt, 45.f * Dt);
			A->SetActorLocationAndRotation(P, FRotator(0.f, GFYaw + 270.f, 0.f)); // the face looks down the mesh's +Y (as in the story stop)
			if (UPointLightComponent* L = GFaceL.Get()) L->SetIntensity(5000.f + 30000.f * GFJolt);
		}
	}
	bool SpawnFace(AZoogiGameMode* G, bool bFollow)
	{
		if (!G || !G->Arena || !G->GetWorld()) return false;
		if (AActor* Old = GFace.Get()) Old->Destroy();
		UStaticMesh* Lv = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Story/GateGolem/lava_creature/StaticMeshes/SM_LavaGolem.SM_LavaGolem"));
		if (!Lv) { UE_LOG(LogZoogi, Warning, TEXT("LAVA TITAN: no SM_LavaGolem")); return false; }
		UWorld* W = G->GetWorld();
		const float Rk = G->Arena->GetKnockoffRadius();
		static float Hw = -1.f, Dw = -1.f; if (Hw < 0.f) { Hw = 0.f; Dw = 0.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiLavaFaceH="), Hw); FParse::Value(FCommandLine::Get(), TEXT("ZoogiLavaFaceDist="), Dw); }
		GFH = Hw > 0.f ? Hw : FMath::Clamp(Rk * 0.85f, 900.f, 2400.f); GFDist = Dw > 0.f ? Dw : 1.28f;
		const FBox Bx = Lv->GetBoundingBox(); GFSc = GFH / FMath::Max(1.f, (float)Bx.GetSize().Z);
		GFCtr = G->Arena->GetActorLocation();
		float Floor = GFCtr.Z; for (AZoogiBall* B : G->Balls) if (B) { Floor = B->BallLocation().Z - ZoogiConst::ZoogiRadius; break; }
		GFZ = Floor - (float)Bx.Min.Z * GFSc - GFH * 0.12f; // sunk a little into the lava past the edge, fists on the rim
		GFCZ = GFZ + (float)Bx.GetCenter().Z * GFSc;
		GFAng = 0.f;
		if (APlayerController* Pc = W->GetFirstPlayerController()) if (Pc->PlayerCameraManager) GFAng = Pc->PlayerCameraManager->GetCameraRotation().Yaw; // across the court from the camera
		GFAng = AwayFromLandmark(GFAng); // never on the landmark (the Volcanic lava dam sits at -ZoogiScreenAng, 0 by default)
		GFPlaced = false; GFFollow = bFollow; GFCur = GFAng; GFYaw = GFAng + 180.f; GFJolt = 0.f; GFaceG = G;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, GFCtr, FVector(GFSc)), Sp);
		if (!A) return false;
		UStaticMeshComponent* M = A->GetStaticMeshComponent();
		M->SetMobility(EComponentMobility::Movable); M->SetStaticMesh(Lv); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->SetBoundsScale(2.f);
		for (int32 mi = 0; mi < M->GetNumMaterials(); ++mi) if (UMaterialInterface* Bm = M->GetMaterial(mi))
		{	// as the story stop: matte stone, the lava cracks glowing
			UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Bm, M);
			Md->SetScalarParameterValue(TEXT("MetallicFactor"), 0.f); Md->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.85f);
			Md->SetVectorParameterValue(TEXT("EmissiveFactor"), FLinearColor(0.05f, 0.02f, 0.008f, 1.f));
			M->SetMaterial(mi, Md);
		}
		UPointLightComponent* Gl = NewObject<UPointLightComponent>(A, TEXT("LavaFaceGlow"));
		Gl->SetupAttachment(M); Gl->RegisterComponent();
		Gl->SetRelativeLocation(FVector(0.f, (float)Bx.Max.Y * 1.6f, (float)Bx.GetCenter().Z)); // in front of the face (+Y)
		Gl->SetIntensity(5000.f); Gl->SetAttenuationRadius(GFH * 1.6f); Gl->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f)); Gl->SetCastShadows(false);
		A->Tags.Add(TEXT("LavaTitan"));
		GFace = A; GFaceL = Gl;
		FaceTick(0.f);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt) -> bool { if (!GFace.IsValid()) return false; FaceTick(Dt); return true; }));
		if (bFollow) GVeil = true; // the Stone Golem keeps the boss logic, out of sight
		UE_LOG(LogZoogi, Log, TEXT("LAVA TITAN: the lava face rises past the rim at yaw %.0f, %.0f m tall, %.0f cm out (court r%.0f)%s"), GFAng, GFH / 100.f, Rk * GFDist, Rk, bFollow ? TEXT(" - the boss: it follows the weak point") : TEXT(""));
		return true;
	}
	bool FaceActive() { return GFace.IsValid(); }
	// b433 (Evan Dec 3 22:18: "The volcano titan should not move only his minion boulder on the field plays for him"): the lava titan
	// stays put; in the raid its MINION BOULDER - the stone-face rock from the Wood Shield stop, painted in the titan's lava - sits on the
	// court in front of it and takes the boss's turns: it rolls straight through the Zoogi it picked, knocking everything in its path, then
	// rolls back to its spot. It is solid (your shots bounce off it). -ZoogiMinionSpeed=<cm/s>
	namespace
	{
		TWeakObjectPtr<AActor> GMin; TWeakObjectPtr<UStaticMeshComponent> GMinFace; FVector GMinHome = FVector::ZeroVector, GMinFrom = FVector::ZeroVector, GMinTo = FVector::ZeroVector;
		float GMinR = 120.f, GMinT = 0.f, GMinLen = 1.f; int32 GMinStage = 0; // 0 home, 1 the charge, 2 back home
		TSet<TWeakObjectPtr<AZoogiBall>> GMinHit;
		TWeakObjectPtr<ACameraActor> GMinCam; TWeakObjectPtr<AActor> GMinOldView; // the charge cam: low behind the boulder
		void MinCamEnd(UWorld* W, float Blend) { if (ACameraActor* C = GMinCam.Get()) { if (APlayerController* Pc = W ? W->GetFirstPlayerController() : nullptr) if (AActor* Ov = GMinOldView.Get()) if (Pc->GetViewTarget() == C) Pc->SetViewTargetWithBlend(Ov, Blend); C->SetLifeSpan(Blend + 0.2f); } GMinCam = nullptr; }
		void MinTick(float Dt)
		{
			AActor* A = GMin.Get(); AZoogiGameMode* G = GFaceG.Get(); if (!A || !G) return;
			Dt = FMath::Min(Dt, 0.1f);
			const FVector Old = A->GetActorLocation(); FVector P = Old;
			if (GMinStage == 1 || GMinStage == 2)
			{
				GMinT += Dt; const float k = FMath::Clamp(GMinT / GMinLen, 0.f, 1.f);
				P = FMath::Lerp(GMinFrom, GMinTo, GMinStage == 1 ? k : k * k * (3.f - 2.f * k));
				if (GMinStage == 1)
				{	// everything in the path is thrown aside
					const FVector Dv = (GMinTo - GMinFrom).GetSafeNormal2D();
					for (AZoogiBall* B : G->Balls) if (B && !B->bOut && !GMinHit.Contains(B))
					{
						const FVector Bp = B->BallLocation();
						if (FVector::Dist2D(Bp, P) > GMinR + ZoogiConst::ZoogiRadius + 10.f) continue;
						GMinHit.Add(B);
						FVector Aw = (Bp - P).GetSafeNormal2D(); if (Aw.IsNearlyZero()) Aw = FVector::CrossProduct(FVector::UpVector, Dv);
						B->SetPlanarVelocity((Dv * 0.75f + Aw * 0.65f).GetSafeNormal() * 1700.f, 120.f);
						AZoogiFX::Spawn(A->GetWorld(), (Bp + P) * 0.5f, FLinearColor(1.f, 0.5f, 0.12f), 240.f, 0.35f, true, 9.f);
						AZoogiFX::Stylized(A->GetWorld(), TEXT("Mid_Explosion"), (Bp + P) * 0.5f, 0.45f);
						ZoogiUtil::PlaySfx(G, TEXT("HitCrush"), 1.f, 0.7f); ZoogiHaptics::Kick(0.5f, A->GetWorld(), TEXT("minion_hit"));
						G->PublicPopup(TEXT("BOULDER SMASH!"), Bp + FVector(0, 0, 200.f), FLinearColor(1.f, 0.45f, 0.1f));
						UE_LOG(LogZoogi, Log, TEXT("MINION BOULDER hits P%d %s"), B->PlayerIndex + 1, *B->Def.Name);
					}
					static double Tr = 0.0; if (FPlatformTime::Seconds() - Tr > 0.06) { Tr = FPlatformTime::Seconds(); AZoogiFX::Spawn(A->GetWorld(), P - FVector(0, 0, GMinR * 0.8f), FLinearColor(1.f, 0.4f, 0.08f), GMinR * 0.9f, 0.4f, true, 6.f); }
				}
				if (k >= 1.f) { if (GMinStage == 1) { GMinStage = 2; GMinT = 0.f; GMinFrom = P; GMinTo = GMinHome; GMinLen = FMath::Max(0.8f, FVector::Dist(P, GMinHome) / 900.f); } else GMinStage = 0; }
			}
			const FVector Mv = P - Old;
			FQuat Q = A->GetActorQuat();
			if (Mv.Size2D() > 0.5f) { const FVector Ax = FVector::CrossProduct(FVector::UpVector, Mv.GetSafeNormal2D()); Q = FQuat(Ax, Mv.Size2D() / GMinR) * Q; }
			A->SetActorLocationAndRotation(P, Q);
			if (ACameraActor* C = GMinCam.Get())
			{	// behind and above the boulder, the face of the titan beyond it at the start
				const FVector Dv = (GMinStage == 1 ? (GMinTo - GMinFrom) : (GMinFrom - GMinTo)).GetSafeNormal2D();
				const FVector E = P - Dv * (GMinR * 5.5f) + FVector(0.f, 0.f, GMinR * 2.6f), L = P + Dv * (GMinR * 3.f);
				C->SetActorLocationAndRotation(FMath::VInterpTo(C->GetActorLocation(), E, Dt, 8.f), (L - C->GetActorLocation()).Rotation());
				if (GMinStage == 2 && GMinT > 0.5f) MinCamEnd(A->GetWorld(), 0.5f);
				if (GMinStage == 0) MinCamEnd(A->GetWorld(), 0.3f);
			}
			if (UStaticMeshComponent* F = GMinFace.Get())
			{	// the stone face looks where it rolls (at home: at the court)
				const FVector Lk = GMinStage == 0 ? (GFCtr - P) : Mv; const float Yw = Lk.IsNearlyZero() ? 0.f : Lk.Rotation().Yaw;
				F->SetWorldRotation(FRotator(0.f, Yw + 270.f, 0.f));
			}
		}
	}
	void SpawnMinion(AZoogiGameMode* G, const FVector& Home)
	{
		if (AActor* Old = GMin.Get()) Old->Destroy();
		UWorld* W = G ? G->GetWorld() : nullptr; if (!W) return;
		UStaticMesh* Rock = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Story/MagmaRock/stone_face_magma/StaticMeshes/SM_MagmaRock.SM_MagmaRock"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		const bool bPainted = Rock != nullptr;
		if (!Rock) Rock = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Story/Boulder/stone_face/StaticMeshes/SM_StoneFace.SM_StoneFace"));
		if (!Rock) { UE_LOG(LogZoogi, Warning, TEXT("MINION BOULDER: no rock mesh")); return; }
		GMinR = ZoogiConst::ZoogiRadius * 2.4f;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Home), Sp); if (!A) return;
		USphereComponent* Col = NewObject<USphereComponent>(A, TEXT("MinionBody"));
		Col->SetSphereRadius(GMinR); Col->SetMobility(EComponentMobility::Movable); Col->SetCollisionProfileName(TEXT("BlockAll")); A->SetRootComponent(Col); Col->RegisterComponent();
		A->SetActorLocation(Home);
		UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(A, TEXT("MinionFace"));
		F->SetStaticMesh(Rock); F->SetCollisionEnabled(ECollisionEnabled::NoCollision); F->SetMobility(EComponentMobility::Movable);
		F->SetupAttachment(Col); F->RegisterComponent();
		const FBox Bb = Rock->GetBoundingBox(); const float Sz = FMath::Max(1.f, (float)Bb.GetSize().GetMax()), Sc = 2.f * GMinR / Sz;
		F->SetRelativeScale3D(FVector(Sc)); F->SetRelativeLocation(-Bb.GetCenter() * Sc); F->SetUsingAbsoluteRotation(true);
		for (int32 mi = 0; mi < F->GetNumMaterials(); ++mi) if (UMaterialInterface* Bm = F->GetMaterial(mi))
		{	// the titan's paint: dark basalt, the lava cracks glowing (the painted copy has them in its texture; the plain one gets a lava tint)
			UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Bm, F);
			Md->SetScalarParameterValue(TEXT("MetallicFactor"), 0.f); Md->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.85f);
			if (!bPainted) { Md->SetVectorParameterValue(TEXT("BaseColorFactor"), FLinearColor(0.45f, 0.32f, 0.28f, 1.f)); Md->SetVectorParameterValue(TEXT("EmissiveFactor"), FLinearColor(0.25f, 0.07f, 0.01f, 1.f)); }
			F->SetMaterial(mi, Md);
		}
		UPointLightComponent* Gl = NewObject<UPointLightComponent>(A, TEXT("MinionGlow"));
		Gl->SetupAttachment(Col); Gl->RegisterComponent(); Gl->SetRelativeLocation(FVector(0.f, 0.f, GMinR * 1.2f));
		Gl->SetIntensity(3000.f); Gl->SetAttenuationRadius(GMinR * 5.f); Gl->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f)); Gl->SetCastShadows(false);
		A->Tags.Add(TEXT("LavaTitan"));
		GMin = A; GMinFace = F; GMinHome = Home; GMinStage = 0;
		MinTick(0.f);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt) -> bool { if (!GMin.IsValid()) return false; MinTick(Dt); return true; }));
		UE_LOG(LogZoogi, Log, TEXT("MINION BOULDER: on the court in front of the lava titan (%s, %.0f cm across)"), bPainted ? TEXT("lava-painted stone face") : TEXT("stone face, lava tint"), GMinR * 2.f);
	}
	bool MinionActive() { return GMin.IsValid(); }
	bool MinionBusy() { return GMin.IsValid() && GMinStage != 0; }
	void MinionCharge(const FVector& Target)
	{	// the boss's turn: straight through the target, stopping short of the far rim
		AActor* A = GMin.Get(); AZoogiGameMode* G = GFaceG.Get(); if (!A || !G || !G->Arena) return;
		static float Spd = [](){ float v = 1500.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiMinionSpeed="), v); return v; }();
		const FVector P0 = A->GetActorLocation(); FVector Dv = Target - P0; Dv.Z = 0.f; if (Dv.IsNearlyZero()) Dv = GFCtr - P0; Dv = Dv.GetSafeNormal2D();
		const float Rk = G->Arena->GetKnockoffRadius();
		float Len = FVector::Dist2D(P0, Target) + 600.f;
		for (int32 i = 0; i < 40; ++i) { const FVector E = P0 + Dv * Len; if (FVector::Dist2D(E, GFCtr) < Rk - GMinR - 60.f) break; Len -= 60.f; } // stays on the court
		GMinFrom = P0; GMinTo = FVector(P0.X, P0.Y, P0.Z) + Dv * FMath::Max(300.f, Len); GMinT = 0.f; GMinLen = FMath::Max(0.6f, Len / Spd); GMinStage = 1; GMinHit.Reset();
		ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 0.55f); ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.9f, 0.8f);
		GFJolt = FMath::Max(GFJolt, 0.35f); // the titan roars it on (its glow flares)
		ZoogiFilm::Begin(TEXT("minion_boulder"), GMinLen + 1.5f);
		if (!FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoMinionCam"))) if (UWorld* W = A->GetWorld())
		{
			MinCamEnd(W, 0.f);
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector E = P0 - Dv * (GMinR * 5.5f) + FVector(0.f, 0.f, GMinR * 2.6f);
			if (ACameraActor* C = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform((P0 - E).Rotation(), E), Sp))
			{
				C->GetCameraComponent()->SetFieldOfView(72.f); C->GetCameraComponent()->bConstrainAspectRatio = false; GMinCam = C;
				if (APlayerController* Pc = W->GetFirstPlayerController()) { GMinOldView = Pc->GetViewTarget(); Pc->SetViewTargetWithBlend(C, 0.25f); }
			}
		}
		UE_LOG(LogZoogi, Log, TEXT("MINION BOULDER charges %.0f cm (%.1f s)"), Len, GMinLen);
	}
	FVector FaceHomeFor(const FVector& Hp) { GMinR = ZoogiConst::ZoogiRadius * 2.4f; const FVector In = (GFCtr - Hp).GetSafeNormal2D(), Sd = FVector::CrossProduct(FVector::UpVector, In); return Hp + In * 650.f + Sd * 520.f + FVector(0.f, 0.f, GMinR - ZoogiConst::ZoogiRadius); } // beside the weak point, never in front of it
	void FaceHit() { GFJolt = 1.f; }
	FVector FaceLook() { return FVector(GFace.IsValid() ? GFace->GetActorLocation().X : GFCtr.X, GFace.IsValid() ? GFace->GetActorLocation().Y : GFCtr.Y, GFCZ + GFH * 0.1f); }
	FVector HeadLoc()
	{
		if (GVeil && GFace.IsValid()) return FaceLook(); // b433: the lava face is the boss's face
		USkeletalMeshComponent* Mc = D.Mc.Get(); if (!Mc) return FVector::ZeroVector;
		return Mc->GetBoneIndex(FName(TEXT("head"))) != INDEX_NONE ? Mc->GetBoneLocation(FName(TEXT("head"))) : D.Pos + FVector(0.f, 0.f, D.H * 0.85f);
	}
	bool CamSpot(FVector& OutPos, FVector& OutLook)
	{	// in front of it, far enough back for the whole body, looking at its chest
		if (GVeil && GFace.IsValid())
		{	// b433: the lava face, straight on
			const FVector Lk = FaceLook(), Fw = FRotator(0.f, GFYaw, 0.f).Vector();
			OutLook = Lk; OutPos = Lk + Fw * (GFH * 1.5f) + FVector(0.f, 0.f, -GFH * 0.1f); return true;
		}
		if (!Active()) return false;
		OutLook = D.UpPos + FVector(0.f, 0.f, D.H * 0.5f); // b177h: framed where it stands, never where it is mid-rise (was under the ground = black)
		OutPos = D.UpPos + Dir(D.Yaw) * (D.H * 2.6f) + FVector(0.f, 0.f, D.H * 0.45f); // b177l: the whole body in frame
		return true;
	}
	void ClearFace() { if (AActor* A = GFace.Get()) A->Destroy(); GFace = nullptr; if (AActor* M = GMin.Get()) M->Destroy(); GMin = nullptr; }
}
