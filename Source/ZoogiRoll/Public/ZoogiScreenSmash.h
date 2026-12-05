// b423 (Evan Dec 1 21:25: "Create a big screen billboard on circuit arena for a animation of a zoogi smashing into and breaking it").
// b424 (Evan Dec 1 22:32: "Yes to all / And yes to two things to make them better"): every arena gets its own LANDMARK past the rim -
//   Meadow windmill, Frozen ice pillar + penguin statue, Volcanic lava dam, Cosmic planet ring + dish, Arabian palace dome + carpet,
//   Tomb pharaoh face, Neon big screen, Training target board, Ancient stone arch, Underrealm crystal geode.
//   A knockout off the edge on the landmark's side sends the Zoogi flying into it (cinematic): it breaks, the attacker scores a
//   +100 LANDMARK BONUS, and it STAYS BROKEN for the rest of the match (one smash per landmark per match).
// -ZoogiScreenSmashTest = one smash on the first aim (P2 as the flyer, P1 the attacker), -ZoogiScreenSmashAlways = any knockout side,
// -ZoogiNoScreenSmash = off, -ZoogiScreenAng=<deg> moves the landmark around the rim.
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
class AZoogiBall;
class UCanvas;

namespace ZoogiScreenSmash
{
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
	ZOOGIROLL_API void OnKO(AZoogiGameMode* G, AZoogiBall* Attacker, AZoogiBall* Victim, const FVector& KOAt);
	/** b433: the first hit of a shot on a rival; at 60%+ power the smash plays when the rival reaches the rim on the landmark side */
	ZOOGIROLL_API void OnPowerHit(AZoogiGameMode* G, AZoogiBall* Attacker, AZoogiBall* Victim, float ShotSpeed);
	/** b427 EDGE SAVE: call every tick while one is armed (the rim pulses green) */
	ZOOGIROLL_API void EdgeArmed(AZoogiGameMode* G);
	/** b427 EDGE SAVE: the save as an action shot (the Zoogi goes over the edge, anchors a vine on the rim and swings back in); false = not played */
	ZOOGIROLL_API bool EdgeSave(AZoogiGameMode* G, AZoogiBall* B, const FVector& Dir);
	ZOOGIROLL_API bool Active();
	/** b434: this Zoogi is mid EDGE SAVE swing (over the edge on purpose) - not a ring-out */
	ZOOGIROLL_API bool Holds(const AZoogiBall* B);
	ZOOGIROLL_API void DrawHud(UCanvas* Cv, TFunctionRef<void(const FString&, float, float, float, const FLinearColor&)> Text);
}
