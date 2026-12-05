// b327/b330: SIGNATURE POWER - see ZoogiSignature.h
#include "ZoogiSignature.h"
#include "ZoogiReactChain.h" // b436
#include "ZoogiRedirect.h" // b436
#include "ZoogiRedirect.h" // b379
#include "ZoogiStory.h" // b378
#include "ZoogiDrill.h" // b373
#include "ZoogiCoach.h" // b349
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiTypes.h"
#include "ZoogiRoll.h"
#include "ZoogiSkills.h"
#include "ZoogiCardSubsystem.h"
#include "ZoogiCards.h"
#include "ZoogiFX.h"
#include "ZoogiArena.h"
#include "ZoogiCrackFX.h"
#include "ZoogiArtifacts.h"
#include "ZoogiArtifactComponent.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ZoogiFrontProfile.h" // b333

namespace ZoogiSignature
{
	enum class EK : uint8 { Kind, Skill, ChainRebound, Homing, ChainLightning, EarthChains, ShadowClones, BlackHole, Blizzard, LavaBurst };
	struct FSig { const TCHAR* Id; EK K; const TCHAR* Name; const TCHAR* Skill; };
	static const FSig GSigs[] = {
		{ TEXT("blue"),      EK::ChainRebound,   TEXT("Chain Rebound"),   nullptr },
		{ TEXT("wraps"),     EK::Homing,         TEXT("Homing Strike"),   nullptr }, // Zephyr
		{ TEXT("luma"),      EK::ChainLightning, TEXT("Chain Lightning"), nullptr }, // Lumi
		{ TEXT("moss"),      EK::EarthChains,    TEXT("Earth Chains"),    nullptr }, // Terra
		{ TEXT("darkzoogy"), EK::ShadowClones,   TEXT("Shadow Clones"),   nullptr }, // Dark
		{ TEXT("bolt"),      EK::Kind,           TEXT("Bolt Balls"),      nullptr }, // EZoogiPower::BoltBalls
		{ TEXT("pinpoint"),  EK::Blizzard,       TEXT("Blizzard"),        nullptr }, // Frosti - b337: icy whirlwind, rivals slowed + slid outward
		{ TEXT("vex"),       EK::BlackHole,      TEXT("Black Hole"),      nullptr }, // b337: void orb pulls rivals in, then bursts them to the edges
		{ TEXT("hotstreak"), EK::LavaBurst,      TEXT("Lava Burst"),      nullptr }, // b337: lava blast + a burning patch
		{ TEXT("sera"),      EK::Skill,          TEXT("Gattling Burst"),  TEXT("gattling_burst") }, // Ember
	};
	static const FSig* Find(const AZoogiBall* B)
	{
		if (!B) return nullptr;
		for (const FSig& S : GSigs) if (B->Def.Id == FName(S.Id)) return &S;
		return nullptr;
	}
	static int32 GCpuDecidedTurn = -1, GCpuFiredTurn = -1;
	struct FHome { TWeakObjectPtr<AZoogiBall> B; int32 Turn = -1; int32 Left = 0; double Next = 0.0; TArray<TWeakObjectPtr<AZoogiBall>> Hit; };
	static FHome GHome;
	// b337: timed power effects (Black Hole pull -> burst, Blizzard swirl, Lava patch)
	struct FFx { EK K = EK::Kind; TWeakObjectPtr<AZoogiBall> B; FVector Ctr = FVector::ZeroVector; double T0 = 0.0, End = 0.0, NextFx = 0.0; int32 EndTurn = -1; bool bBurst = false; TArray<TWeakObjectPtr<AZoogiBall>> Hit; };
	static TArray<FFx> GFx;

