// b410 (Evan: launch readiness - "start the crash reporter"): an on-device crash reporter that needs no outside service.
//  - a session file (Documents/ZoogiCrash/session.txt) says RUNNING / BACKGROUND / CLOSED and carries a snapshot of what the
//    game was doing (screen phase, mode, arena, story stop, memory) refreshed every 2 s, plus the last few breadcrumbs
//  - a fatal error writes the engine's error text into it at once (FCoreDelegates::OnHandleSystemError)
//  - next launch: a session that died while RUNNING (not in the background, where iOS may close apps) becomes a report,
//    crash_<utc>.txt (the last 10 are kept); Settings shows it and COPY puts it on the clipboard for TestFlight feedback
// Apple's own crash logs (TestFlight / App Store) are symbolicated from B410 on: the dSYM is built and uploaded with each build.
// Off in editor / -game test runs unless -ZoogiCrashOn; -ZoogiCrashSim fakes a crashed previous session (tests).
#pragma once

#include "CoreMinimal.h"

namespace ZoogiCrash
{
	ZOOGIROLL_API void Init();
	ZOOGIROLL_API void OnFatal();
	/** a short line kept in the report (the last 8) */
	ZOOGIROLL_API void Crumb(const FString& S);
	/** the newest saved report (empty = none) */
	ZOOGIROLL_API bool HasReport();
	ZOOGIROLL_API FString LastReportWhen();
	ZOOGIROLL_API FString LastReportText();
	/** true once per launch when the previous session crashed */
	ZOOGIROLL_API bool TakeNewReportNotice();
	ZOOGIROLL_API int32 ReportCount();
}
