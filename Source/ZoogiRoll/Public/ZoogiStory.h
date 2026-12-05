#pragma once
// Oct 30 (Evan: "You have complete autonomy for story mode, but it must be more than a ring battle: you need to create
// environments. Tap to travel is enough. Fixed party for missions. Story battles have cards on by default.")
// STORY MODE: 4 episodes, 12 stops, 12 battles, fully voiced in sound effects (no VO yet), P5-style screens over the live 3D arenas.
// Data: Content/Data/Story/{Chapters,Spots,Missions,Dialogue}.csv. Code: ZoogiStoryMode.inl (included by ZoogiP5Style.cpp so it
// shares the P5 paint helpers). Progress: Saved/SaveGames/ZoogiStory.txt (the cleared stop ids).
//  -ZoogiStoryTest  scripted capture run (fresh save; an all-CPU battle that the test ends ~14 s in)
//  -ZoogiStoryLose  the test battle is lost (MISSION FAILED screen)      -ZoogiStoryAll  every episode unlocked
#include "CoreMinimal.h"

class UWorld;
class AZoogiGameMode;
enum class EZoogiCPUTier : uint8;

namespace ZoogiStory
{
	/** the MODE SELECT "STORY" card */
	ZOOGIROLL_API void Open(UWorld* World);
	/** b356 test: show the season cards (0) or Season 1's chapters (1) */
	ZOOGIROLL_API void TestSeason(int32 Season);
	/** b412 home EVENT card: stops cleared in a chapter (Chapters.csv id) and whether it is open */
	ZOOGIROLL_API void ChapterProgress(const FString& ChapterId, int32& OutDone, int32& OutTotal, bool& bOutOpen);
	/** b412: the next Open() goes straight into that chapter's stop map */
	ZOOGIROLL_API void SetOpenChapter(const FString& ChapterId);
	ZOOGIROLL_API bool IsOpen();
	/** b432: a story screen with voices (film / dialogue / VS / battle) - no menu theme; the season, chapter and map menus keep the home theme */
	ZOOGIROLL_API bool QuietScreen();
	/** a story battle is on (the arena HUD skips its own results screen: the story shows MISSION CLEAR / FAILED) */
	ZOOGIROLL_API bool InMission();
	/** b289: the skill the current story stop teaches (Missions.csv skill), NAME_None outside a story battle. It is put in your hand every turn. */
	ZOOGIROLL_API FName MissionSkill();
	/** b422: the current story stop's mission id (Missions.csv), empty outside a story battle */
	ZOOGIROLL_API FString MissionId();
	/** b292: the unlock stage of the current story stop (Missions.csv stage), -1 outside a story battle or when unset */
	ZOOGIROLL_API int32 MissionStage();
	/** b377 (Evan: "no REACTION ... no earth bending yet for League Court"): a Chapter 1 battle is on */
	ZOOGIROLL_API bool InChapter1();
	/** b400 (Evan): a Chapter 9 battle is on - SUPERPOWER opens your 5-skill list, every taught skill is open */
	ZOOGIROLL_API bool InChapter9();
	/** b404 (Evan: "only show tap anywhere in episode 1"): the very first story stop (c1_m1 FIRST MATCH) is on */
	ZOOGIROLL_API bool InFirstStop();
	/** b403 (Evan): every Chapter 9 stop is cleared (the SUPERPOWER skill list unlocks outside the story). -ZoogiCh9Cleared = test */
	ZOOGIROLL_API bool Chapter9Cleared();
	/** b403: the mode card the match was started from allows the skill list (Raid, Party modes, Multiplayer, Training - not Classic) */
	ZOOGIROLL_API void SetSkillListMode(bool bOn, bool bFree = false); // b406: bFree = no Chapter 9 requirement (Multiplayer, Party modes)
	/** b403: SUPERPOWER opens the list of your selected skills in this match (Chapter 9 itself, or after clearing it in the modes above) */
	ZOOGIROLL_API bool SkillListOn();
	/** b378: every power the current story stop allows (Missions.csv skill = a+b+c) */
	ZOOGIROLL_API void MissionSkills(TArray<FName>& Out);
	/** b378: the current stop is a titan stop (raid / boss hunt) */
	ZOOGIROLL_API bool BossStop();
	/** b378: SHOWTIME is open at this stop (Chapter 9) */
	ZOOGIROLL_API bool ShowtimeOpen();
	/** b377: REACTION is taught right after Dawn Training - hidden only there */
	ZOOGIROLL_API bool BeforeReaction();
	/** b292: true when the story has taught this skill by the current stop (always true outside the new anime chapters) */
	ZOOGIROLL_API bool SkillUnlocked(FName Id);
	/** b293: the skills the SKILL menu lists on this stop (only the stop's own skill, or every taught skill on stops without one) */
	ZOOGIROLL_API bool SkillOffered(FName Id);
	/** b293: the stop's training goal line (empty outside the anime chapters) */
	ZOOGIROLL_API FString MissionGoal();
	/** b360 (Evan): the DUEL slot - 0 locked (Chapter 1 stop 4 not cleared), 1 set to empty, 2 CRESCENT SLASH ready (always 2 on that stop) */
	ZOOGIROLL_API int32 DuelCrescentState(const UObject* Ctx);
	/** b360: Chapter 1 stop 4 (c1_m4) - every hit on a rival starts a duel there */
	ZOOGIROLL_API bool DuelStop();
	/** a story screen covers the game: the canvas HUD and the menu stay off */
	ZOOGIROLL_API bool BlocksHud(const AZoogiGameMode* G);
	/** the mission's CPU tier (ZoogiCPU::ActiveTier) */
	ZOOGIROLL_API bool TierOverride(EZoogiCPUTier& Out);
	/** -ZoogiStoryTest: true once, when the scripted battle should end */
	ZOOGIROLL_API bool TestWantsFinish();
	/** -ZoogiStoryTest: opens the story a moment after the menu appears (AZoogiHUD, menu phase) */
	ZOOGIROLL_API void AutoOpenForTest(UWorld* World);
}
