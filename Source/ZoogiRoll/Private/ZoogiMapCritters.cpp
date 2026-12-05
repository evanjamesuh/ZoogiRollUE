// b390: see ZoogiCritters.h
#include "ZoogiMapCritters.h"
#include "ZoogiHaptics.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiArena.h"
#include "ZoogiFX.h"
#include "ZoogiTypes.h"
#include "ZoogiGuide.h"
#include "ZoogiFilm.h"
#include "ZoogiFeel.h"
#include "ZoogiCardSubsystem.h"
#include "ZoogiPlayerController.h"
#include "ZoogiEpisodeCameraDirector.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/Package.h"

namespace ZoogiMapCritters
{
	namespace
	{
		// one creature. Mode: 0 going to an orb, 1 holding it (buried / carried / lifted / clinging / shielding / passing), 2 knocked flying,
		// 3 gone for a while (Wait seconds), 4 chasing a decoy (imps), 5 sealed (wisps)
		struct FCrit
		{
			TWeakObjectPtr<AActor> A, Extra; TWeakObjectPtr<AZoogiOrb> Orb;
			int32 Mode = 3, Bounces = 0, Pair = -1;
			FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector, Home = FVector::ZeroVector;
			float T = 0.f, Ph = 0.f, Wait = 0.f, Pass = 0.f; bool bWave = false; // b427: an imp of the swarm
		};
		struct FState
		{
			FName Kind = NAME_None; bool bSetup = false, bIntro = false; TWeakObjectPtr<AZoogiGameMode> G;
			TArray<FCrit> C; TArray<TWeakObjectPtr<AZoogiOrb>> Locked;
			FVector Decoy = FVector::ZeroVector; int32 DecoyUntil = -1, SealUntil = -1, HumanTurn = -1, ComboTurn = -1, Turns = 0, FWTurn = -1;
			bool bFire = false, bWater = false;
			// b427 (Evan Dec 2: "half as many imps as there are orbs ... a swarm from a far coming and you need to act fast as more and more come")
			int32 Waves = 0, Steals = 0; bool bSwarm = false, bSwarmOver = false, bGrabCam = false; FVector SwarmDir = FVector(1, 0, 0);
		};
		FState S;
		bool Is(const TCHAR* K) { return S.Kind == FName(K); }
		struct FCam { TWeakObjectPtr<ACameraActor> Cam; double T0 = 0.0; float Len = 0.f; int32 Kind = 0; TWeakObjectPtr<AActor> Follow; FVector At = FVector::ZeroVector, Side = FVector(1, 0, 0), From = FVector::ZeroVector, To2 = FVector::ZeroVector; bool bOn = false; };
		FCam GCam;
		float FloorZ(AZoogiGameMode* G) { for (const AZoogiBall* B : G->Balls) if (B && !B->bOut && !B->IsHidden()) return B->BallLocation().Z - ZoogiConst::ZoogiRadius; return G->Arena ? G->Arena->GetActorLocation().Z : 0.f; }
		FVector Ctr(AZoogiGameMode* G) { return G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector; }
		float Rk(AZoogiGameMode* G) { return G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f; }
		void SetDil(AZoogiGameMode* G, float D) { if (G && G->GetWorld()) UGameplayStatics::SetGlobalTimeDilation(G->GetWorld(), D); }
		void EndCam(AZoogiGameMode* G)
		{
			if (!GCam.bOn) return;
			GCam.bOn = false; SetDil(G, 1.f);
			ACameraActor* Cm = GCam.Cam.Get();
			APlayerController* Pc = G && G->GetWorld() ? G->GetWorld()->GetFirstPlayerController() : nullptr;
			if (Cm && Pc && Pc->GetViewTarget() == Cm)
			{
				AActor* Back = nullptr;
				if (const AZoogiPlayerController* Z = Cast<AZoogiPlayerController>(Pc)) Back = (AActor*)Z->MainCam();
				Pc->SetViewTargetWithBlend(Back ? Back : Pc->GetPawn(), 0.35f, VTBlend_Cubic);
			}
			if (Cm) Cm->SetLifeSpan(0.9f);
			GCam.Cam.Reset();
		}
		void StartCam(AZoogiGameMode* G, int32 Kind, float Len, const FVector& At, const FVector& Side, AActor* Follow, float Dil)
		{
			static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoCritterCam"));
			if (bOff || GCam.bOn || !G || !G->GetWorld()) return;
			UWorld* W = G->GetWorld(); APlayerController* Pc = W->GetFirstPlayerController(); if (!Pc) return;
			if (UZoogiEpisodeCameraDirector* CD = UZoogiEpisodeCameraDirector::Get(G)) CD->StopAllShots(true);
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACameraActor* Cm = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(), Sp); if (!Cm) return;
			if (UCameraComponent* Cc = Cm->GetCameraComponent()) { Cc->SetFieldOfView(55.f); Cc->SetConstraintAspectRatio(false); }
			FVector Sd = Side.GetSafeNormal2D(); if (Sd.IsNearlyZero()) Sd = FVector(1, 0, 0);
			GCam.Cam = Cm; GCam.bOn = true; GCam.T0 = FPlatformTime::Seconds(); GCam.Len = Len; GCam.Kind = Kind; GCam.At = At; GCam.Side = Sd; GCam.Follow = Follow;
			Pc->SetViewTargetWithBlend(Cm, 0.f);
			SetDil(G, Dil);
		}
		void TickCam(AZoogiGameMode* G)
		{
			if (!GCam.bOn) return;
			ACameraActor* Cm = GCam.Cam.Get(); const float Tc = (float)(FPlatformTime::Seconds() - GCam.T0);
			if (!Cm || Tc > GCam.Len) { EndCam(G); return; }
			const float a = Tc / GCam.Len, E = a * a * (3.f - 2.f * a);
			FVector Foc = GCam.At; if (AActor* F = GCam.Follow.Get()) if (!F->IsHidden()) Foc = F->GetActorLocation();
			FVector At2;
			if (GCam.Kind == 3) At2 = FMath::Lerp(GCam.From, GCam.To2, E); // b427: the swarm shot - dollies out toward the imps running in from afar
			else if (GCam.Kind == 1) At2 = Foc + GCam.Side.RotateAngleAxis(-40.f + 80.f * E, FVector::UpVector) * FMath::Lerp(420.f, 250.f, E) + FVector(0.f, 0.f, FMath::Lerp(150.f, 80.f, E));
			else { if (Tc > 0.7f) SetDil(G, 1.f); At2 = Foc + GCam.Side * FMath::Lerp(560.f, 820.f, E) + FVector(0.f, 0.f, FMath::Lerp(220.f, 420.f, E)); }
			Cm->SetActorLocationAndRotation(At2, (Foc + FVector(0.f, 0.f, 30.f) - At2).Rotation());
		}

