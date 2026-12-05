// b440: the Dune Wyrm (Grok v6) as a living wall round the court rim - see ZoogiWyrmRing.h
#include "ZoogiWyrmRing.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiTypes.h"
#include "ZoogiPhysics.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiWyrmRing
{
	namespace
	{
		const int32 K = 20; // B00 (tail) .. B19 (neck); joint K = HEAD
		struct FRest
		{
			bool bTried = false, bOk = false;
			TObjectPtr<USkeletalMesh> Mesh = nullptr;
			TArray<FName> Names; TArray<FVector> Pos; TArray<FQuat> Rot; TArray<FVector> Dir; TArray<float> Cum;
			FName Head, Core; FVector HeadPos = FVector::ZeroVector; FQuat HeadRot = FQuat::Identity; FVector HeadDir = FVector(1, 0, 0);
			float Total = 1.f, ModelR = 380.f;
		};
		FRest R;
		struct FLive
		{
			TWeakObjectPtr<AZoogiGameMode> G; TWeakObjectPtr<AActor> Wyrm, Wall; TArray<TWeakObjectPtr<USphereComponent>> Cols;
			float T = 0.f; float HaNow = 0.f, LastWeak = 1e9f, WeakU = 0.3f; bool bHaInit = false; bool bShow = true; bool bLogged = false; float GapFrom = 0.f, GapTo = 0.f; bool bGap = false;
		};
		FLive S;
		float FlagF(const TCHAR* N, float D) { float V = D; FParse::Value(FCommandLine::Get(), N, V); return V; }

		const FRest& Rest()
		{
			if (R.bTried) return R;
			R.bTried = true;
			if (FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoWyrmRing"))) return R;
			USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Story/DuneWyrm/dune_wyrm_v6/SkeletalMeshes/SK_DuneWyrm.SK_DuneWyrm"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M) { UE_LOG(LogZoogi, Warning, TEXT("WYRM RING: SK_DuneWyrm not found")); return R; }
			const FReferenceSkeleton& Rs = M->GetRefSkeleton();
			const TArray<FTransform>& Lp = Rs.GetRefBonePose();
			TArray<FTransform> Cs; Cs.SetNum(Lp.Num());
			for (int32 i = 0; i < Lp.Num(); ++i) { const int32 P = Rs.GetParentIndex(i); Cs[i] = P >= 0 ? Lp[i] * Cs[P] : Lp[i]; }
			TArray<int32> Idx;
			for (int32 k = 0; k < K; ++k) { const int32 I = Rs.FindBoneIndex(FName(*FString::Printf(TEXT("B%02d"), k))); if (I == INDEX_NONE) { UE_LOG(LogZoogi, Warning, TEXT("WYRM RING: bone B%02d missing (%d bones)"), k, Rs.GetNum()); return R; } Idx.Add(I); }
			const int32 Hi = Rs.FindBoneIndex(TEXT("HEAD")), Ci = Rs.FindBoneIndex(TEXT("CORE"));
			if (Hi == INDEX_NONE) { UE_LOG(LogZoogi, Warning, TEXT("WYRM RING: no HEAD bone")); return R; }
			for (int32 k = 0; k < K; ++k) { R.Names.Add(Rs.GetBoneName(Idx[k])); R.Pos.Add(Cs[Idx[k]].GetLocation()); R.Rot.Add(Cs[Idx[k]].GetRotation()); }
			R.Head = Rs.GetBoneName(Hi); R.HeadPos = Cs[Hi].GetLocation(); R.HeadRot = Cs[Hi].GetRotation();
			if (Ci != INDEX_NONE) R.Core = Rs.GetBoneName(Ci);
			R.Cum.Add(0.f);
			for (int32 k = 0; k < K; ++k)
			{
				const FVector Nx = k + 1 < K ? R.Pos[k + 1] : R.HeadPos;
				const FVector D = Nx - R.Pos[k];
				R.Dir.Add(D.GetSafeNormal()); R.Cum.Add(R.Cum.Last() + (float)D.Size());
			}
			R.Total = FMath::Max(1.f, R.Cum.Last());
			R.HeadDir = (R.HeadPos - R.Pos[0]).GetSafeNormal(); // the bind pose is straight: the head looks along the body axis
			// the body's half-thickness in the model: the bounds across the body axis (the head is wider - take a share)
			const FBoxSphereBounds Bd = M->GetBounds();
			const FVector Ax = R.HeadDir.GetAbs();
			const float Across = Ax.X > 0.7f ? FMath::Min(Bd.BoxExtent.Y, Bd.BoxExtent.Z) : Ax.Y > 0.7f ? FMath::Min(Bd.BoxExtent.X, Bd.BoxExtent.Z) : FMath::Min(Bd.BoxExtent.X, Bd.BoxExtent.Y);
			R.ModelR = FlagF(TEXT("ZoogiWyrmModelR="), FMath::Max(50.f, Across * 0.8f));
			R.Mesh = M; R.bOk = true;
			UE_LOG(LogZoogi, Log, TEXT("WYRM RING: %d bones, body %.0f cm to the head joint, axis %s, bounds %s, body radius %.0f, core %s"),
				Rs.GetNum(), R.Total, *R.HeadDir.ToCompactString(), *Bd.BoxExtent.ToCompactString(), R.ModelR, *R.Core.ToString());
			return R;
		}

		FVector Along(const TArray<FVector>& P, const TArray<float>& Cum, float Dist)
		{
			const int32 N = P.Num();
			if (Dist <= 0.f) return P[0];
			if (Dist >= Cum[N - 1]) return P[N - 1];
			int32 i = 1; while (i < N - 1 && Cum[i] < Dist) ++i;
			const float a = (Dist - Cum[i - 1]) / FMath::Max(0.01f, Cum[i] - Cum[i - 1]);
			return FMath::Lerp(P[i - 1], P[i], a);
		}

		void Build(AZoogiGameMode* G)
		{
			UWorld* W = G->GetWorld(); if (!W) return;
			for (TWeakObjectPtr<AActor>* A : { &S.Wyrm, &S.Wall }) if (AActor* Old = A->Get()) Old->Destroy();
			S = FLive(); S.G = G;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(0, 0, -20000.f)), Sp); if (!A) return;
			UPoseableMeshComponent* Pm = NewObject<UPoseableMeshComponent>(A, TEXT("DuneWyrm"));
			Pm->SetMobility(EComponentMobility::Movable); A->SetRootComponent(Pm); Pm->RegisterComponent();
			Pm->SetSkinnedAssetAndUpdate(R.Mesh);
			Pm->SetCollisionEnabled(ECollisionEnabled::NoCollision); Pm->SetBoundsScale(12.f); Pm->SetCastShadow(true);
			for (int32 mi = 0; mi < Pm->GetNumMaterials(); ++mi) if (UMaterialInterface* Bm = Pm->GetMaterial(mi))
			{	// Grok's own textures and colours. Only the metal is turned down: fully metallic glossy gold reflects the black night sky
				// (it rendered black on Arabian Nights) - a satin gold shows its colour under the arena lights.
				UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Bm, Pm);
				Md->SetScalarParameterValue(TEXT("MetallicFactor"), FlagF(TEXT("ZoogiWyrmMetal="), 0.3f));
				Md->SetScalarParameterValue(TEXT("RoughnessFactor"), FlagF(TEXT("ZoogiWyrmRough="), 0.55f));
				// the night arena is too dark for the gold to read: a low self-glow from Grok's own colour texture (its colours, not ours)
				UTexture* BaseTex = nullptr; Bm->GetTextureParameterValue(FMaterialParameterInfo(TEXT("BaseColorTexture")), BaseTex);
				const bool bHeadSlot = Bm->GetName().Contains(TEXT("Head"));
				const float Glow = FlagF(TEXT("ZoogiWyrmGlow="), 4.0f);
				if (BaseTex && Glow > 0.f && !FParse::Param(FCommandLine::Get(), TEXT("ZoogiWyrmNoBaseGlow")))
				{
					Md->SetTextureParameterValue(TEXT("EmissiveTexture"), BaseTex);
					Md->SetVectorParameterValue(TEXT("EmissiveFactor"), FLinearColor(1.f, 1.f, 1.f, 1.f));
					Md->SetScalarParameterValue(TEXT("EmissiveStrength"), Glow);
				}
				else if (bHeadSlot) Md->SetScalarParameterValue(TEXT("EmissiveStrength"), FlagF(TEXT("ZoogiWyrmEyeGlow="), 6.f));
				{
					TArray<FMaterialParameterInfo> Pi; TArray<FGuid> Gi; Bm->GetAllScalarParameterInfo(Pi, Gi);
					FString Names; for (const FMaterialParameterInfo& I : Pi) Names += I.Name.ToString() + TEXT(" ");
					UE_LOG(LogZoogi, Log, TEXT("WYRM RING: material %s base %s scalars: %s"), *Bm->GetName(), *GetNameSafe(BaseTex), *Names);
				}
				{	// keep Grok's textures fully loaded: unstreamed they render black (or blown out) for the first seconds
					for (const TCHAR* Tn : { TEXT("BaseColorTexture"), TEXT("MetallicRoughnessTexture"), TEXT("NormalTexture"), TEXT("EmissiveTexture"), TEXT("OcclusionTexture") })
					if (UTexture* Tx = nullptr; Bm->GetTextureParameterValue(FMaterialParameterInfo(Tn), Tx) && Tx) if (UTexture2D* T2 = Cast<UTexture2D>(Tx)) { T2->SetForceMipLevelsToBeResident(3600.f); T2->bForceMiplevelsToBeResident = true; }
				}
				Pm->SetMaterial(mi, Md);
			}
			A->Tags.Add(TEXT("WyrmRing"));
			S.Wyrm = A;
			// the wall: a chain of blocking spheres that follows the body every frame
			AActor* Wl = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(0, 0, -20000.f)), Sp);
			if (Wl)
			{
				USceneComponent* Root = NewObject<USceneComponent>(Wl, TEXT("WallRoot")); Root->SetMobility(EComponentMobility::Movable); Wl->SetRootComponent(Root); Root->RegisterComponent();
				UPhysicalMaterial* Pmat = ZoogiPhysics::MakeMaterial(Wl, 0.2f, 0.55f, false);
				static const bool bShowCols = FParse::Param(FCommandLine::Get(), TEXT("ZoogiWyrmShowCols"));
				for (int32 i = 0; i < 64; ++i)
				{
					USphereComponent* Sc = NewObject<USphereComponent>(Wl);
					Sc->SetMobility(EComponentMobility::Movable); Sc->SetupAttachment(Root); Sc->SetUsingAbsoluteLocation(true);
					Sc->SetCollisionProfileName(TEXT("BlockAll")); Sc->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
					Sc->SetPhysMaterialOverride(Pmat); Sc->SetCanEverAffectNavigation(false); Sc->SetHiddenInGame(!bShowCols);
					Sc->RegisterComponent();
					S.Cols.Add(Sc);
				}
				Wl->Tags.Add(TEXT("WyrmWall"));
				S.Wall = Wl;
			}
			UE_LOG(LogZoogi, Log, TEXT("WYRM RING: spawned (Grok v6 body + %d wall spheres)"), S.Cols.Num());
		}
	}

	bool Available() { return Rest().bOk; }

	void Show(bool bShow)
	{
		if (S.bShow == bShow) return; S.bShow = bShow;
		if (AActor* A = S.Wyrm.Get()) A->SetActorHiddenInGame(!bShow);
		for (const TWeakObjectPtr<USphereComponent>& C : S.Cols) if (USphereComponent* Sc = C.Get()) Sc->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}

	bool Gap(float& OutFrom, float& OutTo) { OutFrom = S.GapFrom; OutTo = S.GapTo; return S.bGap; }

	bool Tick(AZoogiGameMode* G, float Dt, float HeadAng, float Dip, FVector& OutCore)
	{
		const FRest& Rr = Rest();
		if (!G || !G->Arena || !Rr.bOk) return false;
		if (S.G.Get() != G || !S.Wyrm.IsValid()) Build(G);
		AActor* A = S.Wyrm.Get(); if (!A) return false;
		UPoseableMeshComponent* Pm = Cast<UPoseableMeshComponent>(A->GetRootComponent()); if (!Pm) return false;
		S.T += Dt;
		const float t = S.T;
		static const float ArcDeg = FMath::Clamp(FlagF(TEXT("ZoogiWyrmArc="), 270.f), 120.f, 340.f);
		static const float BodyR = FlagF(TEXT("ZoogiWyrmBodyR="), 300.f);
		static const float Slither = FlagF(TEXT("ZoogiWyrmSlither="), 3.f);
		const float Sc = BodyR / Rr.ModelR; // mesh scale: the body this thick
		const FVector Ctr = G->Arena->GetActorLocation(), Up(0, 0, 1);
		float Floor = Ctr.Z; for (AZoogiBall* B : G->Balls) if (B && !B->bOut) { Floor = B->BallLocation().Z - ZoogiConst::ZoogiRadius; break; }
		const float ER = G->Arena->GetKnockoffRadius(); // the court edge (world units, as the boss uses it)
		const float Rc = ER + BodyR * 0.85f;  // the body hugs the rim: its inner side just over the edge
		const float Zb = Floor + BodyR * 0.55f;
		// the head rears over the rim at the boss's angle (it sways around it - the slither), the body runs back round the rim
		const float NeckDeg = 26.f;
		// b441 (Evan: "the weak spot is its tail or random spot on its body not near its head"): HeadAng is the raid's weak point on
		// the rim; the wyrm lays a random stretch of its body (tail .. mid) over it, so the head rears well away from it
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(S.LastWeak, HeadAng)) > 20.f || S.LastWeak > 1e8f) // a new weak spot (the raid moves it when a stop clears)
		{
			static const float ForceU = FlagF(TEXT("ZoogiWyrmWeakU="), -1.f);
			S.WeakU = ForceU >= 0.f ? ForceU : FMath::FRandRange(0.06f, 0.55f); S.LastWeak = HeadAng;
			UE_LOG(LogZoogi, Log, TEXT("WYRM RING: weak point at yaw %.0f = %.0f%% along the body from the tail"), HeadAng, S.WeakU * 100.f);
		}
		const float HaWant = HeadAng + ArcDeg - S.WeakU * (ArcDeg - NeckDeg);
		if (!S.bHaInit) { S.bHaInit = true; S.HaNow = HaWant; }
		else { const float Dl = FMath::FindDeltaAngleDegrees(S.HaNow, HaWant); S.HaNow += FMath::Clamp(Dl, -50.f * Dt, 50.f * Dt); } // it slithers round to the new spot
		const float Ha = S.HaNow + 3.f * FMath::Sin(t * 0.21f) + Slither * 0.5f * FMath::Sin(t * 0.05f);
		const float A0 = Ha - ArcDeg, A1 = Ha - NeckDeg;
		auto Rim = [&](float Deg, float Rad, float Z) { const float a = FMath::DegreesToRadians(Deg); return FVector(Ctr.X + FMath::Cos(a) * Rad, Ctr.Y + FMath::Sin(a) * Rad, Z); };
		TArray<FVector> Path;
		const int32 NArc = 72;
		for (int32 i = 0; i <= NArc; ++i)
		{
			const float u = (float)i / NArc, Deg = FMath::Lerp(A0, A1, u);
			// a travelling S-wave in and out (the slither), none at the tail tip
			const float Wv = FMath::Sin(u * 18.f - t * 2.4f) * 55.f * FMath::Clamp(u * 6.f, 0.f, 1.f);
			Path.Add(Rim(Deg, Rc + Wv, Zb + 20.f * FMath::Sin(u * 11.f - t * 1.7f)));
		}
		// the neck rises off the rim to the head over the edge, looking down into the court
		const float Rise = FMath::Lerp(1150.f, 350.f, FMath::Clamp(Dip, 0.f, 1.f)) + 60.f * FMath::Sin(t * 1.3f);
		const FVector HeadP = Rim(Ha, ER + BodyR * 0.5f, Floor + Rise);
		const FVector N0 = Path.Last();
		const FVector Tan = FVector(-FMath::Sin(FMath::DegreesToRadians(A1)), FMath::Cos(FMath::DegreesToRadians(A1)), 0.f);
		const float Dn = (float)FVector::Dist(N0, HeadP);
		const FVector Cp = N0 + Tan * Dn * 0.55f + Up * Rise * 0.55f;
		for (int32 i = 1; i <= 16; ++i) { const float u = (float)i / 16.f; Path.Add(FMath::Lerp(FMath::Lerp(N0, Cp, u), FMath::Lerp(Cp, HeadP, u), u)); }
		TArray<float> Cum; Cum.Add(0.f); for (int32 i = 1; i < Path.Num(); ++i) Cum.Add(Cum.Last() + (float)FVector::Dist(Path[i - 1], Path[i]));
		const float Len = Cum.Last();
		// the joints spread along the whole path by the rest proportions (the body stretches to cover the arc)
		TArray<FVector> J; J.SetNum(K + 1);
		for (int32 k = 0; k <= K; ++k) J[k] = Along(Path, Cum, Len * Rr.Cum[k] / Rr.Total);
		const FVector Loc = J[0];
		A->SetActorLocationAndRotation(Loc, FRotator::ZeroRotator);
		A->SetActorScale3D(FVector(Sc));
		if (S.bShow && A->IsHidden()) A->SetActorHiddenInGame(false);
		const float Inv = 1.f / FMath::Max(0.001f, Sc);
		// b441 (Evan: "the head needs to be upright"): full frames, not shortest-arc turns - the back stays up (+Z in the model) and,
		// where the neck stands up, faces out of the court
		const FVector RestUp(0, 0, 1);
		auto Frame = [](const FVector& X, const FVector& Zh) { return FRotationMatrix::MakeFromXZ(X, Zh).ToQuat(); };
		for (int32 k = 0; k < K; ++k)
		{
			FVector D = (J[k + 1] - J[k]).GetSafeNormal(); if (D.IsNearlyZero()) D = (J[K] - J[0]).GetSafeNormal();
			const FVector Out = FVector(J[k].X - Ctr.X, J[k].Y - Ctr.Y, 0.f).GetSafeNormal();
			const float Va = FMath::Clamp((FMath::Abs((float)D.Z) - 0.3f) / 0.5f, 0.f, 1.f);
			const FVector Hint = (Up * (1.f - Va) + Out * Va).GetSafeNormal();
			const FQuat Q = Frame(D, Hint) * Frame(Rr.Dir[k], RestUp).Inverse() * Rr.Rot[k];
			Pm->SetBoneTransformByName(Rr.Names[k], FTransform(Q, (J[k] - Loc) * Inv, FVector::OneVector), EBoneSpaces::ComponentSpace);
		}
		FVector Fwd = (Ctr + Up * 120.f - HeadP).GetSafeNormal();
		const FVector Lk = (FVector(Ctr.X, Ctr.Y, Floor) - HeadP).GetSafeNormal2D();
		Fwd = (Fwd * 0.6f + Lk * 0.4f).GetSafeNormal();
		const FQuat Qh = Frame(Fwd, Up) * Frame(Rr.HeadDir, RestUp).Inverse() * Rr.HeadRot;
		Pm->SetBoneTransformByName(Rr.Head, FTransform(Qh, (J[K] - Loc) * Inv, FVector::OneVector), EBoneSpaces::ComponentSpace);
		OutCore = J[K] + Fwd * (600.f * Sc) + Up * (260.f * Sc); // b441: the face (cams frame it; the weak point is on the body)
		// the wall along the body on the rim (not the rising neck)
		const float ArcLen = Cum[NArc];
		const int32 NC = FMath::Clamp(FMath::CeilToInt(ArcLen / (BodyR * 1.15f)) + 1, 2, S.Cols.Num());
		for (int32 i = 0; i < S.Cols.Num(); ++i)
			if (USphereComponent* C = S.Cols[i].Get())
			{
				if (i >= NC) { if (C->GetCollisionEnabled() != ECollisionEnabled::NoCollision) C->SetCollisionEnabled(ECollisionEnabled::NoCollision); continue; }
				if (S.bShow && C->GetCollisionEnabled() == ECollisionEnabled::NoCollision) C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				C->SetSphereRadius(BodyR, false);
				C->SetWorldLocation(Along(Path, Cum, ArcLen * (float)i / (NC - 1)), false, nullptr, ETeleportType::TeleportPhysics);
			}
		// the backstop: the spheres are the wall, but a sphere teleported onto a resting ball can squeeze it out - so nothing that
		// touches the body side of the rim may cross it (only the gap between head and tail rings out)
		auto Backstop = [&](USphereComponent* P)
		{
			if (!S.bShow || !P || !P->IsSimulatingPhysics()) return;
			const FVector L = P->GetComponentLocation(); FVector2D D(L - Ctr); const float Rr2 = D.Size();
			const float Lim = ER - 10.f;
			if (Rr2 < Lim || L.Z < Floor - 150.f || L.Z > Zb + BodyR) return;
			const float Ang = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
			const float Into = FMath::Fmod(FMath::Fmod(Ang - A0, 360.f) + 360.f, 360.f);
			if (Into > ArcDeg - NeckDeg + 2.f) return; // in the gap or under the rising neck: free to go
			D /= FMath::Max(1.f, Rr2);
			P->SetWorldLocation(FVector(Ctr.X + D.X * Lim, Ctr.Y + D.Y * Lim, L.Z), false, nullptr, ETeleportType::TeleportPhysics);
			FVector V = P->GetPhysicsLinearVelocity(); const float Vr = V.X * D.X + V.Y * D.Y;
			if (Vr > 0.f) { V -= FVector(D.X, D.Y, 0.f) * Vr * 1.55f; P->SetPhysicsLinearVelocity(V); }
		};
		if (S.bShow)
		{
			for (AZoogiBall* B : G->Balls) if (B && !B->bOut) Backstop(B->Sphere);
			for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut) Backstop(O->Sphere);
		}
		// -ZoogiWyrmWallTest: throw every Zoogi at the body (must bounce back), then through the gap (must ring out)
		static const bool bWallTest = FParse::Param(FCommandLine::Get(), TEXT("ZoogiWyrmWallTest"));
		if (bWallTest)
		{
			static int32 Phase = 0;
			static TArray<TWeakObjectPtr<USphereComponent>> Probes;
			auto Throw = [&](float Deg, const TCHAR* What)
			{	// probe balls the size and collision of a Zoogi (the game's own Zoogis sit frozen between turns)
				if (Probes.Num() == 0)
					if (AActor* Pa = G->GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Ctr)))
						for (int32 i = 0; i < 5; ++i)
						{
							USphereComponent* P = NewObject<USphereComponent>(Pa); P->InitSphereRadius(ZoogiConst::ZoogiRadius);
							if (i == 0) Pa->SetRootComponent(P);
							P->SetCollisionProfileName(TEXT("PhysicsActor")); P->SetCollisionObjectType(ECC_Pawn); P->BodyInstance.bUseCCD = true;
							P->SetUsingAbsoluteLocation(true); P->SetHiddenInGame(false); P->SetVisibility(true); P->ShapeColor = FColor::Red;
							P->RegisterComponent(); P->SetSimulatePhysics(true); Probes.Add(P);
						}
				int32 n = 0;
				for (const TWeakObjectPtr<USphereComponent>& Wp : Probes) if (USphereComponent* P = Wp.Get())
				{
					const float a = FMath::DegreesToRadians(Deg + 9.f * (n - 2)); const FVector Dv(FMath::Cos(a), FMath::Sin(a), 0.f);
					P->SetWorldLocation(FVector(Ctr.X, Ctr.Y, Floor + ZoogiConst::ZoogiRadius + 5.f) + Dv * ER * 0.45f, false, nullptr, ETeleportType::TeleportPhysics);
					P->SetPhysicsLinearVelocity(Dv * 4200.f); ++n;
				}
				UE_LOG(LogZoogi, Log, TEXT("WYRM WALLTEST: threw %d probe Zoogis at %.0f deg (%s)"), n, FRotator::NormalizeAxis(Deg), What);
			};
			auto Report = [&](const TCHAR* What)
			{
				int32 Past = 0;
				for (const TWeakObjectPtr<USphereComponent>& Wp : Probes) if (USphereComponent* P = Wp.Get())
				{
					const FVector2D Pp(P->GetComponentLocation() - Ctr); const bool bOut = Pp.Size() > ER + 40.f; Past += bOut;
					UE_LOG(LogZoogi, Log, TEXT("WYRM WALLTEST %s: probe r%.0f (ring-out past %.0f) ang %.0f z%.0f -> %s"), What, Pp.Size(), ER + 40.f, FMath::RadiansToDegrees(FMath::Atan2(Pp.Y, Pp.X)), P->GetComponentLocation().Z - Floor, bOut ? TEXT("RING OUT") : TEXT("kept in"));
				}
				UE_LOG(LogZoogi, Log, TEXT("WYRM WALLTEST %s: %d of %d rang out"), What, Past, Probes.Num());
			};
			for (const TWeakObjectPtr<USphereComponent>& Wp : Probes) Backstop(Wp.Get());
			if (Phase == 0 && t > 6.f) { Phase = 1; Throw(Ha - ArcDeg * 0.5f, TEXT("into the body")); }
			else if (Phase == 1 && t > 8.5f) { Phase = 2; Report(TEXT("after body")); }
			else if (Phase == 2 && t > 9.f) { Phase = 3; Throw(Ha + (360.f - ArcDeg) * 0.5f, TEXT("into the gap")); }
			else if (Phase == 3 && t > 11.5f) { Phase = 4; Report(TEXT("after gap")); }
			else if (Phase == 4 && t > 12.f) { Phase = 5; Throw(A0 + 25.f, TEXT("into the tail")); }
			else if (Phase == 5 && t > 14.5f) { Phase = 6; Report(TEXT("after tail")); }
			else if (Phase == 6 && t > 15.f) { Phase = 7; Throw(A1 - 20.f, TEXT("into the neck base")); }
			else if (Phase == 7 && t > 17.5f) { Phase = 8; Report(TEXT("after neck base")); }
		}
		// the gap: from the head round to the tail
		S.GapFrom = FRotator::NormalizeAxis(Ha); S.GapTo = FRotator::NormalizeAxis(A0 + 360.f); S.bGap = true;
		if (!S.bLogged) { S.bLogged = true; UE_LOG(LogZoogi, Log, TEXT("WYRM RING: rim r%.0f, body r%.0f (scale %.2f, stretch %.2f), arc %.0f deg, gap %.0f..%.0f, %d wall spheres, head %s"),
			ER, BodyR, Sc, Len / (Rr.Total * Sc), ArcDeg, S.GapFrom, S.GapTo, NC, *HeadP.ToCompactString()); }
		return true;
	}
}
