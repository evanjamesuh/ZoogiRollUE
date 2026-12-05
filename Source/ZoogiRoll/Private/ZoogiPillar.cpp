#include "ZoogiPillar.h"
#include "ZoogiTypes.h"
#include "ZoogiRoll.h"
#include "ZoogiAnimeSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "CableComponent.h"

AZoogiPillar::AZoogiPillar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AZoogiPillar::Part(UStaticMesh* Mesh, UMaterialInstanceDynamic* M)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh); C->SetupAttachment(RootComponent);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
	C->SetMaterial(0, M); C->SetVisibility(false);
	C->RegisterComponent();
	return C;
}

AZoogiPillar* AZoogiPillar::Spawn(UWorld* World, AActor* InFrom, const FLinearColor& InColor, float InHeight, float InLife)
{
	if (!World || !InFrom || World->GetNetMode() == NM_DedicatedServer) return nullptr;
	if (FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoPillar"))) return nullptr;
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZoogiPillar* P = World->SpawnActor<AZoogiPillar>(AZoogiPillar::StaticClass(), FTransform(InFrom->GetActorLocation()), SP);
	if (!P) return nullptr;
	P->From = InFrom; P->Color = InColor; P->Height = InHeight; P->Life = InLife; P->R.Initialize(FMath::Rand());
	P->Build(World);
	UE_LOG(LogZoogi, Log, TEXT("PILLAR spawned on %s (h %.0f, life %.1f)"), *InFrom->GetName(), InHeight, InLife);
	return P;
}

void AZoogiPillar::Build(UWorld* World)
{
	const FLinearColor Hot = FMath::Lerp(Color, FLinearColor::White, 0.75f);
	MCore = ZoogiUtil::FxMID(this, Hot, 40.f);
	MCol = ZoogiUtil::FxMID(this, Color, 18.f);
	MDisc = ZoogiUtil::FxMID(this, Color, 10.f);
	UStaticMesh* Cyl = ZoogiUtil::BasicShape(TEXT("Cylinder"));
	UStaticMesh* Cube = ZoogiUtil::BasicShape(TEXT("Cube"));
	UStaticMesh* Sph = ZoogiUtil::BasicShape(TEXT("Sphere"));
	Core = Part(Cyl, MCore);
	Halo = Part(Cyl, MCol);
	Disc = Part(Cyl, MDisc);
	Ring = Part(Cyl, MCol);
	Flare = Part(Sph, MCore);
	for (int32 i = 0; i < 2 * StrandSegs; ++i) Strand.Add(Part(Cube, MCol));
	for (int32 i = 0; i < Rays; ++i) RayC.Add(Part(Cube, MCore));
	for (int32 i = 0; i < NumSparks; ++i)
	{
		Spark.Add(Part(Cube, i % 3 ? MCol : MCore));
		const float A = R.FRandRange(0.f, 2.f * PI);
		const float Sp = R.FRandRange(250.f, 700.f);
		SparkP.Add(FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 20.f);
		SparkV.Add(FVector(FMath::Cos(A) * Sp, FMath::Sin(A) * Sp, R.FRandRange(150.f, 650.f)));
	}
}

AZoogiPillar* AZoogiPillar::SpawnBeam(UWorld* World, AActor* InFrom, AActor* InTo, UCableComponent* InLink, float InRest, const FLinearColor& InColor)
{
	if (!World || !InFrom || !InTo || World->GetNetMode() == NM_DedicatedServer) return nullptr;
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZoogiPillar* P = World->SpawnActor<AZoogiPillar>(AZoogiPillar::StaticClass(), FTransform(InFrom->GetActorLocation()), SP);
	if (!P) return nullptr;
	P->bBeam = true; P->From = InFrom; P->To = InTo; P->Link = InLink; P->Rest = InRest; P->Color = InColor; P->Life = 1e6f;
	P->R.Initialize(FMath::Rand());
	P->Build(World);
	for (int32 i = 0; i < P->SparkP.Num(); ++i) P->SparkV[i] = FVector::ZeroVector;
	UE_LOG(LogZoogi, Log, TEXT("TETHER BEAM %s -> %s (rest %.0f)"), *InFrom->GetName(), *InTo->GetName(), InRest);
	return P;
}

void AZoogiPillar::Layout(float K, bool bJag)
{
	if (AActor* F = From.Get()) Base = F->GetActorLocation() - FVector(0, 0, ZoogiConst::ZoogiRadius - 2.f);
	const float Grow = FMath::Clamp(K * Life / 0.2f, 0.f, 1.f);                  // shoots up in 0.2 s
	const float Fade = FMath::Clamp((Life - K * Life) / 0.6f, 0.f, 1.f);         // fades over the last 0.6 s
	const float H = Height * FMath::InterpEaseOut(0.f, 1.f, Grow, 2.f);
	const float Thin = FMath::Lerp(1.f, 0.35f, 1.f - Fade);
	const FVector Mid = Base + FVector(0, 0, H * 0.5f);
	auto Show = [](UStaticMeshComponent* C, bool b) { if (C) C->SetVisibility(b); };
	// core + halo (engine cylinder: 100 cm wide, 100 cm tall, centred)
	Core->SetWorldLocation(Mid); Core->SetWorldScale3D(FVector(0.13f * Thin, 0.13f * Thin, FMath::Max(H, 1.f) / 100.f)); Show(Core, H > 5.f);
	Halo->SetWorldLocation(Mid); Halo->SetWorldScale3D(FVector(0.34f * Thin, 0.34f * Thin, FMath::Max(H, 1.f) / 100.f)); Show(Halo, H > 5.f);
	// ground disc + expanding ring
	Disc->SetWorldLocation(Base + FVector(0, 0, 1.f)); Disc->SetWorldScale3D(FVector(2.4f, 1.9f, 0.015f) * (0.6f + 0.4f * Grow)); Show(Disc, true);
	const float RingS = 1.f + 5.f * K;
	Ring->SetWorldLocation(Base + FVector(0, 0, 2.f)); Ring->SetWorldScale3D(FVector(RingS, RingS, 0.01f)); Show(Ring, K < 0.55f);
	// starburst flare on top
	const FVector Top = Base + FVector(0, 0, H);
	const float Pulse = 0.85f + 0.3f * FMath::Sin(Age * 38.f);
	Flare->SetWorldLocation(Top); Flare->SetWorldScale3D(FVector(0.75f * Pulse * Fade + 0.05f)); Show(Flare, Grow > 0.6f);
	if (bJag)
	{
		for (int32 i = 0; i < Rays; ++i)
		{
			FVector D = FVector(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), R.FRandRange(-0.6f, 1.f)).GetSafeNormal();
			const float L = R.FRandRange(50.f, 140.f) * Fade;
			UStaticMeshComponent* C = RayC[i];
			C->SetWorldLocation(Top + D * L * 0.5f); C->SetWorldRotation(D.Rotation());
			C->SetWorldScale3D(FVector(L / 100.f, 0.035f, 0.035f)); C->SetVisibility(Grow > 0.6f && L > 4.f);
		}
		// two strands spiralling round the beam, re-jittered so they crackle
		for (int32 s = 0; s < 2; ++s)
		{
			FVector Prev = Base;
			for (int32 j = 0; j < StrandSegs; ++j)
			{
				const float T = (j + 1.f) / StrandSegs;
				const float A = s * PI + T * 5.f * PI + Age * 9.f;
				const float Rad = (22.f + 10.f * R.FRand()) * Thin;
				const FVector Q = Base + FVector(FMath::Cos(A) * Rad, FMath::Sin(A) * Rad, H * T * 0.92f + R.FRandRange(-6.f, 6.f));
				UStaticMeshComponent* C = Strand[s * StrandSegs + j];
				const FVector D = Q - Prev; const float L = D.Size();
				C->SetWorldLocation((Prev + Q) * 0.5f); C->SetWorldRotation(D.Rotation());
				C->SetWorldScale3D(FVector(L / 100.f, 0.045f * Thin, 0.045f * Thin)); C->SetVisibility(L > 1.f && R.FRand() > 0.08f);
				Prev = Q;
			}
		}
	}
	// strengths fade with the pillar
	MCore->SetScalarParameterValue(TEXT("Strength"), 40.f * Fade * (0.85f + 0.15f * Pulse));
	MCol->SetScalarParameterValue(TEXT("Strength"), 18.f * Fade);
	MDisc->SetScalarParameterValue(TEXT("Strength"), 10.f * Fade);
}