		// ---- looks: a ball body with parts (horns / spikes / eyes / antenna) in each map's colours
		struct FLook { FLinearColor Body, Glow, Eye; float R = 20.f; float Rough = 0.6f; int32 Style = 0; /* 0 horns, 1 beetle, 2 wisp, 3 bot, 4 sprite, 5 leech, 6 mote */ };
		UMaterialInstanceDynamic* Keep(UMaterialInstanceDynamic* M) { return M; }
		AActor* Make(UWorld* W, const FLook& L)
		{
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, FVector(0, 0, -5000.f), FVector(L.R * 2.f / 100.f)), Sp);
			if (!A) return nullptr;
			UStaticMeshComponent* Body = A->GetStaticMeshComponent();
			Body->SetMobility(EComponentMobility::Movable); Body->SetCollisionEnabled(ECollisionEnabled::NoCollision); Body->SetCastShadow(false);
			UStaticMesh* Sph = ZoogiUtil::BasicShape(TEXT("Sphere")); UStaticMesh* Cone = ZoogiUtil::BasicShape(TEXT("Cone")); UStaticMesh* Cube = ZoogiUtil::BasicShape(TEXT("Cube")); UStaticMesh* Cyl = ZoogiUtil::BasicShape(TEXT("Cylinder"));
			const bool bGlowBody = L.Style == 2 || L.Style == 4 || L.Style == 6;
			Body->SetStaticMesh(L.Style == 3 ? Cube : Sph);
			Body->SetMaterial(0, bGlowBody ? Keep(ZoogiUtil::GlowMID(A, L.Body, 6.f)) : Keep(ZoogiUtil::SurfaceMID(A, L.Body, L.Rough)));
			UMaterialInstanceDynamic* Gm = Keep(ZoogiUtil::GlowMID(A, L.Glow, 5.f)); UMaterialInstanceDynamic* Em = Keep(ZoogiUtil::GlowMID(A, L.Eye, 8.f));
			auto Part = [&](UStaticMesh* Mm, const FVector& Lc, const FRotator& R, const FVector& Sc, UMaterialInterface* Mt)
			{
				UStaticMeshComponent* Pc = NewObject<UStaticMeshComponent>(A);
				Pc->SetStaticMesh(Mm); Pc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Pc->SetCastShadow(false);
				Pc->SetupAttachment(Body); Pc->SetRelativeLocation(Lc); Pc->SetRelativeRotation(R); Pc->SetRelativeScale3D(Sc); Pc->SetMaterial(0, Mt); Pc->RegisterComponent();
			};
			switch (L.Style)
			{
			case 0: for (int32 sd = -1; sd <= 1; sd += 2) Part(Cone, FVector(-5.f, sd * 26.f, 45.f), FRotator(0.f, 0.f, sd * 25.f), FVector(0.18f, 0.18f, 0.45f), Gm); Part(Sph, FVector(22.f, 0.f, -12.f), FRotator::ZeroRotator, FVector(0.62f), Gm); break;
			case 1: Part(Sph, FVector(-8.f, 0.f, 18.f), FRotator::ZeroRotator, FVector(1.05f, 0.95f, 0.6f), Gm); for (int32 sd = -1; sd <= 1; sd += 2) Part(Cone, FVector(46.f, sd * 12.f, 6.f), FRotator(-90.f, 0.f, 0.f), FVector(0.1f, 0.1f, 0.4f), Gm); break; // shell + mandibles
			case 3: Part(Cyl, FVector(0.f, 0.f, 70.f), FRotator::ZeroRotator, FVector(0.06f, 0.06f, 0.5f), Gm); Part(Sph, FVector(0.f, 0.f, 98.f), FRotator::ZeroRotator, FVector(0.2f), Em); Part(Cube, FVector(46.f, 0.f, 10.f), FRotator::ZeroRotator, FVector(0.1f, 0.8f, 0.25f), Em); break; // antenna + visor
			case 5: for (int32 k = 0; k < 3; ++k) Part(Sph, FVector(-40.f - 30.f * k, 0.f, -10.f * k), FRotator::ZeroRotator, FVector(0.8f - 0.18f * k), Body->GetMaterial(0)); break; // a tail of segments
			default: break;
			}
			if (L.Style == 0 || L.Style == 1 || L.Style == 5) for (int32 sd = -1; sd <= 1; sd += 2) Part(Sph, FVector(42.f, sd * 15.f, 14.f), FRotator::ZeroRotator, FVector(0.18f), Em);
			if (L.Style == 2 || L.Style == 6) Part(Sph, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.6f), Keep(ZoogiUtil::FxMID(A, L.Glow, 1.2f))); // soft halo
			return A;
		}
		FLook LookFor()
		{
			FLook L;
			if (Is(TEXT("scarabs"))) { L.Body = ZoogiUtil::Hex(TEXT("#6B4A1E")); L.Glow = FLinearColor(0.95f, 0.75f, 0.25f); L.Eye = FLinearColor(0.4f, 1.f, 0.9f); L.R = 36.f; L.Rough = 0.3f; L.Style = 1; }
			else if (Is(TEXT("imps"))) { L.Body = ZoogiUtil::Hex(TEXT("#5A2614")); L.Glow = FLinearColor(1.f, 0.35f, 0.05f); L.Eye = FLinearColor(1.f, 0.85f, 0.2f); L.R = 34.f; L.Rough = 0.85f; L.Style = 0; }
			else if (Is(TEXT("wisps"))) { L.Body = FLinearColor(0.75f, 0.45f, 1.f); L.Glow = FLinearColor(0.55f, 0.3f, 1.f); L.Eye = L.Body; L.R = 24.f; L.Style = 2; }
			else if (Is(TEXT("bots"))) { L.Body = ZoogiUtil::Hex(TEXT("#22253A")); L.Glow = FLinearColor(0.2f, 0.95f, 1.f); L.Eye = FLinearColor(1.f, 0.2f, 0.85f); L.R = 36.f; L.Rough = 0.35f; L.Style = 3; }
			else if (Is(TEXT("sprites"))) { L.Body = FLinearColor(1.f, 0.5f, 0.1f); L.Glow = L.Body; L.Eye = L.Body; L.R = 22.f; L.Style = 4; }
			else if (Is(TEXT("leeches"))) { L.Body = ZoogiUtil::Hex(TEXT("#1A0F26")); L.Glow = FLinearColor(0.6f, 0.1f, 0.9f); L.Eye = FLinearColor(0.85f, 0.2f, 1.f); L.R = 26.f; L.Rough = 0.4f; L.Style = 5; }
			else { L.Body = FLinearColor(0.95f, 0.9f, 1.f); L.Glow = FLinearColor(0.6f, 0.4f, 1.f); L.Eye = L.Body; L.R = 20.f; L.Style = 6; }
			return L;
		}
		// ---- shared helpers
		bool Taken(const AZoogiOrb* O) { for (const FCrit& Cr : S.C) if (Cr.Orb.Get() == O && (Cr.Mode == 0 || Cr.Mode == 1)) return true; return false; }
		AZoogiOrb* FreeOrb(AZoogiGameMode* G, const FVector& From, float MaxD = 1e9f)
		{
			AZoogiOrb* Best = nullptr; float Bd = MaxD;
			for (AZoogiOrb* O : G->Orbs) { if (!O || O->bOut || O->IsHidden() || Taken(O)) continue; const float D = FVector::Dist2D(O->OrbLocation(), From); if (D < Bd) { Bd = D; Best = O; } }
			return Best;
		}
		void Lock(AZoogiOrb* O, bool bOn)
		{
			if (!O || !O->Sphere) return;
			if (bOn) { if (!S.Locked.Contains(O)) S.Locked.Add(O); O->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector); O->Sphere->SetSimulatePhysics(false); }
			else { S.Locked.Remove(O); O->Sphere->SetSimulatePhysics(true); O->Sphere->WakeAllRigidBodies(); }
		}
		void Free(FCrit& Cr, const FVector& Push)
		{
			AZoogiOrb* O = Cr.Orb.Get(); Cr.Orb.Reset();
			if (AActor* X = Cr.Extra.Get()) X->SetActorHiddenInGame(true);
			if (!O) return;
			if (O->Sphere) O->Sphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Lock(O, false);
			if (O->Sphere) O->Sphere->SetPhysicsLinearVelocity(Push);
		}
		void Hide(FCrit& Cr, float Wait) { Cr.Mode = 3; Cr.T = 0.f; Cr.Wait = Wait; Cr.Bounces = 0; if (AActor* A = Cr.A.Get()) { A->SetActorHiddenInGame(true); A->SetActorLocation(FVector(0, 0, -5000.f)); } if (AActor* X = Cr.Extra.Get()) X->SetActorHiddenInGame(true); }
		void Knock(AZoogiGameMode* G, FCrit& Cr, const FVector& Dir, const FVector& OrbPush)
		{
			Free(Cr, OrbPush);
			Cr.Mode = 2; Cr.T = 0.f; Cr.Bounces = 0; Cr.Vel = Dir.GetSafeNormal2D() * FMath::FRandRange(900.f, 1300.f) + FVector(0.f, 0.f, FMath::FRandRange(550.f, 800.f));
		}
		void Show(FCrit& Cr) { if (AActor* A = Cr.A.Get()) { A->SetActorHiddenInGame(false); A->SetActorLocation(Cr.Pos); } }
		FVector EdgePoint(AZoogiGameMode* G, float K) { const float Ang = FMath::FRandRange(0.f, 2.f * PI); FVector P = Ctr(G) + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * Rk(G) * K; P.Z = FloorZ(G); return P; }
		FVector CourtPoint(AZoogiGameMode* G)
		{
			for (int32 k = 0; k < 40; ++k)
			{
				const float Ang = FMath::FRandRange(0.f, 2.f * PI), D = FMath::Sqrt(FMath::FRand()) * Rk(G) * 0.7f;
				FVector P = Ctr(G) + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * D; P.Z = FloorZ(G);
				if (G->Arena && G->Arena->IsOffCourt(FVector2D(P))) continue;
				bool bBad = false; for (const AZoogiBall* B : G->Balls) if (B && !B->bOut && FVector::Dist2D(B->BallLocation(), P) < 220.f) bBad = true;
				if (!bBad) return P;
			}
			return Ctr(G);
		}
		AZoogiBall* Human(AZoogiGameMode* G) { for (AZoogiBall* B : G->Balls) if (B && !B->bCPU) return B; return G->Balls.Num() ? G->Balls[0].Get() : nullptr; }
		void Pop(AZoogiGameMode* G, const TCHAR* Tx, const FVector& At, const FLinearColor& Cl) { G->PublicPopup(Tx, At + FVector(0, 0, 220.f), Cl); }
		// flying after a hit: bounce twice, then gone for a while
		bool TickFly(AZoogiGameMode* G, FCrit& Cr, float Dt, float Fz, float Wait)
		{
			if (Cr.Mode != 2) return false;
			AActor* A = Cr.A.Get(); if (!A) return true;
			Cr.Vel.Z -= 1800.f * Dt; Cr.Pos += Cr.Vel * Dt;
			if (Cr.Pos.Z < Fz && Cr.Vel.Z < 0.f) { Cr.Pos.Z = Fz; if (++Cr.Bounces <= 2) { Cr.Vel.Z *= -0.4f; Cr.Vel.X *= 0.6f; Cr.Vel.Y *= 0.6f; } else { Hide(Cr, Wait); return true; } }
			A->SetActorLocation(Cr.Pos); A->AddActorWorldRotation(FRotator(600.f * Dt, 450.f * Dt, 0.f));
			return true;
		}
		bool RolledInto(AZoogiGameMode* G, const FVector& P, float R, AZoogiBall*& By)
		{
			for (AZoogiBall* B : G->Balls) if (B && !B->bOut && !B->IsHidden() && B->GetBallVelocity().Size2D() > 160.f && FVector::Dist2D(B->BallLocation(), P) < ZoogiConst::ZoogiRadius + R + 12.f && FMath::Abs(B->BallLocation().Z - P.Z) < 120.f) { By = B; return true; }
			return false;
		}
		void Burst(AZoogiGameMode* G, const FVector& P, const FLinearColor& Cl, const TCHAR* Sfx1, float Pitch) { AZoogiFX::Spawn(G->GetWorld(), P, Cl, 160.f, 0.45f, false, 12.f); ZoogiUtil::PlaySfx(G, Sfx1, 0.8f, Pitch); }

		// ================= per kind =================
		int32 Count() { if (Is(TEXT("imps"))) return 3; if (Is(TEXT("scarabs"))) return 4; if (Is(TEXT("wisps"))) return 3; if (Is(TEXT("bots"))) return 4; if (Is(TEXT("sprites"))) return 4; if (Is(TEXT("leeches"))) return 8; return 4; }
		void Setup(AZoogiGameMode* G)
		{
			S.bSetup = true;
			UWorld* W = G->GetWorld(); if (!W) return;
			const FLook L = LookFor();
			FLook L2 = L; if (Is(TEXT("sprites"))) { L2.Body = FLinearColor(0.15f, 0.55f, 1.f); L2.Glow = L2.Body; L2.Eye = L2.Body; }
			int32 Cn = Count();
			if (Is(TEXT("imps"))) { int32 No = 0; for (const AZoogiOrb* O : G->Orbs) if (O && !O->bOut && !O->IsHidden()) ++No; Cn = FMath::Max(2, No / 2); } // b427: half as many imps as orbs
			for (int32 k = 0; k < Cn; ++k)
			{
				FCrit Cr; Cr.Ph = FMath::FRand(); Cr.A = Make(W, (Is(TEXT("sprites")) && (k % 2)) ? L2 : L);
				if (!Cr.A.IsValid()) continue;
				Cr.Pos = EdgePoint(G, 0.9f) + FVector(0, 0, L.R); Cr.Mode = 3; Cr.Wait = 0.f; Cr.T = 1.f;
				if (Is(TEXT("bots")) || Is(TEXT("sprites"))) Cr.Pair = k / 2;
				S.C.Add(Cr);
			}
			// extras: sand mounds (scarabs), laser beams (bots), shield bubbles (sprites)
			if (Is(TEXT("scarabs")) || Is(TEXT("bots")) || Is(TEXT("sprites")))
				for (int32 k = 0; k < S.C.Num(); ++k)
				{
					if ((Is(TEXT("bots")) || Is(TEXT("sprites"))) && (k % 2)) continue;
					FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					AStaticMeshActor* X = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FVector(0, 0, -5000.f)), Sp); if (!X) continue;
					UStaticMeshComponent* Xm = X->GetStaticMeshComponent(); Xm->SetMobility(EComponentMobility::Movable); Xm->SetCollisionEnabled(ECollisionEnabled::NoCollision); Xm->SetCastShadow(false);
					if (Is(TEXT("scarabs"))) { Xm->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Sphere"))); Xm->SetMaterial(0, ZoogiUtil::SurfaceMID(X, ZoogiUtil::Hex(TEXT("#D9B26A")), 0.95f)); X->SetActorScale3D(FVector(1.5f, 1.5f, 0.45f)); }
					else if (Is(TEXT("bots"))) { Xm->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Cylinder"))); Xm->SetMaterial(0, ZoogiUtil::FxMID(X, FLinearColor(1.f, 0.15f, 0.8f), 2.5f)); }
					else { Xm->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Sphere"))); Xm->SetMaterial(0, ZoogiUtil::FxMID(X, FLinearColor(0.85f, 0.75f, 1.f), 0.6f)); X->SetActorScale3D(FVector(1.3f)); }
					X->SetActorHiddenInGame(true);
					S.C[k].Extra = X;
				}
			UE_LOG(LogZoogi, Log, TEXT("CRITTERS %s: %d creatures"), *S.Kind.ToString(), S.C.Num());
		}
		FLinearColor KindCol() { const FLook L = LookFor(); return L.Glow; }
		const TCHAR* IntroLine()
		{
			if (Is(TEXT("scarabs"))) return TEXT("SAND SCARABS! THEY'RE BURYING THE ORBS");
			if (Is(TEXT("imps"))) return TEXT("CINDER IMPS! THEY'RE STEALING THE ORBS");
			if (Is(TEXT("wisps"))) return TEXT("RUNE WISPS! THE ORBS WON'T STAY PUT");
			if (Is(TEXT("bots"))) return TEXT("GLITCH BOTS! THEY'RE PLAYING KEEP-AWAY");
			if (Is(TEXT("sprites"))) return TEXT("STORM SPRITES! FIRE AND WATER SHIELDS");
			if (Is(TEXT("leeches"))) return TEXT("SHADOW LEECHES! THEY DRAIN YOUR POWER");
			return TEXT("VOID MOTES! THEY'RE LIFTING THE ORBS");
		}
		void SpawnWave(AZoogiGameMode* G, int32 N, bool bFirst)
		{	// b427: a wave of the swarm appears far out past the rim and runs in
			UWorld* W = G->GetWorld(); if (!W || N <= 0) return;
			const FLook L = LookFor(); AActor* Lead = nullptr; FVector Mid = FVector::ZeroVector; int32 Made = 0;
			const FVector Rt(-S.SwarmDir.Y, S.SwarmDir.X, 0.f);
			for (int32 k = 0; k < N; ++k)
			{
				FCrit Cr; Cr.Ph = FMath::FRand(); Cr.A = Make(W, L); if (!Cr.A.IsValid()) continue;
				Cr.bWave = true; Cr.Mode = 0; Cr.T = 0.f;
				Cr.Pos = Ctr(G) + S.SwarmDir * (Rk(G) + FMath::FRandRange(2300.f, 3500.f)) + Rt * FMath::FRandRange(-900.f, 900.f); Cr.Pos.Z = FloorZ(G) + L.R;
				Show(Cr); if (!Lead) Lead = Cr.A.Get(); Mid += Cr.Pos; ++Made; S.C.Add(Cr);
			}
			++S.Waves; if (!Made) return;
			Mid /= (float)Made;
			AZoogiBall* H = Human(G); const FVector Hl = H ? H->BallLocation() : Ctr(G);
			G->PublicPopup(bFirst ? TEXT("IMP SWARM INCOMING!  DROP A DECOY - MORE COME EVERY TURN") : TEXT("MORE IMPS!  DROP A DECOY!"), Hl + FVector(0, 0, 230.f), FLinearColor(1.f, 0.3f, 0.1f));
			ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.9f, 0.8f);
			for (int32 k = 0; k < 5; ++k) AZoogiFX::Spawn(W, Ctr(G) + S.SwarmDir * Rk(G) + Rt * (k - 2) * 260.f + FVector(0, 0, FloorZ(G) - Ctr(G).Z + 60.f), FLinearColor(1.f, 0.3f, 0.05f), 150.f, 0.8f, true, 10.f); // the rim on their side flares
			StartCam(G, 3, bFirst ? 3.8f : 2.2f, Mid, S.SwarmDir, Lead, 1.f);
			if (GCam.bOn && GCam.Kind == 3)
			{
				GCam.From = Hl - S.SwarmDir * 620.f + FVector(0, 0, 300.f); GCam.To2 = Hl - S.SwarmDir * 330.f + FVector(0, 0, 210.f); // over your shoulder, pushing in toward the swarm
				if (ACameraActor* Cm = GCam.Cam.Get()) if (UCameraComponent* Cc = Cm->GetCameraComponent()) Cc->SetFieldOfView(40.f);
			}
			ZoogiFilm::Mark(TEXT("imp_swarm")); ZoogiHaptics::Rumble(0.5f, 0.6f, W, TEXT("imp_swarm")); // b428
			UE_LOG(LogZoogi, Log, TEXT("CRITTERS imps: swarm wave %d (+%d imps, %d in all)"), S.Waves, Made, S.C.Num());
		}
		void OnHumanTurn(AZoogiGameMode* G)
		{	// your turn starts
			++S.Turns;
			if (Is(TEXT("imps")) && !S.bSwarmOver && S.Turns >= 2)
			{	// b427: from your 2nd turn the swarm comes - a new wave every turn until a DECOY goes down (never more imps than orbs)
				int32 Orbs = 0; for (const AZoogiOrb* O : G->Orbs) if (O && !O->bOut && !O->IsHidden()) ++Orbs;
				if (!S.bSwarm)
				{
					S.bSwarm = true; AZoogiBall* H = Human(G);
					FVector D = H ? Ctr(G) - H->BallLocation() : FVector::ZeroVector; D.Z = 0.f;
					if (D.Size() < 150.f) { const float An = FMath::FRandRange(0.f, 2.f * PI); D = FVector(FMath::Cos(An), FMath::Sin(An), 0.f); }
					S.SwarmDir = D.GetSafeNormal(); // from the far side, across the court from you
				}
				SpawnWave(G, FMath::Min(S.Waves == 0 ? 3 : 2, Orbs - S.C.Num()), S.Waves == 0);
			}
			const float Fz = FloorZ(G);
			if (Is(TEXT("wisps")) && S.SealUntil < G->TurnCounter)
			{	// every free wisp teleports an orb
				int32 N = 0;
				for (FCrit& Cr : S.C) if (Cr.Mode == 0 || Cr.Mode == 1)
				{
					TArray<AZoogiOrb*> Os; for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut && !O->IsHidden()) Os.Add(O);
					if (!Os.Num()) break;
					AZoogiOrb* O = Os[FMath::RandRange(0, Os.Num() - 1)];
					Burst(G, O->OrbLocation(), FLinearColor(0.7f, 0.4f, 1.f), TEXT("Zap"), 1.6f);
					FVector P = CourtPoint(G); P.Z = O->OrbLocation().Z;
					O->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics); if (O->Sphere) O->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector);
					Burst(G, P, FLinearColor(0.7f, 0.4f, 1.f), TEXT("Zap"), 1.9f);
					Cr.Home = P + FVector(0, 0, 70.f); ++N;
				}
				if (N) { Pop(G, TEXT("THE WISPS MOVED THE ORBS!"), Ctr(G) + FVector(0, 0, 100.f), FLinearColor(0.75f, 0.5f, 1.f)); UE_LOG(LogZoogi, Log, TEXT("CRITTERS wisps: %d orbs teleported"), N); }
			}
			if (Is(TEXT("leeches")))
			{
				int32 On = 0; for (const FCrit& Cr : S.C) if (Cr.Mode == 1) ++On;
				if (On >= 3) if (UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G)) if (AZoogiBall* H = Human(G))
					if (const FZoogiCardPlayerState* Ps = CS->Rules().Player(H->PlayerIndex)) if (Ps->Energy > 0)
					{ CS->AddEnergyNow(H->PlayerIndex, -1); Pop(G, TEXT("THE LEECHES DRAIN 1 SP!"), H->BallLocation(), FLinearColor(0.7f, 0.2f, 1.f)); UE_LOG(LogZoogi, Log, TEXT("CRITTERS leeches: %d clinging - drain 1 SP"), On); }
			}
			(void)Fz;
		}

		void TickOne(AZoogiGameMode* G, FCrit& Cr, int32 Idx, float Dt, bool bHold)
		{
			AActor* A = Cr.A.Get(); if (!A) return;
			const FLook L = LookFor();
			const float Fz = FloorZ(G) + L.R;
			Cr.T += Dt;
			if (TickFly(G, Cr, Dt, Fz, Is(TEXT("imps")) ? 3.f : 6.f)) return;
			if (Cr.Mode == 3)
			{	// coming back in from the edge
				if (Cr.T < Cr.Wait || bHold) return;
				if (Cr.bWave && S.bSwarmOver) return; // b427: the swarm is broken
				if (Is(TEXT("bots")) && (Idx % 2)) return; // the second bot of a pair waits for the first to set up a lane
				Cr.Pos = EdgePoint(G, 0.9f) + FVector(0, 0, L.R); Cr.Mode = 0; Cr.T = 0.f; Show(Cr);
				return;
			}
			AZoogiBall* By = nullptr;
			const bool bHittable = Is(TEXT("imps")) || Is(TEXT("wisps")) || Is(TEXT("bots"));
			if (bHittable && Cr.Mode != 5 && RolledInto(G, Cr.Pos, L.R, By))
			{	// knocked flying by a roll / REACTION
				const bool bHad = Cr.Orb.IsValid();
				const FVector Dir = By->GetBallVelocity().GetSafeNormal2D();
				Knock(G, Cr, Dir, Dir * 380.f + FVector(0, 0, 120.f));
				Burst(G, Cr.Pos, L.Glow, TEXT("HitCrack"), 1.7f);
				if (Is(TEXT("bots"))) for (FCrit& O2 : S.C) if (&O2 != &Cr && O2.Pair == Cr.Pair && O2.Mode != 2) { Free(O2, FVector::ZeroVector); Hide(O2, 6.f); }
				Pop(G, Is(TEXT("imps")) ? (bHad ? TEXT("IMP DROPPED IT!") : TEXT("IMP DOWN!")) : Is(TEXT("wisps")) ? TEXT("WISP POPPED!") : TEXT("BOT SMASHED!"), Cr.Pos, L.Glow);
				UE_LOG(LogZoogi, Log, TEXT("CRITTERS %s: knocked flying by P%d"), *S.Kind.ToString(), By->PlayerIndex + 1);
				if (!By->bCPU) StartCam(G, 2, 1.3f, Cr.Pos, -Dir, A, 0.35f);
				return;
			}
			if (bHold) { A->SetActorLocation(Cr.Pos); return; }
			FVector To = Cr.Pos; float Spd = 0.f; const float Now = (float)FPlatformTime::Seconds();
			// ---------------- IMPS
			if (Is(TEXT("imps")))
			{
				if (S.DecoyUntil >= G->TurnCounter && Cr.Mode <= 1) { Free(Cr, FVector(0, 0, 60.f)); Cr.Mode = 4; }
				if (Cr.Mode == 4)
				{
					if (S.DecoyUntil < G->TurnCounter)
					{
						Cr.Mode = 0;
						if (Cr.bWave) { FVector Aw = Cr.Pos - Ctr(G); Aw.Z = 0.f; Burst(G, Cr.Pos, L.Glow, TEXT("HitCrack"), 1.5f); Knock(G, Cr, Aw.IsNearlyZero() ? FVector(1, 0, 0) : Aw, FVector::ZeroVector); return; } // b427: the swarm scatters
					}
					To = S.Decoy + FVector(FMath::Cos(Cr.T * 3.f + Cr.Ph * 6.f), FMath::Sin(Cr.T * 3.f + Cr.Ph * 6.f), 0.f) * 110.f; Spd = 260.f;
				}
				if (Cr.Mode == 0)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { O = FreeOrb(G, Cr.Pos); Cr.Orb = O; }
					if (O)
					{
						To = O->OrbLocation(); Spd = FVector::Dist2D(Cr.Pos, Ctr(G)) > Rk(G) ? 760.f : (Cr.bWave ? 190.f : 150.f); // b427: the swarm sprints in from afar
						if (FVector::Dist2D(To, Cr.Pos) < L.R + ZoogiConst::OrbRadius + 6.f && O->GetVelocity().Size2D() < 60.f) { Lock(O, true); Cr.Mode = 1; ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.6f, 0.7f); UE_LOG(LogZoogi, Log, TEXT("CRITTERS imps: an imp grabs an orb")); if (!S.bGrabCam) { S.bGrabCam = true; StartCam(G, 1, 1.9f, Cr.Pos, Ctr(G) - Cr.Pos, A, 0.5f); } /* b427: the first grab gets a close orbit */ }
					}
					else if (FVector::Dist2D(Cr.Pos, Ctr(G)) > Rk(G) * 0.8f) { To = Ctr(G); Spd = 520.f; // b427: no orb free - still comes onto the court
					}
				}
				if (Cr.Mode == 1)
				{
					FVector Out = Cr.Pos - Ctr(G); Out.Z = 0.f; if (Out.IsNearlyZero()) Out = FVector(1, 0, 0); Out.Normalize();
					To = Ctr(G) + Out * Rk(G) * 1.05f; Spd = 95.f;
					AZoogiOrb* O = Cr.Orb.Get();
					if (!O || O->bOut) { Cr.Orb.Reset(); Cr.Mode = 0; }
					else
					{
						O->SetActorLocation(Cr.Pos + FVector(0.f, 0.f, L.R + ZoogiConst::OrbRadius + 4.f));
						if (FVector::Dist2D(Cr.Pos, Ctr(G)) > Rk(G) * 0.97f)
						{
							Free(Cr, Out * 500.f + FVector(0.f, 0.f, 150.f));
							Pop(G, TEXT("AN IMP STOLE AN ORB!"), Cr.Pos, FLinearColor(1.f, 0.35f, 0.15f)); ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.5f, 1.4f);
							UE_LOG(LogZoogi, Log, TEXT("CRITTERS imps: an orb goes into the lava"));
							ZoogiHaptics::Kick(0.5f, G->GetWorld(), TEXT("imp_steal")); if (S.Steals++ < 2) StartCam(G, 2, 1.4f, Cr.Pos, -Out, nullptr, 0.4f); // b427: the first two steals get a slow-motion shot
							Hide(Cr, 3.f); return;
						}
					}
				}
			}
			// ---------------- SCARABS: dig an orb in, sit on the mound
			else if (Is(TEXT("scarabs")))
			{
				if (Cr.Mode == 0)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { O = FreeOrb(G, Cr.Pos); Cr.Orb = O; }
					if (O)
					{
						To = O->OrbLocation(); Spd = 170.f;
						if (FVector::Dist2D(To, Cr.Pos) < L.R + ZoogiConst::OrbRadius + 8.f && O->GetVelocity().Size2D() < 60.f)
						{	// bury it: sunk into the sand under a mound, your marble rolls straight over
							Lock(O, true); if (O->Sphere) O->Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
							FVector P = O->OrbLocation(); P.Z = FloorZ(G) + ZoogiConst::OrbRadius * 0.35f; O->SetActorLocation(P);
							if (AActor* X = Cr.Extra.Get()) { X->SetActorHiddenInGame(false); X->SetActorLocation(FVector(P.X, P.Y, FloorZ(G) + 10.f)); }
							Cr.Mode = 1; Burst(G, P, FLinearColor(0.9f, 0.75f, 0.45f), TEXT("Debris"), 1.4f);
							UE_LOG(LogZoogi, Log, TEXT("CRITTERS scarabs: an orb is buried"));
						}
					}
				}
				if (Cr.Mode == 1) { if (AZoogiOrb* O = Cr.Orb.Get()) { To = O->OrbLocation() + FVector(0, 0, 50.f); Cr.Pos = FMath::VInterpTo(Cr.Pos, To, Dt, 4.f); A->SetActorLocation(Cr.Pos + FVector(0, 0, FMath::Abs(FMath::Sin(Now * 6.f + Cr.Ph * 4.f)) * 4.f)); A->SetActorRotation(FRotator(0.f, Now * 40.f + Cr.Ph * 360.f, 0.f)); return; } else Cr.Mode = 0; }
			}
			// ---------------- WISPS: drift round the orbs; sealed = still and dim
			else if (Is(TEXT("wisps")))
			{
				if (S.SealUntil >= G->TurnCounter) { Cr.Mode = 5; A->SetActorLocation(Cr.Pos); return; }
				if (Cr.Mode == 5 || Cr.Mode == 0) Cr.Mode = 1;
				if (Cr.Home.IsZero()) { if (AZoogiOrb* O = FreeOrb(G, Cr.Pos)) Cr.Home = O->OrbLocation() + FVector(0, 0, 70.f); else Cr.Home = Ctr(G) + FVector(0, 0, 70.f); }
				const FVector Tgt = Cr.Home + FVector(FMath::Cos(Now * 1.4f + Cr.Ph * 6.f), FMath::Sin(Now * 1.4f + Cr.Ph * 6.f), 0.f) * 120.f;
				Cr.Pos = FMath::VInterpTo(Cr.Pos, FVector(Tgt.X, Tgt.Y, FloorZ(G) + 60.f + 15.f * FMath::Sin(Now * 3.f + Cr.Ph * 5.f)), Dt, 2.f);
				A->SetActorLocation(Cr.Pos); return;
			}
			// ---------------- BOTS: a pair passes an orb back and forth on a laser
			else if (Is(TEXT("bots")))
			{
				FCrit* Mate = nullptr; for (FCrit& O2 : S.C) if (&O2 != &Cr && O2.Pair == Cr.Pair) Mate = &O2;
				if (Idx % 2) { if (Cr.Mode == 1 && Mate) { A->SetActorLocation(Cr.Pos); } return; } // the second bot just stands where it was put
				if (Cr.Mode == 0)
				{	// walk in, grab an orb, set up a lane across it
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { O = FreeOrb(G, Cr.Pos); Cr.Orb = O; }
					if (O)
					{
						To = O->OrbLocation(); Spd = 220.f;
						if (FVector::Dist2D(To, Cr.Pos) < L.R + ZoogiConst::OrbRadius + 10.f && Mate)
						{
							Lock(O, true);
							const FVector Mid = O->OrbLocation(); FVector Ax = (Mid - Ctr(G)).GetSafeNormal2D().RotateAngleAxis(90.f, FVector::UpVector); if (Ax.IsNearlyZero()) Ax = FVector(0, 1, 0);
							Cr.Pos = Mid - Ax * 260.f; Cr.Pos.Z = FloorZ(G) + L.R; Cr.Home = Mid + Ax * 260.f; Cr.Home.Z = Cr.Pos.Z;
							Mate->Pos = Cr.Home; Mate->Mode = 1; Show(*Mate); Cr.Mode = 1; Cr.Pass = 0.f;
							Burst(G, Mid, L.Glow, TEXT("Zap"), 1.4f);
							UE_LOG(LogZoogi, Log, TEXT("CRITTERS bots: a pair starts passing an orb"));
						}
					}
				}
				if (Cr.Mode == 1 && Mate)
				{
					AZoogiOrb* O = Cr.Orb.Get();
					if (!O || O->bOut) { Cr.Orb.Reset(); Cr.Mode = 0; Hide(*Mate, 0.f); Mate->Mode = 3; if (AActor* X = Cr.Extra.Get()) X->SetActorHiddenInGame(true); }
					else
					{
						Cr.Pass += Dt;
						const float Cyc = FMath::Fmod(Cr.Pass, 3.2f); float K;
						if (Cyc < 1.2f) K = Cyc / 1.2f; else if (Cyc < 1.6f) K = 1.f; else if (Cyc < 2.8f) K = 1.f - (Cyc - 1.6f) / 1.2f; else K = 0.f;
						const float Ks = K * K * (3.f - 2.f * K);
						FVector P = FMath::Lerp(Cr.Pos, Mate->Pos, Ks); P.Z = FloorZ(G) + ZoogiConst::OrbRadius + 10.f + FMath::Sin(Ks * PI) * 60.f;
						O->SetActorLocation(P);
						// your marble hits the orb in mid-pass: it's yours
						AZoogiBall* Hb = nullptr;
						if (RolledInto(G, P, ZoogiConst::OrbRadius, Hb))
						{
							Free(Cr, Hb->GetBallVelocity() * 0.9f + FVector(0, 0, 100.f)); Cr.Mode = 0; Hide(*Mate, 6.f); Hide(Cr, 6.f);
							Pop(G, TEXT("PASS BROKEN!"), P, L.Glow); Burst(G, P, L.Glow, TEXT("Zap"), 1.2f);
							UE_LOG(LogZoogi, Log, TEXT("CRITTERS bots: P%d breaks the pass"), Hb->PlayerIndex + 1);
							if (!Hb->bCPU) StartCam(G, 2, 1.3f, P, -Hb->GetBallVelocity(), O, 0.35f);
							return;
						}
						if (AActor* X = Cr.Extra.Get())
						{	// the laser lane
							const FVector Ma = (Cr.Pos + Mate->Pos) * 0.5f, D = Mate->Pos - Cr.Pos;
							X->SetActorHiddenInGame(false); X->SetActorLocation(Ma + FVector(0, 0, 8.f));
							X->SetActorRotation(FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator()); X->SetActorScale3D(FVector(0.05f, 0.05f, D.Size() / 100.f));
						}
						A->SetActorLocation(Cr.Pos + FVector(0, 0, FMath::Abs(FMath::Sin(Now * 5.f)) * 3.f)); A->SetActorRotation(FRotator(0.f, (Mate->Pos - Cr.Pos).Rotation().Yaw, 0.f));
						if (AActor* Ma2 = Mate->A.Get()) Ma2->SetActorRotation(FRotator(0.f, (Cr.Pos - Mate->Pos).Rotation().Yaw, 0.f));
						return;
					}
				}
			}
			// ---------------- SPRITES: a fire + water pair circles an orb inside a bubble
			else if (Is(TEXT("sprites")))
			{
				FCrit* Lead = &Cr; if (Idx % 2) for (FCrit& O2 : S.C) if (&O2 != &Cr && O2.Pair == Cr.Pair) Lead = &O2;
				if (Idx % 2)
				{	// the water sprite follows its fire partner
					if (Lead->Mode == 1 && Lead->Orb.IsValid()) { Cr.Mode = 1; const FVector C0 = Lead->Orb->OrbLocation(); Cr.Pos = C0 + FVector(FMath::Cos(Now * 4.f + PI), FMath::Sin(Now * 4.f + PI), 0.f) * 70.f + FVector(0, 0, 30.f); Show(Cr); }
					else if (Lead->Mode == 0) { Cr.Mode = 0; Cr.Pos = FMath::VInterpTo(Cr.Pos, Lead->Pos + FVector(0, 50, 0), Dt, 5.f); Show(Cr); }
					else { Cr.Mode = 3; if (AActor* Ax = Cr.A.Get()) Ax->SetActorHiddenInGame(true); }
					return;
				}
				if (Cr.Mode == 0)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { O = FreeOrb(G, Cr.Pos); Cr.Orb = O; }
					if (O)
					{
						To = O->OrbLocation(); Spd = 260.f;
						if (FVector::Dist2D(To, Cr.Pos) < 90.f && O->GetVelocity().Size2D() < 60.f) { Lock(O, true); Cr.Mode = 1; Burst(G, To, FLinearColor(1.f, 0.6f, 0.4f), TEXT("Zap"), 1.1f); UE_LOG(LogZoogi, Log, TEXT("CRITTERS sprites: an orb is shielded")); }
					}
				}
				if (Cr.Mode == 1)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { Free(Cr, FVector::ZeroVector); Cr.Mode = 0; return; }
					const FVector C0 = O->OrbLocation();
					Cr.Pos = C0 + FVector(FMath::Cos(Now * 4.f), FMath::Sin(Now * 4.f), 0.f) * 70.f + FVector(0, 0, 30.f); A->SetActorLocation(Cr.Pos);
					if (AActor* X = Cr.Extra.Get()) { X->SetActorHiddenInGame(false); X->SetActorLocation(C0); }
					AZoogiBall* Hb = nullptr;
					if (RolledInto(G, C0, 70.f, Hb) && S.ComboTurn != G->TurnCounter * 10 + Cr.Pair)
					{	// a roll just bounces off the bubble
						S.ComboTurn = G->TurnCounter * 10 + Cr.Pair;
						if (!Hb->bCPU) Pop(G, TEXT("SHIELDED! FIRE + WATER TOGETHER"), C0, FLinearColor(1.f, 0.7f, 0.4f));
						ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.9f, 1.4f);
						if (Hb->Sphere) Hb->Sphere->SetPhysicsLinearVelocity((Hb->BallLocation() - C0).GetSafeNormal2D() * 500.f);
					}
					return;
				}
			}
			// ---------------- LEECHES: cling to an orb, pulse
			else if (Is(TEXT("leeches")))
			{
				if (Cr.Mode == 0)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { O = FreeOrb(G, Cr.Pos, Rk(G) * 0.8f); Cr.Orb = O; }
					if (O) { To = O->OrbLocation(); Spd = 200.f; if (FVector::Dist2D(To, Cr.Pos) < L.R + ZoogiConst::OrbRadius + 6.f) { Lock(O, true); Cr.Mode = 1; ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.5f, 0.6f); UE_LOG(LogZoogi, Log, TEXT("CRITTERS leeches: a leech clings to an orb")); } }
				}
				if (Cr.Mode == 1)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { Free(Cr, FVector::ZeroVector); Cr.Mode = 0; return; }
					const FVector C0 = O->OrbLocation(); const FVector Off = FVector(FMath::Cos(Cr.Ph * 6.28f), FMath::Sin(Cr.Ph * 6.28f), 0.4f).GetSafeNormal() * (ZoogiConst::OrbRadius + L.R * 0.6f);
					Cr.Pos = C0 + Off; A->SetActorLocation(Cr.Pos); A->SetActorRotation((-Off).Rotation());
					A->SetActorScale3D(FVector(L.R * 2.f / 100.f * (1.f + 0.12f * FMath::Sin(Now * 5.f + Cr.Ph * 7.f))));
					return;
				}
			}
			// ---------------- MOTES: lift an orb into the air
			else
			{
				if (Cr.Mode == 0)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { O = FreeOrb(G, Cr.Pos); Cr.Orb = O; }
					if (O) { To = O->OrbLocation(); Spd = 240.f; if (FVector::Dist2D(To, Cr.Pos) < 60.f && O->GetVelocity().Size2D() < 60.f) { Lock(O, true); Cr.Mode = 1; Cr.T = 0.f; Burst(G, To, FLinearColor(0.8f, 0.7f, 1.f), TEXT("Zap"), 2.f); UE_LOG(LogZoogi, Log, TEXT("CRITTERS motes: an orb is lifted")); } }
				}
				if (Cr.Mode == 1)
				{
					AZoogiOrb* O = Cr.Orb.Get(); if (!O || O->bOut) { Free(Cr, FVector::ZeroVector); Cr.Mode = 0; return; }
					FVector P = O->OrbLocation(); const float Up = FloorZ(G) + ZoogiConst::OrbRadius + FMath::Min(1.f, Cr.T / 1.5f) * 280.f + 12.f * FMath::Sin(Now * 2.f + Cr.Ph * 6.f);
					P.Z = Up; O->SetActorLocation(P);
					Cr.Pos = P + FVector(FMath::Cos(Now * 3.f + Cr.Ph * 6.f), FMath::Sin(Now * 3.f + Cr.Ph * 6.f), 0.f) * 55.f + FVector(0, 0, -30.f); A->SetActorLocation(Cr.Pos);
					return;
				}
			}
			if (Spd > 0.f)
			{
				FVector D = To - Cr.Pos; D.Z = 0.f; const float Ln = D.Size();
				if (Ln > 1.f) { Cr.Pos += D / Ln * FMath::Min(Ln, Spd * Dt); A->SetActorRotation(FRotator(0.f, D.Rotation().Yaw, 0.f)); }
			}
			const bool bFloat = Is(TEXT("sprites")) || Is(TEXT("motes")) || Is(TEXT("wisps"));
			Cr.Pos.Z = bFloat ? FloorZ(G) + 70.f + 12.f * FMath::Sin(Now * 3.f + Cr.Ph * 5.f) : Fz + FMath::Abs(FMath::Sin(Cr.T * 12.f + Cr.Ph * 5.f)) * (Cr.Mode == 1 ? 4.f : 10.f);
			if (Cr.bWave)
			{	// b427: out past the rim the swarm comes leaping in over the rocks, trailing cinders (so it shows from the court)
				const float Be = FVector::Dist2D(Cr.Pos, Ctr(G)) - Rk(G);
				if (Be > 0.f) { Cr.Pos.Z += 100.f + Be * 0.3f + 60.f * FMath::Abs(FMath::Sin(Cr.T * 7.f + Cr.Ph * 5.f)); if (FMath::FRand() < 0.35f) AZoogiFX::Spawn(G->GetWorld(), Cr.Pos, FLinearColor(1.f, 0.35f, 0.05f), 70.f, 0.55f, false, 10.f); }
			}
			A->SetActorLocation(Cr.Pos);
		}
	}

	void Arm(FName Kind)
	{
		for (FCrit& Cr : S.C) { if (AZoogiOrb* O = Cr.Orb.Get()) if (O->Sphere) { O->Sphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); O->Sphere->SetSimulatePhysics(true); } if (AActor* A = Cr.A.Get()) A->Destroy(); if (AActor* X = Cr.Extra.Get()) X->Destroy(); }
		for (TWeakObjectPtr<AZoogiOrb>& Lo : S.Locked) if (AZoogiOrb* O = Lo.Get()) if (O->Sphere) O->Sphere->SetSimulatePhysics(true);
		if (S.G.IsValid()) EndCam(S.G.Get());
		S = FState(); S.Kind = Kind;
		if (Kind != NAME_None) UE_LOG(LogZoogi, Log, TEXT("CRITTERS armed: %s"), *Kind.ToString());
	}
	bool On() { return S.Kind != NAME_None; }
	bool CamActive() { return GCam.bOn; }
	void OnDecoy(AZoogiGameMode* G, const FVector& P, int32 Until)
	{
		if (!Is(TEXT("imps")) || !G) return;
		S.Decoy = P; S.DecoyUntil = Until;
		if (S.bSwarm) { S.bSwarm = false; S.bSwarmOver = true; UE_LOG(LogZoogi, Log, TEXT("CRITTERS imps: the decoy breaks the swarm (%d waves came)"), S.Waves); } // b427
		ZoogiHaptics::Kick(0.6f, G->GetWorld(), TEXT("imp_decoy")); ZoogiFilm::Mark(TEXT("imp_decoy")); EndCam(G); StartCam(G, 1, 2.8f, P, FVector(1, 0, 0), nullptr, 0.6f); // b427: a low orbit round the decoy as every imp drops its orb and rushes it
		G->PublicPopup(TEXT("THE IMPS CHASE THE DECOY!"), P + FVector(0, 0, 240.f), FLinearColor(1.f, 0.6f, 0.2f));
		UE_LOG(LogZoogi, Log, TEXT("CRITTERS imps: a decoy - every imp drops its orb and chases it"));
	}
	void OnSkill(AZoogiGameMode* G, AZoogiBall* Caster, FName Id, const FVector& At)
	{
		if (S.Kind == NAME_None || !G || !Caster) return;
		const FVector Me = Caster->BallLocation();
		auto Win = [&](const TCHAR* Tx, const FVector& P) { G->PublicPopup(Tx, P + FVector(0, 0, 240.f), KindCol()); if (!Caster->bCPU) StartCam(G, 2, 1.5f, P, Me - P, nullptr, 0.4f); };
		if (Is(TEXT("scarabs")) && Id == FName(TEXT("water_cannon")))
		{	// the water washes every mound along its line away
			int32 N = 0; FVector Last = At;
			for (FCrit& Cr : S.C) if (Cr.Mode == 1) if (AZoogiOrb* O = Cr.Orb.Get())
			{
				const FVector P = O->OrbLocation();
				const float D = FMath::PointDistToSegment(FVector(P.X, P.Y, 0.f), FVector(Me.X, Me.Y, 0.f), FVector(At.X, At.Y, 0.f) + (FVector(At.X, At.Y, 0.f) - FVector(Me.X, Me.Y, 0.f)).GetSafeNormal() * 300.f);
				if (D > 260.f) continue;
				FVector Up = P; Up.Z = FloorZ(G) + ZoogiConst::OrbRadius + 2.f; O->SetActorLocation(Up);
				Knock(G, Cr, (P - Me), FVector(0, 0, 250.f)); ++N; Last = P;
				Burst(G, P, FLinearColor(0.5f, 0.8f, 1.f), TEXT("Dash"), 1.f);
			}
			if (N) Win(N > 1 ? TEXT("WASHED OUT! THE ORBS ARE BACK") : TEXT("WASHED OUT!"), Last);
			UE_LOG(LogZoogi, Log, TEXT("CRITTERS scarabs: water cannon uncovers %d orbs"), N);
		}
		else if (Is(TEXT("wisps")) && Id == FName(TEXT("rune_seal")))
		{
			S.SealUntil = G->TurnCounter + 2 * FMath::Max(2, G->Balls.Num());
			for (FCrit& Cr : S.C) if (AActor* A = Cr.A.Get()) Burst(G, A->GetActorLocation(), FLinearColor(0.6f, 0.3f, 1.f), TEXT("Zap"), 0.8f);
			Win(TEXT("WISPS SEALED - THE ORBS STAY PUT"), Ctr(G));
			UE_LOG(LogZoogi, Log, TEXT("CRITTERS wisps: sealed until turn %d"), S.SealUntil);
		}
		else if (Is(TEXT("bots")) && Id == FName(TEXT("orb_relay")))
		{	// intercept the pass nearest the target
			FCrit* Best = nullptr; float Bd = 1e9f;
			for (FCrit& Cr : S.C) if (Cr.Mode == 1 && Cr.Orb.IsValid()) { const float D = FVector::Dist2D(Cr.Orb->OrbLocation(), At); if (D < Bd) { Bd = D; Best = &Cr; } }
			if (Best)
			{
				AZoogiOrb* O = Best->Orb.Get(); const FVector P = O->OrbLocation();
				FVector Out = (P - Ctr(G)).GetSafeNormal2D(); if (Out.IsNearlyZero()) Out = (P - Me).GetSafeNormal2D();
				Free(*Best, Out * 1300.f + FVector(0, 0, 150.f));
				for (FCrit& O2 : S.C) if (O2.Pair == Best->Pair) Hide(O2, 6.f);
				Win(TEXT("INTERCEPTED!"), P);
				UE_LOG(LogZoogi, Log, TEXT("CRITTERS bots: orb relay intercepts a pass"));
			}
		}
		else if (Is(TEXT("sprites")) && (Id == FName(TEXT("fire_meteors")) || Id == FName(TEXT("water_cannon"))))
		{	// fire and water in the same turn = steam: every shield bursts
			const int32 Tk = G->TurnCounter;
			if (S.FWTurn != Tk * 100 + Caster->PlayerIndex) { S.FWTurn = Tk * 100 + Caster->PlayerIndex; S.bFire = false; S.bWater = false; }
			if (Id == FName(TEXT("fire_meteors"))) S.bFire = true; else S.bWater = true;
			if (S.bFire && S.bWater)
			{
				int32 N = 0; FVector Last = Ctr(G);
				for (int32 k = 0; k < S.C.Num(); ++k) if ((k % 2) == 0 && S.C[k].Mode == 1) if (AZoogiOrb* O = S.C[k].Orb.Get())
				{
					Last = O->OrbLocation(); Free(S.C[k], FVector(0, 0, 200.f)); Knock(G, S.C[k], Last - Me, FVector::ZeroVector); if (S.C.IsValidIndex(k + 1)) Knock(G, S.C[k + 1], Me - Last, FVector::ZeroVector);
					AZoogiFX::Spawn(G->GetWorld(), Last, FLinearColor(0.95f, 0.95f, 1.f), 260.f, 0.8f, false, 16.f); ++N;
				}
				if (N) { ZoogiUtil::PlaySfx(G, TEXT("Dash"), 1.f, 0.7f); Win(TEXT("STEAM BURST! SHIELDS DOWN"), Last); }
				UE_LOG(LogZoogi, Log, TEXT("CRITTERS sprites: fire + water - %d shields burst"), N);
				S.bFire = S.bWater = false;
			}
		}
		else if (Is(TEXT("leeches")) && Id == FName(TEXT("energy_shockwave")))
		{
			int32 N = 0;
			for (FCrit& Cr : S.C) if (Cr.Mode == 0 || Cr.Mode == 1) if (FVector::Dist2D(Cr.Pos, At) < 520.f) { Knock(G, Cr, Cr.Pos - At, FVector::ZeroVector); ++N; }
			if (N) Win(*FString::Printf(TEXT("%d LEECHES BLASTED OFF!"), N), At);
			UE_LOG(LogZoogi, Log, TEXT("CRITTERS leeches: shockwave blasts %d off"), N);
		}
	}
	void OnShowtime(AZoogiGameMode* G)
	{
		if (!Is(TEXT("motes")) || !G) return;
		int32 N = 0;
		for (FCrit& Cr : S.C) if (Cr.Mode == 1 || Cr.Mode == 0) { if (Cr.Orb.IsValid()) ++N; Knock(G, Cr, Cr.Pos - Ctr(G), FVector(0, 0, -300.f)); }
		G->PublicPopup(TEXT("SHOWTIME! THE ORBS COME DOWN"), Ctr(G) + FVector(0, 0, 300.f), FLinearColor(0.8f, 0.7f, 1.f));
		UE_LOG(LogZoogi, Log, TEXT("CRITTERS motes: showtime drops %d orbs"), N);
	}
	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (S.Kind == NAME_None || !G) return;
		S.G = G;
		if (G->Phase == EZoogiPhase::Menu) return;
		if (!S.bSetup) { if (G->Phase == EZoogiPhase::Aiming && G->Orbs.Num()) Setup(G); return; }
		UWorld* W = G->GetWorld(); if (!W) return;
		const float Dt = FMath::Min(W->GetDeltaSeconds(), 0.05f);
		const bool bHold = ZoogiGuide::Active() || G->Phase == EZoogiPhase::GameOver;
		AZoogiBall* Act = G->GetActiveBall();
		static const bool bCtI = FParse::Param(FCommandLine::Get(), TEXT("ZoogiCritterTest"));
		if (Act && (!Act->bCPU || (bCtI && Act->PlayerIndex == 0)) && G->Phase == EZoogiPhase::Aiming && S.HumanTurn != G->TurnCounter) { S.HumanTurn = G->TurnCounter; OnHumanTurn(G); } // b427: the test's P1 is a CPU
		if (!S.bIntro && Act && (!Act->bCPU || (bCtI && G->TurnCounter >= 2)) && G->Phase == EZoogiPhase::Aiming && S.C.Num())
		{
			S.bIntro = true;
			int32 Fi = 0; for (int32 k = 0; k < S.C.Num(); ++k) if (S.C[k].Mode <= 1) { Fi = k; break; }
			StartCam(G, 1, 2.6f, S.C[Fi].Pos, Ctr(G) - S.C[Fi].Pos, S.C[Fi].A.Get(), 1.f);
			G->PublicPopup(IntroLine(), Act->BallLocation() + FVector(0, 0, 230.f), KindCol());
			UE_LOG(LogZoogi, Log, TEXT("CRITTERS %s: intro shot"), *S.Kind.ToString());
		}
		{	// test (-ZoogiCritterTest): on P1's 3rd turn the counter goes off once (story CPUs never cast)
			static const bool bCt = FParse::Param(FCommandLine::Get(), TEXT("ZoogiCritterTest"));
			static int32 P1Turns = 0, LastT = -1, Fired = -1;
			if (bCt && Act && Act->PlayerIndex == 0 && G->Phase == EZoogiPhase::Aiming && LastT != G->TurnCounter) { LastT = G->TurnCounter; ++P1Turns; }
			if (bCt && Act && Act->PlayerIndex == 0 && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 0.3f && P1Turns >= (Is(TEXT("imps")) ? 3 : 2) && Fired < 0) // b427: imps - the swarm gets two waves in first
			{
				Fired = G->TurnCounter;
				FVector Tg = Ctr(G); for (const FCrit& Cr : S.C) if (Cr.Mode == 1) { Tg = Cr.Orb.IsValid() ? Cr.Orb->OrbLocation() : Cr.Pos; break; }
				UE_LOG(LogZoogi, Log, TEXT("CRITTERS test: the counter for %s"), *S.Kind.ToString());
				if (Is(TEXT("imps"))) OnDecoy(G, Act->BallLocation(), G->TurnCounter + 2);
				else if (Is(TEXT("motes"))) OnShowtime(G);
				else if (Is(TEXT("sprites"))) { OnSkill(G, Act, FName(TEXT("fire_meteors")), Tg); OnSkill(G, Act, FName(TEXT("water_cannon")), Tg); }
				else OnSkill(G, Act, FName(Is(TEXT("scarabs")) ? TEXT("water_cannon") : Is(TEXT("wisps")) ? TEXT("rune_seal") : Is(TEXT("bots")) ? TEXT("orb_relay") : TEXT("energy_shockwave")), Tg);
			}
		}
		TickCam(G);
		for (int32 k = 0; k < S.C.Num(); ++k) TickOne(G, S.C[k], k, Dt, bHold);
	}
}
