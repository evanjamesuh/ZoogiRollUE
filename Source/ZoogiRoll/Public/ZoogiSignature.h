// b327 (Evan: "each character has only one unique skill and that's their super power, this removes the need for the skill menu"):
// SIGNATURE POWER. The P5 SKILL plate is now POWER: one tap uses the Zoogi's own superpower (Def.PowerKind / Def.Ability) for
// Cost() SP, once a turn. Armed kinds (Ricochet, Lock-On, Static Shock, Bandage Bind) ride on the next shot; the others fire at once.
// The skill list, skill cards in the CPU's plan and the loadout SKILL 1 / SKILL 2 rows are gone. GUARD and ITEM stay.
// -ZoogiOldSkills = the old skill menu.
// b330 (Evan): every power is instant, built from the skills with good effects, with automated moves. Default per baller (Def.Id):
// Blue CHAIN REBOUND (auto-aim at the nearest rival + launch, rebounds x2), Zephyr/wraps HOMING STRIKE (launch + 2 auto dives),
// Lumi/luma CHAIN LIGHTNING, Terra/moss EARTH CHAINS, Dark SHADOW CLONES (Wolf Pack), Bolt BOLT BALLS, Frosti/pinpoint ICE SHARDS,
// Vex FIRE METEORS, Hotstreak STATIC SHOCK, Ember/sera GATTLING BURST. A skill equipped in the loadout POWER slot replaces it.
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
class AZoogiBall;
namespace ZoogiSignature
{
	ZOOGIROLL_API bool On();
	ZOOGIROLL_API int32 Cost();
	ZOOGIROLL_API FString Name(const AZoogiBall* B);               // e.g. "RICOCHET"
	ZOOGIROLL_API bool Ready(const AZoogiGameMode* G, const AZoogiBall* B, FString* Why = nullptr);
	ZOOGIROLL_API bool Use(AZoogiGameMode* G, AZoogiBall* B, const TCHAR* Who);
	ZOOGIROLL_API void CpuTurnStart(AZoogiGameMode* G, AZoogiBall* B); // armed kinds: maybe arm before the launch
	ZOOGIROLL_API void Tick(AZoogiGameMode* G);                         // CPU: instant kinds fire mid-roll near a rival; Homing Strike dives
	ZOOGIROLL_API void ApplyDef(AZoogiBall* B);
	ZOOGIROLL_API FString PowerNameFor(FName DefId);
	ZOOGIROLL_API bool PowerSkillOk(FName Id);
	/** b436: the story powers not cast yet this turn (in order) */
	ZOOGIROLL_API void StoryRemaining(const AZoogiGameMode* G, const AZoogiBall* B, TArray<FName>& Out);
	/** b436: cast this story power now (the combination list picked it; SP already paid) */
	ZOOGIROLL_API bool CastStory(AZoogiGameMode* G, AZoogiBall* B, FName Id);                          // b342: a skill that can be equipped as the power (no guards, items, events)                    // b341: a Zoogi's own power name ("" if none)                        // b330: the baller's power name (+ Dark's Wolf Pack) at spawn
}
