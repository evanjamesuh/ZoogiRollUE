// b288 (Evan: "unlock powers over the first few matches" + "earn power during a match"): new players meet the game one layer at a time.
//  match 1: aim and roll only (no SKILL / ITEM / GUARD menu choices, no REACTION, AWAKEN, COMBO, SHOWTIME)
//  match 2: SKILLS - 3 skills from the hand (and GUARD / ITEM)
//  match 3: + REACTION (the mid-roll redirect)
//  match 4: + AWAKEN
//  match 5+: + COMBO and SHOWTIME - everything
// Only the human players are held back; CPUs play the full game. Saved in GameUserSettings [ZoogiRoll.Unlock] Matches.
// A player who had already finished the tutorial before b288 keeps everything. -ZoogiUnlockStage=0..4 (test), -ZoogiAllUnlocked
#pragma once
#include "CoreMinimal.h"

class AZoogiGameMode;

namespace ZoogiUnlocks
{
	/** 0..4 (see above) */
	ZOOGIROLL_API int32 Stage();
	ZOOGIROLL_API bool Skills();       // SKILL / GUARD / ITEM
	ZOOGIROLL_API int32 SkillLimit();  // skills shown from the hand
	ZOOGIROLL_API bool Reaction();
	ZOOGIROLL_API bool Awaken();
	ZOOGIROLL_API bool Combo();
	ZOOGIROLL_API bool Showtime();
	/** b289 (Evan: "for the classic game mode skills aren't allowed"): true in a plain Classic / pass-and-play match - no SKILL menu, no COMBO skills, CPUs play no skill cards.
	 *  GUARD, ITEM, REACTION and AWAKEN stay. Party modes, Raid, Royale, Training, Trick Shot and Story keep skills. -ZoogiClassicSkills = old behaviour */
	ZOOGIROLL_API bool ClassicNoSkills(const AZoogiGameMode* G);
	/** FinishGame: a finished match with a human player counts (not training). */
	ZOOGIROLL_API void OnMatchEnd(AZoogiGameMode* G);
	/** Every frame on a human's aiming turn: the "NEW POWER" callout once per new stage (and the match-1 hint). */
	ZOOGIROLL_API void Announce(AZoogiGameMode* G);
}