	bool On() { static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldSkills")); return !bOld; }
	int32 Cost() { return 3; }

	// a skill in the human's hand = the loadout POWER slot (b330: "skills for each character can be changed in loadout")
	// b378 (Evan: "only that specific power or superpowers are equipped can work"): in a story stop SUPERPOWER casts the stop's own power(s), one each per turn, in order
	static FName GStoryForce; // b436: the combination list's pick
	static int32 GStoryTurn = -1; static TArray<FName> GStoryCast, GStoryCycle; // this turn's casts / the rotation (multi-power stops take turns: fire, then water...)
	static FName StorySkill(const AZoogiGameMode* G, const AZoogiBall* B)
	{
		if (!G || !B || B->bCPU) return NAME_None;
		if (GStoryTurn != G->TurnCounter) { GStoryTurn = G->TurnCounter; GStoryCast.Reset(); }
		TArray<FName> All; ZoogiStory::MissionSkills(All);
		All.RemoveAll([](const FName& Id) { return Id == FName(TEXT("guard")) || Id == FName(TEXT("item")); });
		All.RemoveAll([](const FName& Id) { return GStoryCast.Contains(Id); });
		if (All.Num() == 0) return NAME_None;
		if (GStoryForce != NAME_None && All.Contains(GStoryForce)) return GStoryForce; // b436
		for (const FName& Id : All) if (!GStoryCycle.Contains(Id)) return Id;
		GStoryCycle.Reset(); return All[0];
	}
	static FName LoadoutSkill(const AZoogiGameMode* G, const AZoogiBall* B)
	{
		if (!G || !B || B->bCPU) return NAME_None;
		if (ZoogiStory::MissionStage() >= 0) { const FName Ss = StorySkill(G, B); if (Ss != NAME_None || !ZoogiStory::InChapter9()) return Ss; } // b401: Chapter 9 falls through to your first selected skill (the REACTION pause cast)
		// b333: read the loadout straight from the profile (the card hand is empty now)
		static FName GTest = [](){ FString T; return FParse::Value(FCommandLine::Get(), TEXT("ZoogiPowerSkill="), T) ? FName(*T) : FName(NAME_None); }();
		if (GTest != NAME_None) return GTest;
		const UZoogiFrontProfileSubsystem* Fp = UZoogiFrontProfileSubsystem::Get(G);
		if (!Fp) return NAME_None;
		for (const FName& Id : Fp->Deck(Fp->Data().ActiveDeck)) if (PowerSkillOk(Id) && Fp->IsCardOwned(Id)) return Id; // b342 // b334: ICE WALL is GUARD, never the power
		return NAME_None;
	}
	FString Name(const AZoogiBall* B)
	{
		if (!B) return FString();
		if (B->GetWorld()) if (const AZoogiGameMode* G = B->GetWorld()->GetAuthGameMode<AZoogiGameMode>())
		{
			const FName Ls = LoadoutSkill(G, B);
			if (Ls != NAME_None) { const UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G); const FZoogiCardDef* D = CS ? CS->Def(Ls) : nullptr; return D ? D->Name.ToUpper() : Ls.ToString().Replace(TEXT("_"), TEXT(" ")).ToUpper(); }
		}
		if (const FSig* S = Find(B)) return FString(S->Name).ToUpper();
		return B->Def.Ability.ToUpper();
	}
	bool PowerSkillOk(FName Id)
	{
		static TSet<FName> Ok; if (Ok.Num() == 0) for (const FName& N : ZoogiSkills::AllSkillIds()) Ok.Add(N);
		const FString S = Id.ToString();
		return Ok.Contains(Id) && Id != FName(TEXT("ice_wall")) && Id != FName(TEXT("sapphire_wall")) && Id != FName(TEXT("hex_shield")) && !S.Contains(TEXT("guard")) && Id != FName(TEXT("edge_save")) && Id != FName(TEXT("wood_shield"));
	}
	FString PowerNameFor(FName DefId) { for (const FSig& S : GSigs) if (DefId == FName(S.Id)) return FString(S.Name).ToUpper(); return FString(); }
	void ApplyDef(AZoogiBall* B)
	{
		const FSig* S = Find(B);
		if (!S) return;
		B->Def.Ability = S->Name;
		if (S->K == EK::ShadowClones) B->Def.PowerKind = EZoogiPower::WolfPack; // b330 (Evan: "Shadow Clones - I like how you had Wolfgang"): the Wolf Pack summon
	}
	static bool Launches(const AZoogiGameMode* G, const AZoogiBall* B)
	{
		if (LoadoutSkill(G, B) != NAME_None) return false;
		const FSig* S = Find(B);
		return S && (S->K == EK::ChainRebound || S->K == EK::Homing);
	}

