// b410: see ZoogiCrash.h
#include "ZoogiCrash.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiTypes.h"
#include "ZoogiStory.h"
#include "ZoogiFlourish.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Containers/Ticker.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "CoreGlobals.h"

namespace ZoogiCrash
{
	namespace
	{
		bool GOn = false, GNewNotice = false;
		FString GState = TEXT("RUNNING"), GSnap, GStarted, GFatal;
		TArray<FString> GCrumbs;
		FTSTicker::FDelegateHandle GTick;
		double GLaunch = 0.0;
		FString Dir() { return FString(FPlatformProcess::UserDir()) / TEXT("ZoogiCrash"); }
		FString SessionPath() { return Dir() / TEXT("session.txt"); }
		FString BuildLine() { return FString::Printf(TEXT("Zoogi Roll Arena, code built %s %s"), ANSI_TO_TCHAR(__DATE__), ANSI_TO_TCHAR(__TIME__)); }
		void WriteSession()
		{
			if (!GOn) return;
			FString S = FString::Printf(TEXT("STATE %s\nSTARTED %s (UTC)\nUPDATED %s (UTC), %.0f s after launch\n%s\nDEVICE %s, %s\n"),
				*GState, *GStarted, *FDateTime::UtcNow().ToString(TEXT("%Y-%m-%d %H:%M:%S")), FPlatformTime::Seconds() - GLaunch, *BuildLine(),
				*FPlatformMisc::GetDeviceMakeAndModel(), *FPlatformMisc::GetOSVersion());
			S += TEXT("--- what the game was doing ---\n") + GSnap;
			if (GCrumbs.Num()) S += TEXT("--- last events ---\n") + FString::Join(GCrumbs, TEXT("\n")) + TEXT("\n");
			if (!GFatal.IsEmpty()) S += TEXT("--- fatal error ---\n") + GFatal + TEXT("\n");
			FFileHelper::SaveStringToFile(S, *SessionPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		void Snapshot()
		{
			FString S;
			const FPlatformMemoryStats M = FPlatformMemory::GetStats();
			S += FString::Printf(TEXT("memory used %llu MB, available %llu MB\n"), (unsigned long long)(M.UsedPhysical >> 20), (unsigned long long)(M.AvailablePhysical >> 20));
			UWorld* W = nullptr;
			if (GEngine) for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.World() && (C.WorldType == EWorldType::Game || C.WorldType == EWorldType::PIE)) { W = C.World(); break; }
			if (const AZoogiGameMode* G = W ? W->GetAuthGameMode<AZoogiGameMode>() : nullptr)
			{
				static const TCHAR* Ph[] = { TEXT("menu"), TEXT("aiming"), TEXT("rolling"), TEXT("resolving"), TEXT("game over"), TEXT("forming"), TEXT("drop intro") };
				const int32 Pi = (int32)G->Phase;
				S += FString::Printf(TEXT("phase %s, arena %s, round %d, turn %d, %d Zoogis\n"), Pi >= 0 && Pi < 7 ? Ph[Pi] : TEXT("?"), *ZoogiUtil::ArenaName(G->MenuArena), G->RoundNumber, G->TurnCounter, G->Balls.Num());
				S += FString::Printf(TEXT("mode %s%s%s\n"), G->bRoyaleMode ? TEXT("royale / real time") : G->bComboMode ? TEXT("2v2 combo") : TEXT("classic turns"),
					ZoogiStory::MissionStage() >= 0 ? TEXT(", story stop") : TEXT(""), ZoogiFlourish::On() ? TEXT(", momentum flourish") : TEXT(""));
			}
			else S += TEXT("no match running (menus / loading)\n");
			GSnap = S;
		}
		void SetState(const TCHAR* St) { GState = St; Snapshot(); WriteSession(); }
		TArray<FString> Reports()
		{
			TArray<FString> F; IFileManager::Get().FindFiles(F, *(Dir() / TEXT("crash_*.txt")), true, false);
			F.Sort([](const FString& A, const FString& B) { return A > B; }); // newest first (the name is the UTC time)
			return F;
		}
	}

