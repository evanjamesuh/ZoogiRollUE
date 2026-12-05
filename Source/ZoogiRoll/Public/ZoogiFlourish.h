// b408 (Evan, Nov 29: "For season 2 gameplay stops ... Momentum Flourish System ... movement itself becomes a weapon, with speed,
// collision, direction changes, and accumulated momentum determining the intensity of the combat flourish"):
// the SEASON 2 stops (Missions.csv mode "flourish"). Real time on the BRAWL top view: the marble rolls through a swarm of shadow
// minions. Rolling fast fills MOMENTUM (energy gathers around the marble), every fast collision flashes the minion white, pops a damage
// number (orange = critical) and drops gems; a full meter fires the MOMENTUM BURST (a radial shockwave across the court). Gems level
// you up: pick 1 of 3 skill cards (extra dash, bigger burst, chain spark, orbit shards, gem magnet, overdrive, aftershock, keeper).
// DASH = tap the right half of the screen (Space on PC). Clear = knock out the stop's goal count. Lives / HP = the royale engine's.
// Test: -ZoogiFlourishAuto (a bot rolls + dashes + picks cards), -ZoogiFlourishGoal=N, -ZoogiFlourishMax=N (minions alive at once).
#pragma once

#include "CoreMinimal.h"

class AZoogiGameMode;

namespace ZoogiFlourish
{
	/** Goal > 0 arms the next royale match as a flourish stop (knock out Goal minions); 0 = off */
	ZOOGIROLL_API void Arm(int32 Goal);
	ZOOGIROLL_API bool On();
	ZOOGIROLL_API void Clear();
	ZOOGIROLL_API void OnStart(AZoogiGameMode* G);
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float Dt);
	/** the ally's (and with -ZoogiFlourishAuto the human's) stick; true = Move was set */
	ZOOGIROLL_API bool Drive(AZoogiGameMode* G, int32 Idx, FVector2D& Move);
	ZOOGIROLL_API float SpeedMul(const AZoogiGameMode* G, int32 Idx);
	ZOOGIROLL_API float AccelMul(const AZoogiGameMode* G, int32 Idx);
	/** a press at Pt (viewport px): true = taken (a skill card, or the DASH on the right half) */
	ZOOGIROLL_API bool Tap(AZoogiGameMode* G, const FVector2D& Pt, const FVector2D& View);
	ZOOGIROLL_API void DashTap(AZoogiGameMode* G);

	struct FNum { FVector World = FVector::ZeroVector; int32 Amount = 0; bool bCrit = false; float Born = 0.f; FVector2D Jit = FVector2D::ZeroVector; };
	struct FHudData
	{
		float Momentum = 0.f, Xp01 = 0.f, DashRegen01 = 0.f, CardAge = 0.f, BurstAge = 99.f;
		int32 Kills = 0, Goal = 0, Level = 1, Dash = 0, DashMax = 1;
		bool bCards = false;
		FString CardName[3], CardDesc[3], CardTier[3];
	};
	/** b429: the combat flourish camera - height multiplier (closer in normal play, pulled back + up for the attack), extra downward pitch (degrees), shake offset */
	ZOOGIROLL_API float CamZoom();
	ZOOGIROLL_API float CamPitchAdd();
	ZOOGIROLL_API FVector CamShake();
	ZOOGIROLL_API const FHudData& Hud();
	ZOOGIROLL_API const TArray<FNum>& Nums();
	ZOOGIROLL_API FBox2D CardRect(int32 i, const FVector2D& View);
}