	static int32 Energy(const AZoogiGameMode* G, int32 P)
	{
		const UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G);
		if (!CS || !G->CardsOn()) return 99;
		const FZoogiCardPlayerState* PS = CS->Rules().Player(P);
		return PS ? PS->Energy : 0;
	}

	bool Ready(const AZoogiGameMode* G, const AZoogiBall* B, FString* Why)
	{
		auto No = [&](const TCHAR* W) { if (Why) *Why = W; return false; };
		if (!On() || !G || !B || B->bOut) return No(TEXT("off"));
		const bool bStory = ZoogiStory::MissionStage() >= 0; // b378: story battles - no loadout / signature powers (you or the CPUs), only the stop's own
		if (bStory && (B->bCPU || (StorySkill(G, B) == NAME_None && !(ZoogiStory::InChapter9() && LoadoutSkill(G, B) != NAME_None)))) return No(TEXT("story stop: only its own power")); // b401
		if (G->ActivePlayer != B->PlayerIndex) return No(TEXT("not your turn"));
		const bool bWoodRoll = bStory && G->Phase == EZoogiPhase::Rolling && StorySkill(G, B) == FName(TEXT("wood_shield")) && ZoogiRedirect::Combo() > 0;
		const bool bChain = bStory && G->Phase == EZoogiPhase::Rolling && ZoogiRedirect::Picking() && GStoryCast.Num() > 0 && StorySkill(G, B) != NAME_None && !FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoChainShow")); // b436: the second power of a REACTION chain // b379: WOOD SHIELD at turn start, or right after a REACTION combo
		// b393 (Evan: "Superpower should be able to be activate during while rolling and reaction pause"): story stops take it while rolling too (once a roll)
		if (bStory ? (G->bPowerArmed || (G->Phase != EZoogiPhase::Aiming && G->Phase != EZoogiPhase::Rolling) || (G->Phase == EZoogiPhase::Rolling && G->bPowerUsed && !bWoodRoll && !bChain)) : (G->bPowerUsed || G->bPowerArmed)) return No(TEXT("used this turn"));
		if (B->StunTurns > 0) return No(TEXT("stunned"));
		if (ZoogiSkills::Sealed(G, B->PlayerIndex)) return No(TEXT("sealed"));
		if (ZoogiSkills::EffectBusy() || ZoogiSkills::Picking()) return No(TEXT("a skill is playing"));
		if (!bWoodRoll && (Launches(G, B) ? G->Phase != EZoogiPhase::Aiming : (G->Phase != EZoogiPhase::Aiming && G->Phase != EZoogiPhase::Rolling))) return No(TEXT("not now")); // b393: the whole roll, REACTION pause included (was 6 s)
		if (Energy(G, B->PlayerIndex) < Cost()) return No(TEXT("not enough SP"));
		return true;
	}

	static AZoogiBall* NearestRival(AZoogiGameMode* G, AZoogiBall* B, const FVector& From, const TArray<TWeakObjectPtr<AZoogiBall>>& Skip, float MaxD = 1e9f)
	{
		AZoogiBall* Best = nullptr; float Bd = MaxD;
		for (AZoogiBall* O : G->Balls)
		{
			if (!O || O == B || O->bOut || G->IsAlly(B, O) || Skip.Contains(O)) continue;
			const float D = FVector::Dist2D(O->BallLocation(), From);
			if (D < Bd) { Bd = D; Best = O; }
		}
		return Best;
	}
	static void LaunchAt(AZoogiGameMode* G, AZoogiBall* B, const FVector& At)
	{
		FVector Dir = At - B->BallLocation(); Dir.Z = 0.f; Dir = Dir.GetSafeNormal();
		if (Dir.IsNearlyZero()) Dir = FRotator(0.f, B->AimYaw, 0.f).Vector();
		B->AimYaw = Dir.Rotation().Yaw;
		G->SetAim(true, Dir * (ZoogiConst::FullPull * 0.9f / ZoogiConst::DragScale));
		G->ReleaseAim();
	}
	static FVector ArenaCenter(const AZoogiGameMode* G) { return (G && G->Arena) ? G->Arena->GetActorLocation() : FVector::ZeroVector; }

	// b337 (Evan: "pause like it did so player can choose target"): an aimed skill power opens the pick (the world waits, FIRE casts, cancel/30 s = best target)
	static void CastSkill(AZoogiGameMode* G, AZoogiBall* B, FName Id)
	{
		G->bPowerUsed = true;
		static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("ZoogiPowerAuto"));
		if (!B->bCPU && !bAuto && ZoogiSkills::AimOf(Id) != ZoogiSkills::EAim::Self && ZoogiSkills::BeginPowerPick(G, B, Id)) return;
		ZoogiSkills::SelfCast(G, Id);
	}
	static AZoogiBall* Crowd(AZoogiGameMode* G, AZoogiBall* B, float R)
	{	// the rival with the most rivals around it (ties: nearest to B)
		AZoogiBall* Best = nullptr; int32 Bn = -1; float Bd = 1e9f;
		for (AZoogiBall* O : G->Balls)
		{
			if (!O || O == B || O->bOut || G->IsAlly(B, O)) continue;
			int32 N = 0; for (AZoogiBall* Q : G->Balls) if (Q && Q != B && !Q->bOut && !G->IsAlly(B, Q) && FVector::Dist2D(Q->BallLocation(), O->BallLocation()) < R) ++N;
			const float D = FVector::Dist2D(O->BallLocation(), B->BallLocation());
			if (N > Bn || (N == Bn && D < Bd)) { Bn = N; Bd = D; Best = O; }
		}
		return Best;
	}

	static bool Fire(AZoogiGameMode* G, AZoogiBall* B)
	{
		if (ZoogiStory::MissionStage() >= 0 && !B->bCPU && GStoryForce == NAME_None && G->Phase == EZoogiPhase::Rolling && ZoogiRedirect::Picking())
		{	// b436 (Evan: "the combination list opens up if they have more than one skill"): pick the order
			TArray<FName> Rem; StoryRemaining(G, B, Rem);
			if (Rem.Num() >= 2 && ZoogiReactChain::OpenChooser(G, B, Rem)) return true;
		}
		const FName Ls = LoadoutSkill(G, B);
		if (Ls != NAME_None) { if (ZoogiStory::MissionStage() >= 0) { GStoryCast.Add(Ls); GStoryCycle.AddUnique(Ls); if (ZoogiDrill::Kind() == FName(TEXT("shock")) && Ls == FName(TEXT("energy_shockwave"))) { G->bPowerUsed = true; ZoogiSkills::SelfCast(G, Ls); return true; } } CastSkill(G, B, Ls); return true; } // b378 (Evan: "fix energy shockwave to actually work"): the drill's shockwave bursts straight out of Blue // the loadout skill (story: the stop's power)
		const FSig* S = Find(B);
		const FVector L = B->BallLocation();
		const FLinearColor C = ZoogiUtil::PlayerColor(B->PlayerIndex);
		if (!S || S->K == EK::Kind || S->K == EK::ShadowClones)
		{
			if (!S && ZoogiUtil::IsArmedPower(B->Def.PowerKind)) { ZoogiSkills::SelfCast(G, FName(TEXT("energy_shockwave"))); G->bPowerUsed = true; return true; } // never a shot modifier
			return G->SignatureFire(B); // Bolt Balls, Shadow Clones (Wolf Pack), story Zoogis' instant powers
		}
		switch (S->K)
		{
		case EK::Skill:
			CastSkill(G, B, FName(S->Skill));
			G->PublicPopup(FString(S->Name).ToUpper() + TEXT("!"), L + FVector(0, 0, 160.f), C);
			return true;
		case EK::ChainRebound:
		{	// auto-aim at the nearest rival and launch with the rebound on (2 bounces to the next best targets)
			AZoogiBall* T = NearestRival(G, B, L, {});
			if (!G->SignatureFire(B)) return false; // arms Ricochet (Blue's kind)
			AZoogiFX::Spawn(G->GetWorld(), L, FLinearColor(0.2f, 0.7f, 1.f), 220.f, 0.5f, true, 9.f, B);
			LaunchAt(G, B, T ? T->BallLocation() : L + FRotator(0.f, B->AimYaw, 0.f).Vector() * 500.f);
			return true;
		}
		case EK::Homing:
		{	// launch at the nearest rival, then 2 automatic dives at the next ones
			AZoogiBall* T = NearestRival(G, B, L, {});
			G->bPowerUsed = true;
			GHome = FHome(); GHome.B = B; GHome.Turn = G->TurnCounter; GHome.Left = 2; GHome.Next = FPlatformTime::Seconds() + 0.75; if (T) GHome.Hit.Add(T);
			AZoogiFX::Spawn(G->GetWorld(), L, FLinearColor(0.3f, 1.f, 0.9f), 260.f, 0.6f, true, 10.f, B);
			G->PublicPopup(TEXT("HOMING STRIKE!"), L + FVector(0, 0, 160.f), FLinearColor(0.3f, 1.f, 0.9f));
			ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 1.3f);
			LaunchAt(G, B, T ? T->BallLocation() : L + FRotator(0.f, B->AimYaw, 0.f).Vector() * 500.f);
			return true;
		}
		case EK::ChainLightning:
		{	// a bolt from Lumi to the nearest rival, then it jumps rival to rival; each is knocked back and SHOCKED
			G->bPowerUsed = true;
			TArray<TWeakObjectPtr<AZoogiBall>> Got; FVector From = L; int32 N = 0;
			for (AZoogiBall* T = NearestRival(G, B, L, Got, 1600.f); T && N < 4; T = NearestRival(G, B, From, Got, 1000.f))
			{
				const FVector P = T->BallLocation();
				FVector D = P - From; D.Z = 0.f; D = D.GetSafeNormal();
				T->SetPlanarVelocity(T->GetBallVelocity() + D * 650.f, 160.f);
				T->LastHitPlayer = B->PlayerIndex;
				if (T->Artifact) { T->Artifact->Status = EZoogiStatus::Shocked; T->Artifact->StatusTurns = 1; }
				AZoogiFX::Stylized(G->GetWorld(), TEXT("ElectricShock_v2"), P, 0.6f);
				AZoogiFX::Niagara(G->GetWorld(), TEXT("NS_Burst_Yellow"), P);
				for (int32 k = 1; k < 6; ++k) AZoogiFX::Spawn(G->GetWorld(), FMath::Lerp(From, P, k / 6.f) + FVector(0, 0, 40.f + 25.f * FMath::Sin(k * 2.1f)), FLinearColor(1.f, 0.92f, 0.35f), 45.f, 0.35f, false, 14.f);
				G->PublicPopup(TEXT("SHOCKED"), P + FVector(0, 0, 120.f), FLinearColor(1.f, 0.9f, 0.3f));
				Got.Add(T); From = P; ++N;
			}
			ZoogiUtil::PlaySfx(G, TEXT("Zap"), 1.f, 1.2f);
			G->PublicPopup(N ? FString::Printf(TEXT("CHAIN LIGHTNING x%d!"), N) : FString(TEXT("CHAIN LIGHTNING!")), L + FVector(0, 0, 170.f), FLinearColor(1.f, 0.9f, 0.3f));
			return true;
		}
		case EK::EarthChains:
		{	// stone chains drag the 2 nearest rivals toward the closest edge and bind them (weak next 2 shots)
			G->bPowerUsed = true;
			TArray<TWeakObjectPtr<AZoogiBall>> Got; const FVector Ctr = ArenaCenter(G);
			for (int32 k = 0; k < 2; ++k)
			{
				AZoogiBall* T = NearestRival(G, B, L, Got);
				if (!T) break;
				const FVector P = T->BallLocation();
				FVector Out = P - Ctr; Out.Z = 0.f; Out = Out.GetSafeNormal(UE_SMALL_NUMBER, (P - L).GetSafeNormal2D());
				T->SetPlanarVelocity(Out * 820.f, 90.f);
				T->BoundShots = FMath::Max(T->BoundShots, 2);
				T->LastHitPlayer = B->PlayerIndex;
				AZoogiFX::Spawn(G->GetWorld(), P - FVector(0, 0, ZoogiConst::ZoogiRadius - 4.f), FLinearColor(0.55f, 0.4f, 0.2f), 210.f, 0.8f, true, 10.f);
				AZoogiFX::Stylized(G->GetWorld(), TEXT("Smoke_v2"), P - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), 0.5f);
				AZoogiCrackFX::OnImpact(G->GetWorld(), P - FVector(0, 0, ZoogiConst::ZoogiRadius), 16000.f, EZoogiArtifact::None);
				G->PublicPopup(TEXT("CHAINED!"), P + FVector(0, 0, 120.f), FLinearColor(0.75f, 0.6f, 0.35f));
				Got.Add(T);
			}
			ZoogiUtil::PlaySfx(G, TEXT("RockCrack"), 1.f, 0.85f);
			G->PublicPopup(TEXT("EARTH CHAINS!"), L + FVector(0, 0, 170.f), FLinearColor(0.75f, 0.6f, 0.35f));
			return true;
		}
		case EK::BlackHole:
		{	// a void orb opens in the thick of the rivals: 1.4 s of pull, then it bursts them toward the edges
			G->bPowerUsed = true;
			AZoogiBall* T = Crowd(G, B, 600.f);
			FVector Ctr = T ? (T->BallLocation() + L) * 0.5f : L + FRotator(0.f, B->AimYaw, 0.f).Vector() * 450.f;
			if (T && FVector::Dist2D(T->BallLocation(), L) < 500.f) Ctr = T->BallLocation();
			Ctr.Z = L.Z;
			FFx F; F.K = EK::BlackHole; F.B = B; F.Ctr = Ctr; F.T0 = FPlatformTime::Seconds(); F.End = F.T0 + 1.4; GFx.Add(F);
			AZoogiFX::Spawn(G->GetWorld(), Ctr, FLinearColor(0.45f, 0.1f, 0.8f), 320.f, 1.4f, true, 12.f);
			AZoogiFX::Niagara(G->GetWorld(), TEXT("NS_Burst_Purple"), Ctr);
			ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 0.6f);
			G->PublicPopup(TEXT("BLACK HOLE!"), L + FVector(0, 0, 170.f), FLinearColor(0.7f, 0.35f, 1.f));
			return true;
		}
		case EK::Blizzard:
		{	// an icy whirlwind around Frosti: rivals nearby slide outward, FROZEN (slick) next turn; it keeps swirling 2 s
			G->bPowerUsed = true;
			int32 N = 0;
			for (AZoogiBall* O : G->Balls)
			{
				if (!O || O == B || O->bOut || G->IsAlly(B, O)) continue;
				const FVector P = O->BallLocation(); const float D = FVector::Dist2D(P, L);
				if (D > 850.f) continue;
				FVector Out = P - L; Out.Z = 0.f; Out = Out.GetSafeNormal(UE_SMALL_NUMBER, FVector(1, 0, 0));
				const FVector Tan(-Out.Y, Out.X, 0.f);
				O->SetPlanarVelocity(O->GetBallVelocity() * 0.3f + (Out * 0.85f + Tan * 0.5f).GetSafeNormal() * FMath::Lerp(1100.f, 600.f, D / 850.f), 60.f);
				O->LastHitPlayer = B->PlayerIndex;
				if (O->Artifact) { O->Artifact->Status = EZoogiStatus::Frozen; O->Artifact->StatusTurns = 1; }
				AZoogiFX::Niagara(G->GetWorld(), TEXT("NS_Burst_Blue"), P);
				G->PublicPopup(TEXT("FROZEN"), P + FVector(0, 0, 120.f), FLinearColor(0.6f, 0.9f, 1.f));
				++N;
			}
			FFx F; F.K = EK::Blizzard; F.B = B; F.Ctr = L; F.T0 = FPlatformTime::Seconds(); F.End = F.T0 + 2.0; GFx.Add(F);
			AZoogiFX::Spawn(G->GetWorld(), L, FLinearColor(0.7f, 0.95f, 1.f), 850.f, 0.9f, true, 14.f, B);
			AZoogiFX::Niagara(G->GetWorld(), TEXT("NS_Burst_White"), L);
			ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 0.8f);
			G->PublicPopup(N ? FString::Printf(TEXT("BLIZZARD x%d!"), N) : FString(TEXT("BLIZZARD!")), L + FVector(0, 0, 170.f), FLinearColor(0.6f, 0.9f, 1.f));
			return true;
		}
		case EK::LavaBurst:
		{	// lava erupts under the best target: rivals in the blast fly out BURNED, and the ground keeps burning 2 turns
			G->bPowerUsed = true;
			AZoogiBall* T = Crowd(G, B, 380.f);
			FVector Ctr = T ? T->BallLocation() : L + FRotator(0.f, B->AimYaw, 0.f).Vector() * 450.f; Ctr.Z = L.Z;
			for (AZoogiBall* O : G->Balls)
			{
				if (!O || O == B || O->bOut || G->IsAlly(B, O)) continue;
				const FVector P = O->BallLocation(); const float D = FVector::Dist2D(P, Ctr);
				if (D > 380.f) continue;
				FVector Out = P - Ctr; Out.Z = 0.f; Out = Out.GetSafeNormal(UE_SMALL_NUMBER, (P - L).GetSafeNormal2D());
				O->SetPlanarVelocity(Out * FMath::Lerp(1500.f, 900.f, D / 380.f), 320.f);
				O->LastHitPlayer = B->PlayerIndex;
				if (O->Artifact) { O->Artifact->Status = EZoogiStatus::Burned; O->Artifact->StatusTurns = 1; }
				G->PublicPopup(TEXT("BURNED"), P + FVector(0, 0, 120.f), FLinearColor(1.f, 0.45f, 0.1f));
			}
			const FVector Fl = Ctr - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f);
			AZoogiFX::Stylized(G->GetWorld(), TEXT("Big_Explosion_v2"), Fl, 0.8f);
			AZoogiFX::Niagara(G->GetWorld(), TEXT("NS_Explosion"), Ctr);
			AZoogiFX::Stylized(G->GetWorld(), TEXT("Fire_v2"), Fl, 0.6f);
			AZoogiCrackFX::OnImpact(G->GetWorld(), Ctr - FVector(0, 0, ZoogiConst::ZoogiRadius), 22000.f, EZoogiArtifact::None);
			FFx F; F.K = EK::LavaBurst; F.B = B; F.Ctr = Ctr; F.T0 = FPlatformTime::Seconds(); F.EndTurn = G->TurnCounter + 2 * FMath::Max(1, G->Balls.Num()); GFx.Add(F);
			ZoogiUtil::PlaySfx(G, TEXT("RockCrack"), 1.f, 0.7f);
			G->PublicPopup(TEXT("LAVA BURST!"), L + FVector(0, 0, 170.f), FLinearColor(1.f, 0.45f, 0.1f));
			return true;
		}
		default: break;
		}
		return false;
	}

	static void TickFx(AZoogiGameMode* G)
	{
		const double Now = FPlatformTime::Seconds();
		const float Dt = FMath::Min(G->GetWorld()->GetDeltaSeconds(), 0.05f);
		for (int32 i = GFx.Num() - 1; i >= 0; --i)
		{
			FFx& F = GFx[i];
			AZoogiBall* B = F.B.Get();
			if (!B) { GFx.RemoveAt(i); continue; }
			if (F.K == EK::BlackHole)
			{
				if (Now < F.End)
				{
					for (AZoogiBall* O : G->Balls)
					{
						if (!O || O == B || O->bOut || G->IsAlly(B, O)) continue;
						FVector D = F.Ctr - O->BallLocation(); D.Z = 0.f; const float Dd = D.Size();
						if (Dd > 950.f || Dd < 30.f) continue;
						O->SetPlanarVelocity(O->GetBallVelocity() * 0.92f + D / Dd * 2600.f * Dt, 0.f);
						O->LastHitPlayer = B->PlayerIndex;
					}
					if (Now >= F.NextFx) { F.NextFx = Now + 0.3; AZoogiFX::Spawn(G->GetWorld(), F.Ctr, FLinearColor(0.35f, 0.05f, 0.65f), 260.f, 0.35f, true, 10.f); }
				}
				else
				{	// burst: everyone near the hole is thrown away from it (toward the edges)
					int32 N = 0;
					for (AZoogiBall* O : G->Balls)
					{
						if (!O || O == B || O->bOut || G->IsAlly(B, O)) continue;
						FVector D = O->BallLocation() - F.Ctr; D.Z = 0.f; const float Dd = D.Size();
						if (Dd > 700.f) continue;
						const FVector Out = Dd > 1.f ? D / Dd : FRotator(0.f, FMath::FRand() * 360.f, 0.f).Vector();
						O->SetPlanarVelocity(Out * FMath::Lerp(1700.f, 900.f, Dd / 700.f), 220.f);
						O->LastHitPlayer = B->PlayerIndex; ++N;
					}
					AZoogiFX::Stylized(G->GetWorld(), TEXT("Mid_Explosion_v2"), F.Ctr, 0.7f);
					AZoogiFX::Niagara(G->GetWorld(), TEXT("NS_Burst_Purple"), F.Ctr);
					ZoogiUtil::PlaySfx(G, TEXT("RockCrack"), 1.f, 1.2f);
					G->PublicPopup(N ? FString::Printf(TEXT("VOID BURST x%d!"), N) : FString(TEXT("VOID BURST!")), F.Ctr + FVector(0, 0, 150.f), FLinearColor(0.7f, 0.35f, 1.f));
					UE_LOG(LogZoogi, Log, TEXT("BLACK HOLE burst: %d rivals thrown"), N);
					GFx.RemoveAt(i);
				}
				continue;
			}
			if (F.K == EK::Blizzard)
			{
				if (Now >= F.End) { GFx.RemoveAt(i); continue; }
				const FVector C = B->BallLocation();
				for (AZoogiBall* O : G->Balls)
				{	// rivals still inside the swirl are dragged slow and nudged outward
					if (!O || O == B || O->bOut || G->IsAlly(B, O)) continue;
					FVector D = O->BallLocation() - C; D.Z = 0.f; const float Dd = D.Size();
					if (Dd > 850.f || Dd < 1.f) continue;
					O->SetPlanarVelocity(O->GetBallVelocity() * (1.f - 0.6f * Dt) + D / Dd * 500.f * Dt, 0.f);
				}
				if (Now >= F.NextFx) { F.NextFx = Now + 0.25; const float A = (float)(Now - F.T0) * 540.f; for (int32 k = 0; k < 3; ++k) AZoogiFX::Spawn(G->GetWorld(), C + FRotator(0.f, A + k * 120.f, 0.f).Vector() * 380.f + FVector(0, 0, 50.f), FLinearColor(0.85f, 0.97f, 1.f), 70.f, 0.4f, false, 12.f); }
				continue;
			}
			if (F.K == EK::LavaBurst)
			{
				if (G->TurnCounter > F.EndTurn) { GFx.RemoveAt(i); continue; }
				if (Now >= F.NextFx) { F.NextFx = Now + 1.2; AZoogiFX::Spawn(G->GetWorld(), F.Ctr - FVector(0, 0, ZoogiConst::ZoogiRadius - 4.f), FLinearColor(1.f, 0.35f, 0.05f), 230.f, 1.2f, true, 8.f); }
				for (AZoogiBall* O : G->Balls)
				{	// the burning patch: any rival rolling over it is BURNED and popped up once
					if (!O || O == B || O->bOut || G->IsAlly(B, O) || F.Hit.Contains(O)) continue;
					if (FVector::Dist2D(O->BallLocation(), F.Ctr) > 230.f) continue;
					if (O->Artifact) { O->Artifact->Status = EZoogiStatus::Burned; O->Artifact->StatusTurns = 1; }
					O->SetPlanarVelocity(O->GetBallVelocity(), 260.f);
					O->LastHitPlayer = B->PlayerIndex;
					AZoogiFX::Stylized(G->GetWorld(), TEXT("Fire_v2"), O->BallLocation(), 0.4f);
					G->PublicPopup(TEXT("BURNED"), O->BallLocation() + FVector(0, 0, 120.f), FLinearColor(1.f, 0.45f, 0.1f));
					F.Hit.Add(O);
				}
			}
		}
	}

	void StoryRemaining(const AZoogiGameMode* G, const AZoogiBall* B, TArray<FName>& Out)
	{
		Out.Reset();
		if (!G || !B || B->bCPU || ZoogiStory::MissionStage() < 0) return;
		if (GStoryTurn != G->TurnCounter) { GStoryTurn = G->TurnCounter; GStoryCast.Reset(); }
		ZoogiStory::MissionSkills(Out);
		Out.RemoveAll([](const FName& Id) { return Id == FName(TEXT("guard")) || Id == FName(TEXT("item")) || GStoryCast.Contains(Id); });
	}
	bool CastStory(AZoogiGameMode* G, AZoogiBall* B, FName Id)
	{
		if (!G || !B) return false;
		GStoryForce = Id;
		const bool bOk = Fire(G, B);
		GStoryForce = NAME_None;
		UE_LOG(LogZoogi, Log, TEXT("SIGNATURE P%d story power %s from the combination list (%s)"), B->PlayerIndex + 1, *Id.ToString(), bOk ? TEXT("fired") : TEXT("failed"));
		return bOk;
	}
	bool Use(AZoogiGameMode* G, AZoogiBall* B, const TCHAR* Who)
	{
		if (ZoogiDrill::IsBoulder(B)) return false; // b373: the boulder has no superpower
		FString Why;
		if (G && B && StorySkill(G, B) != NAME_None && ZoogiStory::MissionStage() >= 0) if (UZoogiCardSubsystem* Cs0 = UZoogiCardSubsystem::Get(G)) if (G->CardsOn() && Energy(G, B->PlayerIndex) < Cost()) Cs0->AddEnergyNow(B->PlayerIndex, Cost() - Energy(G, B->PlayerIndex)); // b378: a story stop's own power is always castable
		if (!Ready(G, B, &Why)) { UE_LOG(LogZoogi, Log, TEXT("SIGNATURE P%d %s refused (%s): %s"), B ? B->PlayerIndex + 1 : 0, *Name(B), Who, *Why); return false; }
		UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G);
		const bool bSp = CS && G->CardsOn();
		if (bSp && !CS->SpendEnergy(B->PlayerIndex, Cost())) return false;
		const FString Nm = Name(B);
		const bool bOk = Fire(G, B);
		if (!bOk && bSp) CS->AddEnergyNow(B->PlayerIndex, Cost());
		UE_LOG(LogZoogi, Log, TEXT("SIGNATURE P%d %s %s (%s, %s)"), B->PlayerIndex + 1, *B->Def.Name, *Nm, Who, bOk ? TEXT("fired") : TEXT("failed"));
		if (bOk && !B->bCPU && LoadoutSkill(G, B) == NAME_None)
			if (const FSig* S = Find(B))
			{	// b349 (Evan): the announcer coaches a power that hit nothing
				const TCHAR* L = nullptr; bool bRoll = false;
				switch (S->K)
				{
				case EK::ChainRebound:   L = TEXT("Coach_MissChainRebound"); bRoll = true; break;
				case EK::Homing:         L = TEXT("Coach_MissHoming"); bRoll = true; break;
				case EK::ChainLightning: L = TEXT("Coach_MissChainLightning"); break;
				case EK::EarthChains:    L = TEXT("Coach_MissEarthChains"); break;
				case EK::ShadowClones:   L = TEXT("Coach_MissShadowClones"); bRoll = true; break;
				case EK::Blizzard:       L = TEXT("Coach_MissBlizzard"); break;
				case EK::BlackHole:      L = TEXT("Coach_MissBlackHole"); break;
				case EK::LavaBurst:      L = TEXT("Coach_MissLavaBurst"); break;
				case EK::Skill:          L = TEXT("Coach_MissGattling"); break;
				default: if (B->Def.Id == FName(TEXT("bolt"))) { L = TEXT("Coach_MissBoltBalls"); bRoll = true; } break;
				}
				if (L) ZoogiCoach::OnPower(G, B, L, bRoll, S->K == EK::Skill && ZoogiSkills::Picking());
			}
		return bOk;
	}

	void CpuTurnStart(AZoogiGameMode* G, AZoogiBall* B)
	{
		if (!On() || !G || !B || !B->bCPU || GCpuDecidedTurn == G->TurnCounter) return;
		GCpuDecidedTurn = G->TurnCounter;
		const FSig* S = Find(B);
		if (S && (S->K == EK::Skill || S->K == EK::ChainLightning || S->K == EK::EarthChains || S->K == EK::BlackHole || S->K == EK::LavaBurst || S->K == EK::Blizzard) && Ready(G, B) && FMath::FRand() < 0.5f) { GCpuFiredTurn = G->TurnCounter; Use(G, B, TEXT("cpu")); }
	}

	void Tick(AZoogiGameMode* G)
	{
		if (!On() || !G) return;
		if (GFx.Num()) TickFx(G);
		{	// b334 test: -ZoogiGuardTest opens GUARD's ICE WALL pick on the human's first aim
			static const bool bGt = FParse::Param(FCommandLine::Get(), TEXT("ZoogiGuardTest")); static bool bDone = false;
			AZoogiBall* Hb = G->Balls.IsValidIndex(G->ActivePlayer) ? G->Balls[G->ActivePlayer] : nullptr;
			if (bGt && !bDone && Hb && !Hb->bCPU && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 2.5f && !ZoogiSkills::Picking()) { bDone = true; UE_LOG(LogZoogi, Log, TEXT("GUARD test: opening the ice wall pick -> %d"), ZoogiSkills::BeginFreeCast(G, Hb, FName(TEXT("ice_wall")), 2) ? 1 : 0); }
		}
		// Homing Strike dives
		if (AZoogiBall* Hb = GHome.B.Get())
		{
			if (GHome.Turn != G->TurnCounter || G->Phase != EZoogiPhase::Rolling || Hb->bOut || GHome.Left <= 0) { if (G->Phase != EZoogiPhase::Aiming || GHome.Turn != G->TurnCounter) GHome = FHome(); }
			else if (FPlatformTime::Seconds() >= GHome.Next)
			{
				AZoogiBall* T = NearestRival(G, Hb, Hb->BallLocation(), GHome.Hit);
				if (!T) { GHome.Hit.Reset(); T = NearestRival(G, Hb, Hb->BallLocation(), GHome.Hit); }
				if (T)
				{
					FVector D = T->BallLocation() - Hb->BallLocation(); D.Z = 0.f; D = D.GetSafeNormal();
					Hb->SetPlanarVelocity(D * 1900.f, 260.f);
					AZoogiFX::Spawn(G->GetWorld(), Hb->BallLocation(), FLinearColor(0.3f, 1.f, 0.9f), 160.f, 0.4f, true, 8.f, Hb);
					AZoogiFX::Spawn(G->GetWorld(), T->BallLocation() + FVector(0, 0, 10.f), FLinearColor(1.f, 0.2f, 0.2f), 120.f, 0.6f, true, 10.f, T); // lock-on ring
					ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 0.9f, 1.4f);
					GHome.Hit.Add(T);
					UE_LOG(LogZoogi, Log, TEXT("HOMING STRIKE dive at P%d (%d left)"), T->PlayerIndex + 1, GHome.Left - 1);
				}
				--GHome.Left; GHome.Next = FPlatformTime::Seconds() + 0.8;
			}
		}
		// CPU Shadow Clones / Bolt Balls mid-roll near a rival
		if (G->Phase != EZoogiPhase::Rolling || GCpuFiredTurn == G->TurnCounter) return;
		AZoogiBall* B = G->Balls.IsValidIndex(G->ActivePlayer) ? G->Balls[G->ActivePlayer] : nullptr;
		if (!B || !B->bCPU || G->PhaseTime < 0.3f) return;
		const FSig* S = Find(B);
		if (S && S->K != EK::Kind && S->K != EK::ShadowClones) return;
		if (!S && ZoogiUtil::IsArmedPower(B->Def.PowerKind)) return;
		const FVector L = B->BallLocation();
		for (const AZoogiBall* O : G->Balls)
		{
			if (!O || O == B || O->bOut || G->IsAlly(B, O)) continue;
			if (FVector::Dist2D(O->BallLocation(), L) < 700.f) { GCpuFiredTurn = G->TurnCounter; if (FMath::FRand() < 0.7f) Use(G, B, TEXT("cpu")); return; }
		}
	}
}
