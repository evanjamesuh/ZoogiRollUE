// b437 (Evan Dec 4: "Ensure the golden snake is animated"): Evan's Tripo golden snake (/Game/Story/GoldenSnake/SK_GoldenSnake, rigged in
// Blender by ios\blend_snake_rig.py: bones B00 tail .. B19 head + MOUTH) bent along a body path every frame - the Dune Wyrm finisher and the
// c3_m4 raid boss use it in place of the wyrm built from shapes. On top of the path: a travelling slither wave, a head sway and the head
// aimed where the caller says (its open mouth along HeadFwd). -ZoogiNoSnakeRig = the shape wyrm.
#pragma once
#include "CoreMinimal.h"
class AActor;
class UWorld;

namespace ZoogiSnakeRig
{
	/** the snake asset loads and the rig is on */
	ZOOGIROLL_API bool Available();
	/** spawn one (hidden until the first Pose); Tag is added to the actor */
	ZOOGIROLL_API AActor* Spawn(UWorld* W, FName Tag);
	/** bend it along Path (world points, tail end first, head end last - the head sits on the last point); HeadFwd = where the open mouth
	 *  looks; Scale = mesh scale (1 = Tripo metres -> cm); Wiggle = slither strength (0..1); T = time. Out: the mouth (the glowing core). */
	ZOOGIROLL_API bool Pose(AActor* Snake, const TArray<FVector>& Path, const FVector& HeadFwd, float Scale, float Wiggle, float T, FVector* OutMouth = nullptr);
	/** the rest body length (cm at Scale 1) */
	ZOOGIROLL_API float RestLength();
}
