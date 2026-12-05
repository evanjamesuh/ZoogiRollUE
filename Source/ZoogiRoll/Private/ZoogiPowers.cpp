// Zoogi powers (abilities from ZOOGI_ROSTER), implemented on AZoogiGameMode.
#include "ZoogiGameMode.h"
#include "ZoogiScreenSmash.h" // b433
#include "ZoogiStormCombo.h" // b435
#include "ZoogiGattling.h"
#include "ZoogiBounty.h"
#include "ZoogiShowtime.h"
#include "ZoogiSkillLab.h"
#include "ZoogiFrozenFun.h"
#include "ZoogiActionFun.h"
#include "ZoogiPlayerController.h"
#include "ZoogiRoll.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiClone.h"
#include "ZoogiFX.h"
#include "ZoogiArena.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ZoogiProgression.h"
#include "ZoogiPhysics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ZoogiWolfPack.h"
#include "ZoogiSignature.h" // b327
#include "ZoogiP5Command.h" // b400 Chapter 9 skill list

namespace
{
	constexpr float ExplosionRadius = 310.f;   // balance Oct 3: 450 -> 390 -> 360; Oct 4: 360 -> 310 (Hotstreak won 62% of the 3rd 20-match sample)
	constexpr float ShadowRadius = 520.f;
	constexpr float RuneSealRadius = 460.f;  // Sera (Oct 6): a smaller Shadow Stun pulse that binds instead of freezing
	constexpr float LockOnCone = 35.f;
	constexpr float LockOnRange = 2600.f;
	constexpr float BindShotScale = 0.65f;
	constexpr float BindHitBoost = 1.25f;
	// Everyone gets a perfect lock-on line now, so Pinpoint's power also makes the locked shot hit harder.
	constexpr float PinpointPowerBoost = 1.3f;
	constexpr int32 MaxCharges = 3;

	FLinearColor PowerColor(EZoogiPower P)
	{
		switch (P)
		{
		case EZoogiPower::WolfPack: return FLinearColor(0.45f, 0.65f, 1.f);
		case EZoogiPower::Explosion: return FLinearColor(1.f, 0.38f, 0.06f);
		case EZoogiPower::Ricochet: return FLinearColor(0.25f, 0.55f, 1.f);
		case EZoogiPower::LockOn: return FLinearColor(0.7f, 0.35f, 1.f);
		case EZoogiPower::StaticShock: return FLinearColor(1.f, 0.85f, 0.15f);
		case EZoogiPower::BandageBind: return FLinearColor(0.9f, 0.78f, 0.55f);
		case EZoogiPower::ShadowStun: return FLinearColor(0.45f, 0.15f, 0.95f);
		case EZoogiPower::RuneSeal: return FLinearColor(0.62f, 0.8f, 1.f);
		case EZoogiPower::BoltBalls: return FLinearColor(0.62f, 0.32f, 1.f); // b328
		}
		return FLinearColor::White;
	}

	FVector ActorPos(const AActor* A)
	{
		if (const AZoogiBall* B = Cast<AZoogiBall>(A)) return B->BallLocation();
		if (const AZoogiOrb* O = Cast<AZoogiOrb>(A)) return O->OrbLocation();
		return A ? A->GetActorLocation() : FVector::ZeroVector;
	}

	void PushActor(AActor* A, const FVector& Planar, float Up, int32 Credit)
	{
		if (AZoogiBall* B = Cast<AZoogiBall>(A))
		{
			const FVector V = B->GetBallVelocity();
			B->SetPlanarVelocity(FVector(V.X, V.Y, 0.f) + Planar, Up);
			if (Credit >= 0 && B->PlayerIndex != Credit) B->LastHitPlayer = Credit;
		}
		else if (AZoogiOrb* O = Cast<AZoogiOrb>(A))
		{
			O->Sphere->WakeRigidBody();
			const FVector V = O->Sphere->GetPhysicsLinearVelocity();
			O->Sphere->SetPhysicsLinearVelocity(FVector(V.X + Planar.X, V.Y + Planar.Y, Up != 0.f ? Up : V.Z));
			if (Credit >= 0) O->LastHitBy = Credit;
		}
	}
}

TArray<AActor*> AZoogiGameMode::LiveTargets(const AZoogiBall* Except) const
{
	TArray<AActor*> Out;
	for (AZoogiOrb* O : Orbs) if (O && !O->bOut) Out.Add(O);
	for (AZoogiBall* B : Balls) if (B && B != Except && !B->bOut && !IsAlly(B, Except)) Out.Add(B);
	return Out;
}

bool AZoogiGameMode::CanUsePower() const
{
	const AZoogiBall* B = GetActiveBall();
	if (!B || B->bOut || bPowerUsed) return false;
	if (bArtifactMode && !WolfPackOnly()) return false; // artifact mode: signature powers only ride along with an affinity Infuse (ZoogiAwaken.cpp); Oct 28: classic / 2v2 keep Wolf Pack
	if (B->Charges <= 0 && !bPowerArmed) return false;
	const EZoogiPower P = B->Def.PowerKind;
	if (ZoogiUtil::IsArmedPower(P)) return Phase == EZoogiPhase::Aiming;
	if (P == EZoogiPower::WolfPack) return FParse::Param(FCommandLine::Get(), TEXT("ZoogiWolfSuperpower")) && Phase == EZoogiPhase::Rolling && PhaseTime < 6.f; // b66: Wolf Pack = the skill only
	return (Phase == EZoogiPhase::Aiming || Phase == EZoogiPhase::Rolling) && PhaseTime < 8.f;
}

void AZoogiGameMode::ForceResolveNow(const TCHAR* Why)
{
	if (Phase != EZoogiPhase::Rolling) return;
	UE_LOG(LogZoogi, Log, TEXT("SETTLE forced resolve: %s"), Why);
	EndPowers();
	PullLeft = 0.f;
	CheckKnockoffs();
	SetStage(EZoogiStage::Resolve);
}

