// b362: ambient creatures on every arena - see ZoogiCritters.h
#include "ZoogiCritters.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiBall.h"
#include "ZoogiTypes.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiCritters
{
	namespace
	{
		enum class EK : uint8 { Ground, Air, Drift, Pass, Jumper, Crowd };
		struct FC
		{
			TWeakObjectPtr<AActor> A; TWeakObjectPtr<USceneComponent> Body, P1, P2;
			TArray<TWeakObjectPtr<USceneComponent>> Bits; TArray<FVector> BitP, BitV; // Drift particles
			EK K = EK::Ground; int32 Sp = 0; uint8 S = 0;
			FVector Pos = FVector::ZeroVector, From = FVector::ZeroVector, To = FVector::ZeroVector, Home = FVector::ZeroVector;
			float Yaw = 0.f, T = 0.f, Dur = 1.f, Ph = 0.f, Rad = 0.f, H = 0.f, Spd = 1.f, Wait = 0.f, Boost = 0.f, Flap = 0.f;
		};
		TArray<FC> Cs;
		TWeakObjectPtr<AZoogiGameMode> GG; int32 MatchKey = -1; float FloorZ = 0.f, CourtR = 1500.f; FVector Ctr = FVector::ZeroVector;
		TArray<bool> WasOut; float CheerT = 0.f;
		FRandomStream R(11);

		bool On(const AZoogiGameMode* G)
		{
			static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoCritters"));
			return !bOff && G && G->Arena;
		}
		UStaticMesh* Shape(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet); }
		USceneComponent* Part(AActor* A, USceneComponent* Parent, const TCHAR* Mesh, const FVector& Loc, const FVector& Scl, const FRotator& Rot, const FLinearColor& Col, bool bShadow = true)
		{
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(A);
			M->SetStaticMesh(Shape(Mesh)); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetGenerateOverlapEvents(false);
			M->SetupAttachment(Parent); M->SetRelativeLocation(Loc); M->SetRelativeScale3D(Scl); M->SetRelativeRotation(Rot);
			M->SetCastShadow(bShadow);
			if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
				if (UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, M)) { D->SetVectorParameterValue(TEXT("Color"), Col); M->SetMaterial(0, D); }
			M->RegisterComponent();
			return M;
		}
		USceneComponent* Pivot(AActor* A, USceneComponent* Parent, const FVector& Loc)
		{
			USceneComponent* P = NewObject<USceneComponent>(A); P->SetupAttachment(Parent); P->SetRelativeLocation(Loc); P->RegisterComponent(); return P;
		}
		AActor* NewActor(UWorld* W, const FVector& At, USceneComponent*& Body)
		{
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(At), Sp);
			if (!A) return nullptr;
			USceneComponent* Root = NewObject<USceneComponent>(A); A->SetRootComponent(Root); Root->RegisterComponent(); A->SetActorLocation(At);
			Body = NewObject<USceneComponent>(A); Body->SetupAttachment(Root); Body->RegisterComponent();
			return A;
		}
		FLinearColor C(int32 r, int32 g, int32 b) { return FLinearColor::FromSRGBColor(FColor(r, g, b)); }

		// ---- the species (shapes in cm, x forward, z up)
		enum ESp : int32 { Butterfly, Rabbit, Firefly, Penguin, Snow, FireBat, Ember, Salamander, Jelly, CometFish, ShootStar, Carpet, Caravan,
			Scarab, Bat, Wisp, KoiDrone, Drone, Dummy, Crane, Petal, Koi };
		FC Build(UWorld* W, int32 Sp, const FVector& At)
		{
			FC F; F.Sp = Sp; F.Pos = At; F.Home = At; F.Ph = R.FRandRange(0.f, 6.28f);
			USceneComponent* B = nullptr; AActor* A = NewActor(W, At, B);
			if (!A) return F;
			F.A = A; F.Body = B;
			auto Wings = [&](const FVector& Off, const FVector& Scl, const FLinearColor& Col, float Span)
			{
				for (int32 s = -1; s <= 1; s += 2)
				{
					USceneComponent* Pv = Pivot(A, B, FVector(Off.X, Off.Y * s, Off.Z));
					Part(A, Pv, TEXT("Cube"), FVector(0.f, Span * 0.5f * s, 0.f), Scl, FRotator::ZeroRotator, Col);
					(s < 0 ? F.P1 : F.P2) = Pv;
				}
			};
			switch (Sp)
			{
			case Butterfly: { const FLinearColor Wc = R.FRand() < 0.5f ? C(255, 150, 30) : (R.FRand() < 0.5f ? C(90, 170, 255) : C(250, 230, 60));
				Part(A, B, TEXT("Cylinder"), FVector::ZeroVector, FVector(0.04f, 0.04f, 0.22f), FRotator(90.f, 0, 0), C(30, 20, 20));
				Wings(FVector(0, 2, 0), FVector(0.22f, 0.26f, 0.01f), Wc, 26.f); F.K = EK::Air; break; }
			case Rabbit: { const FLinearColor Fc = R.FRand() < 0.5f ? C(235, 230, 220) : C(150, 110, 80);
				Part(A, B, TEXT("Sphere"), FVector(0, 0, 18), FVector(0.42f, 0.3f, 0.3f), FRotator::ZeroRotator, Fc);
				Part(A, B, TEXT("Sphere"), FVector(20, 0, 32), FVector(0.24f, 0.22f, 0.22f), FRotator::ZeroRotator, Fc);
				Part(A, B, TEXT("Sphere"), FVector(18, 6, 52), FVector(0.06f, 0.08f, 0.22f), FRotator(0, 0, 10), Fc);
				Part(A, B, TEXT("Sphere"), FVector(18, -6, 52), FVector(0.06f, 0.08f, 0.22f), FRotator(0, 0, -10), Fc);
				Part(A, B, TEXT("Sphere"), FVector(-22, 0, 22), FVector(0.1f), FRotator::ZeroRotator, C(250, 250, 250));
				Part(A, B, TEXT("Sphere"), FVector(30, 5, 36), FVector(0.03f), FRotator::ZeroRotator, C(10, 10, 10));
				Part(A, B, TEXT("Sphere"), FVector(30, -5, 36), FVector(0.03f), FRotator::ZeroRotator, C(10, 10, 10));
				F.K = EK::Ground; F.Spd = 260.f; break; }
			case Penguin:
				Part(A, B, TEXT("Sphere"), FVector(0, 0, 30), FVector(0.36f, 0.34f, 0.55f), FRotator::ZeroRotator, C(20, 24, 40));
				Part(A, B, TEXT("Sphere"), FVector(8, 0, 28), FVector(0.26f, 0.28f, 0.45f), FRotator::ZeroRotator, C(245, 245, 250));
				Part(A, B, TEXT("Sphere"), FVector(2, 0, 62), FVector(0.24f), FRotator::ZeroRotator, C(20, 24, 40));
				Part(A, B, TEXT("Cone"), FVector(16, 0, 62), FVector(0.06f, 0.06f, 0.1f), FRotator(-90.f, 0, 0), C(255, 160, 20));
				Part(A, B, TEXT("Sphere"), FVector(12, 6, 68), FVector(0.03f), FRotator::ZeroRotator, C(250, 250, 250));
				Part(A, B, TEXT("Sphere"), FVector(12, -6, 68), FVector(0.03f), FRotator::ZeroRotator, C(250, 250, 250));
				Part(A, B, TEXT("Cube"), FVector(6, 9, 2), FVector(0.14f, 0.07f, 0.02f), FRotator::ZeroRotator, C(255, 160, 20));
				Part(A, B, TEXT("Cube"), FVector(6, -9, 2), FVector(0.14f, 0.07f, 0.02f), FRotator::ZeroRotator, C(255, 160, 20));
				Wings(FVector(0, 15, 36), FVector(0.06f, 0.18f, 0.3f), C(20, 24, 40), 6.f);
				F.K = EK::Ground; F.Spd = 120.f; break;
			case Salamander:
				Part(A, B, TEXT("Sphere"), FVector(0, 0, 8), FVector(0.45f, 0.14f, 0.1f), FRotator::ZeroRotator, C(255, 110, 20));
				Part(A, B, TEXT("Sphere"), FVector(24, 0, 9), FVector(0.14f, 0.12f, 0.09f), FRotator::ZeroRotator, C(255, 110, 20));
				Part(A, B, TEXT("Cone"), FVector(-34, 0, 7), FVector(0.07f, 0.07f, 0.3f), FRotator(90.f, 0, 0), C(40, 20, 20));
				for (int32 s = -1; s <= 1; s += 2) for (int32 f = -1; f <= 1; f += 2) Part(A, B, TEXT("Cylinder"), FVector(10.f * f, 9.f * s, 4), FVector(0.03f, 0.03f, 0.08f), FRotator(0, 0, 50.f * s), C(40, 20, 20));
				Part(A, B, TEXT("Sphere"), FVector(28, 4, 13), FVector(0.025f), FRotator::ZeroRotator, C(255, 240, 60));
				Part(A, B, TEXT("Sphere"), FVector(28, -4, 13), FVector(0.025f), FRotator::ZeroRotator, C(255, 240, 60));
				F.K = EK::Ground; F.Spd = 380.f; break;
			case Scarab:
				Part(A, B, TEXT("Sphere"), FVector(0, 0, 8), FVector(0.3f, 0.22f, 0.13f), FRotator::ZeroRotator, C(30, 90, 110));
				Part(A, B, TEXT("Sphere"), FVector(16, 0, 7), FVector(0.1f, 0.12f, 0.08f), FRotator::ZeroRotator, C(15, 40, 50));
				Part(A, B, TEXT("Cube"), FVector(0, 0, 13), FVector(0.005f, 0.2f, 0.02f), FRotator::ZeroRotator, C(220, 180, 60));
				for (int32 s = -1; s <= 1; s += 2) for (int32 f = -1; f <= 1; f += 1) Part(A, B, TEXT("Cylinder"), FVector(8.f * f, 11.f * s, 3), FVector(0.015f, 0.015f, 0.07f), FRotator(0, 0, 60.f * s), C(15, 30, 30));
				F.K = EK::Ground; F.Spd = 90.f; break;
			case FireBat: case Bat: { const bool bFire = Sp == FireBat; const FLinearColor Bc = bFire ? C(60, 20, 10) : C(25, 20, 35), Wc = bFire ? C(255, 90, 20) : C(45, 35, 60);
				Part(A, B, TEXT("Sphere"), FVector::ZeroVector, FVector(0.2f, 0.14f, 0.14f), FRotator::ZeroRotator, Bc);
				Part(A, B, TEXT("Cone"), FVector(4, 5, 10), FVector(0.04f, 0.04f, 0.07f), FRotator::ZeroRotator, Bc);
				Part(A, B, TEXT("Cone"), FVector(4, -5, 10), FVector(0.04f, 0.04f, 0.07f), FRotator::ZeroRotator, Bc);
				Wings(FVector(0, 6, 2), FVector(0.22f, 0.36f, 0.01f), Wc, 36.f); F.K = EK::Air; break; }
			case Jelly: { const FLinearColor Jc = R.FRand() < 0.5f ? C(200, 110, 255) : C(110, 220, 255);
				Part(A, B, TEXT("Sphere"), FVector(0, 0, 0), FVector(0.7f, 0.7f, 0.45f), FRotator::ZeroRotator, Jc, false);
				Part(A, B, TEXT("Sphere"), FVector(0, 0, -6), FVector(0.5f, 0.5f, 0.2f), FRotator::ZeroRotator, C(255, 240, 255), false);
				for (int32 k = 0; k < 6; ++k) { const float Ag = k * 60.f; Part(A, B, TEXT("Cylinder"), FVector(FMath::Cos(FMath::DegreesToRadians(Ag)) * 20.f, FMath::Sin(FMath::DegreesToRadians(Ag)) * 20.f, -45), FVector(0.02f, 0.02f, 0.75f), FRotator::ZeroRotator, Jc, false); }
				F.K = EK::Air; break; }
			case CometFish: case KoiDrone: case Koi: { const bool bNeon = Sp == KoiDrone; const FLinearColor Fc = Sp == CometFish ? C(90, 240, 255) : bNeon ? (R.FRand() < 0.5f ? C(255, 60, 200) : C(60, 255, 230)) : (R.FRand() < 0.5f ? C(255, 120, 30) : C(250, 250, 245));
				Part(A, B, TEXT("Sphere"), FVector::ZeroVector, FVector(0.45f, 0.18f, 0.22f), FRotator::ZeroRotator, Fc);
				Part(A, B, TEXT("Cone"), FVector(-30, 0, 0), FVector(0.2f, 0.06f, 0.22f), FRotator(90.f, 0, 0), Fc);
				if (Sp == Koi) Part(A, B, TEXT("Sphere"), FVector(8, 0, 8), FVector(0.2f, 0.12f, 0.08f), FRotator::ZeroRotator, C(255, 120, 30));
				if (Sp == CometFish) Part(A, B, TEXT("Cylinder"), FVector(-70, 0, 0), FVector(0.06f, 0.06f, 0.8f), FRotator(90.f, 0, 0), C(200, 250, 255), false);
				Part(A, B, TEXT("Sphere"), FVector(18, 7, 4), FVector(0.03f), FRotator::ZeroRotator, C(10, 10, 10));
				Part(A, B, TEXT("Sphere"), FVector(18, -7, 4), FVector(0.03f), FRotator::ZeroRotator, C(10, 10, 10));
				F.K = Sp == Koi ? EK::Jumper : EK::Air; break; }
			case Wisp:
				Part(A, B, TEXT("Sphere"), FVector::ZeroVector, FVector(0.3f), FRotator::ZeroRotator, C(255, 225, 140), false);
				Part(A, B, TEXT("Cone"), FVector(-28, 0, 0), FVector(0.22f, 0.22f, 0.5f), FRotator(90.f, 0, 0), C(240, 200, 110), false);
				F.K = EK::Air; break;
			case Crane:
				Part(A, B, TEXT("Sphere"), FVector::ZeroVector, FVector(0.5f, 0.2f, 0.2f), FRotator::ZeroRotator, C(250, 250, 250));
				Part(A, B, TEXT("Cylinder"), FVector(40, 0, 6), FVector(0.04f, 0.04f, 0.4f), FRotator(-80.f, 0, 0), C(250, 250, 250));
				Part(A, B, TEXT("Sphere"), FVector(60, 0, 10), FVector(0.08f), FRotator::ZeroRotator, C(220, 30, 30));
				Part(A, B, TEXT("Cone"), FVector(70, 0, 10), FVector(0.03f, 0.03f, 0.12f), FRotator(-90.f, 0, 0), C(60, 60, 60));
				Part(A, B, TEXT("Cylinder"), FVector(-45, 0, -2), FVector(0.02f, 0.02f, 0.45f), FRotator(80.f, 0, 0), C(40, 40, 40));
				Wings(FVector(0, 8, 4), FVector(0.3f, 0.7f, 0.01f), C(245, 245, 245), 70.f); F.K = EK::Air; break;
			case ShootStar:
				Part(A, B, TEXT("Sphere"), FVector::ZeroVector, FVector(0.4f), FRotator::ZeroRotator, C(255, 255, 220), false);
				Part(A, B, TEXT("Cylinder"), FVector(-160, 0, 0), FVector(0.14f, 0.14f, 3.0f), FRotator(90.f, 0, 0), C(255, 240, 160), false);
				F.K = EK::Pass; break;
			case Carpet:
				Part(A, B, TEXT("Cube"), FVector::ZeroVector, FVector(1.6f, 1.0f, 0.03f), FRotator::ZeroRotator, C(190, 30, 50));
				Part(A, B, TEXT("Cube"), FVector(0, 0, 2), FVector(1.3f, 0.7f, 0.01f), FRotator::ZeroRotator, C(240, 190, 60));
				Part(A, B, TEXT("Cube"), FVector(0, 0, 3), FVector(0.8f, 0.4f, 0.01f), FRotator::ZeroRotator, C(30, 60, 150));
				F.K = EK::Pass; break;
			case Caravan:
				for (int32 c = 0; c < 3; ++c)
				{
					const float X = -c * 260.f; const FLinearColor Cc = C(200, 150, 90);
					Part(A, B, TEXT("Sphere"), FVector(X, 0, 130), FVector(1.1f, 0.5f, 0.5f), FRotator::ZeroRotator, Cc);
					Part(A, B, TEXT("Sphere"), FVector(X - 10, 0, 175), FVector(0.45f, 0.4f, 0.4f), FRotator::ZeroRotator, Cc);
					Part(A, B, TEXT("Cylinder"), FVector(X + 60, 0, 170), FVector(0.14f, 0.14f, 0.6f), FRotator(-25.f, 0, 0), Cc);
					Part(A, B, TEXT("Sphere"), FVector(X + 85, 0, 210), FVector(0.22f, 0.16f, 0.16f), FRotator::ZeroRotator, Cc);
					for (int32 l = 0; l < 4; ++l) Part(A, B, TEXT("Cylinder"), FVector(X + (l < 2 ? 35.f : -35.f), (l % 2 ? 18.f : -18.f), 55), FVector(0.08f, 0.08f, 1.1f), FRotator::ZeroRotator, Cc);
					Part(A, B, TEXT("Cube"), FVector(X - 10, 0, 205), FVector(0.5f, 0.6f, 0.08f), FRotator::ZeroRotator, c == 1 ? C(40, 80, 170) : C(170, 40, 60));
				}
				F.K = EK::Pass; break;
			case Drone:
				Part(A, B, TEXT("Cube"), FVector::ZeroVector, FVector(0.35f, 0.35f, 0.15f), FRotator::ZeroRotator, C(30, 30, 45));
				Part(A, B, TEXT("Cube"), FVector(0, 0, -22), FVector(0.25f, 0.25f, 0.25f), FRotator::ZeroRotator, C(220, 160, 80));
				for (int32 k = 0; k < 4; ++k) { const FVector O((k < 2 ? 22.f : -22.f), (k % 2 ? 22.f : -22.f), 8.f); Part(A, B, TEXT("Cylinder"), O, FVector(0.25f, 0.25f, 0.01f), FRotator::ZeroRotator, C(60, 255, 230), false); }
				Part(A, B, TEXT("Sphere"), FVector(18, 0, 0), FVector(0.05f), FRotator::ZeroRotator, C(255, 40, 160), false);
				F.K = EK::Pass; break;
			case Dummy: { const FLinearColor Dc = R.FRand() < 0.5f ? C(210, 170, 110) : C(190, 150, 95);
				Part(A, B, TEXT("Cylinder"), FVector(0, 0, 0), FVector(0.1f, 0.1f, 0.6f), FRotator::ZeroRotator, C(110, 80, 50));
				Part(A, B, TEXT("Sphere"), FVector(0, 0, 70), FVector(0.45f, 0.38f, 0.6f), FRotator::ZeroRotator, Dc);
				Part(A, B, TEXT("Sphere"), FVector(0, 0, 120), FVector(0.3f), FRotator::ZeroRotator, Dc);
				Part(A, B, TEXT("Cube"), FVector(0, 0, 88), FVector(0.01f, 0.4f, 0.05f), FRotator::ZeroRotator, R.FRand() < 0.5f ? C(230, 40, 140) : C(40, 170, 240));
				for (int32 s = -1; s <= 1; s += 2) { USceneComponent* Pv = Pivot(A, B, FVector(0, 22.f * s, 92)); Part(A, Pv, TEXT("Cylinder"), FVector(0, 0, 22), FVector(0.07f, 0.07f, 0.45f), FRotator::ZeroRotator, Dc); (s < 0 ? F.P1 : F.P2) = Pv; }
				Part(A, B, TEXT("Sphere"), FVector(14, 6, 126), FVector(0.04f), FRotator::ZeroRotator, C(10, 10, 10));
				Part(A, B, TEXT("Sphere"), FVector(14, -6, 126), FVector(0.04f), FRotator::ZeroRotator, C(10, 10, 10));
				F.K = EK::Crowd; break; }
			case Firefly: case Snow: case Ember: case Petal:
			{	// a cloud of particles inside one actor
				const int32 N = Sp == Firefly ? 16 : 34;
				const FLinearColor Pc = Sp == Firefly ? C(220, 255, 90) : Sp == Snow ? C(250, 252, 255) : Sp == Ember ? C(255, 120, 30) : C(255, 170, 205);
				const FVector Ps = (Sp == Petal ? FVector(0.08f, 0.06f, 0.01f) : Sp == Snow ? FVector(0.07f) : FVector(0.06f)) * 2.5f; // b362b: bigger
				for (int32 k = 0; k < N; ++k)
				{
					const float Ag = R.FRandRange(0.f, 6.28f), Rr = CourtR * 1.1f * FMath::Sqrt(R.FRand());
					const FVector P(FMath::Cos(Ag) * Rr, FMath::Sin(Ag) * Rr, R.FRandRange(20.f, Sp == Firefly ? 260.f : 900.f));
					F.Bits.Add(Part(A, B, Sp == Petal ? TEXT("Cube") : TEXT("Sphere"), P, Ps, FRotator(R.FRandRange(0.f, 360.f), R.FRandRange(0.f, 360.f), 0.f), Pc, false));
					F.BitP.Add(P);
					F.BitV.Add(FVector(R.FRandRange(-30.f, 30.f), R.FRandRange(-30.f, 30.f), Sp == Snow ? -R.FRandRange(60.f, 110.f) : Sp == Petal ? -R.FRandRange(40.f, 80.f) : Sp == Ember ? R.FRandRange(70.f, 140.f) : R.FRandRange(-12.f, 12.f)));
				}
				F.Pos = FVector(Ctr.X, Ctr.Y, FloorZ); F.K = EK::Drift; break;
			}
			default: break;
			}
			{	// b362b: readable from the game camera (the court is ~4000 cm across)
				float Ks = 1.f;
				switch (Sp) { case Rabbit: Ks = 2.6f; break; case Penguin: Ks = 2.3f; break; case Salamander: Ks = 3.f; break; case Scarab: Ks = 3.4f; break;
					case Butterfly: Ks = 3.f; break; case FireBat: case Bat: Ks = 3.f; break; case Jelly: Ks = 2.2f; break; case CometFish: case KoiDrone: Ks = 2.6f; break;
					case Wisp: Ks = 2.4f; break; case Crane: Ks = 2.2f; break; case ShootStar: Ks = 2.f; break; case Carpet: Ks = 2.2f; break; case Drone: Ks = 2.8f; break;
					case Koi: Ks = 2.8f; break; case Dummy: Ks = 1.7f; break; case Caravan: Ks = 1.6f; break; default: break; }
				A->SetActorScale3D(FVector(Ks));
			}
			A->SetActorLocation(F.Pos);
			return F;
		}

		FVector RingSpot(float R0, float R1) { const float Ag = R.FRandRange(0.f, 6.28f), Rr = CourtR * R.FRandRange(R0, R1); return FVector(Ctr.X + FMath::Cos(Ag) * Rr, Ctr.Y + FMath::Sin(Ag) * Rr, FloorZ); }

		void Add(UWorld* W, int32 Sp, int32 N)
		{
			for (int32 k = 0; k < N; ++k)
			{
				FC F;
				switch (Sp)
				{
				case Rabbit: case Penguin: case Salamander: case Scarab: F = Build(W, Sp, RingSpot(0.35f, 0.8f)); F.Yaw = R.FRandRange(0.f, 360.f); F.Wait = R.FRandRange(0.5f, 3.f); break;
				case Butterfly: F = Build(W, Sp, RingSpot(0.2f, 0.85f) + FVector(0, 0, R.FRandRange(90.f, 220.f))); F.Rad = R.FRandRange(60.f, 160.f); F.Spd = R.FRandRange(0.6f, 1.1f); break;
				case FireBat: case Bat: F = Build(W, Sp, Ctr); F.Rad = CourtR * R.FRandRange(0.5f, 1.0f); F.H = R.FRandRange(250.f, 520.f); F.Spd = R.FRandRange(0.45f, 0.8f) * (R.FRand() < 0.5f ? 1.f : -1.f); break;
				case Jelly: F = Build(W, Sp, Ctr); F.Rad = CourtR * R.FRandRange(0.55f, 1.0f); F.H = R.FRandRange(300.f, 600.f); F.Spd = R.FRandRange(0.06f, 0.12f); break;
				case CometFish: case KoiDrone: F = Build(W, Sp, Ctr); F.Rad = CourtR * R.FRandRange(0.6f, 1.05f); F.H = R.FRandRange(300.f, 650.f); F.Spd = (Sp == CometFish ? R.FRandRange(0.5f, 0.9f) : R.FRandRange(0.12f, 0.2f)) * (R.FRand() < 0.5f ? 1.f : -1.f); break;
				case Wisp: F = Build(W, Sp, Ctr); F.Rad = CourtR * R.FRandRange(0.85f, 1.05f); F.H = R.FRandRange(120.f, 300.f); F.Spd = R.FRandRange(0.3f, 0.5f); break;
				case Crane: F = Build(W, Sp, Ctr); F.Rad = CourtR * R.FRandRange(0.8f, 1.15f); F.H = R.FRandRange(550.f, 850.f); F.Spd = R.FRandRange(0.12f, 0.18f); break;
				case ShootStar: case Carpet: case Drone: F = Build(W, Sp, Ctr + FVector(0, 0, -5000.f)); F.Wait = R.FRandRange(1.f, 6.f) + k * 4.f; F.S = 3; F.A->SetActorHiddenInGame(true); break;
				case Caravan: F = Build(W, Sp, Ctr); F.Rad = CourtR * 2.4f; F.Spd = 0.03f; F.H = 0.f; break;
				case Koi: F = Build(W, Sp, Ctr); F.Wait = R.FRandRange(2.f, 6.f) + k * 2.f; F.S = 3; F.A->SetActorHiddenInGame(true); break;
				case Dummy: { const float Ag = 6.28f * (k + 0.5f) / N; F = Build(W, Sp, FVector(Ctr.X + FMath::Cos(Ag) * CourtR * 1.12f, Ctr.Y + FMath::Sin(Ag) * CourtR * 1.12f, FloorZ)); F.Yaw = FMath::RadiansToDegrees(Ag) + 180.f; break; }
				default: F = Build(W, Sp, Ctr); break;
				}
				if (F.A.IsValid()) Cs.Add(F);
			}
		}

		void Spawn(AZoogiGameMode* G)
		{
			UWorld* W = G->GetWorld();
			switch (G->Arena->GetTheme())
			{
			case EZoogiArena::Meadow: case EZoogiArena::Teaser: Add(W, Butterfly, 6); Add(W, Rabbit, 3); Add(W, Firefly, 1); break;
			case EZoogiArena::Frozen: Add(W, Penguin, 4); Add(W, Snow, 1); break;
			case EZoogiArena::Volcanic: Add(W, FireBat, 6); Add(W, Ember, 1); Add(W, Salamander, 3); break;
			case EZoogiArena::Cosmic: Add(W, Jelly, 4); Add(W, CometFish, 5); Add(W, ShootStar, 3); break;
			case EZoogiArena::Arabian: Add(W, Carpet, 2); Add(W, Caravan, 1); break;
			case EZoogiArena::Tomb: Add(W, Scarab, 6); Add(W, Bat, 6); Add(W, Wisp, 4); break;
			case EZoogiArena::Neon: Add(W, KoiDrone, 3); Add(W, Drone, 3); break;
			case EZoogiArena::Training: Add(W, Dummy, 6); break;
			case EZoogiArena::Ancient: Add(W, Crane, 3); Add(W, Petal, 1); Add(W, Koi, 3); break;
			default: break;
			}
		}
	}

	void Clear()
	{
		for (FC& F : Cs) if (AActor* A = F.A.Get()) A->Destroy();
		Cs.Reset(); MatchKey = -1; WasOut.Reset();
	}

	// b363 (Evan: "everything must have a natural realistic sound effect"): startled creatures make their real sound
	void CritSnd(AZoogiGameMode* G, int32 Sp, float Vol = 1.f)
	{
		const TCHAR* N = Sp == Rabbit ? TEXT("CritRabbit") : Sp == Penguin ? TEXT("CritPenguin") : Sp == Salamander ? TEXT("CritHiss") : Sp == Scarab ? TEXT("CritScarab")
			: (Sp == FireBat || Sp == Bat) ? TEXT("CritBats") : (Sp == Butterfly || Sp == Crane) ? TEXT("CritWings") : nullptr;
		if (!N || !G) return;
		static double LastT = -10.0; static double LastSp[32] = {}; const double Now = FPlatformTime::Seconds();
		const int32 Si = FMath::Clamp(Sp, 0, 31);
		if (Now - LastT < 0.7 || Now - LastSp[Si] < 2.5) return; // one creature sound at a time, each kind at most every 2.5 s
		LastT = Now; LastSp[Si] = Now;
		ZoogiUtil::PlaySfx(G, N, 0.35f * Vol, R.FRandRange(0.94f, 1.08f) * (Sp == FireBat ? 0.88f : 1.f));
	}
	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (!G || !G->GetWorld()) return;
		const bool bMatch = G->Phase != EZoogiPhase::Menu && G->Phase != EZoogiPhase::Forming && G->Phase != EZoogiPhase::DropIntro;
		if (GG.Get() != G || !On(G) || G->Phase == EZoogiPhase::Menu) { if (Cs.Num()) Clear(); GG = G; if (!On(G) || G->Phase == EZoogiPhase::Menu) return; }
		if (G->Phase == EZoogiPhase::Forming && MatchKey >= 0) Clear();
		if (!bMatch) return;
		UWorld* W = G->GetWorld();
		const float Dt = FMath::Min(0.05f, W->GetDeltaSeconds());
		if (MatchKey < 0)
		{
			MatchKey = 1; Ctr = G->Arena->GetActorLocation(); CourtR = G->Arena->GetKnockoffRadius();
			float Zs = 0.f; int32 N = 0; for (const AZoogiBall* Bz : G->Balls) if (Bz && !Bz->bOut) { Zs += Bz->BallLocation().Z - ZoogiConst::ZoogiRadius; ++N; }
			FloorZ = N ? Zs / N : Ctr.Z;
			R.Initialize(GetTypeHash(G->GameSeed) ^ 0x7c3a);
			Spawn(G);
			UE_LOG(LogZoogi, Log, TEXT("CRITTERS: %d on arena %d (r %.0f, floor %.0f)"), Cs.Num(), (int32)G->Arena->GetTheme(), CourtR, FloorZ);
			if (!G->ShotDir.IsEmpty()) { G->TakeShotDelayed(TEXT("critters_a"), 1.5f); G->TakeShotDelayed(TEXT("critters_b"), 6.f); }
		}
		// danger + cheers
		TArray<TPair<FVector, float>> Threats; bool bBigHit = false;
		WasOut.SetNum(G->Balls.Num());
		for (int32 b = 0; b < G->Balls.Num(); ++b)
		{
			const AZoogiBall* Bz = G->Balls[b]; if (!Bz) continue;
			if (Bz->bOut && !WasOut[b]) bBigHit = true;
			WasOut[b] = Bz->bOut;
			if (Bz->bOut) continue;
			const float Sp = Bz->GetBallVelocity().Size2D();
			if (Sp > 1600.f) bBigHit = true;
			Threats.Add(TPair<FVector, float>(Bz->BallLocation(), Sp > 900.f ? 650.f : Sp > 250.f ? 480.f : Sp > 60.f ? 300.f : 170.f));
		}
		if (bBigHit) CheerT = 1.6f; CheerT = FMath::Max(0.f, CheerT - Dt);
		for (int32 i = Cs.Num() - 1; i >= 0; --i)
		{
			FC& F = Cs[i]; AActor* A = F.A.Get(); if (!A) { Cs.RemoveAt(i); continue; }
			F.T += Dt; F.Ph += Dt;
			float Pitch = 0.f, Roll = 0.f, Wing = 0.f, Bob = 0.f;
			switch (F.K)
			{
			case EK::Ground:
			{	// 0 idle, 1 walk, 2 flee, 3 hidden, 4 coming back
				const bool bPeng = F.Sp == Penguin;
				if (F.S <= 1) for (const TPair<FVector, float>& Th : Threats) if (FVector::Dist2D(Th.Key, F.Pos) < Th.Value)
				{
					FVector Away = (F.Pos - Th.Key).GetSafeNormal2D(); if (Away.IsNearlyZero()) Away = FVector(1, 0, 0);
					CritSnd(G, F.Sp); F.S = 2; F.T = 0.f; F.To = FVector(Ctr.X, Ctr.Y, F.Pos.Z) + ((F.Pos - Ctr).GetSafeNormal2D() * 0.6f + Away).GetSafeNormal2D() * CourtR * 1.25f; break;
				}
				if (F.S == 0) { if ((F.Wait -= Dt) <= 0.f) { if (F.Sp == Penguin && R.FRand() < 0.35f) CritSnd(G, Penguin, 0.6f); F.To = RingSpot(0.3f, 0.8f); F.To.Z = F.Pos.Z; F.S = 1; F.T = 0.f; } }
				else if (F.S == 1 || F.S == 2 || F.S == 4)
				{
					const float V = F.Spd * (F.S == 2 ? (bPeng ? 4.f : 2.6f) : 1.f);
					const FVector D = (F.To - F.Pos) * FVector(1, 1, 0); const float Dl = D.Size();
					if (Dl > 5.f) { F.Pos += D / Dl * FMath::Min(Dl, V * Dt); F.Yaw = D.Rotation().Yaw; }
					if (F.Sp == Rabbit) Bob = FMath::Abs(FMath::Sin(F.T * (F.S == 2 ? 14.f : 8.f))) * 18.f;
					else if (bPeng) { if (F.S == 2) Pitch = -75.f; else { Roll = FMath::Sin(F.T * 9.f) * 9.f; Wing = 20.f + FMath::Sin(F.T * 9.f) * 15.f; } }
					else Roll = FMath::Sin(F.T * 22.f) * 4.f;
					if (Dl <= 5.f || (F.S == 2 && FVector::Dist2D(F.Pos, Ctr) > CourtR * 1.2f))
					{
						if (F.S == 2) { F.S = 3; F.Wait = R.FRandRange(8.f, 16.f); A->SetActorHiddenInGame(true); }
						else { F.S = 0; F.Wait = R.FRandRange(1.f, 4.f); }
					}
				}
				else if (F.S == 3 && (F.Wait -= Dt) <= 0.f)
				{	// back in from the rim
					const FVector Rim = RingSpot(1.05f, 1.1f); F.Pos = FVector(Rim.X, Rim.Y, F.Pos.Z); F.To = RingSpot(0.4f, 0.75f); F.To.Z = F.Pos.Z;
					F.S = 4; A->SetActorHiddenInGame(false);
				}
				break;
			}
			case EK::Air:
			{
				for (const TPair<FVector, float>& Th : Threats) if (FVector::Dist2D(Th.Key, F.Pos) < Th.Value + 150.f && F.Pos.Z - FloorZ < 600.f) { if (F.Boost < 0.3f) CritSnd(G, F.Sp, F.Sp == Butterfly ? 0.4f : 1.f); F.Boost = 1.f; }
				if (bBigHit) F.Boost = FMath::Max(F.Boost, 0.6f);
				F.Boost = FMath::Max(0.f, F.Boost - Dt * 0.25f);
				if (F.Sp == Butterfly)
				{	// flutters around its home spot, climbs away when startled
					const FVector Prev = F.Pos;
					F.Pos = F.Home + FVector(FMath::Sin(F.Ph * F.Spd) * F.Rad, FMath::Sin(F.Ph * F.Spd * 1.7f + 1.f) * F.Rad, FMath::Sin(F.Ph * 2.3f) * 25.f + F.Boost * 500.f);
					if (!(F.Pos - Prev).IsNearlyZero()) F.Yaw = (F.Pos - Prev).Rotation().Yaw;
					Wing = FMath::Sin(F.Ph * 28.f) * 60.f;
				}
				else
				{
					const float Ag = F.Ph * F.Spd + i;
					const float Rr = F.Rad * (1.f + 0.25f * F.Boost), Hh = F.H + 500.f * F.Boost + FMath::Sin(F.Ph * (F.Sp == Jelly ? 0.8f : 1.6f)) * (F.Sp == Jelly ? 80.f : 50.f);
					F.Pos = FVector(Ctr.X + FMath::Cos(Ag) * Rr, Ctr.Y + FMath::Sin(Ag) * Rr, FloorZ + Hh);
					F.Yaw = FMath::RadiansToDegrees(Ag) + (F.Spd > 0.f ? 90.f : -90.f);
					if (F.Sp == Jelly) { const float Pu = FMath::Sin(F.Ph * 2.2f); if (USceneComponent* Bd = F.Body.Get()) Bd->SetRelativeScale3D(FVector(1.f + 0.12f * Pu, 1.f + 0.12f * Pu, 1.f - 0.15f * Pu)); }
					else if (F.Sp == Crane) Wing = FMath::Fmod(F.Ph, 4.f) < 1.2f ? FMath::Sin(F.Ph * 7.f) * 35.f : 4.f;
					else if (F.Sp == FireBat || F.Sp == Bat) { Wing = FMath::Sin(F.Ph * 20.f) * 55.f; Roll = (F.Spd > 0.f ? -18.f : 18.f); }
					else if (F.Sp == CometFish || F.Sp == KoiDrone) Roll = FMath::Sin(F.Ph * 3.f) * 10.f;
				}
				break;
			}
			case EK::Drift:
			{
				const float Lim = CourtR * 1.1f, Top = F.Sp == Firefly ? 280.f : 950.f;
				for (int32 k = 0; k < F.Bits.Num(); ++k)
				{
					FVector& P = F.BitP[k]; const FVector& V = F.BitV[k];
					P += (V + FVector(FMath::Sin(F.Ph * 0.9f + k) * 25.f, FMath::Cos(F.Ph * 0.7f + k) * 25.f, F.Sp == Firefly ? FMath::Sin(F.Ph * 1.3f + k) * 20.f : 0.f)) * Dt;
					if (P.Z < 10.f) P.Z = Top; if (P.Z > Top) P.Z = 10.f;
					if (FVector2D(P.X, P.Y).Size() > Lim) { P.X *= -0.9f; P.Y *= -0.9f; }
					if (USceneComponent* Bc = F.Bits[k].Get())
					{
						Bc->SetRelativeLocation(P);
						if (F.Sp == Petal || F.Sp == Snow) Bc->SetRelativeRotation(FRotator(F.Ph * 90.f + k * 20.f, F.Ph * 60.f + k * 33.f, 0.f));
						if (F.Sp == Firefly) { const float Gl = 0.5f + 0.5f * FMath::Sin(F.Ph * 3.f + k * 1.7f); Bc->SetRelativeScale3D(FVector(0.07f + 0.12f * Gl)); }
					}
				}
				A->SetActorLocation(FVector(Ctr.X, Ctr.Y, FloorZ));
				continue;
			}
			case EK::Pass:
			{
				if (F.Sp == Caravan)
				{	// far out on the dunes, walking round the arena
					const float Ag = F.Ph * F.Spd;
					F.Pos = FVector(Ctr.X + FMath::Cos(Ag) * F.Rad, Ctr.Y + FMath::Sin(Ag) * F.Rad, FloorZ - 120.f);
					F.Yaw = FMath::RadiansToDegrees(Ag) + 90.f; Bob = FMath::Abs(FMath::Sin(F.Ph * 3.f)) * 10.f;
					break;
				}
				if (F.S == 3) { if ((F.Wait -= Dt) <= 0.f)
				{	// a new pass across the sky
					const float Ag = R.FRandRange(0.f, 6.28f); const FVector Dir(FMath::Cos(Ag), FMath::Sin(Ag), 0.f), Side(-Dir.Y, Dir.X, 0.f);
					const float Hh = F.Sp == ShootStar ? R.FRandRange(1600.f, 2400.f) : F.Sp == Carpet ? R.FRandRange(700.f, 1100.f) : R.FRandRange(450.f, 750.f);
					const float Off = R.FRandRange(-0.6f, 0.6f) * CourtR, L = CourtR * (F.Sp == ShootStar ? 3.5f : 2.6f);
					F.From = Ctr - Dir * L + Side * Off + FVector(0, 0, Hh); F.To = Ctr + Dir * L + Side * Off + FVector(0, 0, Hh - (F.Sp == ShootStar ? 700.f : 0.f));
					F.Dur = F.Sp == ShootStar ? 1.4f : F.Sp == Carpet ? R.FRandRange(14.f, 20.f) : R.FRandRange(7.f, 10.f);
					F.T = 0.f; F.S = 1; F.Pos = F.From; F.Yaw = (F.To - F.From).Rotation().Yaw; A->SetActorHiddenInGame(false);
				} else break; }
				const float K = FMath::Clamp(F.T / F.Dur, 0.f, 1.f);
				F.Pos = FMath::Lerp(F.From, F.To, K);
				if (F.Sp == ShootStar) Pitch = (F.To - F.From).Rotation().Pitch;
				if (F.Sp == Carpet) { Bob = FMath::Sin(F.Ph * 1.5f) * 30.f; Roll = FMath::Sin(F.Ph * 1.1f) * 6.f; }
				if (F.Sp == Drone) { Bob = FMath::Sin(F.Ph * 4.f) * 8.f; Pitch = -8.f; }
				if (K >= 1.f) { F.S = 3; F.Wait = F.Sp == ShootStar ? R.FRandRange(4.f, 10.f) : R.FRandRange(8.f, 18.f); A->SetActorHiddenInGame(true); }
				break;
			}
			case EK::Jumper:
			{
				if (F.S == 3) { if ((F.Wait -= Dt) <= 0.f)
				{	// a koi leaps out of the water just past the court edge
					const FVector Rim = RingSpot(1.12f, 1.25f); const FVector Tang = FVector(-(Rim.Y - Ctr.Y), Rim.X - Ctr.X, 0.f).GetSafeNormal();
					F.From = Rim - Tang * 160.f + FVector(0, 0, -120.f); F.To = Rim + Tang * 160.f + FVector(0, 0, -120.f);
					F.T = 0.f; F.Dur = 1.1f; F.S = 1; A->SetActorHiddenInGame(false);
				} else break; }
				const float K = FMath::Clamp(F.T / F.Dur, 0.f, 1.f);
				F.Pos = FMath::Lerp(F.From, F.To, K) + FVector(0, 0, FMath::Sin(K * PI) * 320.f);
				F.Yaw = (F.To - F.From).Rotation().Yaw; Pitch = FMath::Lerp(55.f, -55.f, K);
				if (K >= 1.f) { F.S = 3; F.Wait = R.FRandRange(4.f, 9.f); A->SetActorHiddenInGame(true); }
				break;
			}
			case EK::Crowd:
			{
				const float Ch = CheerT > 0.f ? 1.f : 0.f;
				Bob = Ch * FMath::Abs(FMath::Sin(F.Ph * 9.f + i)) * 60.f;
				Roll = (1.f - Ch) * FMath::Sin(F.Ph * 1.2f + i) * 4.f;
				Wing = Ch > 0.f ? 150.f + FMath::Sin(F.Ph * 12.f + i) * 20.f : 15.f;
				if (USceneComponent* L = F.P1.Get()) L->SetRelativeRotation(FRotator(0.f, 0.f, Wing));
				if (USceneComponent* Rw = F.P2.Get()) Rw->SetRelativeRotation(FRotator(0.f, 0.f, -Wing));
				A->SetActorLocationAndRotation(F.Pos + FVector(0, 0, Bob), FRotator(0.f, F.Yaw, Roll));
				continue;
			}
			}
			A->SetActorLocationAndRotation(F.Pos + FVector(0.f, 0.f, Bob), FRotator(0.f, F.Yaw, 0.f));
			if (USceneComponent* Bd = F.Body.Get()) if (F.Sp != Jelly) Bd->SetRelativeRotation(FRotator(Pitch, 0.f, Roll));
			if (USceneComponent* L = F.P1.Get()) L->SetRelativeRotation(FRotator(0.f, 0.f, Wing));
			if (USceneComponent* Rw = F.P2.Get()) Rw->SetRelativeRotation(FRotator(0.f, 0.f, -Wing));
		}
	}
}
