// b362 (Evan: "Like meadows has birds list for each map what we can create for them" -> "Add all"): ambient creatures on every arena,
// built from the engine's basic shapes like ZoogiBirds. Ground walkers scatter when a Zoogi rolls near and come back later, fliers
// circle the arena and climb away from danger, drifting particles fill the air, passers cross the sky, koi jump, a dummy crowd cheers.
//  Meadow: butterflies, rabbits, fireflies (+ the songbirds)       Frozen: penguins, snowflakes (+ snow owls)
//  Volcanic: fire bats, embers, salamanders                         Cosmic: space jellyfish, comet fish, shooting stars
//  Arabian: flying carpets, a camel caravan (+ pigeons)             Tomb: scarabs, bats, sand wisps
//  Neon: koi drones, delivery drones (+ holo birds)                 Training: a cheering dummy crowd (+ sparrows)
//  Ancient: cranes, cherry petals, jumping koi
// -ZoogiNoCritters = off. Proof shots: critters_a / critters_b at the start of a match.
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;

namespace ZoogiCritters
{
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
	ZOOGIROLL_API void Clear();
}
