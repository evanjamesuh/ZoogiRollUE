// Nov 26 b373 (Evan: "these episodes should follow exactly what the anime is portraying ... Wood Shield: the exact same big boulder
// rolling ... the primary objective is to use shield at the right time ... at most five orbs spread out"): story SKILL DRILLS -
// a mission that trains one skill only, with its own win rule (mode drill_<kind> in Story/Missions.csv).
#pragma once
#include "CoreMinimal.h"

class AZoogiGameMode;
class AZoogiBall;

namespace ZoogiDrill
{
	/** "shield" (League Court: the boulder) or NAME_None = off. Called before every story mission starts. */
	ZOOGIROLL_API void Arm(FName Kind);
	ZOOGIROLL_API bool On();
	ZOOGIROLL_API FName Kind();
	/** orbs the drill wants on the ring (0 = the normal set) */
	ZOOGIROLL_API int32 OrbCount();
	/** the drill steers a CPU shot (the boulder always rolls at you); true = Dir / Frac were set */
	ZOOGIROLL_API bool OverrideCPU(AZoogiGameMode* G, AZoogiBall* Me, FVector2D& Dir, float& Frac);
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float Dt);
	/** 1 = cleared, -1 = failed, 0 = still on */
	ZOOGIROLL_API int32 Result();
	/** the shield drill's boulder: no superpower, no transform, it just rolls */
	ZOOGIROLL_API bool IsBoulder(const AActor* A);
	/** the slash drill's wooden training posts (P2-P4): they never take a turn, only a CRESCENT SLASH cuts them */
	ZOOGIROLL_API bool IsPost(const AActor* A);
	/** b375: a drill prop (post / boulder) never talks; a line FOR the player about it ("" = not a prop) */
	ZOOGIROLL_API bool IsProp(const AActor* A);
	/** b379: the HUD draws no player card for drill props (the boulder, the training posts) - known before the HUD is built */
	ZOOGIROLL_API bool HidesBadge(int32 Player);
	/** b379: the boulder action camera is on (special-camera owner) */
	ZOOGIROLL_API bool CamActive();
	/** b385: a PRISM GRENADE went off (frost mites scatter) */
	ZOOGIROLL_API void OnGrenade(AZoogiGameMode* G, const FVector& At, float R);
	/** b377 drill_react: a REACTION redirect just fired for player P */
	ZOOGIROLL_API void OnRedirect(AZoogiGameMode* G, int32 P);
	ZOOGIROLL_API FString PropLine(const AActor* About);
	/** a duel strike landed on D; bCrescent = the PERFECT + ATTACK critical. Returns the damage to apply (posts take none) */
	ZOOGIROLL_API float OnDuelStrike(AZoogiGameMode* G, AZoogiBall* A, AZoogiBall* D, bool bCrescent, float Dmg);
}