bool AZoogiGameMode::TryPower()
{
	// b62 (Evan: "You can't activate super while clashing")
	if (UZoogiFunSys* Fc = UZoogiFunSys::Get(this)) if (Fc->ClashOn()) return false;
	if (ZoogiShowtime::FireArmed(this)) return true; // b142: SHOWTIME armed the Awaken -> SUPERPOWER fires it
	if (UZoogiFunSys* Fun = UZoogiFunSys::Get(this)) if (Fun->TryUltimate(this)) return true; // build 25: full SUPER meter -> signature ultimate
	AZoogiBall* B = GetActiveBall();
	if (!B || !CanUsePower()) return false;
	const EZoogiPower P = B->Def.PowerKind;
	if (ZoogiUtil::IsArmedPower(P))
	{
		bPowerArmed = !bPowerArmed; // toggle; the charge is spent when the shot fires
		ZoogiUtil::PlaySfx(this, TEXT("Arm"), 0.7f, bPowerArmed ? 1.f : 0.8f);
		AZoogiFX::Spawn(GetWorld(), B->BallLocation(), PowerColor(P), bPowerArmed ? 120.f : 60.f, 0.45f, true, 5.f, B);
		UE_LOG(LogZoogi, Log, TEXT("P%d %s %s %s"), B->PlayerIndex + 1, *B->Def.Name, bPowerArmed ? TEXT("armed") : TEXT("disarmed"), *B->Def.Ability);
		return true;
	}
	FireInstantPower(B);
	return true;
}

namespace ZoogiSkills { bool BoltFireAt(AZoogiGameMode* G, AZoogiBall* B, const FVector& From, AActor* Prefer, const FVector* AimPt); } // b328: Bolt Balls (ZoogiSkills.cpp)

bool AZoogiGameMode::SignatureFire(AZoogiBall* B)
{	// b327 (Evan: one unique skill per Zoogi = its superpower) - called by ZoogiSignature::Use after the SP is spent
	if (!B || B->bOut || bPowerUsed || bPowerArmed) return false;
	const EZoogiPower P = B->Def.PowerKind;
	B->Charges = FMath::Max(B->Charges, 1);
	if (ZoogiUtil::IsArmedPower(P))
	{
		if (Phase != EZoogiPhase::Aiming) return false;
		bPowerArmed = true; // OnArmedShot spends it when the shot leaves
		ZoogiUtil::PlaySfx(this, TEXT("Arm"), 0.85f, 1.f);
		AZoogiFX::Spawn(GetWorld(), B->BallLocation(), PowerColor(P), 130.f, 0.5f, true, 5.f, B);
		AddPopup(B->Def.Ability.ToUpper() + TEXT(" READY!"), B->BallLocation() + FVector(0, 0, 150.f), PowerColor(P));
		return true;
	}
	if (Phase != EZoogiPhase::Aiming && Phase != EZoogiPhase::Rolling) return false;
	FireInstantPower(B);
	return true;
}

namespace { bool GWolfSkillFire = false; } // b77: FireWolfSkill -> the Wolf Pack branch for any Zoogi, no charge spent

void AZoogiGameMode::FireWolfSkill(AZoogiBall* Ball)
{
	if (!Ball) return;
	GWolfSkillFire = true;
	FireInstantPower(Ball);
	GWolfSkillFire = false;
}

