#pragma once
// b324/b325: frame-rate logging (-ZoogiPerfLog), the DEV panel SHOW FPS overlay and the match-start FX preload (ZoogiPerfLog.cpp)
#include "CoreMinimal.h"
namespace ZoogiPerfLog
{
	ZOOGIROLL_API bool OverlayOn();
	ZOOGIROLL_API void ToggleOverlay();
	ZOOGIROLL_API FString OverlayText();
}
