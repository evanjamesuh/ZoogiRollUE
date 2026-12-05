// b435 (Evan Dec 4: Chapter 7 THE MEADOW STORM - "for this first combo ... let's make an action clip scene ... a mix of fire too, after so
// many points ... treat the dark Bolt as a boss, that way there's scorekeeping, and then you can do the combo - three different combos, each
// triggered after so much damage ... it has to be a story, it has to be cool, and it has to have comic dialogue (pop-up comments) ...
// essentially a playable video, a playable action scene"):
//  STOP 1 (c7_m1 STEAM BURST, Blue + Vex): score 100 -> COMBO 1 STEAM BURST (Vex's fire meteors + Blue's water cannon = a steam blast that
//         throws the orbs around), score 250 -> COMBO 2 GEYSER FLARE. Comic lines from Vex and Blue before and between.
//  STOP 2 (c7_m2 FREE BOLT): DARK BOLT is a boss - a purple shadow aura and a health bar (300). Every hit on him does damage (harder shots
//         do more) and he answers with a line. At 2/3 -> COMBO 1 STEAM BURST, at 1/3 -> COMBO 2 GEYSER FLARE, at 0 -> COMBO 3 TYPHOON
//         INFERNO: a fire tornado and a water tornado twist into one steam typhoon, rip the Shadow out of him and throw him over the edge.
// Each combo is a short action shot (the court holds still, its own camera, letterbox, title, comic bubbles).
// -ZoogiStormTest=<1|2> = the stop's rules in any match, -ZoogiStormComboTest = one combo per P1 turn, -ZoogiNoStormCombo = off.
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
class AZoogiBall;
class UCanvas;

namespace ZoogiStormCombo
{
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
	/** a shot's contact with a Zoogi (Dark Bolt takes damage) */
	ZOOGIROLL_API void OnContact(AZoogiGameMode* G, AZoogiBall* Shooter, AZoogiBall* Victim, float ShotSpeed);
	ZOOGIROLL_API bool Active();
	/** the combo shot's overlay (letterbox, title, comic bubbles) - drawn instead of the HUD while Active() */
	ZOOGIROLL_API void DrawHud(UCanvas* C);
	/** Dark Bolt's health bar (during play) */
	ZOOGIROLL_API void DrawBar(AZoogiGameMode* G, UCanvas* C);
	/** this Zoogi is being moved by a combo shot - not a ring-out */
	ZOOGIROLL_API bool Holds(const AZoogiBall* B);
	/** b436: a REACTION chain fired both powers - K 0 = FIRE then WATER (STEAM BURST), 1 = WATER then FIRE (GEYSER FLARE) */
	ZOOGIROLL_API void ChainCombination(AZoogiGameMode* G, int32 K);
}
