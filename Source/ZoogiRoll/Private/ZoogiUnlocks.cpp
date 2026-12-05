// b288: powers unlock over the first matches - see ZoogiUnlocks.h
#include "ZoogiUnlocks.h"
#include "ZoogiDrill.h"
#include "ZoogiRoyale.h" // b302 ZoogiBrawl
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiActionFun.h"
#include "ZoogiParty.h"
#include "ZoogiRaid.h"
#include "ZoogiRoyaleMix.h"
#include "ZoogiTrickShot.h"
#include "ZoogiStory.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiUnlocks
{
	namespace
	{
		const TCHAR* Sec = TEXT("ZoogiRoll.Unlock");
		int32 GMatches = -1, GAnnounced = -1, GMatchAnnounce = -1;
		int32 Matches()
		{
			if (GMatches < 0)
			{
				int32 M = -1;
				if (GConfig && !GConfig->GetInt(Sec, TEXT("Matches"), M, GGameUserSettingsIni)) M = -1;
				if (M < 0)
				{	// first run of b288: a player who already played (tutorial done) keeps every power
					float Done = 0.f; if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.Controls"), TEXT("TutorialDone"), Done, GGameUserSettingsIni);
					M = Done > 0.5f ? 99 : 0;
					if (GConfig) { GConfig->SetInt(Sec, TEXT("Matches"), M, GGameUserSettingsIni); GConfig->SetInt(Sec, TEXT("Announced"), M > 0 ? 4 : 0, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
					UE_LOG(LogZoogi, Log, TEXT("UNLOCKS first run: %s"), M > 0 ? TEXT("existing player - everything unlocked") : TEXT("new player - powers unlock over the first matches"));
				}
				GMatches = M;
				if (GConfig) GConfig->GetInt(Sec, TEXT("Announced"), GAnnounced, GGameUserSettingsIni);
			}
			return GMatches;
		}
	}

	int32 Stage()
	{
		static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("ZoogiAllUnlocked"));
		int32 Forced = -1;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZoogiUnlockStage="), Forced)) return FMath::Clamp(Forced, 0, 4);
		if (const int32 Ss = ZoogiStory::MissionStage(); Ss >= 0) return Ss; // b292: story stops reveal the buttons one chapter at a time
		if (bAll) return 4;
		return FMath::Clamp(Matches(), 0, 4);
	}
	bool Skills() { return Stage() >= 1 || ZoogiStory::MissionSkill() != NAME_None; } // b289: a story stop's skill always shows
	int32 SkillLimit() { return Stage() == 1 ? 3 : 99; }
	bool Reaction() { return Stage() >= 2 && !ZoogiBrawl::On(); } // b302: no REACTION in a BRAWL stop
	bool Awaken() { return Stage() >= 3; }
	bool Combo() { return Stage() >= 4; }
	bool Showtime() { return Stage() >= 4 && (ZoogiStory::MissionStage() < 0 || ZoogiStory::ShowtimeOpen()); } // b378: story teaches SHOWTIME in Chapter 9
	bool ClassicNoSkills(const AZoogiGameMode* G)
	{
		static const bool bOld = !FParse::Param(FCommandLine::Get(), TEXT("ZoogiClassicNoSkills")); // b317 (Evan): SKILL is back in Classic
		if (bOld || !G || G->bSoloTraining) return false;
		return ZoogiParty::Kind() == ZoogiParty::EKind::None && !ZoogiRaid::Armed() && !ZoogiRaid::Active() && !ZoogiRoyaleMix::Active() && !ZoogiTrickShot::Active() && !ZoogiStory::InMission();
	}

	void OnMatchEnd(AZoogiGameMode* G)
	{
		if (!G || G->bSoloTraining) return;
		bool bHuman = false; for (AZoogiBall* B : G->Balls) if (B && !B->bCPU) bHuman = true;
		if (!bHuman) return;
		const int32 Was = Matches();
		if (Was >= 99) return;
		GMatches = Was + 1;
		if (GConfig) { GConfig->SetInt(Sec, TEXT("Matches"), GMatches, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
		UE_LOG(LogZoogi, Log, TEXT("UNLOCKS: %d matches played - stage %d"), GMatches, Stage());
	}

	void Announce(AZoogiGameMode* G)
	{
		if (!G) return;
		const int32 St = Stage();
		UZoogiFunSys* F = UZoogiFunSys::Get(G); if (!F) return;
		if (St == 0)
		{	// match 1: the one rule that matters, once per match
			if (GMatchAnnounce == G->GameSeed) return; GMatchAnnounce = G->GameSeed;
			F->PublicCallout(TEXT("AIM AND ROLL"), TEXT("DRAG BACK, LET GO - KNOCK ORBS AND RIVALS OFF. NEW POWERS UNLOCK AS YOU PLAY"), FLinearColor(1.f, 0.82f, 0.25f), 3.f, 1.f);
			return;
		}
		if (ZoogiStory::MissionStage() >= 0 && ZoogiDrill::Kind() != FName(TEXT("react"))) return; // b378: story stops show their own NEW SKILL line (the REACTION banner only at the REACTION stop)
		if (St <= GAnnounced || St >= 99) return;
		GAnnounced = St;
		if (GConfig) { GConfig->SetInt(Sec, TEXT("Announced"), St, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
		static const TCHAR* Title[] = { TEXT(""), ClassicNoSkills(G) ? TEXT("NEW POWERS: GUARD + ITEM") : TEXT("NEW POWER: SKILLS"), TEXT("NEW POWER: REACTION"), TEXT("NEW POWER: AWAKEN"), TEXT("NEW POWERS: COMBO + SHOWTIME") };
		static const TCHAR* Body[] = { TEXT(""), ClassicNoSkills(G) ? TEXT("GUARD SETS A BARRIER, ITEM USES WHAT YOU CARRY. SKILLS ARE FOR THE OTHER MODES - CLASSIC IS AIM AND ROLL") : TEXT("OPEN SKILL IN YOUR MENU - 3 SKILLS, PAID WITH SP THAT GROWS EVERY TURN"),
			TEXT("MID-ROLL, TAP REACTION TO PAUSE AND REDIRECT INTO A GLOWING TARGET (1 CRYSTAL)"),
			TEXT("FILL THE AWAKEN METER AND UNLEASH YOUR ZOOGI'S ULTIMATE FROM THE MENU"),
			TEXT("CHAIN SKILLS WITH COMBO - AND THE LEADER CAN START SHOWTIME") };
		F->PublicCallout(Title[FMath::Clamp(St, 1, 4)], Body[FMath::Clamp(St, 1, 4)], FLinearColor(1.f, 0.82f, 0.25f), 3.5f, 1.f);
		UE_LOG(LogZoogi, Log, TEXT("UNLOCKS: announced stage %d"), St);
	}
}
