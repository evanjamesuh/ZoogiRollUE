// b436 (Evan Dec 4: "reaction is a skill so in a sequence, a player hits reaction, game pauses, superpower becomes available, player clicks
// superpower, and then the combination list opens up if they have more than one skill ... once we fire, we don't actually see it in the orbs
// ... even though the play is frozen the orbs still need ... to be scattered naturally ... everybody's paused ... a bar meter that appears to
// shrink, that's your time before you automatically lose momentum ... you can continue reaction or choose a superpower ... activate the
// second superpower ... that's a combination ... and add it in the storyline"):
//  - BLAST SHOW: a superpower fired inside a REACTION pause lets the world run at full speed for its blast (2.4-3.4 s) while every Zoogi is
//    held where it is (velocity kept for later) - the orbs it hits scatter for real, the REACTION targets follow them. Then the pause resumes.
//  - COMBINATION LIST: SUPERPOWER in the pause with 2+ story powers left opens a chooser (tap the order). FIRE then WATER = STEAM BURST,
//    WATER then FIRE = GEYSER FLARE (the Chapter 7 storm combos play; on Dark Bolt it is bonus damage).
//  - MOMENTUM: the REACTION pause clock is a shrinking bar (ZoogiRedirect), refilled after each blast; empty = the roll loses its momentum.
// -ZoogiNoChainShow = old frozen casts, -ZoogiChainTest = scripted proof (REACTION -> power 1 -> power 2 per human turn).
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
class AZoogiBall;
class APlayerController;
class UCanvas;

namespace ZoogiReactChain
{
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
	/** the blast is playing out (world at full speed, Zoogis held) */
	ZOOGIROLL_API bool ShowOn();
	ZOOGIROLL_API bool ChooserOpen();
	/** something in the chain owns the pause (show, chooser) - the REACTION clock waits */
	ZOOGIROLL_API bool Holds();
	/** SUPERPOWER with 2+ powers left in a REACTION pause: the combination list */
	ZOOGIROLL_API bool OpenChooser(AZoogiGameMode* G, AZoogiBall* B, const TArray<FName>& Skills);
	/** true = the press was the chooser's (or the show's) */
	ZOOGIROLL_API bool Input(AZoogiGameMode* G, APlayerController* PC, const FVector2D& Ptr, bool bPress, bool bRelease);
	ZOOGIROLL_API void Draw(AZoogiGameMode* G, UCanvas* C, APlayerController* PC);
}
