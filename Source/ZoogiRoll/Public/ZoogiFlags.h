// b157: the purple + gold "Z" Zoogi flags waving on every arena (see ZoogiFlags.cpp)
#pragma once
#include "CoreMinimal.h"
class AZoogiGameMode;
namespace ZoogiFlags
{
	ZOOGIROLL_API void Tick(AZoogiGameMode* G, float Dt);
	/** b433: the flags step out of an action shot (they filled the frame next to the weak point) */
	ZOOGIROLL_API void SetHidden(bool bHide);
}