void AZoogiGameMode::FireInstantPower(AZoogiBall* Ball)
{
	const EZoogiPower P = GWolfSkillFire ? EZoogiPower::WolfPack : Ball->Def.PowerKind;
	const FLinearColor C = PowerColor(P);
	const FVector L = Ball->BallLocation();
	if (!GWolfSkillFire)
	{
		Ball->Charges = FMath::Max(0, Ball->Charges - 1);
		ZoogiProgressHooks::PowerUsed().Broadcast(Ball->PlayerIndex); // read-only (progression award hooks)
		bPowerUsed = true;
	}
	AddPopup(GWolfSkillFire ? FString(TEXT("WOLF PACK!")) : Ball->Def.Ability.ToUpper() + TEXT("!"), L + FVector(0, 0, 140.f), C);
	if (P != EZoogiPower::WolfPack || !ZoogiWolf::On()) ZoogiUtil::PlaySfx(this, P == EZoogiPower::Explosion ? TEXT("Explosion") : TEXT("Zap"), 0.9f, P == EZoogiPower::ShadowStun ? 0.7f : (P == EZoogiPower::RuneSeal ? 1.25f : 1.f));
	TakeShotDelayed(FString::Printf(TEXT("power_%s"), *Ball->Def.Id.ToString()), P == EZoogiPower::WolfPack ? 0.6f : 0.15f);

	switch (P)
	{
	case EZoogiPower::BoltBalls:
	{	// b328 (Evan: Bolt Balls assigned to Bolt, every power instant): three bolts at once, one per target - rivals first, then orbs
		TArray<AActor*> Ts = LiveTargets(Ball);
		Ts.Sort([&](const AActor& A, const AActor& Bb) { const float Ka = Cast<AZoogiBall>(&A) ? 0.7f : 1.f, Kb = Cast<AZoogiBall>(&Bb) ? 0.7f : 1.f; return FVector::Dist2D(ActorPos(&A), L) * Ka < FVector::Dist2D(ActorPos(&Bb), L) * Kb; });
		int32 Nb = 0;
		for (int32 k = 0; k < 3; ++k) if (ZoogiSkills::BoltFireAt(this, Ball, L, Ts.Num() ? Ts[k % Ts.Num()] : nullptr, nullptr)) ++Nb;
		AZoogiFX::Stylized(GetWorld(), TEXT("ElectricShock"), L, 1.2f);
		UE_LOG(LogZoogi, Log, TEXT("%s BOLT BALLS: %d bolts at %d target(s)"), *Ball->Def.Name, Nb, FMath::Min(3, Ts.Num()));
		break;
	}
	case EZoogiPower::Explosion:
	{
		AZoogiFX::Spawn(GetWorld(), L, C, ExplosionRadius, 0.7f, false, 16.f);
		AZoogiFX::Niagara(GetWorld(), TEXT("NS_Explosion"), L);
		AZoogiFX::Stylized(GetWorld(), TEXT("Big_Explosion"), L - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), 0.8f); // Hotstreak: the pack's big cartoon blast
		AZoogiFX::Stylized(GetWorld(), TEXT("Smoke_v2"), L - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), 0.6f);
		AZoogiFX::Spawn(GetWorld(), L, FLinearColor(1.f, 0.85f, 0.3f), ExplosionRadius * 0.45f, 0.35f, false, 25.f);
		AZoogiFX::Spawn(GetWorld(), L - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), FLinearColor(1.f, 0.55f, 0.1f), ExplosionRadius * 1.15f, 0.8f, true, 10.f);
		int32 N = 0;
		for (AActor* T : LiveTargets(Ball))
		{
			const FVector D = ActorPos(T) - L;
			const float Dist = FVector2D(D.X, D.Y).Size();
			if (Dist > ExplosionRadius + ZoogiConst::ZoogiRadius) continue;
			const float K = 1.f - FMath::Clamp(Dist / (ExplosionRadius + ZoogiConst::ZoogiRadius), 0.f, 1.f);
			const FVector Dir = FVector(D.X, D.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector(1, 0, 0));
			PushActor(T, Dir * (470.f + 1100.f * K), 200.f + 180.f * K, Ball->PlayerIndex); // Oct 4: 550+1300k -> 470+1100k; // balance Oct 3 (20-match sample): 600+1400k -> 550+1300k, Hotstreak won 50%
			++N;
		}
		UE_LOG(LogZoogi, Log, TEXT("P%d %s explosion pushed %d"), Ball->PlayerIndex + 1, *Ball->Def.Name, N);
		break;
	}
	case EZoogiPower::ShadowStun:
	{
		AZoogiFX::Spawn(GetWorld(), L - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), C, ShadowRadius, 1.0f, true, 14.f);
		AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Purple"), L, FRotator::ZeroRotator, 1.6f);
		AZoogiFX::Spawn(GetWorld(), L, FLinearColor(0.35f, 0.08f, 0.9f), ShadowRadius * 0.8f, 0.9f, false, 12.f);
		int32 N = 0;
		for (AZoogiBall* B : Balls)
		{
			if (!B || B == Ball || B->bOut) continue;
			if (FVector::Dist2D(B->BallLocation(), L) > ShadowRadius + ZoogiConst::ZoogiRadius) continue;
			B->StunTurns = FMath::Max(B->StunTurns, 1);
			// Artifact rules: the stun fires on Nightshade's powered impact (Void affinity); freezing the target in place
			// cancelled the knock (affinity turns averaged -1 pt). There the stun only skips the victim's next turn.
			if (!bArtifactMode) B->SetPlanarVelocity(FVector::ZeroVector);
			AZoogiFX::Spawn(GetWorld(), B->BallLocation(), C, 110.f, 0.6f, false, 6.f, B);
			AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Purple"), B->BallLocation(), FRotator::ZeroRotator, 0.7f);
			AddPopup(TEXT("FROZEN"), B->BallLocation() + FVector(0, 0, 110.f), C);
			++N;
		}
		UE_LOG(LogZoogi, Log, TEXT("P%d %s shadow stun froze %d"), Ball->PlayerIndex + 1, *Ball->Def.Name, N);
		break;
	}
	case EZoogiPower::RuneSeal:
	{
		// Sera: Shadow Stun's pulse (smaller radius) carrying Bandage Bind's curse: nearby rivals' next 2 shots are weak
		// (BoundShots, consumed in the shot code). No freeze and no skipped turn, so it is weaker than Shadow Stun.
		AZoogiFX::Spawn(GetWorld(), L - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), C, RuneSealRadius, 1.0f, true, 12.f);
		AZoogiFX::Spawn(GetWorld(), L - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), FLinearColor(0.95f, 0.8f, 0.45f), RuneSealRadius * 0.7f, 0.8f, true, 8.f);
		AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Gold"), L, FRotator::ZeroRotator, 1.3f);
		int32 N = 0;
		for (AZoogiBall* B : Balls)
		{
			if (!B || B == Ball || B->bOut || IsAlly(Ball, B)) continue;
			if (FVector::Dist2D(B->BallLocation(), L) > RuneSealRadius + ZoogiConst::ZoogiRadius) continue;
			B->BoundShots = FMath::Max(B->BoundShots, 2);
			B->LastHitPlayer = Ball->PlayerIndex;
			AZoogiFX::Spawn(GetWorld(), B->BallLocation(), C, 110.f, 0.6f, true, 6.f, B);
			AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Gold"), B->BallLocation(), FRotator::ZeroRotator, 0.7f);
			AddPopup(TEXT("SEALED"), B->BallLocation() + FVector(0, 0, 110.f), C);
			++N;
		}
		UE_LOG(LogZoogi, Log, TEXT("P%d %s rune seal bound %d"), Ball->PlayerIndex + 1, *Ball->Def.Name, N);
		break;
	}
	case EZoogiPower::WolfPack:
	{
		// Nov 1: Wolf Pack 2.0 (howl summon, paint targets, Alpha, formation ... ZoogiWolfPack.h); -ZoogiOldWolfPack = below
		if (!GWolfSkillFire && !ZoogiSignature::On() && !FParse::Param(FCommandLine::Get(), TEXT("ZoogiWolfSuperpower"))) { // b328: Wolf Pack is Wolfgang's / Tavi's power again
			 UE_LOG(LogZoogi, Log, TEXT("WOLF PACK power ignored (b66: it is a skill now)")); break; }
		if (ZoogiWolf::On()) if (UZoogiWolfPackSys* WP = UZoogiWolfPackSys::Get(this)) { WP->BeginSummon(this, Ball); break; }
		TArray<AActor*> Targets = LiveTargets(Ball);
		Targets.Sort([&L](const AActor& A, const AActor& B) { return FVector::DistSquared2D(ActorPos(&A), L) < FVector::DistSquared2D(ActorPos(&B), L); });
		const FVector V = Ball->GetBallVelocity();
		FVector Fwd = FVector(V.X, V.Y, 0.f).GetSafeNormal();
		if (Fwd.IsNearlyZero()) Fwd = FRotator(0.f, Ball->AimYaw, 0.f).Vector();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
		const FVector Offsets[3] = { Right * 115.f, -Right * 115.f, -Fwd * 120.f };
		// Oct 28 (Evan): Wolfgang clones again (Wolfgang's own mesh for everyone's pack), tinted in the caster's colour so you
		// can tell whose pack it is. Falls back to the caster's model when the Wolfgang mesh is missing.
		UStaticMesh* Wolf = ZoogiUtil::LoadMesh(TEXT("/Game/Zoogis/wolfgang/SM_wolfgang.SM_wolfgang"));
		if (!Wolf) Wolf = Ball->Visual ? Ball->Visual->GetStaticMesh() : nullptr;
		for (int32 i = 0; i < 3; ++i)
		{
			const FVector SpawnL = L + Offsets[i] + FVector(0, 0, 8.f);
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			AZoogiClone* Cl = GetWorld()->SpawnActor<AZoogiClone>(AZoogiClone::StaticClass(), FTransform(Fwd.Rotation(), SpawnL), SP);
			if (!Cl) continue;
			AActor* T = Targets.IsValidIndex(i) ? Targets[i] : (Targets.Num() ? Targets[0] : nullptr);
			Cl->InitClone(Wolf, T, Ball->PlayerIndex, 1750.f, Ball->Def.MeshAsset.IsNone() ? FLinearColor(0.3f, 0.55f, 1.f) : Ball->Def.Color); // balance Oct 3: 1800 -> 1650 -> 1750 (52% win share in sample 1, 5% in sample 2)
			Cl->Sphere->SetPhysicsLinearVelocity(Fwd * 900.f + Offsets[i].GetSafeNormal() * 400.f);
			Clones.Add(Cl);
			AZoogiFX::Spawn(GetWorld(), SpawnL, C, 90.f, 0.4f, false, 6.f);
			AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_White"), SpawnL, FRotator::ZeroRotator, 0.6f);
		}
		UE_LOG(LogZoogi, Log, TEXT("P%d %s wolf pack: %d clones"), Ball->PlayerIndex + 1, *Ball->Def.Name, Clones.Num());
		break;
	}
	default:
		break;
	}
}

