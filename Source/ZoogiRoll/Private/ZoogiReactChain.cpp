// b436: the REACTION -> SUPERPOWER -> COMBINATION chain - see ZoogiReactChain.h
#include "ZoogiReactChain.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiTypes.h"
#include "ZoogiFX.h"
#include "ZoogiSkills.h"
#include "ZoogiRedirect.h"
#include "ZoogiSignature.h"
#include "ZoogiStory.h"
#include "ZoogiBanter.h"
#include "ZoogiStormCombo.h"
#include "ZoogiClassicPad.h"
#include "ZoogiFilm.h"
#include "ZoogiHaptics.h"
#include "ZoogiActionFun.h"
#include "ZoogiCardSubsystem.h"
#include "Components/SphereComponent.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void ZoogiFunCanvasText(UCanvas* C, const FString& S, float X, float Y, float Px, const FLinearColor& Col, int32 Align, int32 Which);
void ZoogiFunCanvasQuad(UCanvas* C, const FVector2D& Ctr, float Len, float Hgt, float AngDeg, float Skew, const FLinearColor& Col);

namespace ZoogiReactChain
{
	namespace
	{
		const FName FireId(TEXT("fire_meteors")), WaterId(TEXT("water_cannon"));
		const FLinearColor ColVex(1.f, 0.38f, 0.22f), ColBlue(0.25f, 0.78f, 1.f);
		double Now() { return FPlatformTime::Seconds(); }
		bool Off() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoChainShow")); return b; }
		bool TestOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiChainTest")); return b; }
		bool Chapter7() { if (!ZoogiStory::InMission()) return false; const FString Id = ZoogiStory::MissionId(); return Id == TEXT("c7_m1") || Id == TEXT("c7_m2"); }

		struct FHold { TWeakObjectPtr<AZoogiBall> B; FVector P = FVector::ZeroVector, V = FVector::ZeroVector, W = FVector::ZeroVector; };
		struct FShow { bool bOn = false; double Until = 0.0; FName Id; TArray<FHold> Hold; };
		FShow S;
		double SeenCastAt = -1.0;
		int32 Turn = -1; TArray<FName> Casts; bool bComboDone = false, bLowSaid = false, bChooserSaid = false;

		struct FPlate { FName Id; FVector2D P0, P1; };
		struct FChooser { bool bOn = false; double T0 = 0.0; TWeakObjectPtr<AZoogiGameMode> G; TWeakObjectPtr<AZoogiBall> B; TArray<FName> Skills; TArray<FPlate> Plates; };
		FChooser Ch;

		// the scripted proof
		int32 TStep = 0, TTurn = -1, TTurns = 0, TTry = 0; double TAt = 0.0;

		FString SkillName(AZoogiGameMode* G, FName Id)
		{
			if (const UZoogiCardSubsystem* Cs = G ? UZoogiCardSubsystem::Get(G) : nullptr) if (const FZoogiCardDef* D = Cs->Def(Id)) return D->Name.ToUpper();
			return Id.ToString().Replace(TEXT("_"), TEXT(" ")).ToUpper();
		}
		FLinearColor SkillCol(FName Id) { return Id == FireId ? FLinearColor(1.f, 0.42f, 0.12f) : Id == WaterId ? FLinearColor(0.2f, 0.65f, 1.f) : FLinearColor(0.85f, 0.75f, 1.f); }
		float ShowLen(FName Id) { return Id == FireId ? 3.4f : Id == WaterId ? 2.6f : 2.2f; }

		void Say(const TCHAR* Who, const FString& T, const FLinearColor& C, float Delay = 0.f) { if (Chapter7()) ZoogiBanter::Script(Who, T, C, Delay, 2.8f); }