void AZoogiPillar::BeamTick(float Dt)
{
	AActor* A = From.Get(); AActor* B = To.Get();
	if (!A || !B || !Link.IsValid()) { Destroy(); return; } // the band let go / was dropped
	Age += Dt;
	const FVector Pa = A->GetActorLocation(), Pb = B->GetActorLocation();
	const float Dist = FVector::Dist2D(Pa, Pb);
	const float T01 = FMath::Clamp((Dist - Rest) / 900.f, 0.f, 1.f);       // 0 slack .. 1 about to snap
	const float Shoot = FMath::Clamp(Age / 0.2f, 0.f, 1.f);                 // shoots out from you to the rival in 0.2 s
	const FVector End = FMath::Lerp(Pa, Pb, FMath::InterpEaseOut(0.f, 1.f, Shoot, 2.f));
	const FVector Ax = End - Pa; const float L = Ax.Size();
	const FVector Dir = L > 1.f ? Ax / L : FVector::ForwardVector;
	const FRotator Rot = FRotationMatrix::MakeFromZ(Dir).Rotator(); // engine cylinder runs along Z
	const float Thin = FMath::Lerp(1.f, 0.45f, T01);
	const FLinearColor Col = FMath::Lerp(Color, FLinearColor(1.f, 0.18f, 0.08f), T01);
	const float Buzz = 0.85f + 0.3f * FMath::Sin(Age * (30.f + 50.f * T01));
	const FVector Mid = (Pa + End) * 0.5f;
	Core->SetWorldLocation(Mid); Core->SetWorldRotation(Rot); Core->SetWorldScale3D(FVector(0.07f * Thin, 0.07f * Thin, FMath::Max(L, 1.f) / 100.f)); Core->SetVisibility(L > 5.f);
	Halo->SetWorldLocation(Mid); Halo->SetWorldRotation(Rot); Halo->SetWorldScale3D(FVector(0.2f * Thin, 0.2f * Thin, FMath::Max(L, 1.f) / 100.f)); Halo->SetVisibility(L > 5.f);
	Disc->SetVisibility(false); Ring->SetVisibility(false);
	Flare->SetWorldLocation(End); Flare->SetWorldScale3D(FVector(0.45f * Buzz)); Flare->SetVisibility(Shoot > 0.6f);
	NextJag -= Dt;
	if (NextJag <= 0.f)
	{
		NextJag = 0.04f;
		const FVector S1 = FVector::CrossProduct(Dir, FVector::UpVector).GetSafeNormal(), S2 = FVector::CrossProduct(S1, Dir);
		for (int32 s = 0; s < 2; ++s)
		{
			FVector Prev = Pa;
			for (int32 j = 0; j < StrandSegs; ++j)
			{
				const float T = (j + 1.f) / StrandSegs;
				const float An = s * PI + T * FMath::Max(L / 60.f, 4.f) + Age * 11.f;
				const float Rad = (14.f + 7.f * R.FRand()) * Thin;
				const FVector Q = Pa + Dir * (L * T) + (S1 * FMath::Cos(An) + S2 * FMath::Sin(An)) * Rad;
				UStaticMeshComponent* C = Strand[s * StrandSegs + j];
				const FVector D = Q - Prev; const float Ls = D.Size();
				C->SetWorldLocation((Prev + Q) * 0.5f); C->SetWorldRotation(D.Rotation());
				C->SetWorldScale3D(FVector(Ls / 100.f, 0.035f * Thin, 0.035f * Thin)); C->SetVisibility(Ls > 1.f && R.FRand() > 0.06f);
				Prev = Q;
			}
		}
		for (int32 i = 0; i < Rays; ++i)
		{	// a crackling starburst where the band grips the rival
			const FVector D = FVector(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), R.FRandRange(-0.5f, 1.f)).GetSafeNormal();
			const float Lr = R.FRandRange(25.f, 70.f) * (0.7f + 0.6f * T01);
			UStaticMeshComponent* C = RayC[i];
			C->SetWorldLocation(End + D * Lr * 0.5f); C->SetWorldRotation(D.Rotation());
			C->SetWorldScale3D(FVector(Lr / 100.f, 0.025f, 0.025f)); C->SetVisibility(Shoot > 0.6f);
		}
	}
	// sparks drip off the band (more when it is stretched)
	for (int32 i = 0; i < Spark.Num(); ++i)
	{
		SparkV[i].Z -= 1400.f * Dt; SparkP[i] += SparkV[i] * Dt;
		if (SparkP[i].Z < -60.f || SparkV[i].IsNearlyZero())
		{
			if (R.FRand() < 0.15f + 0.6f * T01) { SparkP[i] = Dir * L * R.FRand(); SparkV[i] = FVector(R.FRandRange(-250.f, 250.f), R.FRandRange(-250.f, 250.f), R.FRandRange(50.f, 350.f)); }
			else { Spark[i]->SetVisibility(false); SparkV[i] = FVector::ZeroVector; continue; }
		}
		UStaticMeshComponent* C = Spark[i];
		C->SetWorldLocation(Pa + SparkP[i]); C->SetWorldRotation(SparkV[i].Rotation());
		C->SetWorldScale3D(FVector(0.12f, 0.025f, 0.025f)); C->SetVisibility(true);
	}
	const FLinearColor Hot = FMath::Lerp(Col, FLinearColor::White, 0.7f);
	MCore->SetVectorParameterValue(TEXT("Color"), Hot); MCore->SetScalarParameterValue(TEXT("Strength"), 34.f * Buzz * Shoot);
	MCol->SetVectorParameterValue(TEXT("Color"), Col); MCol->SetScalarParameterValue(TEXT("Strength"), (14.f + 10.f * T01) * Shoot);
}

