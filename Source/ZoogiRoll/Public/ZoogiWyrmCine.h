// b421 (Evan Dec 1 18:36: "For dune wyrm battle give me preview options of animated camera clips of action scenario of player using
// water cannon to shoot at the boss ... activating water cannon skill appears like the duel action list but just the water cannon option
// ... an epic third person view after dealing enough damage"): the WATER CANNON finisher of the Dune Wyrm raid.
//  - a duel-style action list with one plate (WATER CANNON) slides in, the player taps it
//  - the golden Dune Wyrm (built from shapes: a segmented gold body, dark bands, a glowing core in its mouth) bursts out of the sand
//  - Frosti charges and fires the water cannon into the core, the wyrm recoils, CRITICAL banner
// Camera options (previews): 1 OVER THE SHOULDER, 2 HERO ORBIT, 3 BEAM RIDE, 4 WYRM'S-EYE.
// Live (b421, Evan "All four"): every 25% of the wyrm's health lost unlocks one finisher; the four cameras take turns. -ZoogiNoWyrmCine = off.
// b422 (Evan "Let do this for every boss for that skill" - each raid's own skill): Frost Dragon ICE WALL (ride the ramp into its heart),
// Magma Colossus FIRE METEORS, Leviathan AWAKEN (golden beam), Heart Titan ENERGY SHOCKWAVE, Void Titan SHOWTIME (the allies' beams +
// a rainbow beam). Those bosses are the raid's own models (aimed at their head); only the Dune Wyrm is built. -ZoogiBossCineMission=<id> forces a config.
// -ZoogiWyrmCineTest=N plays option N on the first aim; -ZoogiWyrmCineTour plays 1..4 one after another (each filmed wyrm_<n>).
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
class UCanvas;
class AZoogiBall;

namespace ZoogiWyrmCine
{
	ZOOGIROLL_API bool Play(AZoogiGameMode* G, int32 CamOption);
	/** bLive: the real finisher - the plate waits for the player's tap and the hit deals raid damage */
	ZOOGIROLL_API bool PlayAs(AZoogiGameMode* G, int32 CamOption, bool bLive, AZoogiBall* Shooter);
	/** a tap while the WATER CANNON plate is up (the player controller sends every press here while the finisher plays) */
	ZOOGIROLL_API void Tap();
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
	/** b423: the Dune Wyrm raid's boss is the golden wyrm (the mech hidden) */
	ZOOGIROLL_API bool BossWanted(const AZoogiGameMode* G);
	ZOOGIROLL_API void BossTick(AZoogiGameMode* G, float Dt);
	/** the wyrm's core this frame (the boss head point), false when it is not up */
	ZOOGIROLL_API bool BossHead(FVector& Out);
	ZOOGIROLL_API bool Active();
	ZOOGIROLL_API void DrawHud(UCanvas* Cv, TFunctionRef<void(const FString&, float, float, float, const FLinearColor&)> Text);
}
