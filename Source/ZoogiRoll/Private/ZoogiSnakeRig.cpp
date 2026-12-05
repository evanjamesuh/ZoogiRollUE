// b437: the golden snake bent along a path - see ZoogiSnakeRig.h
#include "ZoogiSnakeRig.h"
#include "ZoogiRoll.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiSnakeRig
{
	namespace
	{
		const int32 K = 20;
		struct FRest
		{
			bool bTried = false, bOk = false;
			TObjectPtr<USkeletalMesh> Mesh = nullptr;
			TArray<FName> Names; TArray<FVector> Pos; TArray<FQuat> Rot; TArray<FVector> Dir; TArray<float> Len;
			FName Mouth; FVector MouthPos = FVector::ZeroVector, MouthDir = FVector(1, 0, 0); float Total = 0.f;
		};
		FRest R;
		const FRest& Rest()
		{
			if (R.bTried) return R;
			R.bTried = true;
			// b437 v3 (Evan Dec 4 21:24: "The new snake is ugly go back to the previous wyrm"): off - the previous wyrm everywhere. -ZoogiSnakeRig = try the rig.
			if (!FParse::Param(FCommandLine::Get(), TEXT("ZoogiSnakeRig"))) return R;
			USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Story/GoldenSnake/snake_rig/SkeletalMeshes/SK_GoldenSnake.SK_GoldenSnake"), nullptr, LOAD_NoWarn | LOAD_Quiet); // the glTF importer's own folders
			if (!M) { UE_LOG(LogZoogi, Warning, TEXT("SNAKE RIG: SK_GoldenSnake not found")); return R; }
			const FReferenceSkeleton& Rs = M->GetRefSkeleton();
			const TArray<FTransform>& Lp = Rs.GetRefBonePose();
			TArray<FTransform> Cs; Cs.SetNum(Lp.Num());
			for (int32 i = 0; i < Lp.Num(); ++i) { const int32 P = Rs.GetParentIndex(i); Cs[i] = P >= 0 ? Lp[i] * Cs[P] : Lp[i]; }
			auto Find = [&](const FString& N) { const int32 I = Rs.FindBoneIndex(FName(*N)); return I; };
			TArray<int32> Idx;
			for (int32 k = 0; k < K; ++k) { const int32 I = Find(FString::Printf(TEXT("B%02d"), k)); if (I == INDEX_NONE) { UE_LOG(LogZoogi, Warning, TEXT("SNAKE RIG: bone B%02d missing (%d bones)"), k, Rs.GetNum()); return R; } Idx.Add(I); }
			const int32 Mi = Find(TEXT("MOUTH"));
			for (int32 k = 0; k < K; ++k)
			{
				R.Names.Add(Rs.GetBoneName(Idx[k])); R.Pos.Add(Cs[Idx[k]].GetLocation()); R.Rot.Add(Cs[Idx[k]].GetRotation());
			}
			// each bone runs to the next joint; the head bone's own tip from its child-less length = the step before it
			for (int32 k = 0; k < K; ++k)
			{
				const FVector Nx = k + 1 < K ? R.Pos[k + 1] : R.Pos[k] + (R.Pos[k] - R.Pos[k - 1]);
				const FVector D = Nx - R.Pos[k]; R.Len.Add((float)D.Size()); R.Dir.Add(D.GetSafeNormal());
				R.Total += R.Len.Last();
			}
			if (Mi != INDEX_NONE)
			{
				R.Mouth = Rs.GetBoneName(Mi); R.MouthPos = Cs[Mi].GetLocation();
				R.MouthDir = R.Dir[K - 1]; // the open mouth looks along the head bone (measured in Blender: 15 deg apart)
			}
			else { R.MouthPos = R.Pos[K - 1] + R.Dir[K - 1] * R.Len[K - 1]; R.MouthDir = R.Dir[K - 1]; }
			R.Mesh = M; R.bOk = true;
			UE_LOG(LogZoogi, Log, TEXT("SNAKE RIG: %d bones, body %.0f cm, mouth %s dir %s"), Rs.GetNum(), R.Total, *R.MouthPos.ToCompactString(), *R.MouthDir.ToCompactString());
			return R;
		}
		// a point Dist cm along the polyline (beyond its ends: carried on along the end segments)
		FVector Along(const TArray<FVector>& P, const TArray<float>& Cum, float Dist)
		{
			const int32 N = P.Num();
			if (Dist <= 0.f) { const FVector D = (P[1] - P[0]).GetSafeNormal(); return P[0] + D * Dist; }
			if (Dist >= Cum[N - 1]) { const FVector D = (P[N - 1] - P[N - 2]).GetSafeNormal(); return P[N - 1] + D * (Dist - Cum[N - 1]); }
			int32 i = 1; while (i < N - 1 && Cum[i] < Dist) ++i;
			const float a = (Dist - Cum[i - 1]) / FMath::Max(0.01f, Cum[i] - Cum[i - 1]);
			return FMath::Lerp(P[i - 1], P[i], a);
		}
	}

	bool Available() { return Rest().bOk; }
	float RestLength() { return Rest().Total; }

	AActor* Spawn(UWorld* W, FName Tag)
	{
		const FRest& Rr = Rest(); if (!W || !Rr.bOk) return nullptr;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(0, 0, -20000.f)), Sp); if (!A) return nullptr;
		UPoseableMeshComponent* Pm = NewObject<UPoseableMeshComponent>(A, TEXT("Snake"));
		Pm->SetMobility(EComponentMobility::Movable); A->SetRootComponent(Pm); Pm->RegisterComponent();
		Pm->SetSkinnedAssetAndUpdate(Rr.Mesh);
		// b437 v2 (Evan Dec 4 21:20: "The colors and look need the look identical no exceptions"): the model's own material and texture
		// exactly as imported - no tint, no metal, no glow of ours.
		Pm->SetCollisionEnabled(ECollisionEnabled::NoCollision); Pm->SetBoundsScale(8.f); Pm->SetCastShadow(true);
		A->SetActorHiddenInGame(true);
		if (!Tag.IsNone()) A->Tags.Add(Tag);
		return A;
	}

	bool Pose(AActor* Snake, const TArray<FVector>& Path, const FVector& HeadFwd, float Scale, float Wiggle, float T, FVector* OutMouth)
	{
		const FRest& Rr = Rest();
		if (!Snake || !Rr.bOk || Path.Num() < 2) return false;
		UPoseableMeshComponent* Pm = Cast<UPoseableMeshComponent>(Snake->GetRootComponent()); if (!Pm) return false;
		TArray<float> Cum; Cum.Add(0.f); for (int32 i = 1; i < Path.Num(); ++i) Cum.Add(Cum.Last() + (float)FVector::Dist(Path[i - 1], Path[i]));
		const float Len = Cum.Last();
		// b437 v2 (Evan: "I preferred how the previous version wyrm body moved on the field"): the body spans the old wyrm's whole path,
		// tail to head, so it moves exactly like the previous wyrm (the joints spread along the path by the rest proportions; nothing added)
		TArray<FVector> J; J.SetNum(K + 1);
		{
			float E = 0.f;
			J[0] = Path[0];
			for (int32 k = 0; k < K; ++k) { E += Rr.Len[k]; J[k + 1] = Along(Path, Cum, Len * E / FMath::Max(1.f, Rr.Total)); }
		}
		const FVector Loc = J[0];
		Snake->SetActorLocationAndRotation(Loc, FRotator::ZeroRotator);
		Snake->SetActorScale3D(FVector(Scale));
		if (Snake->IsHidden()) Snake->SetActorHiddenInGame(false);
		const float Inv = 1.f / FMath::Max(0.001f, Scale);
		for (int32 k = 0; k < K - 1; ++k)
		{
			const FVector D = (J[k + 1] - J[k]).GetSafeNormal();
			const FQuat Q = FQuat::FindBetweenNormals(Rr.Dir[k], D.IsNearlyZero() ? Rr.Dir[k] : D) * Rr.Rot[k];
			Pm->SetBoneTransformByName(Rr.Names[k], FTransform(Q, (J[k] - Loc) * Inv, FVector::OneVector), EBoneSpaces::ComponentSpace);
		}
		// the head: the open mouth looks along HeadFwd, with a small sway
		FVector Hf = HeadFwd.GetSafeNormal(); if (Hf.IsNearlyZero()) Hf = (J[K] - J[K - 1]).GetSafeNormal();
		const FQuat Qh = FQuat::FindBetweenNormals(Rr.MouthDir, Hf) * Rr.Rot[K - 1];
		Pm->SetBoneTransformByName(Rr.Names[K - 1], FTransform(Qh, (J[K - 1] - Loc) * Inv, FVector::OneVector), EBoneSpaces::ComponentSpace);
		if (OutMouth)
		{
			const FVector Off = (Qh * Rr.Rot[K - 1].Inverse()).RotateVector(Rr.MouthPos - Rr.Pos[K - 1]);
			*OutMouth = J[K - 1] + Off * Scale;
		}
		return true;
	}
}
