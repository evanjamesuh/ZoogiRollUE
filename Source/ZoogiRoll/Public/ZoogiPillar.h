// Nov 25 b369 (Evan sent a picture of glowing light pillars - "Build a look alike for free"):
// a pillar of light that shoots up from a marble when it casts a superpower: a hot white core inside a glow in the
// player's colour, two energy strands spiralling up it, a starburst flare on top, a glowing disc on the ground and
// sparks spraying out of the base. Built from engine basic shapes + the additive FX material (no paid assets).
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZoogiPillar.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UCableComponent;

UCLASS()
class ZOOGIROLL_API AZoogiPillar : public AActor
{
	GENERATED_BODY()
public:
	AZoogiPillar();
	static AZoogiPillar* Spawn(UWorld* World, AActor* From, const FLinearColor& Color, float Height = 720.f, float Life = 1.9f);
	/** b371 (Evan: "use that shit as a tether"): the same pillar look lying flat as the TETHER band from From to To.
	 *  Lives while Link (the band's hidden cable) lives; Rest = the band's slack length (cm) - stretched past it the beam goes thin and red-hot. */
	static AZoogiPillar* SpawnBeam(UWorld* World, AActor* From, AActor* To, UCableComponent* Link, float Rest, const FLinearColor& Color);
	virtual void Tick(float DeltaSeconds) override;
private:
	static constexpr int32 StrandSegs = 16;
	static constexpr int32 Rays = 10;
	static constexpr int32 NumSparks = 26;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Halo;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Disc;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Flare;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Strand;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RayC;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Spark;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MCore;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MCol;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MDisc;
	TWeakObjectPtr<AActor> From;
	TWeakObjectPtr<AActor> To;
	TWeakObjectPtr<UCableComponent> Link;
	bool bBeam = false;
	float Rest = 0.f;
	FVector Base = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	TArray<FVector> SparkP, SparkV;
	float Height = 720.f, Life = 1.9f, Age = 0.f, Wait = 0.f, NextJag = 0.f;
	FRandomStream R;
	UStaticMeshComponent* Part(UStaticMesh* Mesh, UMaterialInstanceDynamic* M);
	void Layout(float K, bool bJag);
	void BeamTick(float Dt);
	void Build(UWorld* World);
};