AActor* AZoogiGameMode::GetLockTarget() const
{
	const AZoogiBall* B = GetActiveBall();
	if (!B || !bPowerArmed || B->Def.PowerKind != EZoogiPower::LockOn) return nullptr;
	const FVector2D Pull(AimPull.X, AimPull.Y);
	if (Pull.Size() < 20.f) return nullptr;
	const FVector2D Dir = Pull.GetSafeNormal();
	const FVector2D From(B->BallLocation());
	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (AActor* T : LiveTargets(B))
	{
		const FVector2D To = FVector2D(ActorPos(T)) - From;
		const float Dist = To.Size();
		if (Dist < 1.f || Dist > LockOnRange) continue;
		const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(To / Dist, Dir), -1.f, 1.f)));
		if (Ang > LockOnCone) continue;
		const float Score = Ang * 25.f + Dist * 0.15f;
		if (Score < BestScore) { BestScore = Score; Best = T; }
	}
	return Best;
}

FVector AZoogiGameMode::GetEffectivePull() const
{
	if (AActor* T = GetLockTarget())
	{
		const FVector To = ActorPos(T) - GetActiveBall()->BallLocation();
		const float Len = FMath::Min(FVector2D(AimPull.X, AimPull.Y).Size() * PinpointPowerBoost, ZoogiConst::FullPull / ZoogiConst::DragScale);
		return FVector(To.X, To.Y, 0.f).GetSafeNormal() * Len;
	}
	return AimPull;
}

void AZoogiGameMode::OnArmedShot(AZoogiBall* Ball)
{
	if (!bPowerArmed || !Ball) return;
	const EZoogiPower P = Ball->Def.PowerKind;
	Ball->Charges = FMath::Max(0, Ball->Charges - 1);
	ZoogiProgressHooks::PowerUsed().Broadcast(Ball->PlayerIndex); // read-only (progression award hooks)
	bPowerArmed = false;
	bPowerUsed = true;
	PowerTouched.Reset();
	const FLinearColor C = PowerColor(P);
	AZoogiFX::Spawn(GetWorld(), Ball->BallLocation(), C, 140.f, 0.6f, false, 7.f, Ball);
	if (P != EZoogiPower::Explosion && P != EZoogiPower::ShadowStun && P != EZoogiPower::RuneSeal) AZoogiFX::Niagara(GetWorld(), AZoogiFX::PowerBurst(P), Ball->BallLocation(), FRotator::ZeroRotator, 0.8f);
	AddPopup(Ball->Def.Ability.ToUpper() + TEXT("!"), Ball->BallLocation() + FVector(0, 0, 140.f), C);
	TakeShotDelayed(FString::Printf(TEXT("power_%s"), *Ball->Def.Id.ToString()), 0.6f);
	ZoogiUtil::PlaySfx(this, TEXT("Zap"), 0.6f, 1.3f);
	switch (P)
	{
	case EZoogiPower::StaticShock: Ball->SetPhasing(true); AZoogiFX::Stylized(GetWorld(), TEXT("ElectricShock"), Ball->BallLocation(), 0.5f); break;
	case EZoogiPower::Ricochet: RicochetsLeft = 2; RicochetFrom = nullptr; RicochetTimer = -1.f; break;
	default: break;
	}
	UE_LOG(LogZoogi, Log, TEXT("P%d %s used %s"), Ball->PlayerIndex + 1, *Ball->Def.Name, *Ball->Def.Ability);
}

