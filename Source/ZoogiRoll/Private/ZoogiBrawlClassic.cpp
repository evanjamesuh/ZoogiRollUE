// b300 (Evan): turn-based BRAWL - see ZoogiBrawlClassic.h
#include "ZoogiBrawlClassic.h"
#include "ZoogiP5Command.h" // b318
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiArena.h"
#include "ZoogiFX.h"
#include "ZoogiTypes.h"
#include "ZoogiRoll.h"
#include "ZoogiRoyale.h"
#include "Components/SphereComponent.h"

namespace ZoogiBrawlC
{
	static constexpr float GuardSec = 1.6f, GuardCD = 3.f, GuardMass = 9.f, ImpR = 600.f, ImpSpeed = 1600.f;
	static float GLeft[8] = { 0 }, GCool[8] = { 0 }, GCpuThink[8] = { 0 };
	static int32 GImpTurn[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
	static bool GHeavy[8] = { false };

	bool On(const AZoogiGameMode* G) { return G && ZoogiBrawl::On() && !G->bRoyaleMode && !G->bComboMode; }
	int32 Human(const AZoogiGameMode* G)
	{
		if (!G) return -1;
		for (int32 i = 0; i < G->Balls.Num(); ++i) if (G->Balls[i] && !G->Balls[i]->bCPU) return i;
		return -1;
	}
	bool InPlay(const AZoogiGameMode* G) { return On(G) && (G->Phase == EZoogiPhase::Aiming || G->Phase == EZoogiPhase::Rolling || G->Phase == EZoogiPhase::Resolving); }
	static bool Ok(const AZoogiGameMode* G, int32 Idx) { return InPlay(G) && G->Balls.IsValidIndex(Idx) && Idx < 8 && G->Balls[Idx] && !G->Balls[Idx]->bOut; }
	bool Guarding(int32 Idx) { return Idx >= 0 && Idx < 8 && GLeft[Idx] > 0.f; }
	bool GuardReady(const AZoogiGameMode* G, int32 Idx) { return Ok(G, Idx) && GCool[Idx] <= 0.f; }
	float GuardCDFrac(int32 Idx) { return (Idx >= 0 && Idx < 8) ? FMath::Clamp(GCool[Idx] / GuardCD, 0.f, 1.f) : 0.f; }
	bool Guard(AZoogiGameMode* G, int32 Idx, const TCHAR* Who)
	{
		if (!GuardReady(G, Idx)) return false;
		AZoogiBall* B = G->Balls[Idx];
		GLeft[Idx] = GuardSec; GCool[Idx] = GuardCD + GuardSec; GHeavy[Idx] = true;
		B->SetMassScale(GuardMass);
		const FLinearColor Col(0.35f, 0.85f, 1.f);
		AZoogiFX::Spawn(G->GetWorld(), B->BallLocation(), Col, 160.f, GuardSec, false, 12.f, B);
		G->PublicPopup(TEXT("GUARD!"), B->BallLocation() + FVector(0, 0, 170.f), Col);
		ZoogiUtil::PlaySfx(G, TEXT("UiConfirm"), 0.7f, 0.8f);
		UE_LOG(LogZoogi, Log, TEXT("BRAWL guard P%d (%s)"), Idx + 1, Who);
		return true;
	}
	bool ImpulseReady(const AZoogiGameMode* G, int32 Idx)
	{
		if (!Ok(G, Idx) || G->ActivePlayer != Idx) return false;
		if (G->Phase != EZoogiPhase::Aiming && G->Phase != EZoogiPhase::Rolling) return false;
		return GImpTurn[Idx] != G->TurnCounter;
	}
	bool Impulse(AZoogiGameMode* G, int32 Idx, const TCHAR* Who)
	{
		if (!ImpulseReady(G, Idx)) return false;
		GImpTurn[Idx] = G->TurnCounter;
		AZoogiBall* B = G->Balls[Idx];
		const FVector L = B->BallLocation();
		const FLinearColor Col = ZoogiUtil::PlayerColor(Idx);
		AZoogiFX::Spawn(G->GetWorld(), FVector(L.X, L.Y, L.Z - 40.f), Col, ImpR, 0.5f, true, 10.f);
		AZoogiFX::ShockwaveByMag(G->GetWorld(), L, 22000.f, &Col, false, false);
		ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 0.6f, 1.15f);
		int32 Hit = 0;
		for (int32 j = 0; j < G->Balls.Num(); ++j)
		{
			AZoogiBall* O = G->Balls[j];
			if (j == Idx || !O || O->bOut || !O->Sphere || !O->Sphere->IsSimulatingPhysics()) continue;
			FVector D = O->BallLocation() - L; D.Z = 0.f;
			const float Dist = D.Size();
			if (Dist > ImpR || Dist < 1.f) continue;
			if (Guarding(j)) { G->PublicPopup(TEXT("BLOCKED!"), O->BallLocation() + FVector(0, 0, 130.f), FLinearColor(0.35f, 0.85f, 1.f)); continue; }
			const float K = 1.f - 0.45f * Dist / ImpR;
			O->Sphere->WakeRigidBody();
			O->Sphere->SetPhysicsLinearVelocity(O->Sphere->GetPhysicsLinearVelocity() + D / Dist * ImpSpeed * K + FVector(0, 0, 180.f * K));
			O->LastHitPlayer = Idx;
			++Hit;
		}
		G->PublicPopup(TEXT("IMPULSE!"), L + FVector(0, 0, 190.f), Col);
		if (G->Phase == EZoogiPhase::Rolling && G->ActivePlayer == Idx) ZoogiP5Cmd::KeepRoll(G, B); // b318 (Evan): IMPULSE keeps the reaction momentum
		UE_LOG(LogZoogi, Log, TEXT("BRAWL impulse P%d (%s): %d rival(s) blasted"), Idx + 1, Who, Hit);
		return true;
	}
	void Tick(AZoogiGameMode* G, float Dt)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			GCool[i] = FMath::Max(0.f, GCool[i] - Dt);
			if (GLeft[i] > 0.f) GLeft[i] -= Dt;
			if (GHeavy[i] && GLeft[i] <= 0.f) { GHeavy[i] = false; if (G && G->Balls.IsValidIndex(i) && G->Balls[i]) G->Balls[i]->SetMassScale(1.f); }
		}
		if (!InPlay(G)) return;
		// CPU: guard against a fast incoming Zoogi; impulse on its own turn when a rival is close
		for (int32 i = 0; i < G->Balls.Num() && i < 8; ++i)
		{
			AZoogiBall* Me = G->Balls[i];
			if (!Me || !Me->bCPU || Me->bOut || (GCpuThink[i] -= Dt) > 0.f) continue;
			GCpuThink[i] = 0.2f;
			const FVector ML = Me->BallLocation();
			for (int32 j = 0; j < G->Balls.Num(); ++j)
			{
				const AZoogiBall* O = G->Balls[j];
				if (j == i || !O || O->bOut) continue;
				FVector D = ML - O->BallLocation(); D.Z = 0.f;
				const float Dist = D.Size();
				const FVector OV = O->GetBallVelocity();
				const float Closing = Dist > 1.f ? (OV.X * D.X + OV.Y * D.Y) / Dist : 0.f;
				if (Dist < 600.f && Closing > 600.f && GuardReady(G, i) && FMath::FRand() < 0.55f) { Guard(G, i, TEXT("cpu")); break; }
				if (G->ActivePlayer == i && G->Phase == EZoogiPhase::Rolling && Dist < ImpR * 0.8f && ImpulseReady(G, i) && FMath::FRand() < 0.5f) { Impulse(G, i, TEXT("cpu")); break; }
			}
		}
	}
}