void AZoogiPillar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min((float)FApp::GetDeltaTime(), 0.05f);
	if (bBeam) { BeamTick(Dt); return; }
	if (UZoogiAnimeSubsystem* An = GetWorld() ? GetWorld()->GetSubsystem<UZoogiAnimeSubsystem>() : nullptr)
		if (An->IsBusy() && Wait < 4.f) { Wait += Dt; TArray<UStaticMeshComponent*> All; GetComponents(All); for (UStaticMeshComponent* C : All) C->SetVisibility(false); return; }
	Age += Dt;
	if (Age > Life) { Destroy(); return; }
	NextJag -= Dt;
	const bool bJag = NextJag <= 0.f; if (bJag) NextJag = 0.04f;
	const float K = Age / Life;
	Layout(K, bJag);
	// sparks spray out of the base and fall
	for (int32 i = 0; i < Spark.Num(); ++i)
	{
		SparkV[i].Z -= 1400.f * Dt; SparkP[i] += SparkV[i] * Dt;
		if (SparkP[i].Z < 0.f) { SparkP[i].Z = 0.f; SparkV[i] *= FVector(0.5f, 0.5f, -0.3f); }
		const FVector D = SparkV[i].GetSafeNormal();
		UStaticMeshComponent* C = Spark[i];
		C->SetWorldLocation(Base + SparkP[i]); C->SetWorldRotation(D.Rotation());
		C->SetWorldScale3D(FVector(0.16f, 0.03f, 0.03f));
		C->SetVisibility(Age < Life * 0.75f && (i * 0.02f) < Age);
	}
}