void AZoogiGameMode::OnShooterContact(AZoogiBall* Shooter, AActor* Other)
{
	if (IsAlly(Shooter, Other)) return; // 2v2: friendly contact is a redirect (Ally Bump), never an attack
	ZoogiBounty::OnContact(this, Shooter, Other); // b179
	ZoogiGattling::OnContact(this, Shooter, Other); // b182: SHOWTIME meter
	if (Phase == EZoogiPhase::Rolling && Shooter) if (AZoogiBall* PwV = Cast<AZoogiBall>(Other)) ZoogiScreenSmash::OnPowerHit(this, Shooter, PwV, ShotSpeed); // b433
	if (Shooter) if (AZoogiBall* StV = Cast<AZoogiBall>(Other)) ZoogiStormCombo::OnContact(this, Shooter, StV, ShotSpeed); // b435: Dark Bolt takes damage
	// (b433): a 60%+ hit on a rival (any contact in the shot, not only the first) into the landmark side
	// First contact of the shot: impact flash in the shooter's colour, hit-stop and camera kick.
	if (Phase == EZoogiPhase::Rolling && Shooter && Other && !bShotImpacted)
	{
		bShotImpacted = true;
		const float S = FMath::Clamp((ShotSpeed - 500.f) / 2200.f, 0.2f, 1.f);
		const FVector Mid = (Shooter->BallLocation() + ActorPos(Other)) * 0.5f;
		const FLinearColor PC = ZoogiUtil::PlayerColor(Shooter->PlayerIndex);
		AZoogiFX::Spawn(GetWorld(), Mid, FLinearColor(1.f, 0.97f, 0.9f), 90.f + 90.f * S, 0.22f, false, 14.f);
		AZoogiFX::Spawn(GetWorld(), Mid - FVector(0, 0, ZoogiConst::ZoogiRadius - 4.f), PC, 150.f + 150.f * S, 0.45f, true, 10.f);
		if (S > 0.6f) AddPopup(TEXT("SMASH!"), Mid + FVector(0, 0, 150.f), PC);
		if (AZoogiPlayerController* PCtl = Cast<AZoogiPlayerController>(GetWorld()->GetFirstPlayerController())) PCtl->OnImpact(S);
		ZoogiShow::NoteImpact(GetWorld(), Mid, Other, S); // Oct 29 (build 20): action cameras + crowd gasp
		// b326 (Evan: "full power into opponent it didn't move and I fit out of bounds" / "like the actual anime"): ANIME SMASH -
		// a strong, square first hit on a Zoogi sends the rival flying along the hit line and the attacker stops dead (no flying off after it).
		static const bool bNoSmash = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoAnimeSmash"));
		AZoogiBall* VB = Cast<AZoogiBall>(Other);
		if (!bNoSmash && VB && !VB->bOut && S > 0.5f && !IsRoyaleMatch())
		{
			FVector Dir = VB->BallLocation() - Shooter->BallLocation(); Dir.Z = 0.f; Dir = Dir.GetSafeNormal();
			const FVector SV = Shooter->GetBallVelocity();
			const FVector In = FVector(SV.X, SV.Y, 0.f).GetSafeNormal();
			const float Align = In.IsNearlyZero() ? 1.f : FMath::Clamp(FVector::DotProduct(In, Dir), 0.f, 1.f);
			if (!Dir.IsNearlyZero() && Align > 0.35f)
			{
				const float Out = FMath::Max(VB->GetBallVelocity().Size2D(), ShotSpeed * (0.75f + 0.3f * S) * Align);
				VB->SetPlanarVelocity(Dir * Out, 90.f * S);
				VB->LastHitPlayer = Shooter->PlayerIndex;
				Shooter->SetPlanarVelocity(FVector(SV.X, SV.Y, 0.f) * FMath::Lerp(0.45f, 0.2f, S));
				UE_LOG(LogZoogi, Log, TEXT("ANIME SMASH P%d -> P%d: power %.2f, align %.2f, rival out %.0f cm/s, attacker braked"), Shooter->PlayerIndex + 1, VB->PlayerIndex + 1, S, Align, Out);
			}
		}
	}
	if (Phase == EZoogiPhase::Rolling && Shooter && Other) ApplyInfuseImpact(Shooter, Other);
	if (Phase != EZoogiPhase::Rolling || !Shooter || !Other || !bPowerUsed) return;
	const EZoogiPower P = Shooter->Def.PowerKind;
	AZoogiBall* OtherBall = Cast<AZoogiBall>(Other);
	switch (P)
	{
	case EZoogiPower::Ricochet:
		if (RicochetsLeft > 0 && RicochetTimer < 0.f && RicochetFrom.Get() != Other)
		{
			RicochetFrom = Other;
			RicochetTimer = 0.08f;
		}
		break;
	case EZoogiPower::StaticShock:
		if (OtherBall && Shooter->bPhasing && !PowerTouched.Contains(OtherBall))
		{
			PowerTouched.Add(OtherBall);
			OtherBall->StunTurns = FMath::Max(OtherBall->StunTurns, 1);
			OtherBall->LastHitPlayer = Shooter->PlayerIndex;
			const FVector D = OtherBall->BallLocation() - Shooter->BallLocation();
			const FVector V = Shooter->GetBallVelocity();
			FVector Side = FVector::CrossProduct(FVector::UpVector, FVector(V.X, V.Y, 0.f).GetSafeNormal());
			if (FVector::DotProduct(Side, D) < 0.f) Side = -Side;
			OtherBall->SetPlanarVelocity(Side * 680.f + FVector(V.X, V.Y, 0.f) * 0.3f, 150.f); // balance: 450 -> 680 (Bolt scored 0 in 5 matches)
			AZoogiFX::Spawn(GetWorld(), OtherBall->BallLocation(), PowerColor(P), 140.f, 0.5f, false, 9.f, OtherBall);
			AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Yellow"), OtherBall->BallLocation());
			AZoogiFX::Stylized(GetWorld(), TEXT("ElectricShock_v2"), OtherBall->BallLocation(), 0.45f); // Bolt's stun zap on the rival
			AddPopup(TEXT("STUNNED"), OtherBall->BallLocation() + FVector(0, 0, 110.f), PowerColor(P));
			ZoogiUtil::PlaySfx(this, TEXT("Zap"), 0.8f, 1.6f);
			UE_LOG(LogZoogi, Log, TEXT("%s static shock: phased through P%d and stunned it"), *Shooter->Def.Name, OtherBall->PlayerIndex + 1);
		}
		break;
	case EZoogiPower::BandageBind:
		if (OtherBall && !PowerTouched.Contains(OtherBall))
		{
			PowerTouched.Add(OtherBall);
			// Balance Oct 3: the bind used to damp the victim's knock velocity by 45%, which made Wraps' powered hits unable to knock anyone off
			// (Wraps scored 0 in all 9 sample matches). Now the hit keeps its full force and the curse lasts two shots.
			OtherBall->BoundShots = 2;
			// The curse also yanks: the bound victim takes the hit 25% harder (Wraps won 4% of sample 2 even with full hit force).
			{
				const FVector V = OtherBall->GetBallVelocity();
				OtherBall->SetPlanarVelocity(FVector(V.X, V.Y, 0.f) * BindHitBoost);
			}
			AZoogiFX::Spawn(GetWorld(), OtherBall->BallLocation(), PowerColor(P), 120.f, 0.7f, true, 6.f, OtherBall);
			AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Gold"), OtherBall->BallLocation(), FRotator::ZeroRotator, 0.8f);
			AddPopup(TEXT("BOUND"), OtherBall->BallLocation() + FVector(0, 0, 110.f), PowerColor(P));
			ZoogiUtil::PlaySfx(this, TEXT("Arm"), 0.6f, 0.6f);
			UE_LOG(LogZoogi, Log, TEXT("%s bandage bind: bound P%d"), *Shooter->Def.Name, OtherBall->PlayerIndex + 1);
		}
		break;
	default:
		break;
	}
}

