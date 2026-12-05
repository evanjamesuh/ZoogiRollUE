// b400 (Evan: "action cam close up between the two showcasing both expressions ... turn actual gameplay into comical and serious
// animated scenes within the actual gameplay, not the anime" - "build all 10"): in-match face-off moments with the marble faces.
//  1 STARE-DOWN   a targeted launch: slow-mo close-up of both marbles just before contact (attacker determined, target scared)
//  2 WHIFF        a targeted shot that misses by a hair: target smug, shooter surprised (scared if it drifts to the edge)
//  3 EDGE HANG    the target teeters on the rim: scared / crying, then laughing if it stays on, or a fall with the shooter laughing
//  4 DAVID & GOLIATH  a light marble knocks off a much heavier one: smug -> surprised -> crying
//  5 REBOUND      the shooter bounces off toward the edge instead: shooter scared, target laughing
//  6 DOUBLE KO    both fall: wide slow-mo, both crying, then dizzy
//  7 GRUDGE       the rival who knocked you out comes at you again: they look angry, you look scared (smug back if you survive)
//  8 FRIENDLY BUMP an ally hits you: both surprised, the bumper sad, you wink
//  9 POWER CLASH  both angry through the clash; winner laughing, loser dizzy
// 10 LAST ORB     one orb left: the shooter determined, the nearest rival scared; the scorer laughs (confetti), the rest sad
// Off: -ZoogiNoFaceOff. Test: -ZoogiFaceOffTest (every CPU shot counts as targeted, logs each scene).
#pragma once
#include "CoreMinimal.h"

class AZoogiGameMode;

namespace ZoogiFaceOff
{
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
	/** > 0 while a face-off wants slow motion. */
	ZOOGIROLL_API float SlowMo();
	/** The face-off owns the camera. */
	ZOOGIROLL_API bool CamActive();
}
