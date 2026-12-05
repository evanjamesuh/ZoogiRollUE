// Nov 22 b349 (Evan: "Use Buzzy to narration comments when players either react too slow, they missed ... the first reaction or when
// they miss any type of skill ... to help people progress and learn how to play ... the announcer voice"): coaching VO.
// Lines: SourceArt/Audio/VO_Coach (Buzzy TTS) -> /Game/Audio/VO/S_VO_Coach_*. On by default; -ZoogiNoCoach = off.
#pragma once

#include "CoreMinimal.h"

class AZoogiGameMode;
class AZoogiBall;

namespace ZoogiCoach
{
	/** every frame (ZoogiActionFun): REACTION windows, skill / power results */
	ZOOGIROLL_API void Tick(AZoogiGameMode* G);
	/** ZoogiRedirect::Begin: the human pressed REACT */
	ZOOGIROLL_API void OnReactBegin(AZoogiGameMode* G);
	/** ZoogiSignature::Use: the human's power fired. Line = its coach line; bRoll = it plays out over the roll; bViaSkill = it opens a skill pick (judged when that skill casts) */
	ZOOGIROLL_API void OnPower(AZoogiGameMode* G, AZoogiBall* B, const TCHAR* Line, bool bRoll, bool bViaSkill);
}
