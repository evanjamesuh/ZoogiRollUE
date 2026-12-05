// b390 (Evan: "each map ... similar things happen" -> "All. Some creatures can still be hit with a normal reaction, some require items or
// skills. The other items don't unlock until season 2" -> "ship all in one build"): a creature layer on top of a story match, one kind per
// map, armed from Missions.csv column "critter". The Frost Mites (Ch 2, Prism Grenade) live in ZoogiDrill (drill_mites).
//   scarabs - Sunscorch Dunes (c3_m2): Sand Scarabs bury orbs under sand mounds (your marble rolls over them). WATER CANNON washes a mound away.
//   imps    - Ember Caldera (c4_m3): Cinder Imps carry orbs off to the lava. Any roll / REACTION into one knocks it flying (it drops the orb);
//             a DECOY makes every imp drop its orb and chase the fake.
//   wisps   - Sunken Archive (c5_m2): Rune Wisps teleport orbs to new spots at the start of your turn. Roll into a wisp to pop it for a while;
//             RUNE SEAL freezes them all for two rounds.
//   bots    - Neon Circuit (c6_m2): Glitch Bots pass an orb back and forth on a laser. Hit the orb or a bot to break the pass; ORB RELAY
//             intercepts the nearest pass and flings the orb away.
//   sprites - Meadow Storm (c7_m1): a fire sprite + a water sprite shield an orb (it's locked). Only FIRE METEORS + WATER CANNON in the same
//             turn (the combo) bursts the shields in steam.
//   leeches - Underrealm (c8_m3): Shadow Leeches cling to orbs (locked) and drain your SP while 3+ hold on. ENERGY SHOCKWAVE blasts them off.
//   motes   - Void Ring (c9_m2): Void Motes lift orbs out of reach into the air. SHOWTIME pulls every orb back down.
#pragma once

#include "CoreMinimal.h"

class AZoogiGameMode;
class AZoogiBall;

namespace ZoogiMapCritters
{
	ZOOGIROLL_API void Arm(FName Kind);
	ZOOGIROLL_API bool On();
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
	ZOOGIROLL_API bool CamActive();
	/** a DECOY went down at P (it lasts until TurnCounter > Until) */
	ZOOGIROLL_API void OnDecoy(AZoogiGameMode* G, const FVector& P, int32 Until);
	/** a skill was cast (At = its target / centre) */
	ZOOGIROLL_API void OnSkill(AZoogiGameMode* G, AZoogiBall* Caster, FName Id, const FVector& At);
	/** SHOWTIME started */
	ZOOGIROLL_API void OnShowtime(AZoogiGameMode* G);
}
