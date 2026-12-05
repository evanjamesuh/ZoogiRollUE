// b391 (Evan: "What cool things can you make the penguins do to affect the game?" -> "Do all of that"): Frozen Ring penguins that play.
//  - belly-slide bowling: every 3rd launch a penguin torpedoes across the court on a warned line, bumping marbles and orbs
//  - penguin pins: 6 penguins in a triangle each round; knock all 6 in one turn = STRIKE +200, 4-5 = +80
//  - waddle wall: a row of penguins marches round the edge; a marble that hits that stretch of edge bounces back in
//  - fish toss: a fish lands on the court each round; the first marble over it gets +1 SP
//  - edge rescue / revenge: a marble that stops at the edge may get shoved back in - or, if its player bonked penguins this round, off
//  - penguin fans: a big shot (2+ things knocked out in one roll) makes the penguins round the edge cheer: +15% SHOWTIME meter
// Every Frozen Ring match except the skill drills, Royale and Brawl. -ZoogiNoPenguinPlay = off.
#pragma once

#include "CoreMinimal.h"

class AZoogiGameMode;

namespace ZoogiPenguins
{
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float RealDt);
}