void AZoogiGameMode::TickPowers(float Dt)
{
	Clones.RemoveAll([](const TObjectPtr<AZoogiClone>& C) { return !IsValid(C.Get()); });
	AZoogiBall* Ball = GetActiveBall();
	if (RicochetTimer >= 0.f && Ball && !Ball->bOut)
	{
		RicochetTimer -= Dt;
		if (RicochetTimer < 0.f)
		{
			// Bounce toward the target that is easiest to knock off from here (close, and near the edge along the bounce line),
			// rather than simply the nearest one (that kept Lars juggling centre orbs: 9 avg points in the 20-match sample).
			const FVector L = Ball->BallLocation();
			const float Decel = Arena ? Arena->GetRollingDecel() : 600.f;
			AActor* Best = nullptr;
			float BestD = TNumericLimits<float>::Max();
			float BestNeed = 1050.f;
			for (AActor* T : LiveTargets(Ball))
			{
				if (T == RicochetFrom.Get()) continue;
				const FVector TP = ActorPos(T);
				const float D = FVector::Dist2D(TP, L);
				if (D > 2200.f || D < 1.f) continue;
				const FVector2D Dir2 = FVector2D(TP - L).GetSafeNormal();
				const float Edge = Arena ? Arena->DistanceToEdge(FVector2D(TP), Dir2) : 1000.f;
				// Too close to the rim on this line and Lars would follow it off.
				const float Cost = D * 0.6f + Edge + (Edge < 160.f ? 700.f : 0.f) + (Cast<AZoogiBall>(T) ? -150.f : 0.f);
				if (Cost < BestD)
				{
					BestD = Cost; Best = T;
					const float TM = Cast<AZoogiBall>(T) ? Cast<AZoogiBall>(T)->Def.MassRatio() : ZoogiConst::OrbMassRatio;
					const float Transfer = 1.7f * Ball->Def.MassRatio() / (Ball->Def.MassRatio() + TM);
					const float VIn = FMath::Sqrt(2.f * Decel * (Edge + 200.f)) / FMath::Max(Transfer, 0.3f);
					BestNeed = FMath::Sqrt(VIn * VIn + 2.f * Decel * FMath::Max(0.f, D - 2.f * ZoogiConst::ZoogiRadius));
				}
			}
			if (Best)
			{
				const FVector Dir = (ActorPos(Best) - L).GetSafeNormal2D();
				const float Speed = FMath::Clamp(FMath::Max3(Ball->PlanarSpeed(), ShotSpeed * 0.6f, BestNeed), 1050.f, 1900.f);
				Ball->SetPlanarVelocity(Dir * Speed);
				AZoogiFX::Spawn(GetWorld(), L, PowerColor(EZoogiPower::Ricochet), 120.f, 0.4f, false, 8.f);
				AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Green"), L, FRotator::ZeroRotator, 0.8f);
				AddPopup(TEXT("RICOCHET"), L + FVector(0, 0, 110.f), PowerColor(EZoogiPower::Ricochet));
				ZoogiUtil::PlaySfx(this, TEXT("Zap"), 0.5f, 2.f);
				RicochetsLeft--;
				UE_LOG(LogZoogi, Log, TEXT("%s ricochet toward %s (%.0f cm), %d left"), *Ball->Def.Name, *Best->GetName(), BestD, RicochetsLeft);
			}
			else
			{
				RicochetsLeft = 0;
			}
		}
	}
}

void AZoogiGameMode::EndPowers()
{
	bPowerArmed = false;
	bPowerUsed = false;
	RicochetsLeft = 0;
	RicochetTimer = -1.f;
	PowerTouched.Reset();
	for (AZoogiClone* C : Clones) if (IsValid(C)) C->Destroy();
	Clones.Reset();
	for (AZoogiBall* B : Balls)
	{
		if (!B || !B->bPhasing) continue;
		B->SetPhasing(false);
		// Bolt may have stopped inside another Zoogi: move it to the closest free spot.
		for (AZoogiBall* O : Balls)
		{
			if (!O || O == B || O->bOut || B->bOut) continue;
			if (FVector::Dist2D(O->BallLocation(), B->BallLocation()) < 2.f * ZoogiConst::ZoogiRadius + 2.f)
			{
				FVector Away = (B->BallLocation() - O->BallLocation()).GetSafeNormal2D();
				if (Away.IsNearlyZero()) Away = FVector(1, 0, 0);
				B->PlaceAt(O->BallLocation() + Away * (2.f * ZoogiConst::ZoogiRadius + 15.f) + FVector(0, 0, 5.f), B->AimYaw);
			}
		}
	}
}

