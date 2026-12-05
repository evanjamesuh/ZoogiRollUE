// b300 (Evan Nov 15): turn-based BRAWL stops for the story - classic turns, NO orbs (points only for knocking Zoogis off),
// top-down camera, no REACTION. GUARD (the REACTION spot) any time, even on a rival's turn: a heavy shield that rams bounce off.
// IMPULSE (the SUPERPOWER spot) once per turn: blasts the rivals near you away. The CPU uses both. ZoogiBrawl::On() = this stop.
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
namespace ZoogiBrawlC
{
	ZOOGIROLL_API bool On(const AZoogiGameMode* G);          // a classic (turn) match with BRAWL rules
	ZOOGIROLL_API int32 Human(const AZoogiGameMode* G);
	ZOOGIROLL_API bool InPlay(const AZoogiGameMode* G);
	ZOOGIROLL_API bool GuardReady(const AZoogiGameMode* G, int32 Idx);
	ZOOGIROLL_API bool Guarding(int32 Idx);
	ZOOGIROLL_API bool Guard(AZoogiGameMode* G, int32 Idx, const TCHAR* Who);
	ZOOGIROLL_API bool ImpulseReady(const AZoogiGameMode* G, int32 Idx);
	ZOOGIROLL_API bool Impulse(AZoogiGameMode* G, int32 Idx, const TCHAR* Who);
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float Dt);
	ZOOGIROLL_API float GuardCDFrac(int32 Idx);               // 0 = ready
}
