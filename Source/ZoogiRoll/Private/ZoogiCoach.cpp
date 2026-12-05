// Nov 22 b349: coaching VO (see ZoogiCoach.h)
#include "ZoogiCoach.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiArtifactComponent.h"
#include "ZoogiRedirect.h"
#include "ZoogiSkills.h"
#include "ZoogiSkillLab.h"
#include "ZoogiSignature.h"
#include "ZoogiAnnouncerSubsystem.h"
#include "ZoogiRoll.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiCoach
{
	static double Now() { return FPlatformTime::Seconds(); }
	static bool Off() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoCoach")); return b; }
	static bool TestOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiCoachTest")); return b; }
	static bool SayAllOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiCoachSayAll")); return b; }

	static bool Say(AZoogiGameMode* G, const FString& Line, float Cooldown, bool bForce = false)
	{
		UZoogiAnnouncerSubsystem* A = G && G->GetWorld() ? G->GetWorld()->GetSubsystem<UZoogiAnnouncerSubsystem>() : nullptr;
		const bool bOk = A && A->Coach(Line, Cooldown, bForce);
		UE_LOG(LogZoogi, Log, TEXT("COACH %s -> %s"), *Line, bOk ? TEXT("spoken") : TEXT("skipped"));
		return bOk;
	}

	// ---- REACTION
	static TWeakObjectPtr<AZoogiGameMode> GW;
	static int32 RollTurn = -1;
	static bool bRolling = false, bUsedRoll = false, bMissedOnce = false;
	static double AvailT0 = -1.0, AvailSum = 0.0, LastT = 0.0;
	static int32 HumanRolls = 0; static double TestAt = 0.0; static bool bTestPower = false; static int32 TestAims = 0, TestAimTurn = -1;

	// ---- skill / power results: rivals + orbs before, compared until the effect has played out
	struct FSnap { TWeakObjectPtr<AActor> A; FVector P = FVector::ZeroVector; bool bOut = false; uint8 St = 0; };
	struct FCheck { bool bOn = false; FString Line; double T0 = 0.0, MinT = 2.0, MaxT = 9.0; int32 Player = -1; bool bRoll = false, bSawRoll = false; TArray<FSnap> S; };
	static FCheck Ck;
	static double LastCastSeen = 0.0;
	static FString PendLine; static int32 PendP = -1; static double PendUntil = 0.0;

	static void Snap(AZoogiGameMode* G, int32 P, FCheck& C)
	{
		C.S.Reset();
		for (AZoogiBall* B : G->Balls)
			if (B && B->PlayerIndex != P) { FSnap s; s.A = B; s.P = B->BallLocation(); s.bOut = B->bOut; s.St = B->Artifact ? (uint8)B->Artifact->Status : 0; C.S.Add(s); }
		for (AZoogiOrb* O : G->Orbs)
			if (O) { FSnap s; s.A = O; s.P = O->GetActorLocation(); C.S.Add(s); }
	}
	static bool AnyHit(const FCheck& C)
	{
		for (const FSnap& s : C.S)
		{
			AActor* A = s.A.Get();
			if (!A) return true; // an orb scored / removed
			if (AZoogiBall* B = Cast<AZoogiBall>(A))
			{
				if (B->bOut != s.bOut) return true;
				if (B->Artifact && (uint8)B->Artifact->Status != s.St) return true;
				if (FVector::Dist2D(B->BallLocation(), s.P) > 60.f) return true;
			}
			else if (FVector::Dist2D(A->GetActorLocation(), s.P) > 60.f) return true;
		}
		return false;
	}
	static void Watch(AZoogiGameMode* G, int32 P, const FString& Line, double MinT, double MaxT, bool bRoll)
	{
		Ck = FCheck(); Ck.bOn = true; Ck.Line = Line; Ck.T0 = Now(); Ck.MinT = MinT; Ck.MaxT = MaxT; Ck.Player = P; Ck.bRoll = bRoll;
		Snap(G, P, Ck);
		UE_LOG(LogZoogi, Log, TEXT("COACH watching P%d %s (%d rivals/orbs, %s)"), P + 1, *Line, Ck.S.Num(), bRoll ? TEXT("over the roll") : TEXT("effect"));
	}
	static const TCHAR* AimLine(ZoogiSkills::EAim A)
	{
		switch (A)
		{
		case ZoogiSkills::EAim::Area: return TEXT("Coach_MissArea");
		case ZoogiSkills::EAim::Line: return TEXT("Coach_MissLine");
		case ZoogiSkills::EAim::Tap: return TEXT("Coach_MissTap");
		case ZoogiSkills::EAim::MultiTap: return TEXT("Coach_MissMultiTap");
		case ZoogiSkills::EAim::Spots: return TEXT("Coach_MissSpots");
		default: return TEXT("Coach_Miss");
		}
	}
	static AZoogiBall* HumanOf(AZoogiGameMode* G, int32 P)
	{
		for (AZoogiBall* B : G->Balls) if (B && B->PlayerIndex == P && !B->bCPU) return B;
		return nullptr;
	}

	void OnPower(AZoogiGameMode* G, AZoogiBall* B, const TCHAR* Line, bool bRoll, bool bViaSkill)
	{
		if (Off() || !G || !B || B->bCPU || !Line) return;
		if (bViaSkill) { PendLine = Line; PendP = B->PlayerIndex; PendUntil = Now() + 30.0; return; }
		LastCastSeen = Now(); // a power that casts a skill inside Fire is judged as the power
		Watch(G, B->PlayerIndex, Line, 2.0, bRoll ? 25.0 : 9.0, bRoll);
	}

	void OnReactBegin(AZoogiGameMode* G)
	{
		if (Off() || !G) return;
		const double Late = AvailT0 >= 0.0 ? Now() - AvailT0 : 0.0;
		const bool bFirstThisRoll = !bUsedRoll;
		bUsedRoll = true;
		UE_LOG(LogZoogi, Log, TEXT("COACH react pressed %.1f s after REACT lit"), Late);
		if (bFirstThisRoll && Late > 1.5) Say(G, TEXT("Coach_Slow"), 30.f);
	}

	void Tick(AZoogiGameMode* G)
	{
		if (Off() || !G || !G->GetWorld()) return;
		const double T = Now(); const double Dt = FMath::Clamp(T - LastT, 0.0, 0.25); LastT = T;
		if (GW.Get() != G) { GW = G; bMissedOnce = false; Ck.bOn = false; bRolling = false; RollTurn = -1; HumanRolls = 0; PendLine.Reset(); }

		// SAY ALL (proof): every coach line once, 4 s apart
		if (SayAllOn())
		{
			static const TCHAR* All[] = { TEXT("Coach_Slow"), TEXT("Coach_MissFirst"), TEXT("Coach_MissReact"), TEXT("Coach_Miss"), TEXT("Coach_MissArea"), TEXT("Coach_MissLine"),
				TEXT("Coach_MissTap"), TEXT("Coach_MissMultiTap"), TEXT("Coach_MissSpots"), TEXT("Coach_MissChainRebound"), TEXT("Coach_MissHoming"), TEXT("Coach_MissChainLightning"),
				TEXT("Coach_MissEarthChains"), TEXT("Coach_MissShadowClones"), TEXT("Coach_MissBoltBalls"), TEXT("Coach_MissBlizzard"), TEXT("Coach_MissBlackHole"),
				TEXT("Coach_MissLavaBurst"), TEXT("Coach_MissGattling") };
			static int32 I = 0; static double At = T + 6.0;
			if (I < (int32)UE_ARRAY_COUNT(All) && T >= At) { Say(G, All[I++], 0.f, true); At = T + 4.0; }
		}

		// ---- REACTION: a human roll where REACT lit up and was never pressed
		AZoogiBall* Ab = G->GetActiveBall();
		const bool bHumanRoll = G->Phase == EZoogiPhase::Rolling && Ab && !Ab->bCPU && !ZoogiSkillLab::Open();
		if (bHumanRoll && (!bRolling || G->TurnCounter != RollTurn))
		{
			bRolling = true; RollTurn = G->TurnCounter; bUsedRoll = false; AvailT0 = -1.0; AvailSum = 0.0; ++HumanRolls; TestAt = T;
		}
		if (bRolling && bHumanRoll)
		{
			if (TestOn()) G->AwakenCharge[Ab->PlayerIndex] = FMath::Max(G->AwakenCharge[Ab->PlayerIndex], 1);
			if (ZoogiRedirect::Available(G)) { if (AvailT0 < 0.0) AvailT0 = T; AvailSum += Dt; }
			// proof: roll 1 ignores REACT (missed first reaction), roll 2 presses it 3 s late (too slow)
			if (TestOn() && HumanRolls == 2 && !bUsedRoll && AvailT0 >= 0.0 && T - AvailT0 > 1.7 && ZoogiRedirect::Begin(G)) ZoogiRedirect::CancelPick(TEXT("coach test"));
		}
		if (bRolling && !bHumanRoll && !ZoogiRedirect::Picking())
		{
			bRolling = false;
			UE_LOG(LogZoogi, Log, TEXT("COACH roll over: REACT lit %.1f s, used %d"), AvailSum, bUsedRoll ? 1 : 0);
			if (!bUsedRoll && AvailSum > 0.8)
			{
				if (!bMissedOnce) bMissedOnce = Say(G, TEXT("Coach_MissFirst"), 0.f, true);
				else Say(G, TEXT("Coach_MissReact"), 45.f);
			}
		}

		// proof: the human's 3rd aim fires its power
		if (TestOn() && G->Phase == EZoogiPhase::Aiming && Ab && !Ab->bCPU && G->TurnCounter != TestAimTurn && G->PhaseTime > 2.f)
		{
			TestAimTurn = G->TurnCounter;
			++TestAims;
			if (TestAims == 2) UE_LOG(LogZoogi, Log, TEXT("COACH test: power -> %d"), ZoogiSignature::Use(G, Ab, TEXT("coach test")) ? 1 : 0);
			if (TestAims == 1) { UE_LOG(LogZoogi, Log, TEXT("COACH test: frost_spikes on the human's own spot")); ZoogiSkills::SelfCast(G, FName(TEXT("frost_spikes"))); }
		}

		// ---- skills cast by the human
		FName Id; int32 P = -1; double At = 0.0;
		if (ZoogiSkills::LastCast(Id, P, At) && At > LastCastSeen)
		{
			LastCastSeen = At;
			if (HumanOf(G, P) && !ZoogiSkillLab::Open())
			{
				if (!PendLine.IsEmpty() && P == PendP && T < PendUntil) { Watch(G, P, PendLine, 2.0, 9.0, false); PendLine.Reset(); }
				else if (ZoogiSkills::AimOf(Id) != ZoogiSkills::EAim::Self) Watch(G, P, AimLine(ZoogiSkills::AimOf(Id)), 1.5, 8.0, false);
			}
		}
		if (Ck.bOn)
		{
			const double E = T - Ck.T0;
			if (AnyHit(Ck)) { Ck.bOn = false; UE_LOG(LogZoogi, Log, TEXT("COACH %s: it hit (%.1f s)"), *Ck.Line, E); }
			else
			{
				bool bEnd;
				if (Ck.bRoll) { const bool bR = G->Phase == EZoogiPhase::Rolling; if (bR) Ck.bSawRoll = true; bEnd = (Ck.bSawRoll && !bR && E > Ck.MinT) || E > Ck.MaxT; }
				else bEnd = (E > Ck.MinT && !ZoogiSkills::EffectBusy()) || E > Ck.MaxT;
				if (bEnd) { Ck.bOn = false; Say(G, Ck.Line, 0.f); }
			}
		}
	}
}