void AZoogiGameMode::CPUPowerTick()
{
	AZoogiBall* B = GetActiveBall();
	if (!B || !B->bCPU || !bCPUUsePower || !CanUsePower()) return;
	const EZoogiPower P = B->Def.PowerKind;
	const bool bLockedMain = Phase == EZoogiPhase::Aiming && IsAimStep() && TargetLock.IsValid() && !bSoftLock;
	if (ZoogiUtil::IsArmedPower(P))
	{
		// Arm once the target is locked in Main, so the "armed" flash reads before the Battle camera swings in.
		if (bLockedMain && !bPowerArmed && LockTime > 0.25f) TryPower();
		return;
	}
	const FVector L = B->BallLocation();
	if (Phase == EZoogiPhase::Aiming)
	{
		CPUExplPrevN = 0;
		// Shadow Stun before shooting if a rival is already close.
		if ((P == EZoogiPower::ShadowStun || P == EZoogiPower::RuneSeal) && bLockedMain && LockTime > 0.2f)
		{
			const float Rad = P == EZoogiPower::RuneSeal ? RuneSealRadius : ShadowRadius;
			for (AZoogiBall* O : Balls) if (O && O != B && !O->bOut && !IsAlly(B, O) && FVector::Dist2D(O->BallLocation(), L) < Rad) { TryPower(); break; }
		}
		return;
	}
	if (P == EZoogiPower::WolfPack)
	{
		// Release the pack while still fast and with targets around (clones home on the 3 nearest).
		int32 Near = 0;
		for (AActor* T : LiveTargets(B)) if (FVector::Dist2D(ActorPos(T), L) < 900.f) ++Near;
		if ((Near >= 2 && PhaseTime > 0.2f) || PhaseTime > 0.7f) TryPower();
	}
	else if (P == EZoogiPower::Explosion)
	{
		int32 N = 0;
		bool bEdgeKill = false;
		for (AActor* T : LiveTargets(B))
		{
			const FVector D = ActorPos(T) - L;
			const float Dist = FVector2D(D.X, D.Y).Size();
			if (Dist >= ExplosionRadius * 0.85f) continue;
			++N;
			// A rival close to the rim inside the blast = likely knock-off.
			if (Cast<AZoogiBall>(T) && Dist > 1.f && Arena && Arena->DistanceToEdge(FVector2D(ActorPos(T)), FVector2D(D.X, D.Y) / Dist) < 450.f) bEdgeKill = true;
		}
		const bool bPastPeak = N >= 2 && N < CPUExplPrevN; // the crowd is starting to thin: blow now
		const bool bSlow = B->PlanarSpeed() < 200.f && PhaseTime > 0.5f;
		if (N >= 3 || bPastPeak || bEdgeKill || (N >= 1 && bSlow)) TryPower();
		CPUExplPrevN = FMath::Max(CPUExplPrevN, N);
	}
	else if (P == EZoogiPower::ShadowStun || P == EZoogiPower::RuneSeal)
	{
		const float Rad = P == EZoogiPower::RuneSeal ? RuneSealRadius : ShadowRadius;
		for (AZoogiBall* O : Balls)
		{
			if (O && O != B && !O->bOut && !IsAlly(B, O) && FVector::Dist2D(O->BallLocation(), L) < Rad + 40.f)
			{
				TryPower();
				break;
			}
		}
	}
}

// ------------------------------------------------------------------ classic SUPERPOWER / REACTION (Oct 27, Phase 3)

bool AZoogiGameMode::ClassicButtonsOn() const
{
	if (bRoyaleMode || ZoogiSkillLab::Open()) return false; // Oct 28: 2v2 gets the SUPERPOWER (Wolf Pack) / REACTION buttons too; b108: not in the lab
	if (Phase != EZoogiPhase::Aiming && Phase != EZoogiPhase::Rolling && Phase != EZoogiPhase::Resolving) return false;
	const AZoogiBall* B = GetActiveBall();
	return B && !B->bCPU;
}

bool AZoogiGameMode::ClassicAimBar() const
{
	static const bool bDrag = FParse::Param(FCommandLine::Get(), TEXT("ZoogiDragAim"));
	return !bDrag && !bComboMode && !bRoyaleMode;
}

void AZoogiGameMode::AimPreset(int32 Step)
{
	AimPowerStep = FMath::Clamp(Step, 0, 3);
	if (!IsHumanAiming() || !IsAimStep()) return;
	EnsureArrowAim(TEXT("preset")); // build 27 (Evan): AUTO / CONTROL / DRIVE / LAUNCH fire along the arrow when nothing was aimed
	if (HasAim())
	{
		UE_LOG(LogZoogi, Log, TEXT("AIM PRESET %d: shoot at %s"), AimPowerStep, TargetLock.IsValid() ? *TargetName(TargetLock.Get()) : TEXT("the floor point"));
		CommitLock();
		return;
	}
	if (const AZoogiBall* B = GetActiveBall()) AddPopup(TEXT("TAP A RIVAL OR AN ORB FIRST"), B->BallLocation() + FVector(0, 0, 190.f), FLinearColor(0.6f, 0.85f, 1.f));
	UE_LOG(LogZoogi, Log, TEXT("AIM PRESET %d: no target yet"), AimPowerStep);
}

