// b433 (Evan Dec 3 21:09: "Like we did for the landmark create three different action attack bank fly and smash clips when player
// hit the weak point. Show me each preview"): a Zoogi slamming a raid boss's WEAK POINT plays one of three action shots, in turn:
//   0 ATTACK      - wind-up, then a straight rocket charge behind the Zoogi into the weak point
//   1 BANK        - it banks off the rim in a wide shot and ricochets into the weak point
//   2 FLY & SMASH - it launches high into the sky, hangs at the top, then dives down onto the weak point
// Everything on the court holds still while it plays (real-time clock, ~2.6-3.3 s); the Zoogi lands back where it hit and bounces off.
// -ZoogiWeakCine=<0|1|2> = always that one, -ZoogiNoWeakCine = off, -ZoogiWeakCineTest = P1 is lined up on the weak point and fires.
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
class AZoogiBall;

namespace ZoogiWeakCine
{
	/** a Zoogi just hit the weak point at Hp; false = not played (one already playing, another cinematic, once per turn) */
	ZOOGIROLL_API bool Play(AZoogiGameMode* G, AZoogiBall* B, const FVector& Hp);
	ZOOGIROLL_API bool Active();
	/** the test line-up (call every tick from the raid) */
	ZOOGIROLL_API void TestTick(AZoogiGameMode* G, const FVector& Hp);
}
