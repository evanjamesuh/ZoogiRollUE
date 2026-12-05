#include "ZoogiDrill.h"
#include "ZoogiActionFun.h" // b401 raid callouts
#include "ZoogiExpressionComponent.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiArena.h"
#include "ZoogiSkills.h"
#include "ZoogiTypes.h"
#include "ZoogiRoll.h"
#include "ZoogiFX.h"
#include "ZoogiCardSubsystem.h"
#include "ZoogiRedirect.h"
#include "ZoogiSignature.h" // b379
#include "ZoogiPlayerController.h"
#include "ZoogiEpisodeCameraDirector.h"
#include "ZoogiFeel.h"
#include "ZoogiGrenadeItem.h" // b385
#include "UObject/Package.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMeshActor.h"
#include "TimerManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiDrill
{
	float BoulderK();
	namespace
	{
		struct FState
		{
			FName Kind = NAME_None;
			bool bSetup = false;
			int32 Blocks = 0, Need = 3, Result = 0;
			int32 HitTurn = -1;          // the boulder turn whose contact was already counted
			int32 ShieldTurn = -1;       // test: the human turn the auto shield went up on
			bool bFinishQueued = false;
			int32 Cuts = 0, Reacts = 0, FreeTurn = -1, Blasts = 0, AutoTurn = -1;
			TArray<TWeakObjectPtr<AZoogiOrb>> Counted;
			TWeakObjectPtr<AZoogiBall> Boulder, Me;
			int32 LaunchTurn = -1;       // b379: the boulder turn it already rolled on
			TWeakObjectPtr<UStaticMeshComponent> Face; float FaceYaw = 0.f;
			TWeakObjectPtr<AActor> Guard; bool bGuardPlaced = false; float GuardEyeUp = 0.f; float GuardYaw0 = 0.f; float GuardYawNow = 0.f; float GuardH = 0.f; FVector GuardEye = FVector::ZeroVector; FVector GuardFwd = FVector(1, 0, 0); // b382 the lava guardian on the edge
			bool bGolemIntro = false; int32 Pushes = 0; bool bGolemMoving = false; FVector GolemRest = FVector::ZeroVector; int32 SkipTurn = -1; // b380 gate golem
			struct FRuin { TWeakObjectPtr<AActor> A; int32 Group = 0; double HitAt = 0.0; };
			TArray<FRuin> Ruins; TArray<bool> GroupHit;
			TArray<TWeakObjectPtr<AZoogiBall>> Posts, Cut;
			// b401 (Evan: "add another round ... a raid match ... the boss is stagnant on the edge but the ball form acts as a player")
			int32 Raid = 0;              // 0 posts, 1 posts done (raid about to start), 2 the Court Titan raid round
			TWeakObjectPtr<AZoogiBall> Core; int32 CoreHits = 0, CoreNeed = 3, CoreHitTurn = -1, CoreDuelTurn = -1;
			double RaidAt = 0.0, FlinchAt = 0.0, FallAt = 0.0; float TitanYawOff = 270.f;
			// b385 frost mites (Evan: "frost mites gather around orbs to the point they can't be touched and you must use a grenade to disperse them")
			struct FMite { TWeakObjectPtr<AActor> A; TWeakObjectPtr<AZoogiOrb> On; int32 Slot = 0, Mode = 3; FVector Pos = FVector::ZeroVector, From = FVector::ZeroVector, Vel = FVector::ZeroVector; double T0 = 0.0; float Ph = 0.f; float Age = 0.f; int32 Bounces = 0; };
			TArray<FMite> Mites; int32 MiteTurn = -1, LockPopTurn = -1, LumiTurn = -1, Knocked = 0;
			TArray<TWeakObjectPtr<AZoogiOrb>> LockedOrbs;
			int32 MCam = 0; FVector MCamAt = FVector::ZeroVector; FVector MCamSide = FVector(0, 1, 0); bool bMiteIntro = false; // b386 mite camera: 1 intro swarm, 2 grenade blast
		};
		FState S;
		float FaceOff() { static float v = [](){ float f = 270.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiFaceYaw="), f); return f; }(); return v; }
		FVector FaceDir() { return FRotator(0.f, S.FaceYaw, 0.f).Vector(); } // where the stone face looks (world)
		// b379 (Evan: "more buildings and things to fall over so the boulder can crash into and destroy, like Bad Company"):
		// little block buildings around the court - towers, walls, pillars - real physics pieces the boulder smashes through
		float FloorZ() { return (S.Me.IsValid() ? S.Me->BallLocation().Z : 0.f) - ZoogiConst::ZoogiRadius; }
		void SpawnBuilding(AZoogiGameMode* G, const FVector& Bf, const FVector& Dir, int32 Kind)
		{
			UWorld* W = G->GetWorld(); if (!W) return;
			UStaticMesh* Cube = ZoogiUtil::BasicShape(TEXT("Cube")); UStaticMesh* Cyl = ZoogiUtil::BasicShape(TEXT("Cylinder"));
			static const FLinearColor Cols[] = { ZoogiUtil::Hex(TEXT("#8C8A93")), ZoogiUtil::Hex(TEXT("#6E5A8C")), ZoogiUtil::Hex(TEXT("#B07A4A")), ZoogiUtil::Hex(TEXT("#5C6F86")) };
			const int32 Grp = S.GroupHit.Num();
			const FLinearColor Col = Cols[Grp % 4], Col2 = Cols[(Grp + 1) % 4];
			auto Block = [&](UStaticMesh* M, const FVector& P, const FVector& Sc, const FRotator& R, const FLinearColor& Cl, float Kg)
			{
				FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(R, P, Sc), Sp);
				if (!A) return;
				UStaticMeshComponent* Mc = A->GetStaticMeshComponent();
				Mc->SetMobility(EComponentMobility::Movable); Mc->SetStaticMesh(M);
				Mc->SetMaterial(0, ZoogiUtil::SurfaceMID(A, Cl, 0.85f));
				Mc->SetCollisionProfileName(TEXT("PhysicsActor")); Mc->SetSimulatePhysics(true); Mc->SetMassOverrideInKg(NAME_None, Kg, true);
				Mc->SetLinearDamping(0.4f); Mc->SetAngularDamping(0.6f);
				Mc->PutRigidBodyToSleep();
				S.Ruins.Add({ A, Grp });
			};
			const FRotator Face(0.f, Dir.Rotation().Yaw + 90.f, 0.f);
			const FVector Rt = Face.Vector(), Up(0, 0, 1);
			const float U = 60.f; // one block = 60 cm (cube mesh is 100 cm)
			switch (Kind % 3)
			{
			case 0: // a little tower: 2 x 2, 4 high
				for (int32 z = 0; z < 4; ++z) for (int32 x = 0; x < 2; ++x) for (int32 y = 0; y < 2; ++y)
					Block(Cube, Bf + Rt * (x - 0.5f) * U + Dir * (y - 0.5f) * U + Up * (z * U + U * 0.5f + 1.f), FVector(U / 100.f * 0.98f), Face, z == 3 ? Col2 : Col, 18.f);
				break;
			case 1: // a wall: 5 wide, 3 high, brick-offset
				for (int32 z = 0; z < 3; ++z) for (int32 x = 0; x < 5; ++x)
					Block(Cube, Bf + Rt * ((x - 2.f) + (z % 2 ? 0.5f : 0.f)) * U * 1.2f + Up * (z * U * 0.6f + U * 0.3f + 1.f), FVector(U * 1.18f / 100.f, U * 0.5f / 100.f, U * 0.6f / 100.f), Face, Col, 14.f);
				break;
			default: // three stone pillars with a lintel
				for (int32 x = -1; x <= 1; ++x) Block(Cyl, Bf + Rt * x * U * 1.6f + Up * (U * 1.5f + 1.f), FVector(0.45f, 0.45f, 3.f * U / 100.f), Face, Col, 30.f);
				Block(Cube, Bf + Up * (U * 3.f + U * 0.25f + 2.f), FVector(U * 4.2f / 100.f, U * 0.6f / 100.f, U * 0.5f / 100.f), Face, Col2, 25.f);
				break;
			}
			S.GroupHit.Add(false);
		}
		// b379 (Evan: "more buildings and things to fall over so the boulder can crash into and destroy, like Bad Company"):
		// block buildings round the court + a fresh one dropped in the boulder's path on every attack
		void SpawnRuins(AZoogiGameMode* G)
		{
			static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoRuins"));
			if (bOff || !G || !G->Arena || !G->GetWorld()) return;
			const FVector C = G->Arena->GetActorLocation();
			const float Rk = G->Arena->GetKnockoffRadius();
			const FVector Me = S.Me.IsValid() ? S.Me->BallLocation() : C, Bo = S.Boulder.IsValid() ? S.Boulder->BallLocation() : C;
			for (int32 k = 0; k < 7; ++k)
			{
				const FVector Dir = FRotator(0.f, (360.f / 7.f) * k + 17.f, 0.f).Vector();
				const FVector Base = C + Dir * Rk * (k % 2 ? 0.62f : 0.45f);
				const FVector Bf(Base.X, Base.Y, FloorZ());
				if (FVector::Dist2D(Bf, Me) < 420.f || FVector::Dist2D(Bf, Bo) < 520.f) continue; // never on top of you or the boulder
				SpawnBuilding(G, Bf, Dir, k);
			}
			UE_LOG(LogZoogi, Log, TEXT("DRILL shield: %d ruin pieces in %d buildings round the court"), S.Ruins.Num(), S.GroupHit.Num());
		}
		void BuildingInPath(AZoogiGameMode* G, const FVector& From, const FVector& To)
		{	// every attack crashes through something
			static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoRuins"));
			const float D = FVector::Dist2D(From, To);
			if (bOff || !G || D < 1000.f) return;
			const FVector Dir = (To - From).GetSafeNormal2D();
			const FVector P = From + Dir * D * 0.5f;
			for (const auto& Rn : S.Ruins) if (const AActor* A = Rn.A.Get()) if (FVector::Dist2D(A->GetActorLocation(), P) < 260.f) return; // something already stands there
			SpawnBuilding(G, FVector(P.X, P.Y, FloorZ()), Dir, S.GroupHit.Num() + 1);
			UE_LOG(LogZoogi, Log, TEXT("DRILL shield: a building drops into the boulder's path (%.0f cm out)"), D * 0.5f);
		}
		void ClearRuins() { for (auto& Bk : S.Ruins) if (AActor* A = Bk.A.Get()) A->Destroy(); S.Ruins.Reset(); S.GroupHit.Reset(); }
		void RockBurst(AZoogiGameMode* G, const FVector& P, const FVector& V)
		{	// stone chips fly (little rocks, gone in a few seconds)
			UWorld* W = G ? G->GetWorld() : nullptr; if (!W) return;
			UStaticMesh* Cube = ZoogiUtil::BasicShape(TEXT("Cube"));
			for (int32 k = 0; k < 10; ++k)
			{
				FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				const float Sz = FMath::FRandRange(0.12f, 0.3f);
				AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f), P + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 60.f), FVector(Sz)), Sp);
				if (!A) continue;
				UStaticMeshComponent* Mc = A->GetStaticMeshComponent();
				Mc->SetMobility(EComponentMobility::Movable); Mc->SetStaticMesh(Cube);
				Mc->SetMaterial(0, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(k % 2 ? TEXT("#6F6C75") : TEXT("#8B847A")), 0.9f));
				Mc->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); Mc->SetCollisionResponseToAllChannels(ECR_Ignore); Mc->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
				Mc->SetSimulatePhysics(true); Mc->SetMassOverrideInKg(NAME_None, 3.f, true);
				const FVector Out = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * FMath::FRandRange(300.f, 900.f) + V.GetSafeNormal2D() * 400.f;
				Mc->SetPhysicsLinearVelocity(Out + FVector(0, 0, FMath::FRandRange(500.f, 1100.f)));
				Mc->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-700.f, 700.f)));
				A->SetLifeSpan(FMath::FRandRange(2.5f, 4.f));
			}
		}
		void TickRuins(AZoogiGameMode* G, AZoogiBall* B)
		{
			if (!B) return;
			const FVector Bp = B->BallLocation(); const FVector V = B->GetBallVelocity();
			const float R = ZoogiConst::ZoogiRadius * BoulderK();
			for (int32 i = S.Ruins.Num() - 1; i >= 0; --i)
			{
				AActor* A = S.Ruins[i].A.Get();
				if (!A) { S.Ruins.RemoveAt(i); continue; }
				if (A->GetActorLocation().Z < Bp.Z - 2500.f) { A->Destroy(); S.Ruins.RemoveAt(i); continue; } // fell off the world
				if (S.Ruins[i].HitAt > 0.0 && FPlatformTime::Seconds() - S.Ruins[i].HitAt > 9.0) { A->Destroy(); S.Ruins.RemoveAt(i); continue; } // the rubble clears
				if (V.Size2D() < 300.f) continue;
				const FVector P = A->GetActorLocation();
				if (FVector::Dist2D(P, Bp) > R + 70.f) continue;
				if (S.Ruins[i].HitAt <= 0.0) S.Ruins[i].HitAt = FPlatformTime::Seconds();
				UStaticMeshComponent* Mc = Cast<AStaticMeshActor>(A) ? Cast<AStaticMeshActor>(A)->GetStaticMeshComponent() : nullptr;
				if (!Mc) continue;
				const FVector Out = ((P - Bp).GetSafeNormal2D() * 0.6f + V.GetSafeNormal2D() * 0.8f).GetSafeNormal();
				Mc->WakeAllRigidBodies();
				Mc->SetPhysicsLinearVelocity(Out * FMath::Clamp(V.Size2D() * 0.9f, 500.f, 1900.f) + FVector(0, 0, FMath::FRandRange(250.f, 520.f)));
				Mc->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-300.f, 300.f)));
				const int32 Gi = S.Ruins[i].Group;
				if (S.GroupHit.IsValidIndex(Gi) && !S.GroupHit[Gi])
				{	// the first piece of a building: CRASH
					S.GroupHit[Gi] = true;
					// b379 (Evan: "use the earthbending sfx for the crashes - shakes and rocks fly")
					ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 1.f, 0.9f); ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 0.9f, 1.05f);
					{ TWeakObjectPtr<AZoogiGameMode> WG = G; FTimerHandle Th; G->GetWorldTimerManager().SetTimer(Th, [WG]() { if (AZoogiGameMode* Gm = WG.Get()) ZoogiUtil::PlaySfx(Gm, TEXT("Debris"), 0.8f, 1.f); }, 0.3f, false); }
					AZoogiFX::Spawn(G->GetWorld(), P, FLinearColor(0.75f, 0.68f, 0.6f), 320.f, 0.6f, false, 14.f);
					RockBurst(G, P, V);
					ZoogiFeel::TryCameraShake(0.7f, G->GetWorld());
					G->PublicPopup(TEXT("CRASH!"), P + FVector(0, 0, 220.f), FLinearColor(1.f, 0.75f, 0.3f));
					UE_LOG(LogZoogi, Log, TEXT("DRILL shield: the boulder smashes building %d"), Gi);
				}
			}
		}
		void TickBoulderBody(AZoogiGameMode* G, AZoogiBall* B, AZoogiBall* H)
		{	// solid and heavy: it never takes off (Evan: "it can't fly into space - real physics wouldn't allow that"); the face looks where it goes
			if (!B || !B->Sphere) return;
			const FVector V = B->GetBallVelocity();
			if (V.Z > 0.f && B->Sphere->IsSimulatingPhysics()) B->Sphere->SetPhysicsLinearVelocity(FVector(V.X, V.Y, FMath::Min(V.Z, 0.f)));
			if (G && H && G->ActivePlayer == B->PlayerIndex && G->Phase == EZoogiPhase::Rolling && S.HitTurn != G->TurnCounter && B->Sphere->IsSimulatingPhysics())
			{	// it comes for you: steers back onto you through the rubble and keeps its weight up until it hits (the anime's boulder never misses)
				const FVector Vn = B->GetBallVelocity(); const float Sp = Vn.Size2D();
				const FVector Want = (H->BallLocation() - B->BallLocation()).GetSafeNormal2D();
				if (!Want.IsNearlyZero() && Sp > 60.f)
				{
					const float Dt = FMath::Min(0.05f, B->GetWorld()->GetDeltaSeconds());
					const FVector Nd = FMath::Lerp(Vn.GetSafeNormal2D(), Want, FMath::Clamp(Dt * 4.f, 0.f, 1.f)).GetSafeNormal2D();
					const float NewSp = FMath::Max(Sp, 1100.f);
					B->Sphere->SetPhysicsLinearVelocity(Nd * NewSp + FVector(0, 0, FMath::Min(Vn.Z, 0.f)));
				}
				if (FMath::Fmod((float)FPlatformTime::Seconds(), 0.45f) < 0.02f) ZoogiFeel::TryCameraShake(0.25f, G->GetWorld()); // the ground shakes as it rolls
			}
			const FVector To = V.Size2D() > 120.f ? V.GetSafeNormal2D() : (H ? (H->BallLocation() - B->BallLocation()).GetSafeNormal2D() : FaceDir());
			if (!To.IsNearlyZero())
			{
				const float Want = To.Rotation().Yaw;
				S.FaceYaw = FMath::FixedTurn(S.FaceYaw, Want, 360.f * FMath::Max(0.016f, B->GetWorld() ? B->GetWorld()->GetDeltaSeconds() : 0.016f));
			}
			if (UStaticMeshComponent* F = S.Face.Get())
			{
				const float Bob = V.Size2D() > 120.f ? FMath::Sin((float)FPlatformTime::Seconds() * 9.f) * 4.f : 0.f; // a heavy rocking as it rolls
				F->SetWorldRotation(FRotator(Bob, S.FaceYaw + FaceOff(), 0.f));
			}
		}
		// b379 (Evan: "an epic action camera animation every time the big boulder attacks"): 3 cuts, real-time clock
		//  A 0.0-0.9 s  low in front of the boulder, looking up at the stone face as it starts to roll (slow motion)
		//  B 0.9-1.7 s  a tracking shot beside its path, rolling with it
		//  C 1.7 s-hit  behind Blue, the boulder filling the frame as it comes in; the hit = shake + a beat of slow motion
		struct FCam { TWeakObjectPtr<ACameraActor> Cam; double T0 = 0.0, HitAt = 0.0; bool bOn = false; FVector Dir = FVector::ForwardVector; };
		FCam GCam;
		bool CamOff() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoBoulderCam")); return b; }
		void SetDil(AZoogiGameMode* G, float D) { if (G && G->GetWorld()) UGameplayStatics::SetGlobalTimeDilation(G->GetWorld(), D); }
		void EndBoulderCam(AZoogiGameMode* G, float Blend)
		{
			if (!GCam.bOn) return;
			GCam.bOn = false; SetDil(G, 1.f);
			ACameraActor* C = GCam.Cam.Get();
			APlayerController* Pc = G && G->GetWorld() ? G->GetWorld()->GetFirstPlayerController() : nullptr;
			if (C && Pc && Pc->GetViewTarget() == C)
			{
				AActor* Back = nullptr;
				if (const AZoogiPlayerController* Z = Cast<AZoogiPlayerController>(Pc)) Back = (AActor*)Z->MainCam();
				Pc->SetViewTargetWithBlend(Back ? Back : Pc->GetPawn(), Blend, VTBlend_Cubic);
			}
			if (C) C->SetLifeSpan(Blend + 0.5f);
			GCam.Cam.Reset();
			UE_LOG(LogZoogi, Log, TEXT("DRILL boulder cam: end"));
		}
		void StartBoulderCam(AZoogiGameMode* G, const FVector& Dir)
		{
			if (CamOff() || !G || !G->GetWorld()) return;
			UWorld* W = G->GetWorld(); APlayerController* Pc = W->GetFirstPlayerController();
			if (!Pc) return;
			if (UZoogiEpisodeCameraDirector* CD = UZoogiEpisodeCameraDirector::Get(G)) CD->StopAllShots(true);
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACameraActor* C = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(), Sp);
			if (!C) return;
			if (UCameraComponent* Cc = C->GetCameraComponent()) { Cc->SetFieldOfView(64.f); Cc->SetConstraintAspectRatio(false); }
			GCam.Cam = C; GCam.bOn = true; GCam.T0 = FPlatformTime::Seconds(); GCam.HitAt = 0.0; GCam.Dir = Dir.GetSafeNormal2D();
			Pc->SetViewTargetWithBlend(C, 0.f);
			SetDil(G, 0.35f);
			ZoogiUtil::PlaySfx(G, TEXT("HitCrack"), 0.8f, 0.45f);
			UE_LOG(LogZoogi, Log, TEXT("DRILL boulder cam: start"));
		}
		void TickBoulderCam(AZoogiGameMode* G, AZoogiBall* B, AZoogiBall* H)
		{
			if (!GCam.bOn) return;
			ACameraActor* C = GCam.Cam.Get();
			const double Now = FPlatformTime::Seconds(), T = Now - GCam.T0;
			if (!C || !B || !H || T > 5.0 || G->Phase == EZoogiPhase::GameOver || (GCam.HitAt > 0.0 && Now - GCam.HitAt > 0.75)) { EndBoulderCam(G, 0.45f); return; }
			const float R = ZoogiConst::ZoogiRadius * BoulderK();
			const FVector Bp = B->BallLocation(), Hp = H->BallLocation();
			FVector Fw = (Hp - Bp).GetSafeNormal2D(); if (Fw.IsNearlyZero()) Fw = GCam.Dir;
			const FVector Rt = FVector::CrossProduct(FVector::UpVector, Fw);
			FVector At, Look; float Fov = 64.f, Roll = 0.f;
			if (T < 1.2)
			{	// A (Evan: "the face close-up of the boulder first"): straight into the stone face, a slow push in
				const float a = (float)(T / 1.2);
				const FVector Fd = FaceDir();
				At = Bp + Fd * R * FMath::Lerp(3.6f, 2.7f, a) + FVector(0, 0, R * 0.15f);
				Look = Bp + FVector(0, 0, R * 0.08f); Fov = FMath::Lerp(52.f, 44.f, a); Roll = FMath::Lerp(-4.f, 2.f, a);
				SetDil(G, T < 0.8 ? 0.2f : 0.5f);
			}
			else if (T < 2.0)
			{	// B: tracking beside the path, rolling with it
				SetDil(G, 1.f);
				const float b = (float)((T - 1.2) / 0.8);
				At = Bp + Rt * R * 3.4f - Fw * R * FMath::Lerp(0.6f, -0.4f, b) + FVector(0, 0, R * 0.2f);
				Look = Bp + Fw * R * 1.2f; Fov = 70.f; Roll = FMath::Lerp(4.f, 0.f, b);
			}
			else
			{	// C: behind Blue, the boulder coming straight at the lens
				At = Hp + Rt * R * 3.2f - Fw * R * 1.8f + FVector(0, 0, R * 1.1f); // beside and behind Blue, high enough to see both
				Look = FMath::Lerp(Hp, Bp, 0.55f) + FVector(0, 0, R * 0.3f); Fov = 72.f;
				if (GCam.HitAt <= 0.0 && FVector::Dist2D(Bp, Hp) < R + ZoogiConst::ZoogiRadius + 160.f)
				{
					GCam.HitAt = Now; SetDil(G, 0.25f);
					ZoogiUtil::PlaySfx(G, TEXT("EpicBig"), 1.f, 0.8f); ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 0.9f, 0.9f);
					RockBurst(G, (Bp + Hp) * 0.5f, B->GetBallVelocity());
					ZoogiFeel::TryCameraShake(1.f, G->GetWorld());
					UE_LOG(LogZoogi, Log, TEXT("DRILL boulder cam: impact"));
				}
				if (GCam.HitAt > 0.0 && Now - GCam.HitAt > 0.35) SetDil(G, 1.f);
			}
			{ const FVector Off = At - Bp; if (Off.Size() < R * 1.5f) At = Bp + Off.GetSafeNormal() * R * 1.5f; } // never inside the boulder
			FRotator Rot = (Look - At).Rotation(); Rot.Roll = Roll;
			C->SetActorLocationAndRotation(At, Rot);
			if (UCameraComponent* Cc = C->GetCameraComponent()) Cc->SetFieldOfView(Fov);
		}
		AZoogiBall* Human(AZoogiGameMode* G) { return G && G->Balls.Num() ? G->Balls[0] : nullptr; }

		// b380 (Evan: "the Chapter 4 gate golem should be moved only by Fire Meteors"): the anime's gate golem - "I do not move."
		// A huge stone golem in front of a stone gate. Rolls bounce off it (hundreds of times your weight); FIRE METEORS shove it.
		// Shove it 3 times (or off the edge) = CLEAR. It takes no turns.
		// b382 (Evan: "it should be big and on the edge looking over the match"): the lava creature is a giant guardian
		// standing at the edge of the court behind the gate, watching the match - scenery, no collision, it turns to follow the action.
		void SpawnGuard(AZoogiGameMode* G, AZoogiBall* Gb)
		{
			UWorld* W = G->GetWorld();
			UStaticMesh* Lv = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Story/GateGolem/lava_creature/StaticMeshes/SM_LavaGolem.SM_LavaGolem"));
			if (!W || !Lv) { UE_LOG(LogZoogi, Warning, TEXT("DRILL golem: no lava guardian mesh")); return; }
			const FVector Ctr = G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector;
			const float Rk = G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f;
			FVector Dg2 = (G->Balls[0] ? Gb->BallLocation() - G->Balls[0]->BallLocation() : Gb->BallLocation() - Ctr); Dg2.Z = 0.f; // behind the golem as you aim at it if (Dg2.IsNearlyZero()) Dg2 = FVector(1, 0, 0); Dg2.Normalize();
			static float GdK = [](){ float v = 0.9f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGuardK="), v); return v; }();
			static float GdD = [](){ float v = 1.3f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGuardDist="), v); return v; }();
			const float GH = FMath::Clamp(Rk * GdK, 800.f, 2600.f);
			const FBox Bx = Lv->GetBoundingBox();
			const float Sc = GH / FMath::Max(1.f, (float)Bx.GetSize().Z);
			const float FloorZ = Gb->BallLocation().Z - ZoogiConst::ZoogiRadius * Gb->GetActorScale3D().Z;
			FVector Pos = Ctr + Dg2 * Rk * GdD; Pos.Z = FloorZ - (float)Bx.Min.Z * Sc - GH * 0.12f; // sunk a little into the lava past the edge
			const FVector Fwd = (Ctr - Pos).GetSafeNormal2D();
			const float Yaw0 = Fwd.Rotation().Yaw;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator(0.f, Yaw0 + 270.f, 0.f), Pos, FVector(Sc)), Sp);
			if (!A) return;
			UStaticMeshComponent* M = A->GetStaticMeshComponent();
			M->SetMobility(EComponentMobility::Movable); M->SetStaticMesh(Lv); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
			for (int32 mi = 0; mi < M->GetNumMaterials(); ++mi) if (UMaterialInterface* Bm = M->GetMaterial(mi))
			{
				UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Bm, M);
				Md->SetScalarParameterValue(TEXT("MetallicFactor"), 0.f); Md->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.85f);
				Md->SetVectorParameterValue(TEXT("EmissiveFactor"), FLinearColor(0.05f, 0.02f, 0.008f, 1.f));
				M->SetMaterial(mi, Md);
			}
			UPointLightComponent* Gl = NewObject<UPointLightComponent>(A, TEXT("GuardGlow"));
			Gl->SetupAttachment(M); Gl->RegisterComponent();
			Gl->SetWorldLocation(Pos + FVector(0, 0, (float)Bx.GetCenter().Z * Sc) + Fwd * GH * 0.7f);
			Gl->SetIntensity(5000.f); Gl->SetAttenuationRadius(GH * 1.6f); Gl->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f)); Gl->SetCastShadows(false);
			S.Guard = A; S.GuardYaw0 = Yaw0; S.GuardYawNow = Yaw0; S.GuardH = GH; S.GuardFwd = Fwd;
			S.GuardEyeUp = ((float)Bx.GetCenter().Z + (float)Bx.GetSize().Z * 0.1f) * Sc; S.GuardEye = Pos + FVector(0, 0, S.GuardEyeUp);
			UE_LOG(LogZoogi, Log, TEXT("DRILL golem: lava guardian on the edge, %.0f cm tall, %.0f cm from the centre (court r %.0f)"), GH, Rk * GdD, Rk);
		}
		void TickGuard(AZoogiGameMode* G)
		{	// it watches the match: turns (a little) toward whoever is moving
			AActor* A = S.Guard.Get(); if (!A || !G->GetWorld()) return;
			if (!S.bGuardPlaced && G->Phase == EZoogiPhase::Aiming && G->ActivePlayer == 0 && Human(G))
			{	// b383: when you first aim, it stands on the far edge - straight ahead of you, over the court
				S.bGuardPlaced = true;
				const FVector Ctr = G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector;
				const float Rk = G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f;
				FVector Dir = Ctr - Human(G)->BallLocation(); Dir.Z = 0.f; if (Dir.IsNearlyZero()) Dir = FVector(1, 0, 0); Dir.Normalize();
				static float GdD2 = [](){ float v = 1.3f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGuardDist="), v); return v; }();
				FVector Pos = Ctr + Dir * Rk * GdD2; Pos.Z = A->GetActorLocation().Z;
				const FVector Fwd = (Ctr - Pos).GetSafeNormal2D();
				S.GuardYaw0 = S.GuardYawNow = Fwd.Rotation().Yaw; S.GuardFwd = Fwd; S.GuardEye = Pos + FVector(0, 0, S.GuardEyeUp);
				A->SetActorLocationAndRotation(Pos, FRotator(0.f, S.GuardYaw0 + 270.f, 0.f));
				UE_LOG(LogZoogi, Log, TEXT("DRILL golem: lava guardian moved to the far edge, straight ahead of Blue"));
			}
			AZoogiBall* Lk = (G->Balls.IsValidIndex(G->ActivePlayer) && G->Balls[G->ActivePlayer]) ? (AZoogiBall*)G->Balls[G->ActivePlayer] : Human(G);
			float Want = S.GuardYaw0;
			if (Lk) { const float Ty = (Lk->BallLocation() - A->GetActorLocation()).GetSafeNormal2D().Rotation().Yaw; Want = S.GuardYaw0 + FMath::Clamp(FRotator::NormalizeAxis(Ty - S.GuardYaw0), -35.f, 35.f); }
			S.GuardYawNow = FMath::FInterpTo(S.GuardYawNow, Want, G->GetWorld()->GetDeltaSeconds(), 1.2f);
			A->SetActorRotation(FRotator(0.f, S.GuardYawNow + 270.f, 0.f));
		}
		void SetupGolem(AZoogiGameMode* G)
		{
			AZoogiBall* Gb = G->Balls[1];
			S.Me = G->Balls[0]; S.Boulder = Gb; S.Need = 3; S.bSetup = true;
			static float K = [](){ float v = 2.2f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGolemK="), v); return v; }();
			Gb->SetActorScale3D(FVector(K));
			{	// it stands in the middle of the court (three shoves to clear, not one off the edge)
				FVector P = Gb->GetActorLocation();
				if (G->Arena) { const FVector C = G->Arena->GetActorLocation(); FVector D = P - C; D.Z = 0.f; if (D.IsNearlyZero()) D = FVector(1, 0, 0); P = C + D.GetSafeNormal() * G->Arena->GetKnockoffRadius() * 0.3f; P.Z = Gb->GetActorLocation().Z; }
				Gb->SetActorLocation(P + FVector(0, 0, (K - 1.f) * ZoogiConst::ZoogiRadius), false, nullptr, ETeleportType::TeleportPhysics);
			}
			Gb->Def.Name = TEXT("The Gate"); Gb->Def.Id = FName(TEXT("gate_golem"));
			if (Gb->Sphere) { Gb->Sphere->SetMassScale(NAME_None, 220.f); Gb->Sphere->SetLinearDamping(0.8f); Gb->Sphere->SetAngularDamping(50.f); }
			TInlineComponentArray<UMeshComponent*> Ms(Gb);
			if (UStaticMesh* Slab = ZoogiUtil::BasicShape(TEXT("Cube")))
			{	// b383 (Evan: "take this off the field"): no golem on the court - the thing you shove is the gate itself, a big stone slab
				for (UMeshComponent* M : Ms) if (M) M->SetVisibility(false, false);
				UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(Gb, TEXT("GateSlab"));
				F->SetStaticMesh(Slab); F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				F->SetupAttachment(Gb->Sphere ? (USceneComponent*)Gb->Sphere : Gb->GetRootComponent());
				F->SetUsingAbsoluteRotation(true); F->SetUsingAbsoluteScale(true);
				const float Rg = ZoogiConst::ZoogiRadius * K; // the hidden ball's radius: the slab is as tall as the ball, a bit wider
				F->SetWorldScale3D(FVector(Rg * 1.3f / 100.f, Rg * 2.7f / 100.f, Rg * 2.1f / 100.f));
				F->SetMaterial(0, ZoogiUtil::SurfaceMID(Gb, ZoogiUtil::Hex(TEXT("#6E5E50")), 0.95f));
				F->RegisterComponent(); F->SetRelativeLocation(FVector::ZeroVector);
				S.Face = F;
			}
			const FVector To = (S.Me->BallLocation() - Gb->BallLocation()).GetSafeNormal2D();
			S.FaceYaw = To.Rotation().Yaw;
			S.GolemRest = Gb->BallLocation();
			// the gate behind it: two stone pillars and a lintel (fixed scenery)
			if (UWorld* W = G->GetWorld())
			{
				UStaticMesh* Cube = ZoogiUtil::BasicShape(TEXT("Cube")); UStaticMesh* Cyl = ZoogiUtil::BasicShape(TEXT("Cylinder"));
				const FVector Back = Gb->BallLocation() - To * ZoogiConst::ZoogiRadius * K * 2.2f;
				const FVector Rt = FVector::CrossProduct(FVector::UpVector, To);
				const float Fz = Gb->BallLocation().Z - ZoogiConst::ZoogiRadius * K;
				const FRotator Rot(0.f, To.Rotation().Yaw + 90.f, 0.f);
				auto Piece = [&](UStaticMesh* M, const FVector& P, const FVector& Sc)
				{
					FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Rot, P, Sc), Sp);
					if (!A) return;
					A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable); A->GetStaticMeshComponent()->SetStaticMesh(M);
					A->GetStaticMeshComponent()->SetMaterial(0, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#7A6A5C")), 0.9f));
					A->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
					S.Ruins.Add({ A, -1 });
				};
				static const bool bOldGate = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldGatePillars")); // b383: the slab is the gate now
				if (bOldGate) { for (int32 sd = -1; sd <= 1; sd += 2) Piece(Cyl, FVector(Back.X, Back.Y, Fz) + Rt * sd * 260.f + FVector(0, 0, 220.f), FVector(0.9f, 0.9f, 4.4f));
				Piece(Cube, FVector(Back.X, Back.Y, Fz) + FVector(0, 0, 470.f), FVector(6.6f, 1.1f, 0.8f)); }
			}
			SpawnGuard(G, Gb);
			G->PublicPopup(TEXT("THE GATE - ONLY FIRE METEORS CAN MOVE IT!"), Gb->BallLocation() + FVector(0, 0, 320.f), FLinearColor(1.f, 0.5f, 0.2f));
			UE_LOG(LogZoogi, Log, TEXT("DRILL golem: P2 is the gate golem (x%.1f, x220 mass), shove it %d times with FIRE METEORS"), K, S.Need);
		}
		void SetupSlash(AZoogiGameMode* G)
		{	// the anime (Story_C1_13): Vex rolls at a row of wooden training posts - "wait until they're close, then cut through"
			S.Me = G->Balls[0];
			UMaterialInstanceDynamic* Wood = ZoogiUtil::SurfaceMID(G, ZoogiUtil::Hex(TEXT("#9A6B3F")), 0.8f);
			UMaterialInstanceDynamic* Ring = ZoogiUtil::SurfaceMID(G, ZoogiUtil::Hex(TEXT("#6E4A2A")), 0.85f);
			UStaticMesh* Cyl = ZoogiUtil::BasicShape(TEXT("Cylinder"));
			const FVector Me = G->Balls[0]->BallLocation();
			FVector2D Fwd = -FVector2D(Me).GetSafeNormal(); if (Fwd.IsNearlyZero()) Fwd = FVector2D(1.f, 0.f);
			const FVector2D Side(-Fwd.Y, Fwd.X);
			int32 k = 0;
			for (int32 i = 1; i < G->Balls.Num(); ++i)
			{
				AZoogiBall* P = G->Balls[i]; if (!P) continue;
				const FVector2D Pos = FVector2D(Me) + Fwd * (900.f + 250.f * (k % 2)) + Side * (-520.f + 520.f * k);
				P->PlaceAt(FVector(Pos.X, Pos.Y, Me.Z), 0.f);
				TInlineComponentArray<UMeshComponent*> Ms(P);
				for (UMeshComponent* M : Ms) if (M) M->SetVisibility(false, true);
				if (P->Sphere) { P->Sphere->SetMassScale(NAME_None, 6.f); P->Sphere->SetLinearDamping(4.f); P->Sphere->SetAngularDamping(8.f); }
				UStaticMeshComponent* Log = NewObject<UStaticMeshComponent>(P);
				Log->SetStaticMesh(Cyl); Log->SetupAttachment(P->GetRootComponent()); Log->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Log->SetUsingAbsoluteRotation(true); Log->SetWorldRotation(FRotator::ZeroRotator);
				Log->SetRelativeLocation(FVector(0, 0, 30.f)); Log->SetRelativeScale3D(FVector(0.9f, 0.9f, 1.6f)); Log->SetMaterial(0, Wood); Log->RegisterComponent();
				UStaticMeshComponent* Base = NewObject<UStaticMeshComponent>(P);
				Base->SetStaticMesh(Cyl); Base->SetupAttachment(P->GetRootComponent()); Base->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Base->SetUsingAbsoluteRotation(true); Base->SetWorldRotation(FRotator::ZeroRotator);
				Base->SetRelativeLocation(FVector(0, 0, -45.f)); Base->SetRelativeScale3D(FVector(1.25f, 1.25f, 0.12f)); Base->SetMaterial(0, Ring); Base->RegisterComponent();
				P->Def.Name = TEXT("Training Post");
				S.Posts.Add(P); ++k;
			}
			S.Need = S.Posts.Num();
			S.bSetup = true;
			G->PublicPopup(TEXT("ROLL INTO A POST, THEN PICK ATTACK!"), Me + FVector(0, 0, 220.f), FLinearColor(0.45f, 0.85f, 1.f));
			UE_LOG(LogZoogi, Log, TEXT("DRILL slash: %d wooden training posts, %d orbs, cut them all with CRESCENT SLASH"), S.Posts.Num(), G->Orbs.Num());
		}

		// ---------------- b401 THE COURT TITAN (raid round after the posts) ----------------
		// The stone giant stands on the edge of the court and never moves. Its ball form (the core) plays as P2: it takes turns and
		// rolls at you. Hit the core 3 times (a roll hit = 1, CRESCENT SLASH in the duel = 1 more) or knock it off the edge.
		void SpawnTitan(AZoogiGameMode* G, const FVector& Dir)
		{
			UWorld* W = G->GetWorld();
			UStaticMesh* Tm = nullptr;
			for (const TCHAR* Pth : { TEXT("/Game/Story/CourtTitan/court_titan/StaticMeshes/SM_CourtTitan.SM_CourtTitan"), TEXT("/Game/Story/CourtTitan/StaticMeshes/SM_CourtTitan.SM_CourtTitan"), TEXT("/Game/Story/CourtTitan/SM_CourtTitan.SM_CourtTitan") })
				if (!Tm) Tm = LoadObject<UStaticMesh>(nullptr, Pth, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!W || !Tm || !S.Me.IsValid()) { UE_LOG(LogZoogi, Warning, TEXT("DRILL raid: no Court Titan mesh")); return; }
			const FVector Ctr = G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector;
			const float Rk = G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f;
			static float TK = [](){ float v = 0.85f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiTitanK="), v); return v; }();
			static float TD = [](){ float v = 1.3f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiTitanDist="), v); return v; }();
			static float TY = [](){ float v = 270.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiTitanYaw="), v); return v; }();
			S.TitanYawOff = TY;
			const float GH = FMath::Clamp(Rk * TK, 800.f, 2600.f);
			const FBox Bx = Tm->GetBoundingBox();
			const float Sc = GH / FMath::Max(1.f, (float)Bx.GetSize().Z);
			const float Fz = S.Me->BallLocation().Z - ZoogiConst::ZoogiRadius;
			FVector Pos = Ctr + Dir * Rk * TD; Pos.Z = Fz - (float)Bx.Min.Z * Sc - GH * 0.1f; // its feet a little below the court, past the edge
			const FVector Fwd = (Ctr - Pos).GetSafeNormal2D();
			const float Yaw0 = Fwd.Rotation().Yaw;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator(0.f, Yaw0 + TY, 0.f), Pos, FVector(Sc)), Sp);
			if (!A) return;
			UStaticMeshComponent* M = A->GetStaticMeshComponent();
			M->SetMobility(EComponentMobility::Movable); M->SetStaticMesh(Tm); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
			for (int32 mi = 0; mi < M->GetNumMaterials(); ++mi) if (UMaterialInterface* Bm = M->GetMaterial(mi))
			{
				UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Bm, M);
				Md->SetScalarParameterValue(TEXT("MetallicFactor"), 0.f); Md->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.8f);
				Md->SetVectorParameterValue(TEXT("EmissiveFactor"), FLinearColor(0.01f, 0.02f, 0.05f, 1.f));
				M->SetMaterial(mi, Md);
			}
			UPointLightComponent* Gl = NewObject<UPointLightComponent>(A, TEXT("TitanGlow"));
			Gl->SetupAttachment(M); Gl->RegisterComponent();
			Gl->SetWorldLocation(Pos + FVector(0, 0, (float)Bx.GetCenter().Z * Sc) + Fwd * GH * 0.7f);
			Gl->SetIntensity(6000.f); Gl->SetAttenuationRadius(GH * 1.6f); Gl->SetLightColor(FLinearColor(0.55f, 0.75f, 1.f)); Gl->SetCastShadows(false);
			S.Guard = A; S.GuardYaw0 = Yaw0; S.GuardYawNow = Yaw0; S.GuardH = GH; S.GuardFwd = Fwd; S.bGuardPlaced = true;
			S.GuardEyeUp = ((float)Bx.GetCenter().Z + (float)Bx.GetSize().Z * 0.3f) * Sc; S.GuardEye = Pos + FVector(0, 0, S.GuardEyeUp);
			UE_LOG(LogZoogi, Log, TEXT("DRILL raid: the Court Titan stands on the edge, %.0f cm tall, %.0f cm from the centre (mesh %s)"), GH, Rk * TD, *Tm->GetPathName());
		}
		void TickTitan(AZoogiGameMode* G)
		{	// it never leaves its spot: it watches whoever is moving, rocks back when its core is hit, topples when the core is beaten
			AActor* A = S.Guard.Get(); if (!A || !G->GetWorld()) return;
			const double Now = FPlatformTime::Seconds();
			AZoogiBall* Lk = (G->Balls.IsValidIndex(G->ActivePlayer) && G->Balls[G->ActivePlayer]) ? (AZoogiBall*)G->Balls[G->ActivePlayer] : S.Me.Get();
			float Want = S.GuardYaw0;
			if (Lk && S.FallAt <= 0.0) { const float Ty = (Lk->BallLocation() - A->GetActorLocation()).GetSafeNormal2D().Rotation().Yaw; Want = S.GuardYaw0 + FMath::Clamp(FRotator::NormalizeAxis(Ty - S.GuardYaw0), -35.f, 35.f); }
			S.GuardYawNow = FMath::FInterpTo(S.GuardYawNow, Want, G->GetWorld()->GetDeltaSeconds(), 1.2f);
			float Lean = 0.f;
			if (S.FallAt > 0.0) { const float a = FMath::Clamp((float)(Now - S.FallAt) / 1.8f, 0.f, 1.f); Lean = 78.f * a * a; }
			else if (S.FlinchAt > 0.0 && Now - S.FlinchAt < 0.7) Lean = 11.f * FMath::Sin(PI * (float)(Now - S.FlinchAt) / 0.7f);
			const FVector Ax = FVector::CrossProduct(FVector::UpVector, S.GuardFwd).GetSafeNormal();
			A->SetActorRotation(FQuat(Ax, FMath::DegreesToRadians(-Lean)) * FRotator(0.f, S.GuardYawNow + S.TitanYawOff, 0.f).Quaternion());
		}
		void CoreHit(AZoogiGameMode* G, int32 N, bool bSlash)
		{
			AZoogiBall* C = S.Core.Get(); if (!C || S.Result != 0 || N <= 0) return;
			S.CoreHits = FMath::Min(S.CoreNeed, S.CoreHits + N); S.FlinchAt = FPlatformTime::Seconds();
			const FVector P = C->BallLocation();
			AZoogiFX::Spawn(G->GetWorld(), P + FVector(0, 0, 40.f), FLinearColor(1.f, 0.8f, 0.25f), 320.f, 0.55f, true, 12.f);
			ZoogiUtil::PlaySfx(G, TEXT("HitCrack"), 1.f, 0.75f); ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.7f, 1.f);
			G->PublicPopup(FString::Printf(TEXT("%s %d/%d"), bSlash ? TEXT("CRESCENT SLASH! TITAN") : TEXT("TITAN HIT!"), S.CoreHits, S.CoreNeed), P + FVector(0, 0, 260.f), FLinearColor(1.f, 0.85f, 0.3f));
			if (C->Expression) C->Expression->Trigger(EZoogiExpr::Dizzy, 1.2f, TEXT("titan core hit"));
			UE_LOG(LogZoogi, Log, TEXT("DRILL raid: titan core hit %d/%d (%s)"), S.CoreHits, S.CoreNeed, bSlash ? TEXT("crescent slash") : TEXT("roll"));
			if (S.CoreHits >= S.CoreNeed)
			{
				S.Result = 1; S.FallAt = FPlatformTime::Seconds();
				if (UZoogiFunSys* Fc = UZoogiFunSys::Get(G)) Fc->PublicCallout(TEXT("THE COURT TITAN FALLS!"), TEXT("CHAPTER 1 RAID CLEAR"), FLinearColor(1.f, 0.82f, 0.2f), 2.4f, 1.1f);
			}
		}
		void StartRaid(AZoogiGameMode* G)
		{
			AZoogiBall* H = S.Me.Get(); AZoogiBall* C = S.Posts.Num() ? S.Posts[0].Get() : nullptr;
			if (!H || !C) { S.Result = 1; return; }
			S.Cut.Remove(S.Posts[0]); S.Core = C; S.Raid = 2; S.CoreHits = 0;
			const FVector Ctr = G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector;
			const float Rk = G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f;
			FVector Dir = Ctr - H->BallLocation(); Dir.Z = 0.f; if (Dir.Size() < 60.f) Dir = FVector(1, 0, 0); Dir.Normalize();
			const float K = 1.5f;
			C->SetActorHiddenInGame(false); C->bOut = false; C->SetActorScale3D(FVector(K));
			if (C->Sphere)
			{
				C->Sphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); C->Sphere->SetSimulatePhysics(true); C->Sphere->SetMassScale(NAME_None, 5.f);
				if (H->Sphere) { C->Sphere->SetLinearDamping(H->Sphere->GetLinearDamping()); C->Sphere->SetAngularDamping(H->Sphere->GetAngularDamping()); }
			}
			FVector P = Ctr + Dir * Rk * 0.32f; P.Z = H->BallLocation().Z + (K - 1.f) * ZoogiConst::ZoogiRadius;
			C->PlaceAt(P, (-Dir).Rotation().Yaw);
			C->ApplyBallFace(TEXT("titan"));
			C->Def.Name = TEXT("Court Titan"); C->Def.Id = FName(TEXT("court_titan"));
			SpawnTitan(G, Dir);
			if (UZoogiFunSys* Fc = UZoogiFunSys::Get(G)) Fc->PublicCallout(TEXT("RAID: THE COURT TITAN!"), TEXT("HIT ITS CORE 3 TIMES - OR KNOCK IT OFF THE COURT"), FLinearColor(0.45f, 0.75f, 1.f), 3.2f, 1.1f);
			ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 1.f, 0.8f);
			if (S.Guard.IsValid()) { StartBoulderCam(G, -Dir); SetDil(G, 1.f); }
			UE_LOG(LogZoogi, Log, TEXT("DRILL raid: round 2 - the Court Titan on the edge, its core is P%d (x%.1f, x5 mass), %d hits to clear"), C->PlayerIndex + 1, K, S.CoreNeed);
		}

		// ---------------- b385 FROST MITES ----------------
		// Little ice critters. 3+ of them on an orb = a frozen shell: the orb is locked (physics off - your marble clinks off it).
		// A PRISM GRENADE scatters every mite in its blast; each of your turns the survivors (and 2 new ones) crawl back onto free orbs,
		// next to the clusters that are already there - so they bunch up, and one grenade can free two orbs. Knock 5 orbs off.
		const float MiteR = 18.f;
		AActor* MakeMite(UWorld* W, const FVector& At)
		{
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, At, FVector(MiteR * 2.f / 100.f)), Sp);
			if (!A) return nullptr;
			UStaticMeshComponent* Body = A->GetStaticMeshComponent();
			Body->SetMobility(EComponentMobility::Movable); Body->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Sphere")));
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision); Body->SetCastShadow(false);
			static TWeakObjectPtr<UMaterialInstanceDynamic> Ice, Spk, Eye;
			if (!Ice.IsValid()) { UMaterialInstanceDynamic* M = ZoogiUtil::SurfaceMID(GetTransientPackage(), ZoogiUtil::Hex(TEXT("#3E92D6")), 0.3f); M->AddToRoot(); Ice = M; }
			if (!Spk.IsValid()) { UMaterialInstanceDynamic* M = ZoogiUtil::SurfaceMID(GetTransientPackage(), ZoogiUtil::Hex(TEXT("#E8F7FF")), 0.15f); M->AddToRoot(); Spk = M; }
			if (!Eye.IsValid()) { UMaterialInstanceDynamic* M = ZoogiUtil::GlowMID(GetTransientPackage(), FLinearColor(0.55f, 0.95f, 1.f), 6.f); M->AddToRoot(); Eye = M; }
			Body->SetMaterial(0, Ice.Get());
			auto Part = [&](UStaticMesh* Mm, const FVector& L, const FRotator& R, const FVector& Sc, UMaterialInterface* Mt)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
				C->SetStaticMesh(Mm); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
				C->SetupAttachment(Body); C->SetRelativeLocation(L); C->SetRelativeRotation(R); C->SetRelativeScale3D(Sc); C->SetMaterial(0, Mt); C->RegisterComponent();
			};
			UStaticMesh* Cone = ZoogiUtil::BasicShape(TEXT("Cone")); UStaticMesh* Sph = ZoogiUtil::BasicShape(TEXT("Sphere"));
			// crystal spikes on the back and top (cone tips point out), two glowing eyes at the front (+X)
			const FRotator Dirs[6] = { FRotator(0, 0, 0), FRotator(-40, 180, 0), FRotator(-35, 120, 0), FRotator(-35, 240, 0), FRotator(-70, 60, 0), FRotator(-70, 300, 0) };
			for (int32 k = 0; k < 4; ++k)
			{
				const FVector D = FRotator(90.f + Dirs[k].Pitch, Dirs[k].Yaw, 0.f).Vector(); // up-ish and outward
				Part(Cone, D * 42.f, FRotationMatrix::MakeFromZ(D).Rotator(), FVector(0.22f, 0.22f, k == 0 ? 0.7f : 0.5f), Spk.Get());
			}
			for (int32 sd = -1; sd <= 1; sd += 2) Part(Sph, FVector(40.f, sd * 17.f, 12.f), FRotator::ZeroRotator, FVector(0.2f), Eye.Get());
			return A;
		}
		FVector MiteSlot(const AZoogiOrb* O, int32 Slot, float Ph)
		{	// round the orb in a shell: 5 slots round the sides, one on top
			const FVector C = O->OrbLocation();
			// b386 (Evan: "more mites, orbs gathered by more mites"): 10 a shell - 6 low round the sides, 3 higher up, 1 on top
			if (Slot >= 9) return C + FVector(0.f, 0.f, ZoogiConst::OrbRadius + MiteR * 0.6f);
			if (Slot >= 6) { const float A2 = FMath::DegreesToRadians((Slot - 6) * 120.f + 30.f + Ph * 40.f); return C + FVector(FMath::Cos(A2), FMath::Sin(A2), 0.f) * (ZoogiConst::OrbRadius * 0.75f + MiteR * 0.4f) + FVector(0.f, 0.f, ZoogiConst::OrbRadius * 0.62f); }
			const float A = FMath::DegreesToRadians(Slot * 60.f + Ph * 30.f);
			return C + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (ZoogiConst::OrbRadius + MiteR * 0.55f) + FVector(0.f, 0.f, (Slot % 2) ? MiteR * 0.3f : -MiteR * 0.55f);
		}
		int32 MitesOn(const AZoogiOrb* O) { int32 N = 0; for (const FState::FMite& M : S.Mites) if (M.On.Get() == O && (M.Mode == 0 || M.Mode == 1)) ++N; return N; }
		bool OrbLocked(const AZoogiOrb* O) { int32 N = 0; for (const FState::FMite& M : S.Mites) if (M.On.Get() == O && M.Mode == 0) ++N; return N >= 3; }
		void SetOrbLock(AZoogiOrb* O, bool bLock)
		{
			if (!O || !O->Sphere) return;
			const bool bWas = S.LockedOrbs.Contains(O);
			if (bLock == bWas) return;
			if (bLock) { S.LockedOrbs.Add(O); O->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector); O->Sphere->SetSimulatePhysics(false); }
			else { S.LockedOrbs.Remove(O); O->Sphere->SetSimulatePhysics(true); O->Sphere->WakeAllRigidBodies(); }
		}
		void SendMite(AZoogiGameMode* G, FState::FMite& M, AZoogiOrb* O, int32 Slot, const FVector& From)
		{
			M.On = O; M.Slot = Slot; M.Mode = 1; M.From = From; M.T0 = FPlatformTime::Seconds();
			if (AActor* A = M.A.Get()) { A->SetActorHiddenInGame(false); A->SetActorLocation(From); }
		}
		void Regroup(AZoogiGameMode* G, int32 NewOnes)
		{	// your turn starts: reserve mites (+ new ones from the edge) crawl onto free orbs - next to the clusters already there
			UWorld* W = G->GetWorld(); if (!W) return;
			const FVector Ctr = G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector;
			const float Rk = G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f;
			const float Fz = S.Me.IsValid() ? S.Me->BallLocation().Z - ZoogiConst::ZoogiRadius : Ctr.Z;
			for (int32 k = 0; k < NewOnes && S.Mites.Num() < 120; ++k) { FState::FMite M; M.A = MakeMite(W, FVector(0, 0, -5000.f)); M.Ph = FMath::FRand(); if (M.A.IsValid()) { M.A->SetActorHiddenInGame(true); S.Mites.Add(M); } }
			TArray<int32> Free; for (int32 i = 0; i < S.Mites.Num(); ++i) if (S.Mites[i].Mode == 3 && S.Mites[i].A.IsValid()) Free.Add(i);
			int32 Sent = 0;
			while (Free.Num())
			{
				// the free orb nearest to a cluster (or the fullest unfinished cluster)
				AZoogiOrb* Best = nullptr; float BestD = 1e9f;
				for (AZoogiOrb* O : G->Orbs)
				{
					if (!O || O->bOut || O->IsHidden()) continue;
					const int32 N = MitesOn(O); if (N >= 10) continue;
					float D = 1e8f - N * 1e6f; // finish a started shell first
					if (N == 0) { D = 5e8f; for (AZoogiOrb* Q : G->Orbs) if (Q && Q != O && !Q->bOut && MitesOn(Q) >= 3) D = FMath::Min(D, (float)FVector::Dist2D(O->OrbLocation(), Q->OrbLocation())); }
					if (D < BestD) { BestD = D; Best = O; }
				}
				if (!Best) break;
				const int32 Mi = Free.Pop();
				const float Ang = FMath::FRandRange(0.f, 2.f * PI);
				FVector From = Ctr + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * Rk * 0.9f; From.Z = Fz + MiteR;
				SendMite(G, S.Mites[Mi], Best, MitesOn(Best), From);
				++Sent;
			}
			if (Sent) { ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.5f, 1.9f); UE_LOG(LogZoogi, Log, TEXT("DRILL mites: %d mites crawl back onto the orbs (%d mites)"), Sent, S.Mites.Num()); }
		}
		void SetupMites(AZoogiGameMode* G)
		{
			AZoogiBall* Lumi = G->Balls[1];
			S.Me = G->Balls[0]; S.Boulder = Lumi; S.Need = FMath::Min(5, FMath::Max(1, G->Orbs.Num())); S.bSetup = true; // b387: 11 orbs, knock 5 off
			if (Lumi && G->Arena)
			{	// Lumi watches from the edge (she hands you the grenades) - she doesn't play
				const FVector C = G->Arena->GetActorLocation();
				FVector D = Lumi->BallLocation() - C; D.Z = 0.f; if (D.IsNearlyZero()) D = FVector(1, 0, 0);
				FVector P = C + D.GetSafeNormal() * G->Arena->GetKnockoffRadius() * 0.82f; P.Z = Lumi->BallLocation().Z;
				Lumi->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
				if (Lumi->Sphere) { Lumi->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector); Lumi->Sphere->SetSimulatePhysics(false); }
			}
			UWorld* W = G->GetWorld();
			// b385 (Evan: "generate less orbs, allow the critters to gather more than 1 orb"): 5 orbs in two tight bunches (3 + 2),
			// each bunch buried under one swarm - one grenade on a bunch frees all of it
			TArray<AZoogiOrb*> Os; for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut) Os.Add(O);
			const int32 N = Os.Num();
			if (G->Arena)
			{
				const FVector C = G->Arena->GetActorLocation();
				const float Rr = 520.f, Gap = ZoogiConst::OrbRadius * 2.f + 22.f;
				const FVector Me2 = S.Me->BallLocation();
				const float Base = FMath::Atan2(C.Y - Me2.Y, C.X - Me2.X); // the bunches sit across the court from you
				// b387 (Evan: "add three more groups of mites/orbs"): 5 bunches round the court - 3 + 2 + 2 + 2 + 2 = 11 orbs
				auto Gp = [&](float Ang, float Rad) { return C + FVector(FMath::Cos(Base + Ang), FMath::Sin(Base + Ang), 0.f) * Rad; };
				const FVector Ga = Gp(-0.55f, Rr), Gb2 = Gp(0.75f, Rr), Gc = Gp(2.05f, Rr * 1.15f), Gd = Gp(-1.95f, Rr * 1.15f), Ge = Gp(0.1f, Rr * 1.75f);
				const FVector Offs[11] = { Ga, Ga + FVector(Gap, 0, 0), Ga + FVector(Gap * 0.5f, Gap * 0.87f, 0), Gb2, Gb2 + FVector(0, Gap, 0),
					Gc, Gc + FVector(Gap, 0, 0), Gd, Gd + FVector(0, Gap, 0), Ge, Ge + FVector(Gap * 0.7f, Gap * 0.7f, 0) };
				for (int32 k = 0; k < N && k < 11; ++k)
				{
					FVector L = Offs[k]; L.Z = Os[k]->OrbLocation().Z;
					Os[k]->SetActorLocation(L, false, nullptr, ETeleportType::TeleportPhysics);
					if (Os[k]->Sphere) Os[k]->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector);
				}
			}
			TArray<int32> Cover; for (int32 k = 0; k < N; ++k) Cover.Add(k);
			for (int32 Oi : Cover) if (Os.IsValidIndex(Oi))
				for (int32 k = 0; k < 8; ++k) // b387: 8 a shell to start (88 mites), they fill to 10
				{
					FState::FMite M; M.Ph = FMath::FRand(); M.On = Os[Oi]; M.Slot = k; M.Mode = 0; M.Pos = MiteSlot(Os[Oi], k, M.Ph);
					M.A = W ? MakeMite(W, M.Pos) : nullptr; if (M.A.IsValid()) S.Mites.Add(M);
				}
			S.MiteTurn = -1;
			G->PublicPopup(TEXT("FROST MITES! THEY'VE FROZEN THE ORBS"), S.Me->BallLocation() + FVector(0, 0, 230.f), FLinearColor(0.6f, 0.9f, 1.f));
			UE_LOG(LogZoogi, Log, TEXT("DRILL mites: %d orbs, %d mites on %d of them - knock %d orbs off"), N, S.Mites.Num(), Cover.Num(), S.Need);
		}
		void TickMites(AZoogiGameMode* G, AZoogiBall* H, AZoogiBall* Lumi)
		{
			const double Nw = FPlatformTime::Seconds();
			const float Dt = FMath::Min(G->GetWorld() ? G->GetWorld()->GetDeltaSeconds() : 0.016f, 0.05f);
			// Lumi: no turns, stays put
			if (Lumi)
			{
				if (Lumi->Sphere && Lumi->Sphere->IsSimulatingPhysics()) Lumi->Sphere->SetSimulatePhysics(false);
				if (G->ActivePlayer == Lumi->PlayerIndex && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.4f && S.SkipTurn != G->TurnCounter) { S.SkipTurn = G->TurnCounter; G->SkillEndsTurn(); }
			}
			// your turn starts: the mites regroup, Lumi tosses you a grenade
			if (G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming && S.MiteTurn != G->TurnCounter)
			{
				const bool bFirst = S.MiteTurn < 0;
				S.MiteTurn = G->TurnCounter;
				if (bFirst && !S.bMiteIntro)
				{	// b386: the swarm close-up - the camera creeps low round a frozen bunch
					S.bMiteIntro = true;
					FVector Sm = FVector::ZeroVector; int32 Nb = 0;
					for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut && OrbLocked(O)) { if (Nb == 0 || FVector::Dist2D(O->OrbLocation(), Sm / Nb) < 300.f) { Sm += O->OrbLocation(); ++Nb; } }
					if (Nb)
					{
						S.MCamAt = Sm / Nb; S.MCamSide = (H->BallLocation() - S.MCamAt).GetSafeNormal2D();
						StartBoulderCam(G, S.MCamSide); SetDil(G, 1.f); S.MCam = 1;
						ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.6f, 2.2f);
						UE_LOG(LogZoogi, Log, TEXT("DRILL mites cam: swarm close-up (%d orbs)"), Nb);
					}
				}
				if (!bFirst) Regroup(G, 4);
				if (ZoogiGrenade::Count(G, 0) <= 0)
				{
					ZoogiGrenade::Give(G, 0);
					if (Lumi) G->PublicPopup(TEXT("LUMI: HERE - CATCH!"), Lumi->BallLocation() + FVector(0, 0, 220.f), FLinearColor(0.8f, 0.55f, 1.f));
					G->PublicFeed(TEXT("LUMI TOSSES YOU A PRISM GRENADE  -  ITEM TO THROW IT"), FLinearColor(0.8f, 0.55f, 1.f));
				}
			}
			// test: throw at the biggest bunch, then roll
			static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("ZoogiDrillAuto"));
			if (bAuto && G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.5f && S.AutoTurn != G->TurnCounter)
			{
				S.AutoTurn = G->TurnCounter;
				FVector At = FVector::ZeroVector; int32 BestN = 0;
				for (AZoogiOrb* O : G->Orbs) if (O && OrbLocked(O))
				{
					int32 Nn = 0; FVector Sm = FVector::ZeroVector;
					for (AZoogiOrb* Q : G->Orbs) if (Q && OrbLocked(Q) && FVector::Dist2D(Q->OrbLocation(), O->OrbLocation()) < 520.f) { ++Nn; Sm += Q->OrbLocation(); }
					if (Nn > BestN) { BestN = Nn; At = Sm / Nn; }
				}
				if (BestN > 0) { UE_LOG(LogZoogi, Log, TEXT("DRILL test: auto PRISM GRENADE at a bunch of %d frozen orbs"), BestN); ZoogiGrenade::Lob(G, H, At); }
			}
			// b386 mite camera (Evan: "a special camera animation dealing with mites")
			if (GCam.bOn && S.MCam > 0)
			{
				ACameraActor* Cm = GCam.Cam.Get(); const float Tc = (float)(Nw - GCam.T0);
				const float Len = S.MCam == 1 ? 2.8f : 1.7f;
				if (!Cm || Tc > Len) { EndBoulderCam(G, 0.35f); S.MCam = 0; }
				else
				{
					const float a = Tc / Len, Ez = a * a * (3.f - 2.f * a);
					FVector At2, Look;
					if (S.MCam == 1)
					{	// low sweep round the swarm, creeping closer
						const float Ang = FMath::DegreesToRadians(-50.f + 100.f * Ez);
						const FVector Dv = S.MCamSide.RotateAngleAxis(FMath::RadiansToDegrees(Ang), FVector::UpVector);
						At2 = S.MCamAt + Dv * FMath::Lerp(430.f, 240.f, Ez) + FVector(0.f, 0.f, FMath::Lerp(110.f, 55.f, Ez));
						Look = S.MCamAt + FVector(0.f, 0.f, 25.f);
						if (UCameraComponent* Cc = Cm->GetCameraComponent()) Cc->SetFieldOfView(FMath::Lerp(60.f, 48.f, Ez));
					}
					else
					{	// the grenade: slow motion right beside the blast, pulling back as the mites fly past
						if (Tc > 0.9f) SetDil(G, 1.f);
						const FVector Sd = FVector::CrossProduct(FVector::UpVector, S.MCamSide).GetSafeNormal();
						At2 = S.MCamAt + S.MCamSide * FMath::Lerp(780.f, 1050.f, Ez) + Sd * FMath::Lerp(220.f, 320.f, Ez) + FVector(0.f, 0.f, FMath::Lerp(330.f, 560.f, Ez)); // outside the shockwave's white flash
						Look = S.MCamAt + FVector(0.f, 0.f, FMath::Lerp(90.f, 30.f, Ez));
						if (UCameraComponent* Cc = Cm->GetCameraComponent()) Cc->SetFieldOfView(FMath::Lerp(70.f, 58.f, Ez));
					}
					Cm->SetActorLocationAndRotation(At2, (Look - At2).Rotation());
				}
			}
			// the mites: sit in their shell (skitter), crawl to an orb, or tumble away after a blast
			for (int32 i = S.Mites.Num() - 1; i >= 0; --i)
			{
				FState::FMite& M = S.Mites[i];
				AActor* A = M.A.Get(); if (!A) { S.Mites.RemoveAt(i); continue; }
				AZoogiOrb* O = M.On.Get();
				if ((M.Mode == 0 || M.Mode == 1) && (!O || O->bOut || O->IsHidden())) { M.Mode = 2; M.Age = 0.f; M.Bounces = 0; M.Vel = FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), 500.f); M.T0 = Nw; M.Pos = A->GetActorLocation(); }
				if (M.Mode == 0)
				{
					const float T = (float)Nw;
					const FVector P = MiteSlot(O, M.Slot, M.Ph) + FVector(0.f, 0.f, 2.5f * FMath::Sin(T * 11.f + M.Ph * 9.f));
					A->SetActorLocation(P);
					const FVector Out = (P - O->OrbLocation()).GetSafeNormal2D();
					A->SetActorRotation(FRotator(0.f, Out.Rotation().Yaw + 12.f * FMath::Sin(T * 7.f + M.Ph * 5.f), 0.f));
				}
				else if (M.Mode == 1)
				{
					const FVector To = MiteSlot(O, M.Slot, M.Ph);
					const float D = FVector::Dist2D(M.From, To);
					const float K = FMath::Clamp((float)(Nw - M.T0) / FMath::Clamp(D / 1400.f, 0.5f, 1.6f), 0.f, 1.f);
					FVector P = FMath::Lerp(M.From, To, K); P.Z += FMath::Abs(FMath::Sin(K * PI * 7.f)) * 22.f * (1.f - K);
					A->SetActorLocation(P); A->SetActorRotation(FRotator(0.f, (To - M.From).Rotation().Yaw, 0.f));
					if (K >= 1.f) M.Mode = 0;
				}
				else if (M.Mode == 2)
				{	// b389 (Evan: "when hit with the grenades the mites should scatter"): game time, not real time - the slow-mo grenade shot
					// used to hide them after 1.1 real seconds, a third of the way through their flight. Now they fly, bounce twice and run.
					M.Age += Dt;
					M.Vel.Z -= 1800.f * Dt; M.Pos += M.Vel * Dt;
					const float Fz = (S.Me.IsValid() ? S.Me->BallLocation().Z - ZoogiConst::ZoogiRadius : M.Pos.Z - 1000.f) + MiteR;
					if (M.Pos.Z < Fz && M.Vel.Z < 0.f)
					{
						M.Pos.Z = Fz;
						if (++M.Bounces <= 2) { M.Vel.Z = -M.Vel.Z * 0.4f; M.Vel.X *= 0.65f; M.Vel.Y *= 0.65f; }
						else { M.Mode = 4; M.Age = 0.f; M.Vel = FVector(M.Vel.X, M.Vel.Y, 0.f).GetSafeNormal() * FMath::FRandRange(380.f, 560.f); if (M.Vel.IsNearlyZero()) M.Vel = FVector(450.f, 0.f, 0.f); }
					}
					A->SetActorLocation(M.Pos); A->AddActorWorldRotation(FRotator(720.f * Dt, 540.f * Dt, 0.f));
					if (M.Age > 4.f) M.Mode = 4;
				}
				else if (M.Mode == 4)
				{	// scurrying away across the ice, little hops, then off the edge: 60% of them come back next turn
					M.Age += Dt;
					M.Pos += M.Vel * Dt;
					const float Fz = (S.Me.IsValid() ? S.Me->BallLocation().Z - ZoogiConst::ZoogiRadius : M.Pos.Z) + MiteR;
					M.Pos.Z = Fz + FMath::Abs(FMath::Sin(M.Age * 18.f + M.Ph * 6.f)) * 9.f;
					A->SetActorLocation(M.Pos); A->SetActorRotation(FRotator(0.f, M.Vel.Rotation().Yaw, 0.f));
					const bool bOff = G->Arena && FVector::Dist2D(M.Pos, G->Arena->GetActorLocation()) > G->Arena->GetKnockoffRadius() * 0.95f;
					if (bOff || M.Age > 2.2f)
					{
						if (FMath::FRand() < 0.4f) { A->Destroy(); S.Mites.RemoveAt(i); continue; } // b386: 60% come back
						M.Mode = 3; M.On = nullptr; M.Bounces = 0; A->SetActorHiddenInGame(true); A->SetActorLocation(FVector(0, 0, -5000.f));
					}
				}
			}
			// locked orbs: 3+ mites in place
			for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut) SetOrbLock(O, OrbLocked(O));
			for (int32 i = S.LockedOrbs.Num() - 1; i >= 0; --i) if (!S.LockedOrbs[i].IsValid() || S.LockedOrbs[i]->bOut) S.LockedOrbs.RemoveAt(i);
			// your marble clinks off a frozen orb
			if (G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Rolling && S.LockPopTurn != G->TurnCounter)
				for (const TWeakObjectPtr<AZoogiOrb>& Wo : S.LockedOrbs) if (AZoogiOrb* O = Wo.Get())
					if (FVector::Dist2D(O->OrbLocation(), H->BallLocation()) < ZoogiConst::OrbRadius + ZoogiConst::ZoogiRadius + 25.f)
					{
						S.LockPopTurn = G->TurnCounter;
						G->PublicPopup(TEXT("FROZEN SOLID! THROW A GRENADE"), O->OrbLocation() + FVector(0, 0, 180.f), FLinearColor(0.6f, 0.9f, 1.f));
						ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 1.f, 1.6f);
						AZoogiFX::Spawn(G->GetWorld(), O->OrbLocation(), FLinearColor(0.7f, 0.95f, 1.f), 120.f, 0.35f, false, 8.f);
						UE_LOG(LogZoogi, Log, TEXT("DRILL mites: Blue clinks off a frozen orb"));
						break;
					}
			// orbs knocked off on your turn count
			for (AZoogiOrb* O : G->Orbs) if (O && O->bOut && !S.Counted.Contains(O))
			{
				S.Counted.Add(O);
				if (G->ActivePlayer != 0) continue;
				++S.Knocked;
				G->PublicPopup(FString::Printf(TEXT("ORB OFF! %d/%d"), S.Knocked, S.Need), H->BallLocation() + FVector(0, 0, 230.f), FLinearColor(0.45f, 0.85f, 1.f));
				UE_LOG(LogZoogi, Log, TEXT("DRILL mites: orb off %d/%d"), S.Knocked, S.Need);
				if (S.Knocked >= S.Need) S.Result = 1;
			}
			if (H->bOut) { S.Result = -1; UE_LOG(LogZoogi, Log, TEXT("DRILL mites: you fell off")); }
		}
		void Setup(AZoogiGameMode* G)
		{
			if (S.Kind == FName(TEXT("mites"))) { if (G->Balls.Num() >= 2 && G->Balls[0] && G->Balls[1]) SetupMites(G); return; } // b385
			if (S.Kind == FName(TEXT("slash"))) { if (G->Balls.Num() >= 2 && G->Balls[0]) SetupSlash(G); return; }
			if (S.Kind == FName(TEXT("golem"))) { if (G->Balls.Num() >= 2 && G->Balls[0] && G->Balls[1]) SetupGolem(G); return; }
			if (S.Kind == FName(TEXT("shock")))
			{	// b378 (anime Story_C1_08-09: "Nowhere left to aim!" - the orbs crowd round Blue, Energy Shockwave blasts them away)
				if (G->Balls.Num() < 1 || !G->Balls[0]) return;
				S.Me = G->Balls[0]; S.Need = 5; S.bSetup = true;
				const FVector C = G->Balls[0]->BallLocation();
				int32 k = 0; const int32 N = FMath::Max(1, G->Orbs.Num());
				for (AZoogiOrb* O : G->Orbs) if (O) { const float A = 2.f * PI * k++ / N; O->Respawn(FVector(C.X + FMath::Cos(A) * 250.f, C.Y + FMath::Sin(A) * 250.f, O->GetActorLocation().Z)); }
				G->PublicPopup(TEXT("SURROUNDED! SUPERPOWER = ENERGY SHOCKWAVE"), C + FVector(0, 0, 230.f), FLinearColor(0.45f, 0.85f, 1.f));
				UE_LOG(LogZoogi, Log, TEXT("DRILL shock: %d orbs ringed round you - blast %d off with ENERGY SHOCKWAVE"), N, S.Need);
				return;
			}
			if (S.Kind == FName(TEXT("react")))
			{	// b377 (Evan: "a match to learn reaction after dawn training"): launch, then tap REACTION mid-roll and pick a target
				if (G->Balls.Num() < 1 || !G->Balls[0]) return;
				S.Me = G->Balls[0]; S.Need = 3; S.bSetup = true;
				G->PublicPopup(TEXT("LAUNCH, THEN TAP REACTION WHILE YOU ROLL!"), G->Balls[0]->BallLocation() + FVector(0, 0, 220.f), FLinearColor(0.35f, 0.9f, 1.f));
				UE_LOG(LogZoogi, Log, TEXT("DRILL react: redirect %d times with REACTION"), S.Need);
				return;
			}
			if (G->Balls.Num() < 2 || !G->Balls[0] || !G->Balls[1]) return;
			S.Me = G->Balls[0]; S.Boulder = G->Balls[1];
			AZoogiBall* B = G->Balls[1];
			// the anime's stone-faced boulder: grey granite, and heavy (shockwaves and bumps barely move it)
			UMaterialInstanceDynamic* Stone = ZoogiUtil::SurfaceMID(B, ZoogiUtil::Hex(TEXT("#77767C")), 0.95f);
			TInlineComponentArray<UMeshComponent*> Ms(B);
			for (UMeshComponent* M : Ms) if (M) for (int32 i = 0; i < M->GetNumMaterials(); ++i) M->SetMaterial(i, Stone);
			if (B->Sphere) { B->Sphere->SetMassScale(NAME_None, 3.5f); B->Sphere->SetLinearDamping(B->Sphere->GetLinearDamping()); }
			// b379 (Evan: "it should not be acting like a player or be as small as a player"): a giant stone-faced boulder
			B->SetActorScale3D(FVector(BoulderK()));
			B->Def.Name = TEXT("Boulder"); B->Def.Id = FName(TEXT("boulder")); // not Hotstreak any more (its marker shows the stone face)
			B->SetActorLocation(B->GetActorLocation() + FVector(0, 0, (BoulderK() - 1.f) * ZoogiConst::ZoogiRadius));
			if (UStaticMesh* Face = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Story/Boulder/stone_face/StaticMeshes/SM_StoneFace.SM_StoneFace")))
			{	// the Tripo stone face model replaces the marble skin
				for (UMeshComponent* M : Ms) if (M) M->SetVisibility(false, false);
				UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(B, TEXT("StoneFace"));
				F->SetStaticMesh(Face); F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				F->SetupAttachment(B->Sphere ? (USceneComponent*)B->Sphere : B->GetRootComponent()); F->RegisterComponent();
				const FBox Bb = Face->GetBoundingBox(); const float Sz = FMath::Max(1.f, (float)Bb.GetSize().GetMax());
				F->SetRelativeScale3D(FVector(2.f * ZoogiConst::ZoogiRadius / Sz)); // fills the (scaled) sphere
				F->SetRelativeLocation(-Bb.GetCenter() * (2.f * ZoogiConst::ZoogiRadius / Sz));
				F->SetUsingAbsoluteRotation(true); // b379 (Evan: "the face is important"): the stone face always looks where it rolls
				S.Face = F;
				// b380 (Evan: "I wanted this face" - the light grey stone, white eyes): a clean grey stone look whatever the arena light -
				// no metal, matte, a touch of its own light, and a soft white key light on the face
				for (int32 mi = 0; mi < F->GetNumMaterials(); ++mi) if (UMaterialInterface* Bm = F->GetMaterial(mi))
				{
					UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Bm, F);
					Md->SetVectorParameterValue(TEXT("BaseColorFactor"), FLinearColor(1.15f, 1.15f, 1.17f, 1.f));
					Md->SetScalarParameterValue(TEXT("MetallicFactor"), 0.f);
					Md->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.95f);
					Md->SetVectorParameterValue(TEXT("EmissiveFactor"), FLinearColor(0.05f, 0.05f, 0.055f, 1.f));
					F->SetMaterial(mi, Md);
				}
				{	// b380 (Evan's reference: big white eyes, black pupils, under the stone brows) - the eyes sit in the sockets
					static float Ex = 20.f, Ey = 37.5f, Ez = 6.5f, Er = 7.6f;
					static bool bRead = false; if (!bRead) { bRead = true; FParse::Value(FCommandLine::Get(), TEXT("ZoogiEyeX="), Ex); FParse::Value(FCommandLine::Get(), TEXT("ZoogiEyeY="), Ey); FParse::Value(FCommandLine::Get(), TEXT("ZoogiEyeZ="), Ez); FParse::Value(FCommandLine::Get(), TEXT("ZoogiEyeR="), Er); }
					UStaticMesh* Sph = ZoogiUtil::BasicShape(TEXT("Sphere"));
					for (int32 sd = -1; sd <= 1; sd += 2)
					{
						UStaticMeshComponent* Ew = NewObject<UStaticMeshComponent>(B); Ew->SetStaticMesh(Sph); Ew->SetCollisionEnabled(ECollisionEnabled::NoCollision); Ew->SetCastShadow(false);
						Ew->SetupAttachment(F); Ew->RegisterComponent(); Ew->SetMaterial(0, ZoogiUtil::SurfaceMID(B, FLinearColor(0.93f, 0.93f, 0.93f), 0.7f));
						Ew->SetRelativeLocation(FVector(sd * Ex, Ey, Ez)); Ew->SetRelativeScale3D(FVector(Er * 2.f / 100.f, Er * 0.9f / 100.f, Er * 1.5f / 100.f));
						UStaticMeshComponent* Pu = NewObject<UStaticMeshComponent>(B); Pu->SetStaticMesh(Sph); Pu->SetCollisionEnabled(ECollisionEnabled::NoCollision); Pu->SetCastShadow(false);
						Pu->SetupAttachment(F); Pu->RegisterComponent(); Pu->SetMaterial(0, ZoogiUtil::SurfaceMID(B, FLinearColor(0.02f, 0.02f, 0.02f), 0.3f));
						Pu->SetRelativeLocation(FVector(sd * (Ex - Er * 0.15f), Ey + Er * 0.42f, Ez - Er * 0.1f)); Pu->SetRelativeScale3D(FVector(Er * 0.62f / 100.f, Er * 0.3f / 100.f, Er * 0.62f / 100.f));
					}
				}
				UPointLightComponent* Key = NewObject<UPointLightComponent>(B, TEXT("FaceKey"));
				Key->SetupAttachment(F); Key->RegisterComponent();
				Key->SetRelativeLocation(FVector(0.f, 140.f, 60.f)); // in front of the face (the face looks down the mesh +Y: FaceOff 270)
				Key->SetIntensity(2600.f); Key->SetAttenuationRadius(900.f); Key->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f)); Key->SetCastShadows(false);
				UE_LOG(LogZoogi, Log, TEXT("DRILL shield: stone face mesh on the boulder (%.0f units)"), Sz);
			}
			else UE_LOG(LogZoogi, Log, TEXT("DRILL shield: stone face mesh missing - grey marble boulder"));
			S.bSetup = true;
			G->PublicPopup(TEXT("THE BOULDER - WOOD SHIELD BEFORE IT ROLLS!"), B->BallLocation() + FVector(0, 0, 220.f), FLinearColor(0.85f, 0.65f, 0.35f));
			UE_LOG(LogZoogi, Log, TEXT("DRILL shield: P2 is the boulder (stone, x3.5 mass), %d orbs, block it %d times"), G->Orbs.Num(), S.Need);
			SpawnRuins(G);
		}
	}

	void Arm(FName InKind)
	{
		ClearRuins(); GCam = FCam();
		if (AActor* Ga = S.Guard.Get()) Ga->Destroy();
		for (FState::FMite& Mt : S.Mites) if (AActor* Ma = Mt.A.Get()) Ma->Destroy(); // b385
		for (TWeakObjectPtr<AZoogiOrb>& Lo : S.LockedOrbs) if (AZoogiOrb* Oo = Lo.Get()) if (Oo->Sphere) Oo->Sphere->SetSimulatePhysics(true);
		S = FState();
		S.Kind = InKind;
		if (InKind != NAME_None) UE_LOG(LogZoogi, Log, TEXT("DRILL armed: %s"), *InKind.ToString());
	}
	bool On() { return S.Kind != NAME_None; }
	FName Kind() { return S.Kind; }
	int32 OrbCount() { return S.Kind == FName(TEXT("mites")) ? 11 : S.Kind == FName(TEXT("shock")) ? 10 : S.Kind == FName(TEXT("react")) ? 0 : S.Kind != NAME_None ? 5 : 0; } // react: the normal orbs (targets to redirect into)
	int32 Result() { return S.Result; }
	bool IsBoulder(const AActor* A) { return A && S.Kind != NAME_None && S.Boulder.Get() == A; }
	float BoulderK() { static float K = [](){ float v = 2.6f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiBoulderK="), v); return v; }(); return K; }
	bool CamActive() { return GCam.bOn; }
	void OnGrenade(AZoogiGameMode* G, const FVector& At, float R)
	{	// b385: a PRISM GRENADE blast scatters every frost mite in it
		if (S.Kind != FName(TEXT("mites")) || !G) return;
		int32 N = 0;
		for (FState::FMite& M : S.Mites)
		{
			AActor* A = M.A.Get(); if (!A || M.Mode >= 2) continue;
			const FVector P = A->GetActorLocation();
			if (FVector::Dist2D(P, At) > R * 1.15f) continue;
			FVector Dir = (P - At).GetSafeNormal2D(); if (Dir.IsNearlyZero()) Dir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
			M.Mode = 2; M.T0 = FPlatformTime::Seconds(); M.Age = 0.f; M.Bounces = 0; M.Pos = P; M.Vel = Dir.RotateAngleAxis(FMath::FRandRange(-25.f, 25.f), FVector::UpVector) * FMath::FRandRange(800.f, 1400.f) + FVector(0.f, 0.f, FMath::FRandRange(500.f, 850.f));
			++N;
		}
		for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut) SetOrbLock(O, OrbLocked(O)); // freed before the shockwave hits them
		if (N)
		{
			ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 0.8f, 1.6f); ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.9f, 2.f);
			AZoogiFX::Spawn(G->GetWorld(), At + FVector(0, 0, 30.f), FLinearColor(0.75f, 0.95f, 1.f), R, 0.6f, false, 14.f);
			G->PublicPopup(FString::Printf(TEXT("SCATTERED %d MITES!"), N), At + FVector(0, 0, 260.f), FLinearColor(0.6f, 0.9f, 1.f));
			if (!GCam.bOn && S.Me.IsValid())
			{	// b386: the blast in slow motion
				S.MCamAt = At; S.MCamSide = (S.Me->BallLocation() - At).GetSafeNormal2D(); if (S.MCamSide.IsNearlyZero()) S.MCamSide = FVector(1, 0, 0);
				StartBoulderCam(G, S.MCamSide); S.MCam = 2;
				ZoogiFeel::TryCameraShake(0.6f, G->GetWorld());
				UE_LOG(LogZoogi, Log, TEXT("DRILL mites cam: grenade blast"));
			}
		}
		UE_LOG(LogZoogi, Log, TEXT("DRILL mites: grenade at (%.0f, %.0f) scatters %d mites, %d orbs still frozen"), At.X, At.Y, N, S.LockedOrbs.Num());
	}
	bool HidesBadge(int32 Player) { return ((S.Kind == FName(TEXT("shield")) || S.Kind == FName(TEXT("golem")) || S.Kind == FName(TEXT("mites"))) && Player == 1) || (S.Kind == FName(TEXT("slash")) && Player >= 1); }
	bool IsPost(const AActor* A) { if (!A || S.Kind != FName(TEXT("slash"))) return false; if (S.Raid == 2 && A == S.Core.Get()) return false; /* b401: the titan core is a player */ for (const TWeakObjectPtr<AZoogiBall>& P : S.Posts) if (P.Get() == A) return true; return false; }
	void OnRedirect(AZoogiGameMode* G, int32 P)
	{
		if (S.Kind != FName(TEXT("react")) || !G || P != 0 || S.Result != 0) return;
		++S.Reacts;
		if (AZoogiBall* H = G->Balls.Num() ? G->Balls[0] : nullptr) G->PublicPopup(FString::Printf(TEXT("REACTION! %d/%d"), S.Reacts, S.Need), H->BallLocation() + FVector(0, 0, 230.f), FLinearColor(0.35f, 0.9f, 1.f));
		UE_LOG(LogZoogi, Log, TEXT("DRILL react: redirect %d/%d"), S.Reacts, S.Need);
		if (S.Reacts >= S.Need) S.Result = 1;
	}
	bool IsProp(const AActor* A) { return IsPost(A) || IsBoulder(A); }
	FString PropLine(const AActor* About)
	{
		static const TCHAR* PostL[] = { TEXT("Wait until it's close... then cut through."), TEXT("One clean cut."), TEXT("Not power. Timing."), TEXT("Steady... ATTACK!") };
		static const TCHAR* RockL[] = { TEXT("Some rivals you can't blow away..."), TEXT("Shield up - here it comes!"), TEXT("Hold your ground!"), TEXT("That rock is HUGE!") };
		if (IsPost(About)) return PostL[FMath::RandRange(0, 3)];
		if (IsBoulder(About)) return RockL[FMath::RandRange(0, 3)];
		return FString();
	}
	float OnDuelStrike(AZoogiGameMode* G, AZoogiBall* A, AZoogiBall* D, bool bCrescent, float Dmg)
	{
		if (G && D && S.Raid == 2 && D == S.Core.Get())
		{	// b401: a duel strike on the titan core - CRESCENT SLASH is worth an extra hit (the roll hit itself already counted)
			if (S.CoreDuelTurn != G->TurnCounter && A == S.Me.Get()) { S.CoreDuelTurn = G->TurnCounter; CoreHit(G, (S.CoreHitTurn == G->TurnCounter ? 0 : 1) + (bCrescent ? 1 : 0), bCrescent); S.CoreHitTurn = G->TurnCounter; }
			return Dmg;
		}
		if (!G || !D || !IsPost(D)) return Dmg;
		if (S.Cut.Contains(D)) return 0.f; // already cut
		if (!bCrescent)
		{
			G->PublicPopup(TEXT("NOT THAT ONE! PICK ATTACK - CRESCENT SLASH"), D->BallLocation() + FVector(0, 0, 220.f), FLinearColor(1.f, 0.55f, 0.25f));
			UE_LOG(LogZoogi, Log, TEXT("DRILL slash: a plain hit on a post - nothing (needs CRESCENT SLASH)"));
			return 0.f;
		}
		++S.Cuts; S.Cut.Add(D);
		// cut through: the post splits and drops away
		const FVector P = D->BallLocation();
		AZoogiFX::Spawn(G->GetWorld(), P + FVector(0, 0, 60.f), FLinearColor(0.75f, 0.5f, 0.25f), 260.f, 0.5f, false, 12.f);
		ZoogiUtil::PlaySfx(G, TEXT("HitCrack"), 1.f, 0.8f);
		TInlineComponentArray<UStaticMeshComponent*> Ms(D);
		for (UStaticMeshComponent* M : Ms) if (M) M->SetVisibility(false);
		if (D->Sphere) { D->Sphere->SetSimulatePhysics(false); D->Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		D->bOut = true;
		G->PublicPopup(FString::Printf(TEXT("CUT THROUGH! %d/%d"), S.Cuts, S.Need), P + FVector(0, 0, 240.f), FLinearColor(0.45f, 0.85f, 1.f));
		UE_LOG(LogZoogi, Log, TEXT("DRILL slash: CRESCENT SLASH cuts post %d/%d"), S.Cuts, S.Need);
		if (S.Cuts >= S.Need)
		{
			static const bool bNoRaid = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoSlashRaid"));
			if (bNoRaid) S.Result = 1;
			else { S.Raid = 1; S.RaidAt = FPlatformTime::Seconds() + 1.5; UE_LOG(LogZoogi, Log, TEXT("DRILL slash: all posts cut - the Court Titan raid round is next")); } // b401
		}
		return 0.f;
	}

	bool OverrideCPU(AZoogiGameMode* G, AZoogiBall* Me, FVector2D& Dir, float& Frac)
	{
		if (S.Kind == FName(TEXT("slash")) && G && Me && Me->bCPU && Me == S.Me.Get())
		{	// the (test) CPU player rolls at the nearest standing post, medium speed
			AZoogiBall* Best = nullptr; float Bd = 1e9f;
			for (const TWeakObjectPtr<AZoogiBall>& Wp : S.Posts) if (AZoogiBall* P = Wp.Get()) if (!S.Cut.Contains(Wp) && !P->bOut) { const float D = FVector::Dist2D(P->BallLocation(), Me->BallLocation()); if (D < Bd) { Bd = D; Best = P; } }
			if (!Best) return false;
			Dir = FVector2D(Best->BallLocation() - Me->BallLocation()).GetSafeNormal();
			Frac = FMath::Clamp(0.35f + Bd / 5000.f, 0.4f, 0.75f);
			UE_LOG(LogZoogi, Log, TEXT("DRILL slash test: P1 rolls at a post (%.0f cm)"), Bd);
			return true;
		}
		if (S.Kind == FName(TEXT("slash")) && S.Raid == 2 && G && Me && Me == S.Core.Get())
		{	// b401: the titan core plays as a player - it rolls straight at you
			AZoogiBall* Hc = S.Me.Get(); if (!Hc || Hc->bOut) return false;
			const FVector2D Dc = FVector2D(Hc->BallLocation() - Me->BallLocation()); if (Dc.IsNearlyZero()) return false;
			Dir = Dc.GetSafeNormal(); Frac = FMath::Clamp(0.45f + Dc.Size() / 4500.f, 0.5f, 0.85f);
			UE_LOG(LogZoogi, Log, TEXT("DRILL raid: the titan core rolls at you (%.0f cm, %.0f%%)"), Dc.Size(), Frac * 100.f);
			return true;
		}
		if (S.Kind != FName(TEXT("shield")) || !G || !Me || Me != S.Boulder.Get()) return false;
		AZoogiBall* H = S.Me.Get();
		if (!H || H->bOut) return false;
		const FVector2D D = FVector2D(H->BallLocation() - Me->BallLocation());
		if (D.IsNearlyZero()) return false;
		Dir = D.GetSafeNormal();
		Frac = FMath::Clamp(0.55f + D.Size() / 4000.f, 0.6f, 0.95f); // it always rolls straight at you, hard
		UE_LOG(LogZoogi, Log, TEXT("DRILL shield: the boulder rolls at you (%.0f cm, %.0f%%)"), D.Size(), Frac * 100.f);
		return true;
	}

	void Tick(AZoogiGameMode* G, float Dt)
	{
		if (S.Kind == NAME_None || !G) return;
		if (!S.bSetup) { if (G->Phase == EZoogiPhase::Aiming && G->Balls.Num() >= 2) Setup(G); return; }
		AZoogiBall* H = S.Me.Get(); AZoogiBall* B = S.Boulder.Get();
		const bool bSlash = S.Kind == FName(TEXT("slash"));
		const bool bReact = S.Kind == FName(TEXT("react"));
		const bool bShock = S.Kind == FName(TEXT("shock"));
		const bool bMites = S.Kind == FName(TEXT("mites"));
		if (!H || (!B && !bSlash && !bReact && !bShock && !bMites)) return;
		if (S.Result != 0)
		{
			if (S.Raid == 2) TickTitan(G); // b401: it topples
			if (GCam.bOn && GCam.HitAt > 0.0 && FPlatformTime::Seconds() - GCam.HitAt > 0.75) EndBoulderCam(G, 0.45f); else if (GCam.bOn) { AZoogiBall* Hc = S.Me.Get(); AZoogiBall* Bc = S.Boulder.Get(); TickBoulderCam(G, Bc, Hc); }
			if (!S.bFinishQueued && G->Phase != EZoogiPhase::GameOver && (G->Phase == EZoogiPhase::Aiming || G->PhaseTime > 4.f) && !(S.Raid == 2 && FPlatformTime::Seconds() - S.FallAt < 2.6) /* b401: let it topple */)
			{
				S.bFinishQueued = true;
				G->WinnerIndex = S.Result > 0 ? 0 : 1;
				UE_LOG(LogZoogi, Log, TEXT("DRILL %s over: %s (%d blocks, %d cuts, %d reactions)"), *S.Kind.ToString(), S.Result > 0 ? TEXT("CLEARED") : TEXT("FAILED"), S.Blocks, S.Cuts, S.Reacts);
				G->PublicFinishGame();
			}
			return;
		}
		if (bMites) { TickMites(G, H, B); return; } // b385
		if (bSlash)
		{	// cut posts stay gone (a round reset would bring an out Zoogi back)
			for (const TWeakObjectPtr<AZoogiBall>& Wp : S.Cut) if (AZoogiBall* Cp = Wp.Get())
			{
				if (Cp->Sphere && Cp->Sphere->IsSimulatingPhysics()) Cp->Sphere->SetSimulatePhysics(false);
				if (Cp->Sphere) Cp->Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				if (Cp->GetActorLocation().Z > -4000.f) Cp->SetActorLocation(FVector(0.f, 0.f, -6000.f));
				Cp->SetActorHiddenInGame(true); Cp->bOut = true;
			}
			if (S.Raid == 1 && FPlatformTime::Seconds() > S.RaidAt && G->Phase == EZoogiPhase::Aiming && G->ActivePlayer == 0) StartRaid(G); // b401
			if (S.Raid == 2)
			{
				TickTitan(G);
				if (GCam.bOn)
				{	// the giant's face first - it towers over the court
					ACameraActor* Cc = GCam.Cam.Get(); const double Tc = FPlatformTime::Seconds() - GCam.T0;
					if (!Cc || Tc > 2.8 || !S.Guard.IsValid()) EndBoulderCam(G, 0.f);
					else
					{
						const float a = (float)(Tc / 2.8); const FVector Ey = S.GuardEye;
						const FVector At = Ey + S.GuardFwd * S.GuardH * FMath::Lerp(1.6f, 1.25f, a) + FVector(0, 0, S.GuardH * FMath::Lerp(0.12f, 0.04f, a));
						Cc->SetActorLocationAndRotation(At, (Ey - FVector(0, 0, S.GuardH * 0.18f) - At).Rotation());
						if (UCameraComponent* Cp2 = Cc->GetCameraComponent()) Cp2->SetFieldOfView(FMath::Lerp(58.f, 50.f, a));
					}
				}
				AZoogiBall* Co = S.Core.Get();
				if (Co && S.Result == 0)
				{
					if (Co->bOut)
					{
						S.Result = 1; S.FallAt = FPlatformTime::Seconds();
						if (UZoogiFunSys* Fc = UZoogiFunSys::Get(G)) Fc->PublicCallout(TEXT("RING OUT! THE COURT TITAN FALLS!"), TEXT("CHAPTER 1 RAID CLEAR"), FLinearColor(1.f, 0.82f, 0.2f), 2.4f, 1.1f);
						UE_LOG(LogZoogi, Log, TEXT("DRILL raid: the titan core was knocked off the court"));
					}
					else if (G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Rolling && S.CoreHitTurn != G->TurnCounter)
					{
						const float Reach = ZoogiConst::ZoogiRadius * (1.f + Co->GetActorScale3D().X) + 18.f;
						if (FVector::Dist(H->BallLocation(), Co->BallLocation()) < Reach && (H->GetBallVelocity() - Co->GetBallVelocity()).Size() > 120.f) { S.CoreHitTurn = G->TurnCounter; CoreHit(G, 1, false); }
					}
					static const bool bRaidAuto = FParse::Param(FCommandLine::Get(), TEXT("ZoogiRaidAuto")); // test: a hit every one of your turns
					if (bRaidAuto && S.Result == 0 && G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 2.5f && S.AutoTurn != G->TurnCounter) { S.AutoTurn = G->TurnCounter; CoreHit(G, 1, false); G->TakeShotDelayed(TEXT("raid_titan_hit"), 0.35f); }
				}
			}
		}
		if (bShock && S.Result == 0)
		{
			if (G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming)
			{
				if (UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G)) if (const FZoogiCardPlayerState* Ps = CS->Rules().Player(0)) if (Ps->Energy < 4) CS->AddEnergyNow(0, 4 - Ps->Energy);
				static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("ZoogiDrillAuto"));
				if (bAuto && G->PhaseTime > 0.7f && S.AutoTurn != G->TurnCounter) { S.AutoTurn = G->TurnCounter; UE_LOG(LogZoogi, Log, TEXT("DRILL test: auto ENERGY SHOCKWAVE")); ZoogiSkills::SelfCast(G, FName(TEXT("energy_shockwave"))); }
			}
			for (AZoogiOrb* O : G->Orbs) if (O && O->bOut && !S.Counted.Contains(O))
			{
				S.Counted.Add(O);
				if (G->ActivePlayer != 0) continue; // only what you blast on your own turn counts
				++S.Blasts;
				G->PublicPopup(FString::Printf(TEXT("BLASTED! %d/%d"), S.Blasts, S.Need), H->BallLocation() + FVector(0, 0, 230.f), FLinearColor(0.45f, 0.85f, 1.f));
				UE_LOG(LogZoogi, Log, TEXT("DRILL shock: orb blasted off %d/%d"), S.Blasts, S.Need);
				if (S.Blasts >= S.Need) S.Result = 1;
			}
			return;
		}
		if (bShock) return;
		if (S.Kind == FName(TEXT("golem")))
		{
			// b381: the gate golem's face close-up when the battle starts ("I do not move.")
			TickGuard(G);
			if (!S.bGolemIntro && G->Phase == EZoogiPhase::Aiming && G->ActivePlayer == 0) { S.bGolemIntro = true; StartBoulderCam(G, FaceDir()); SetDil(G, 1.f); }
			if (GCam.bOn)
			{
				ACameraActor* C = GCam.Cam.Get(); const double T = FPlatformTime::Seconds() - GCam.T0;
				if (!C || T > 2.4) EndBoulderCam(G, 0.f); // b382: a straight cut back (the blend went through the lava guardian = black frames)
				else
				{
					const float R = ZoogiConst::ZoogiRadius * 2.2f; const float a = (float)(T / 2.4);
					if (S.Guard.IsValid())
					{	// b382: the lava guardian's face first - it towers over the court
						const FVector Ey = S.GuardEye;
						const FVector At = Ey + S.GuardFwd * S.GuardH * FMath::Lerp(1.45f, 1.15f, a) + FVector(0, 0, S.GuardH * FMath::Lerp(0.32f, 0.2f, a)); // up over the gate, the whole face in frame
						C->SetActorLocationAndRotation(At, (Ey - At).Rotation());
					}
					else
					{
					const FVector Bp = B->BallLocation();
					const FVector At = Bp + FaceDir() * R * FMath::Lerp(3.8f, 2.8f, a) + FVector(0, 0, R * FMath::Lerp(0.4f, 0.15f, a));
					C->SetActorLocationAndRotation(At, (Bp + FVector(0, 0, R * 0.1f) - At).Rotation());
					}
					if (UCameraComponent* Cc = C->GetCameraComponent()) Cc->SetFieldOfView(FMath::Lerp(55.f, 46.f, a));
				}
			}
			// its turn: none - it does not move
			if (G->ActivePlayer == B->PlayerIndex && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.4f && S.SkipTurn != G->TurnCounter) { S.SkipTurn = G->TurnCounter; G->SkillEndsTurn(); UE_LOG(LogZoogi, Log, TEXT("DRILL golem: the golem does not move (turn skipped)")); }
			// your turn: always enough SP for FIRE METEORS
			if (G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming)
			{
				if (UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G)) if (const FZoogiCardPlayerState* Ps = CS->Rules().Player(0)) if (Ps->Energy < 3) CS->AddEnergyNow(0, 3 - Ps->Energy);
				static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("ZoogiDrillAuto"));
				if (bAuto && G->PhaseTime > 0.8f && S.AutoTurn != G->TurnCounter) { S.AutoTurn = G->TurnCounter; UE_LOG(LogZoogi, Log, TEXT("DRILL test: auto FIRE METEORS")); ZoogiSkills::AwakenCastAt(G, H, FName(TEXT("fire_meteors")), B->BallLocation()); } // test: dropped right on the golem
			}
			if (UStaticMeshComponent* F = S.Face.Get()) { static float Off = [](){ float v = 0.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiGolemYaw="), v); return v; }(); /* b381: the lava golem's face is the mesh +Y like the boulder's */ F->SetWorldRotation(FRotator(0.f, S.FaceYaw + Off, 0.f)); }
			if (B->Sphere && B->Sphere->IsSimulatingPhysics()) { const FVector V = B->GetBallVelocity(); if (V.Z > 0.f) B->Sphere->SetPhysicsLinearVelocity(FVector(V.X, V.Y, 0.f)); }
			const float Sp = B->GetBallVelocity().Size2D();
			if (Sp > 80.f && !S.bGolemMoving && G->ActivePlayer == 0)
			{	// a meteor hit: the stone slab slides back hard (a roll can't do this - it is hundreds of times your weight)
				S.bGolemMoving = true;
				const FVector V = B->GetBallVelocity();
				if (B->Sphere) B->Sphere->SetPhysicsLinearVelocity(V.GetSafeNormal2D() * FMath::Clamp(Sp * 0.9f, 260.f, 340.f));
				ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.8f, 0.9f);
			}
			if (S.bGolemMoving && B->Sphere && B->Sphere->IsSimulatingPhysics())
			{	// stone grinding on stone: it slides ~2-3 m and stops (the ball code would let it roll on)
				const float Dg = FMath::Min(0.05f, B->GetWorld()->GetDeltaSeconds());
				const FVector V = B->GetBallVelocity();
				const float Ns = FMath::Min(340.f, FMath::Max(0.f, V.Size2D() - 160.f * Dg)); // each meteor kicks again - never faster than a heavy slide
				B->Sphere->SetPhysicsLinearVelocity(V.GetSafeNormal2D() * Ns * FMath::Max(0.f, 1.f - 1.6f * Dg) + FVector(0, 0, FMath::Min(V.Z, 0.f)));
				B->Sphere->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
			if (B->bOut) { S.Result = 1; UE_LOG(LogZoogi, Log, TEXT("DRILL golem: shoved off the edge!")); return; }
			if (S.bGolemMoving && Sp < 40.f)
			{
				S.bGolemMoving = false;
				const float D = FVector::Dist2D(B->BallLocation(), S.GolemRest);
				if (D > 60.f)
				{
					++S.Pushes; S.GolemRest = B->BallLocation();
					G->PublicPopup(FString::Printf(TEXT("THE GOLEM MOVES! %d/%d"), S.Pushes, S.Need), B->BallLocation() + FVector(0, 0, 340.f), FLinearColor(1.f, 0.6f, 0.2f));
					ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 1.f, 0.8f); ZoogiFeel::TryCameraShake(0.6f, G->GetWorld());
					UE_LOG(LogZoogi, Log, TEXT("DRILL golem: shoved %.0f cm - %d/%d"), D, S.Pushes, S.Need);
					if (S.Pushes >= S.Need) S.Result = 1;
				}
			}
			return;
		}
		if (bReact)
		{	// a free REACTION pick every turn of yours (the drill is about using it, not saving crystals)
			if (G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming && S.FreeTurn != G->TurnCounter && G->PhaseTime > 0.2f) { S.FreeTurn = G->TurnCounter; ZoogiRedirect::GrantFree(0, 3); }
			return;
		}
		if (bSlash) return; // rolling off is no fail here - you are back next round; the drill ends on 3 cuts or the last round
		// your turn: always enough SP for the shield (the drill is about timing, not saving up)
		if (G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming)
			if (UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G)) if (const FZoogiCardPlayerState* Ps = CS->Rules().Player(0)) if (Ps->Energy < 3) CS->AddEnergyNow(0, 3 - Ps->Energy);
		// test: the (CPU) human puts the shield up every turn
		static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("ZoogiDrillAutoShield"));
		if (bAuto && G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.6f && S.ShieldTurn != G->TurnCounter && !ZoogiSkills::IsShielded(H))
		{
			S.ShieldTurn = G->TurnCounter;
			UE_LOG(LogZoogi, Log, TEXT("DRILL test: auto WOOD SHIELD (turn %d)"), G->TurnCounter);
			ZoogiSkills::Execute(G, H, FName(TEXT("wood_shield")));
		}
		// test (-ZoogiDrillShieldAfterReact): WOOD SHIELD from SUPERPOWER right after a REACTION mid-roll - the roll stops, turn over
		static const bool bAfterReact = FParse::Param(FCommandLine::Get(), TEXT("ZoogiDrillShieldAfterReact"));
		if (bAfterReact && G->ActivePlayer == 0 && G->Phase == EZoogiPhase::Rolling && ZoogiRedirect::Combo() >= 1 && !ZoogiRedirect::Picking() && S.ShieldTurn != G->TurnCounter && !ZoogiSkills::IsShielded(H))
		{
			S.ShieldTurn = G->TurnCounter;
			UE_LOG(LogZoogi, Log, TEXT("DRILL test: SUPERPOWER after REACTION x%d -> %s"), ZoogiRedirect::Combo(), ZoogiSignature::Use(G, H, TEXT("test after reaction")) ? TEXT("WOOD SHIELD") : TEXT("refused"));
		}
		// b379: the boulder is not a player - no aiming show, it just rolls at you as soon as your shot settles
		if (G->ActivePlayer == 1 && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.5f && S.LaunchTurn != G->TurnCounter && !B->bOut)
		{
			S.LaunchTurn = G->TurnCounter;
			FVector2D Dir; float Frac = 0.8f;
			if (G->Arena && FVector::Dist2D(B->BallLocation(), H->BallLocation()) < 1800.f && B->Sphere)
			{	// every attack is a long run-up: the boulder rolls back out to the far side first (hidden by the face close-up)
				const FVector C = G->Arena->GetActorLocation(); const float Rk = G->Arena->GetKnockoffRadius();
				FVector Away = (B->BallLocation() - H->BallLocation()).GetSafeNormal2D(); if (Away.IsNearlyZero()) Away = (C - H->BallLocation()).GetSafeNormal2D();
				FVector P = H->BallLocation() + Away * 2400.f;
				FVector Pc = P - C; Pc.Z = 0.f; if (Pc.Size() > Rk * 0.8f) P = C + Pc.GetSafeNormal() * Rk * 0.8f;
				P.Z = B->BallLocation().Z;
				B->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector); B->Sphere->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				B->Sphere->SetWorldLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
				UE_LOG(LogZoogi, Log, TEXT("DRILL shield: the boulder rolls back for a run-up (%.0f cm away)"), FVector::Dist2D(P, H->BallLocation()));
			}
			if (OverrideCPU(G, B, Dir, Frac))
			{
				B->AimYaw = FVector(Dir, 0.f).Rotation().Yaw; S.FaceYaw = B->AimYaw; // the face turns to you at once
				G->SetAim(true, FVector(Dir, 0.f) * (ZoogiConst::FullPull * Frac / ZoogiConst::DragScale));
				G->ReleaseAim();
				BuildingInPath(G, B->BallLocation(), H->BallLocation());
				ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.9f, 0.85f);
				StartBoulderCam(G, FVector(Dir, 0.f));
				UE_LOG(LogZoogi, Log, TEXT("DRILL shield: the boulder rolls on its own (%.0f%%)"), Frac * 100.f);
			}
		}
		TickBoulderCam(G, B, H);
		TickBoulderBody(G, B, H);
		TickRuins(G, B);
		// the boulder's roll: the first contact with you is the test
		if (G->ActivePlayer == 1 && G->Phase == EZoogiPhase::Rolling && S.HitTurn != G->TurnCounter)
		{
			const float D = FVector::Dist2D(H->BallLocation(), B->BallLocation());
			const bool bSh = ZoogiSkills::IsShielded(H);
			if (D < (1.f + BoulderK()) * ZoogiConst::ZoogiRadius + (bSh ? 130.f : 20.f) && B->GetBallVelocity().Size2D() > 120.f) // the wooden dome stops it further out
			{
				S.HitTurn = G->TurnCounter;
				const FVector Up = H->BallLocation() + FVector(0, 0, 200.f);
				if (bSh)
				{
					++S.Blocks;
					G->PublicPopup(FString::Printf(TEXT("BLOCKED! %d/%d"), S.Blocks, S.Need), Up, FLinearColor(0.55f, 0.9f, 0.35f));
					ZoogiUtil::PlaySfx(G, TEXT("HitCrack"), 1.f, 0.7f);
					AZoogiFX::Spawn(G->GetWorld(), (H->BallLocation() + B->BallLocation()) * 0.5f, FLinearColor(0.75f, 0.55f, 0.3f), 220.f, 0.4f, false, 10.f);
					UE_LOG(LogZoogi, Log, TEXT("DRILL shield: BLOCKED %d/%d"), S.Blocks, S.Need);
					if (S.Blocks >= S.Need) S.Result = 1;
				}
				else
				{	// no shield: the boulder flattens you - you get thrown hard
					const FVector Dir = (H->BallLocation() - B->BallLocation()).GetSafeNormal2D();
					if (H->Sphere) { H->Sphere->WakeAllRigidBodies(); H->Sphere->SetPhysicsLinearVelocity(Dir * 2400.f + FVector(0, 0, 250.f)); }
					G->PublicPopup(TEXT("SMASHED! SHIELD UP BEFORE IT ROLLS"), Up, FLinearColor(1.f, 0.3f, 0.2f));
					UE_LOG(LogZoogi, Log, TEXT("DRILL shield: smashed (no shield)"));
				}
			}
		}
		if (H->bOut) { S.Result = -1; UE_LOG(LogZoogi, Log, TEXT("DRILL shield: you were knocked out")); }
	}
}
