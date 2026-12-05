// b440 (Evan Dec 5 11:06: "Make sure the body is connected and not chopped in to piece because wyrm is expected to curve the edge of the
// arena slithering around the circle its body used as a barrier prevent orbs, only the gap between head and tail is how you can score knockouts"):
// Grok's Dune Wyrm v6 (one watertight skeletal mesh, /Game/Story/DuneWyrm/dune_wyrm_v6/SkeletalMeshes/SK_DuneWyrm, bones B00 tail .. B19 neck,
// HEAD, JAW, CORE) bent every frame around the outside of the court rim. The body is a solid wall (a chain of moving blocking spheres along
// it) - orbs and Zoogis bounce off it; the only way off the court is the gap between the tail and the rearing head. The ring follows the
// boss's angle (its attacks / weak point) and slowly slithers round. -ZoogiNoWyrmRing = the old shape wyrm. Tunables: -ZoogiWyrmArc=280
// (degrees of rim the body covers), -ZoogiWyrmBodyR=240 (wall half-thickness, cm), -ZoogiWyrmSlither=3 (deg/s), -ZoogiWyrmShowCols.
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;

namespace ZoogiWyrmRing
{
	/** the v6 mesh loads and the ring is on */
	ZOOGIROLL_API bool Available();
	/** pose + walls for this frame. HeadAng = where the head rears over the rim (deg), Dip = the boss's dip (0 up .. 1 down).
	 *  Out: the glowing core in the throat (the weak point). False = nothing posed. */
	ZOOGIROLL_API bool Tick(AZoogiGameMode* G, float Dt, float HeadAng, float Dip, FVector& OutCore);
	/** hide / show the wyrm and its walls (the finisher cinematic brings its own) */
	ZOOGIROLL_API void Show(bool bShow);
	/** the rim gap between the tail and the head (deg, world yaw) - for the HUD / CPU aiming */
	ZOOGIROLL_API bool Gap(float& OutFromDeg, float& OutToDeg);
}