	void Crumb(const FString& S)
	{
		if (!GOn) return;
		GCrumbs.Add(FString::Printf(TEXT("%.0f s  %s"), FPlatformTime::Seconds() - GLaunch, *S));
		if (GCrumbs.Num() > 8) GCrumbs.RemoveAt(0);
		WriteSession();
	}

	void Init()
	{
		const bool bSim = FParse::Param(FCommandLine::Get(), TEXT("ZoogiCrashSim"));
		GOn = !GIsEditor || bSim || FParse::Param(FCommandLine::Get(), TEXT("ZoogiCrashOn"));
#if WITH_EDITOR
		if (!bSim && !FParse::Param(FCommandLine::Get(), TEXT("ZoogiCrashOn"))) GOn = false; // editor -game test runs are killed by the test runner - not crashes
#endif
		if (!GOn) return;
		GLaunch = FPlatformTime::Seconds();
		IFileManager::Get().MakeDirectory(*Dir(), true);
		if (bSim) FFileHelper::SaveStringToFile(TEXT("STATE RUNNING\nSTARTED (simulated test session)\n--- what the game was doing ---\nphase rolling, arena Frozen Ring (simulated)\n"), *SessionPath());
		FString Old;
		if (FFileHelper::LoadFileToString(Old, *SessionPath()) && (Old.StartsWith(TEXT("STATE RUNNING")) || Old.StartsWith(TEXT("STATE FATAL"))))
		{	// the last session died in the foreground: keep it as a report
			const FString Name = FString::Printf(TEXT("crash_%s.txt"), *FDateTime::UtcNow().ToString(TEXT("%Y-%m-%d_%H-%M-%S")));
			FFileHelper::SaveStringToFile(TEXT("ZOOGI ROLL ARENA CRASH REPORT\nThe game closed unexpectedly. Found at the next launch, ") + FDateTime::UtcNow().ToString(TEXT("%Y-%m-%d %H:%M (UTC)")) + TEXT("\n\n") + Old,
				*(Dir() / Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			GNewNotice = true;
			TArray<FString> R = Reports();
			for (int32 i = 10; i < R.Num(); ++i) IFileManager::Get().Delete(*(Dir() / R[i]));
			UE_LOG(LogZoogi, Log, TEXT("CRASH previous session died (%s) -> %s"), Old.StartsWith(TEXT("STATE FATAL")) ? TEXT("fatal error") : TEXT("closed while running"), *Name);
		}
		GStarted = FDateTime::UtcNow().ToString(TEXT("%Y-%m-%d %H:%M:%S"));
		SetState(TEXT("RUNNING"));
		FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddLambda([]() { SetState(TEXT("BACKGROUND")); });
		FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddLambda([]() { SetState(TEXT("RUNNING")); });
		FCoreDelegates::ApplicationWillTerminateDelegate.AddLambda([]() { SetState(TEXT("CLOSED")); });
		FCoreDelegates::GetMemoryTrimDelegate().AddLambda([]() { Crumb(TEXT("LOW MEMORY WARNING from the system")); });
		GTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) { if (GState == TEXT("RUNNING")) { Snapshot(); WriteSession(); } return true; }), 2.f);
		UE_LOG(LogZoogi, Log, TEXT("CRASH reporter on (%s), %d saved reports"), *Dir(), Reports().Num());
	}

	void OnFatal()
	{
		if (!GOn) return;
		GFatal = GErrorHist;
		GState = TEXT("FATAL");
		WriteSession(); // no snapshot here: the engine may be half torn down
	}

	bool HasReport() { return GOn && Reports().Num() > 0; }
	int32 ReportCount() { return GOn ? Reports().Num() : 0; }
	FString LastReportWhen()
	{
		TArray<FString> R = Reports(); if (!R.Num()) return FString();
		FString W = R[0].Mid(6, 16); // crash_YYYY-MM-DD_HH-MM
		W.ReplaceInline(TEXT("_"), TEXT(" ")); return W.Left(10) + TEXT(" ") + W.Mid(11).Replace(TEXT("-"), TEXT(":")) + TEXT(" UTC");
	}
	FString LastReportText() { TArray<FString> R = Reports(); FString S; if (R.Num()) FFileHelper::LoadFileToString(S, *(Dir() / R[0])); return S; }
	bool TakeNewReportNotice() { const bool b = GNewNotice; GNewNotice = false; return b; }
}