		void StartShow(AZoogiGameMode* G, FName Id)
		{
			S = FShow(); S.bOn = true; S.Id = Id; S.Until = Now() + ShowLen(Id);
			for (AZoogiBall* B : G->Balls) if (B && !B->bOut && B->Sphere)
			{
				FHold H; H.B = B; H.P = B->GetActorLocation(); H.V = B->Sphere->GetPhysicsLinearVelocity(); H.W = B->Sphere->GetPhysicsAngularVelocityInDegrees();
				S.Hold.Add(H);
			}
			for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut && O->Sphere) O->Sphere->WakeAllRigidBodies();
			UE_LOG(LogZoogi, Log, TEXT("CHAIN show: %s plays out in the REACTION pause (%.1f s, %d Zoogis held)"), *Id.ToString(), ShowLen(Id), S.Hold.Num());
			ZoogiFilm::Mark(FString::Printf(TEXT("chain_show_%s"), *Id.ToString()));
		}
		void HoldTick()
		{
			for (const FHold& H : S.Hold) if (AZoogiBall* B = H.B.Get()) if (!B->bOut && B->Sphere)
			{
				B->SetActorLocation(H.P, false, nullptr, ETeleportType::TeleportPhysics);
				B->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector); B->Sphere->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
		}
		void Combination(AZoogiGameMode* G)
		{	// both powers in one REACTION chain: the order picks the combo
			bComboDone = true;
			const int32 iF = Casts.IndexOfByKey(FireId), iW = Casts.IndexOfByKey(WaterId);
			const int32 K = iF < iW ? 0 : 1; // FIRE then WATER = STEAM BURST, WATER then FIRE = GEYSER FLARE
			UE_LOG(LogZoogi, Log, TEXT("CHAIN COMBINATION: %s -> %s"), *Casts[0].ToString(), K == 0 ? TEXT("STEAM BURST") : TEXT("GEYSER FLARE"));
			if (UZoogiFunSys* F = UZoogiFunSys::Get(G)) F->PublicCallout(TEXT("COMBINATION!"), K == 0 ? TEXT("FIRE + WATER = STEAM BURST") : TEXT("WATER + FIRE = GEYSER FLARE"), FLinearColor(1.f, 0.85f, 0.35f), 1.3f, 1.f);
			ZoogiUtil::PlaySfx(G, TEXT("EpicBig"), 0.9f, 1.1f);
			ZoogiHaptics::Rumble(0.4f, 1.f, G->GetWorld(), TEXT("chain_combination"));
			ZoogiFilm::Mark(TEXT("chain_combination"));
			ZoogiStormCombo::ChainCombination(G, K);
		}
		void EndShow(AZoogiGameMode* G)
		{
			for (const FHold& H : S.Hold) if (AZoogiBall* B = H.B.Get()) if (!B->bOut && B->Sphere)
			{	// their momentum comes back untouched
				B->SetActorLocation(H.P, false, nullptr, ETeleportType::TeleportPhysics);
				B->Sphere->SetPhysicsLinearVelocity(H.V); B->Sphere->SetPhysicsAngularVelocityInDegrees(H.W);
			}
			UE_LOG(LogZoogi, Log, TEXT("CHAIN show over: back to the REACTION pause (momentum refilled)"));
			S = FShow();
			ZoogiRedirect::Refill();
			bLowSaid = false;
			if (!G) return;
			const bool bBoth = Casts.Contains(FireId) && Casts.Contains(WaterId);
			if (bBoth && !bComboDone) Combination(G);
			else if (!bBoth && Casts.Num() == 1)
			{
				TArray<FName> Left; ZoogiSignature::StoryRemaining(G, G->GetActiveBall(), Left);
				if (Left.Num() > 0) Say(TEXT("Blue"), FString::Printf(TEXT("Now %s - before the momentum runs out!"), *SkillName(G, Left[0])), ColBlue);
			}
		}
		void Pick(AZoogiGameMode* G, FName Id)
		{
			AZoogiBall* B = Ch.B.Get();
			Ch = FChooser();
			UE_LOG(LogZoogi, Log, TEXT("CHAIN chooser: %s first"), *Id.ToString());
			ZoogiUtil::PlaySfx(G, TEXT("UiConfirm"), 0.9f, 1.15f);
			if (G && B) ZoogiSignature::CastStory(G, B, Id);
		}
	}

	bool ShowOn() { return S.bOn; }
	bool ChooserOpen() { return Ch.bOn; }
	bool Holds() { return S.bOn || Ch.bOn || ZoogiStormCombo::Active(); }

	bool OpenChooser(AZoogiGameMode* G, AZoogiBall* B, const TArray<FName>& Skills)
	{
		if (Off() || !G || !B || Skills.Num() < 2 || Ch.bOn) return false;
		Ch = FChooser(); Ch.bOn = true; Ch.T0 = Now(); Ch.G = G; Ch.B = B; Ch.Skills = Skills;
		UE_LOG(LogZoogi, Log, TEXT("CHAIN chooser open: %d powers (%s / %s)"), Skills.Num(), *Skills[0].ToString(), *Skills[1].ToString());
		ZoogiUtil::PlaySfx(G, TEXT("UiClick"), 0.9f, 1.1f);
		if (!bChooserSaid) { bChooserSaid = true; Say(TEXT("Vex"), TEXT("Pick the order! Fire first makes STEAM."), ColVex); }
		ZoogiFilm::Mark(TEXT("chain_chooser"));
		return true;
	}

	bool Input(AZoogiGameMode* G, APlayerController* PC, const FVector2D& Ptr, bool bPress, bool bRelease)
	{
		if (S.bOn) return true; // the blast is playing - no picks
		if (!Ch.bOn) return false;
		if (!bRelease || Now() - Ch.T0 < 0.3) return true;
		for (const FPlate& Pl : Ch.Plates) if (Ptr.X >= Pl.P0.X && Ptr.X <= Pl.P1.X && Ptr.Y >= Pl.P0.Y && Ptr.Y <= Pl.P1.Y) { Pick(G, Pl.Id); return true; }
		return true;
	}

	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (!G || Off()) return;
		if (G->TurnCounter != Turn) { Turn = G->TurnCounter; Casts.Reset(); bComboDone = false; bLowSaid = false; if (S.bOn) EndShow(nullptr); Ch = FChooser(); }
		AZoogiBall* A = G->GetActiveBall();
		// a power that went off in the REACTION pause: let it play out
		{
			FName Id; int32 P = -1; double At = 0.0;
			if (ZoogiSkills::LastCast(Id, P, At) && At > SeenCastAt + 0.001)
			{
				SeenCastAt = At;
				if (A && !A->bCPU && P == A->PlayerIndex && G->Phase == EZoogiPhase::Rolling)
				{
					Casts.Add(Id);
					if (ZoogiRedirect::Picking() && !S.bOn) StartShow(G, Id);
				}
			}
		}
		if (S.bOn)
		{
			if (G->Phase != EZoogiPhase::Rolling || !ZoogiRedirect::Picking() || Now() >= S.Until) EndShow(G);
			else HoldTick();
		}
		if (Ch.bOn)
		{
			if (!ZoogiRedirect::Picking() || G->Phase != EZoogiPhase::Rolling) Ch = FChooser();
			else if (Now() - Ch.T0 > 12.0) Pick(G, Ch.Skills[0]); // nobody chose: the list's order
		}
		if (ZoogiRedirect::Picking() && !Holds() && !bLowSaid && ZoogiRedirect::MomentumFrac() < 0.3f && A && !A->bCPU) { bLowSaid = true; Say(TEXT("Vex"), TEXT("Momentum's fading - MOVE!"), ColVex); }

		// ---- scripted proof (-ZoogiChainTest): one chain per human turn, FIRE->WATER then WATER->FIRE
		if (!TestOn() || !A || A->bCPU || G->Phase != EZoogiPhase::Rolling || TTurns >= 2) return;
		if (TTurn != G->TurnCounter) { if (TStep >= 6) ++TTurns; TTurn = G->TurnCounter; TStep = 0; TAt = Now() + 0.5; if (TTurns >= 2) return; }
		if (Now() < TAt || S.bOn || ZoogiStormCombo::Active()) return;
		const FName First = TTurns == 0 ? FireId : WaterId;
		switch (TStep)
		{
		case 0:
			if (A->PlayerIndex >= 0 && A->PlayerIndex < 4) G->AwakenCharge[A->PlayerIndex] = FMath::Max(G->AwakenCharge[A->PlayerIndex], 3);
			if (ZoogiRedirect::Picking() || ZoogiRedirect::Begin(G)) { TStep = 1; TAt = Now() + 0.7; ZoogiFilm::Begin(FString::Printf(TEXT("chain_%d"), TTurns + 1), 24.f); UE_LOG(LogZoogi, Log, TEXT("CHAIN TEST turn %d: REACTION open"), TTurns + 1); }
			else TAt = Now() + 0.25;
			break;
		case 1: case 3:
		{
			if (Ch.bOn) { TStep = TStep + 1; break; }
			FString Why; const bool bReady = ZoogiSignature::Ready(G, A, &Why);
			const FVector2D Pc = ZoogiClassicPad::PowerScreenCenter();
			const bool bOk = Pc.X >= 0.f && ZoogiClassicPad::PressAt(Pc);
			UE_LOG(LogZoogi, Log, TEXT("CHAIN TEST: SUPERPOWER tapped %d (ready %d %s, button %.0f, chooser %d, power pick %d, pause %d)"), bOk ? 1 : 0, bReady ? 1 : 0, *Why, Pc.X, Ch.bOn ? 1 : 0, ZoogiSkills::Picking() ? 1 : 0, ZoogiRedirect::Picking() ? 1 : 0);
			if (!bOk && !Ch.bOn && !ZoogiSkills::Picking() && ++TTry < 8) { TAt = Now() + 0.5; break; }
			TTry = 0; TStep = TStep + 1; TAt = Now() + 0.9;
			break;
		}
		case 2: case 4:
			if (Ch.bOn) { G->TakeShot(FString::Printf(TEXT("chain_%d_chooser"), TTurns + 1)); Pick(G, Ch.Skills.Contains(First) ? First : Ch.Skills[0]); TAt = Now() + 0.9; break; }
			if (ZoogiSkills::Picking()) { G->TakeShot(FString::Printf(TEXT("chain_%d_pick_%d"), TTurns + 1, TStep / 2)); ZoogiSkills::Cancel(TEXT("chain test - best target")); }
			TStep = TStep == 2 ? 3 : 5; TAt = Now() + 0.6;
			break;
		case 5:
			UE_LOG(LogZoogi, Log, TEXT("CHAIN TEST turn %d: chain done (casts %d, combination %d), momentum left to run out"), TTurns + 1, Casts.Num(), bComboDone ? 1 : 0);
			TStep = 6;
			break;
		default: break;
		}
	}

	void Draw(AZoogiGameMode* G, UCanvas* C, APlayerController* PC)
	{
		if (!C || !G || Off()) return;
		const float Wd = C->ClipX, Ht = C->ClipY, U = FMath::Min(Wd, Ht) / 1080.f;
		if (S.bOn)
		{
			ZoogiFunCanvasQuad(C, FVector2D(Wd * 0.5f, Ht * 0.085f), 640.f * U, 74.f * U, -3.f, 12.f * U, FLinearColor(0.f, 0.f, 0.f, 0.8f));
			ZoogiFunCanvasText(C, FString::Printf(TEXT("%s!"), *SkillName(G, S.Id)), Wd * 0.5f, Ht * 0.085f, 40.f * U, SkillCol(S.Id), 1, 0);
		}
		if (!Ch.bOn) return;
		const float Age = (float)(Now() - Ch.T0), Pop = 1.f + 0.25f * FMath::Clamp(1.f - Age / 0.2f, 0.f, 1.f);
		{ FCanvasTileItem Dim(FVector2D(0.f, 0.f), FVector2D(Wd, Ht), FLinearColor(0.f, 0.f, 0.05f, 0.45f)); Dim.BlendMode = SE_BLEND_Translucent; C->DrawItem(Dim); }
		const float Cy = Ht * 0.46f;
		ZoogiFunCanvasQuad(C, FVector2D(Wd * 0.5f, Cy - 190.f * U), 900.f * U * Pop, 96.f * U * Pop, -3.f, 16.f * U, FLinearColor(0.f, 0.f, 0.f, 0.92f));
		ZoogiFunCanvasText(C, TEXT("COMBINATION"), Wd * 0.5f, Cy - 205.f * U, 56.f * U * Pop, FLinearColor(1.f, 0.85f, 0.3f), 1, 0);
		ZoogiFunCanvasText(C, TEXT("TAP THE POWER TO FIRE FIRST"), Wd * 0.5f, Cy - 160.f * U, 24.f * U, FLinearColor::White, 1, 0);
		const int32 N = Ch.Skills.Num();
		const float Pw = FMath::Min(420.f * U, Wd * 0.4f), Ph = 170.f * U, Gap = 40.f * U;
		const float X0 = Wd * 0.5f - (N * Pw + (N - 1) * Gap) * 0.5f;
		Ch.Plates.Reset();
		for (int32 i = 0; i < N; ++i)
		{
			const FName Id = Ch.Skills[i]; const FLinearColor Col = SkillCol(Id);
			const FVector2D P0(X0 + i * (Pw + Gap), Cy - Ph * 0.5f + 30.f * U);
			FCanvasTileItem Sh(P0 + FVector2D(8.f, 8.f) * U, FVector2D(Pw, Ph), FLinearColor(0.f, 0.f, 0.f, 0.7f)); Sh.BlendMode = SE_BLEND_Translucent; C->DrawItem(Sh);
			FCanvasTileItem Bg(P0, FVector2D(Pw, Ph), Col * 0.55f + FLinearColor(0.f, 0.f, 0.f, 0.45f)); C->DrawItem(Bg);
			FCanvasTileItem Tp(P0, FVector2D(Pw, 10.f * U), Col); C->DrawItem(Tp);
			ZoogiFunCanvasText(C, FString::FromInt(i + 1), P0.X + 40.f * U, P0.Y + Ph * 0.5f, 64.f * U, FLinearColor(1.f, 1.f, 1.f, 0.85f), 1, 0);
			ZoogiFunCanvasText(C, SkillName(G, Id), P0.X + Pw * 0.56f, P0.Y + Ph * 0.42f, 38.f * U, FLinearColor::White, 1, 0);
			ZoogiFunCanvasText(C, Id == FireId ? TEXT("METEORS ON THE ORBS") : Id == WaterId ? TEXT("BLAST ONE - SCATTER THE REST") : TEXT(""), P0.X + Pw * 0.56f, P0.Y + Ph * 0.72f, 20.f * U, FLinearColor(1.f, 1.f, 1.f, 0.85f), 1, 0);
			FPlate Pl; Pl.Id = Id; Pl.P0 = P0; Pl.P1 = P0 + FVector2D(Pw, Ph); Ch.Plates.Add(Pl);
		}
		const bool bFW = Ch.Skills.Contains(FireId) && Ch.Skills.Contains(WaterId);
		if (bFW)
		{
			ZoogiFunCanvasQuad(C, FVector2D(Wd * 0.5f, Cy + Ph * 0.5f + 90.f * U), 980.f * U, 70.f * U, 2.f, 12.f * U, FLinearColor(0.f, 0.f, 0.f, 0.88f));
			ZoogiFunCanvasText(C, TEXT("FIRE > WATER = STEAM BURST      WATER > FIRE = GEYSER FLARE"), Wd * 0.5f, Cy + Ph * 0.5f + 90.f * U, 24.f * U, FLinearColor(1.f, 0.85f, 0.35f), 1, 0);
		}
	}
}