bool AZoogiGameMode::ClassicSuperpowerReady() const
{
	const AZoogiBall* B = GetActiveBall();
	if (!B || B->bCPU || B->bOut) return false;
	if (ZoogiShowtime::Armed(this, B->PlayerIndex)) return true; // b142: the armed Awaken
	if (UZoogiFunSys* Fun = UZoogiFunSys::Get(this)) if (Fun->UltimateReady(this, B->PlayerIndex)) return true; // build 25: ultimate ready
	if (UZoogiWolfPackSys* WP = UZoogiWolfPackSys::Get(this)) if (WP->HumanPackOut()) return true; // Nov 1: recall / charge the pack
	if (ZoogiSignature::On() && Phase == EZoogiPhase::Aiming && ZoogiP5Cmd::Ch9HasSkills(const_cast<AZoogiGameMode*>(this))) return true; // b400 Chapter 9 skill list
	if (ZoogiSignature::On()) return ZoogiSignature::Ready(this, B); // b332 (Evan): the SUPERPOWER button is the power - red when ready
	if (WolfPackOnly()) return CanUsePower(); // Oct 28: the button is Wolf Pack only (classic / 2v2)
	if (AwakenChargeOn() && B->Artifact && Phase == EZoogiPhase::Aiming && !bStandbyAwaken && (Stage == EZoogiStage::Awaken || IsAimStep()) && CardsAwakenReady(B->PlayerIndex)) return true;
	return CanUsePower();
}

bool AZoogiGameMode::ClassicSuperpower()
{
	const AZoogiBall* B = GetActiveBall();
	if (!B || B->bCPU || bRoyaleMode) return false;
	if (ZoogiShowtime::FireArmed(this)) return true; // b142: SHOWTIME armed the Awaken -> SUPERPOWER fires it
	if (UZoogiWolfPackSys* WP = UZoogiWolfPackSys::Get(this)) if (WP->HumanPackOut()) { WP->OnPowerTap(); return true; } // Nov 1: tap again = RECALL
	if (ZoogiSignature::On() && ZoogiP5Cmd::Ch9Superpower(this)) return true; // b400 Chapter 9: the skill list
	if (ZoogiSignature::On()) return ZoogiSignature::Use(this, const_cast<AZoogiBall*>(B), TEXT("human superpower")); // b332: the baller's power
	if (WolfPackOnly())
	{
		// Oct 28 (Evan): Wolf Pack (Wolfgang clones) is the only power in classic and 2v2 - tap it while your shot rolls
		if (TryPower()) return true;
		const TCHAR* Why = TEXT("WOLF PACK IS A SKILL NOW - EQUIP IT IN INVENTORY"); // b66
		AddPopup(Why, B->BallLocation() + FVector(0, 0, 190.f), FLinearColor(0.6f, 0.75f, 1.f));
		UE_LOG(LogZoogi, Log, TEXT("SUPERPOWER P%d: wolf pack not ready (%s, charges %d)"), B->PlayerIndex + 1, Why, B->Charges);
		return false;
	}
	if (AwakenChargeOn() && CardsUseAwaken(TEXT("SUPERPOWER"))) return true;
	if (!bArtifactMode && TryPower()) return true;
	AddPopup(TEXT("SUPERPOWER CHARGING"), B->BallLocation() + FVector(0, 0, 190.f), FLinearColor(0.6f, 0.75f, 1.f));
	UE_LOG(LogZoogi, Log, TEXT("SUPERPOWER P%d: not ready"), B->PlayerIndex + 1);
	return false;
}

bool AZoogiGameMode::ClassicReactionReady() const
{
	// Oct 30 (Evan): "free hop gone" - the REACTION button is only the tap button now; -ZoogiFreeHop brings the hop back
	static const bool bHop = FParse::Param(FCommandLine::Get(), TEXT("ZoogiFreeHop"));
	if (!bHop) return false;
	const AZoogiBall* B = GetActiveBall();
	return B && !B->bCPU && !B->bOut && Phase == EZoogiPhase::Rolling && !bReactionUsed && B->Sphere && B->Sphere->IsSimulatingPhysics();
}

bool AZoogiGameMode::ClassicReaction()
{
	AZoogiBall* B = GetActiveBall();
	if (!ClassicReactionReady() || bRoyaleMode) return false;
	if (!ZoogiPhysics::IsGrounded(B->Sphere, ZoogiConst::ZoogiRadius)) return false;
	bReactionUsed = true;
	FVector V = B->Sphere->GetPhysicsLinearVelocity();
	V.Z = FMath::Max(V.Z, 0.f) + 560.f;
	B->Sphere->WakeRigidBody();
	B->Sphere->SetPhysicsLinearVelocity(V);
	const FVector L = B->BallLocation();
	AZoogiFX::Spawn(GetWorld(), L - FVector(0, 0, ZoogiConst::ZoogiRadius - 4.f), FLinearColor(0.6f, 0.9f, 1.f), 120.f, 0.3f, true, 6.f);
	ZoogiUtil::PlaySfx(this, TEXT("Arm"), 0.45f, 1.5f);
	UE_LOG(LogZoogi, Log, TEXT("REACTION P%d: hop (speed %.0f)"), B->PlayerIndex + 1, V.Size2D());
	return true;
}

// ------------------------------------------------------------------ Oct 28 (Evan): Wolf Pack only in classic / 2v2

bool AZoogiGameMode::WolfPackOnly() const
{
	return !bRoyaleMode; // classic (incl. training) and 2v2 Combo
}

void AZoogiGameMode::ApplyWolfPackOnly(AZoogiBall* B)
{
	if (B && ZoogiSignature::On()) { ZoogiSignature::ApplyDef(B); return; } // b330: the baller's own power name (Dark = Shadow Clones)
	if (!B || !WolfPackOnly() || ZoogiSignature::On()) return; // b327: every Zoogi keeps its own superpower
	B->Def.PowerKind = EZoogiPower::WolfPack;
	B->Def.Ability = TEXT("Wolf Pack");
	B->Def.AbilityDesc = TEXT("While rolling, send three Wolfgang clones that chase the nearest orbs or rivals");
}
