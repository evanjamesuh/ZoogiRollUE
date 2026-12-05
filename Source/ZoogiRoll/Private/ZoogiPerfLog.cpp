// b324 (Evan: "improve the game" -> performance pass): -ZoogiPerfLog = every 5 s of play logs the frame rate (average, 1% low, worst
// frame), how many actors and active Niagara systems are alive, the arena and the mode; a PERF SUMMARY line when the world ends.
// Off without the flag (no cost). Read the lines with: grep "PERF" <log>.
#include "ZoogiPerfLog.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/StrongObjectPtr.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiRoll.h"
#include "ZoogiTypes.h"
#include "NiagaraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/App.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/CoreDelegates.h"

namespace ZoogiPerfLog
{
	static TArray<float> GMs;             // frame times (ms) of the current 5 s window
	static TArray<float> GAllMs;          // every frame of the run (for the summary)
	static double GWinStart = 0.0;
	static int32 GMaxNiagara = 0, GMaxActors = 0;

	static FString ModeName(const AZoogiGameMode* G)
	{
		if (!G) return TEXT("?");
		if (G->bRoyaleMode) return TEXT("royale");
		if (G->bComboMode) return TEXT("2v2");
		return TEXT("classic");
	}

	static void Report(const TCHAR* What, TArray<float>& Ms, UWorld* W, const AZoogiGameMode* G)
	{
		if (Ms.Num() < 10) return;
		TArray<float> S = Ms; S.Sort();
		double Sum = 0.0; for (float M : S) Sum += M;
		const float Avg = (float)(Sum / S.Num());
		const float P99 = S[FMath::Clamp(FMath::FloorToInt(S.Num() * 0.99f), 0, S.Num() - 1)];
		const float Worst = S.Last();
		int32 Actors = 0; if (W) for (TActorIterator<AActor> It(W); It; ++It) ++Actors;
		int32 Nia = 0; for (TObjectIterator<UNiagaraComponent> It; It; ++It) if (It->GetWorld() == W && It->IsActive()) ++Nia;
		GMaxNiagara = FMath::Max(GMaxNiagara, Nia); GMaxActors = FMath::Max(GMaxActors, Actors);
		const FString Arena = (G && G->Arena) ? ZoogiUtil::ArenaName(G->Arena->GetTheme()) : FString(TEXT("-"));
		UE_LOG(LogZoogi, Log, TEXT("PERF %s: %.1f fps avg, %.1f fps 1%% low, worst %.1f ms, %d frames | actors %d, niagara %d | %s on %s"),
			What, 1000.f / FMath::Max(0.01f, Avg), 1000.f / FMath::Max(0.01f, P99), Worst, S.Num(), Actors, Nia, *ModeName(G), *Arena);
	}

	// ---- b325: DEV overlay + FX preload
	static bool GOverlay = false;
	static TArray<float> GOvMs; static int32 GHitches = 0; static double GOvAt = 0.0; static FString GOvText;
	bool OverlayOn() { return GOverlay; }
	void ToggleOverlay() { GOverlay = !GOverlay; GOvMs.Reset(); GHitches = 0; GOvText = TEXT("FPS ..."); UE_LOG(LogZoogi, Log, TEXT("PERF overlay %s"), GOverlay ? TEXT("on") : TEXT("off")); }
	FString OverlayText() { return GOvText; }
	static const TCHAR* GFxList[] = {
		TEXT("/Game/ArrowTrail/FX/NS_ArrowTrail_Water.NS_ArrowTrail_Water"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Teal_Small_1s.VFX_Shockwave_01_Teal_Small_1s"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Red_Small_1s.VFX_Shockwave_01_Red_Small_1s"),
		TEXT("/Game/StylizedToonVFX3/Effects/NS_Ice_wall.NS_Ice_wall"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Teal_1s.VFX_Shockwave_01_Teal_1s"),
		TEXT("/Game/VFX_PackVol1/Particles/P_Mid_Explosion_Converted.P_Mid_Explosion_Converted"),
		TEXT("/Game/VFX_PackVol1/Particles/P_Fire_v2_Converted.P_Fire_v2_Converted"),
		TEXT("/Game/VFX_PackVol1/Particles/P_ElectricShock_v2_Converted.P_ElectricShock_v2_Converted"),
		TEXT("/Game/VFX_PackVol1/Particles/P_ElectricShock_Converted.P_ElectricShock_Converted"),
		TEXT("/Game/ArrowTrail/FX/NS_ArrowTrail_Magic.NS_ArrowTrail_Magic"),
		TEXT("/Game/ArrowTrail/FX/NS_ArrowTrail_Basic.NS_ArrowTrail_Basic"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Red_1s.VFX_Shockwave_01_Red_1s"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Orange_Small_1s.VFX_Shockwave_01_Orange_Small_1s"),
		TEXT("/Game/Vefects/Easy_Impact_Frames/VFX/Frames/Particles/NS_Impact_Frame_Advanced_08_Always.NS_Impact_Frame_Advanced_08_Always"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V37.NS_Earthbender_V37"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Orange_1s.VFX_Shockwave_01_Orange_1s"),
		TEXT("/Game/Vefects/Easy_Impact_Frames/VFX/Frames/Particles/NS_Impact_Frame_Advanced_07_Always.NS_Impact_Frame_Advanced_07_Always"),
		TEXT("/Game/VFX_PackVol1/Particles/P_Smoke_v2_Converted.P_Smoke_v2_Converted"),
		TEXT("/Game/VFX_PackVol1/Particles/P_Mid_Explosion_v2_Converted.P_Mid_Explosion_v2_Converted"),
		TEXT("/Game/VFX_PackVol1/Particles/P_Big_Explosion_v2_Converted.P_Big_Explosion_v2_Converted"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Vertical/VFX_Shockwave_Vertical_01_White_Big_1s.VFX_Shockwave_Vertical_01_White_Big_1s"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Red_Big_1s.VFX_Shockwave_01_Red_Big_1s"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V48.NS_Earthbender_V48"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V38.NS_Earthbender_V38"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V36.NS_Earthbender_V36"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Teal_Big_1s.VFX_Shockwave_01_Teal_Big_1s"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V29.NS_Earthbender_V29"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V13.NS_Earthbender_V13"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V06.NS_Earthbender_V06"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V05.NS_Earthbender_V05"),
		TEXT("/Game/Vefects/Easy_Shockwaves_VFX/VFX/Shockwaves/Particles/Color_Variation/VFX_Shockwave_01_Orange_Big_1s.VFX_Shockwave_01_Orange_Big_1s"),
		TEXT("/Game/Vefects/Easy_Impact_Frames/VFX/Extras/Particles/NS_Extra_Lightning_Example_VFX.NS_Extra_Lightning_Example_VFX"),
		TEXT("/Game/VFX_PackVol1/Particles/P_Smoke_Converted.P_Smoke_Converted"),
		TEXT("/Game/StylizedToonVFX3/Effects/NS_Magic_ray.NS_Magic_ray"),
		TEXT("/Game/StylizedToonVFX3/Effects/NS_Fire_meteors.NS_Fire_meteors"),
		TEXT("/Game/StylizedToonVFX3/Effects/NS_Energy_shockwave.NS_Energy_shockwave"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V47.NS_Earthbender_V47"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V09.NS_Earthbender_V09"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V08.NS_Earthbender_V08"),
		TEXT("/Game/EarthbenderV1/Particles/NiagaraSystems/NS_Earthbender_V04.NS_Earthbender_V04")
	};
	static TArray<TStrongObjectPtr<UObject>> GKeep;
	static TWeakObjectPtr<UWorld> GPreWorld;
	static void Preload(UWorld* W)
	{
		static const bool bNo = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoFxPreload"));
		if (bNo || GPreWorld.Get() == W) return;
		GPreWorld = W;
		if (GKeep.Num() > 0) return; // already in memory from an earlier match
		int32 N = 0;
		for (const TCHAR* Path : GFxList)
		{
			const FString Full(Path); FString Pkg, Obj;
			if (!Full.Split(TEXT("."), &Pkg, &Obj)) continue;
			LoadPackageAsync(Pkg, FLoadPackageAsyncDelegate::CreateLambda([Full](const FName&, UPackage* Pk, EAsyncLoadingResult::Type R)
			{
				if (R != EAsyncLoadingResult::Succeeded || !Pk) return;
				if (UObject* O = FindObject<UObject>(nullptr, *Full)) GKeep.Add(TStrongObjectPtr<UObject>(O));
			}));
			++N;
		}
		UE_LOG(LogZoogi, Log, TEXT("PERF fx preload: %d effects loading in the background"), N);
	}
	static bool Tick(float)
	{
		static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("ZoogiPerfLog"));
		UGameViewportClient* VC = GEngine ? GEngine->GameViewport : nullptr;
		UWorld* W = VC ? VC->GetWorld() : nullptr;
		AZoogiGameMode* G = W ? W->GetAuthGameMode<AZoogiGameMode>() : nullptr;
		if (!G) return true;
		Preload(W);
		const float Ms = (float)(FApp::GetDeltaTime() * 1000.0);
		if (GOverlay && Ms > 0.f && Ms < 2000.f)
		{
			GOvMs.Add(Ms); if (Ms > 50.f) ++GHitches;
			const double Tn = FPlatformTime::Seconds();
			if (Tn - GOvAt > 1.0 && GOvMs.Num() > 5)
			{
				TArray<float> S = GOvMs; S.Sort(); double Sum = 0.0; for (float M : S) Sum += M;
				const float P99 = S[FMath::Clamp(FMath::FloorToInt(S.Num() * 0.99f), 0, S.Num() - 1)];
				GOvText = FString::Printf(TEXT("FPS %.0f   1%% LOW %.0f   HITCHES %d"), 1000.0 / FMath::Max(0.01, Sum / S.Num()), 1000.f / FMath::Max(0.01f, P99), GHitches);
				GOvAt = Tn; if (GOvMs.Num() > 600) GOvMs.RemoveAt(0, GOvMs.Num() - 600);
			}
		}
		if (!bOn) return true;
		if (Ms > 0.f && Ms < 1000.f) { GMs.Add(Ms); GAllMs.Add(Ms); }
		const double Now = FPlatformTime::Seconds();
		if (GWinStart <= 0.0) GWinStart = Now;
		if (Now - GWinStart >= 5.0) { Report(TEXT("5s"), GMs, W, G); GMs.Reset(); GWinStart = Now; }
		return true;
	}

	static void Summary()
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("ZoogiPerfLog")) || GAllMs.Num() < 10) return;
		TArray<float> S = GAllMs; S.Sort();
		double Sum = 0.0; for (float M : S) Sum += M;
		const float Avg = (float)(Sum / S.Num());
		const float P99 = S[FMath::Clamp(FMath::FloorToInt(S.Num() * 0.99f), 0, S.Num() - 1)];
		int32 Over33 = 0; for (float M : S) if (M > 33.4f) ++Over33;
		UE_LOG(LogZoogi, Log, TEXT("PERF SUMMARY: %.1f fps avg, %.1f fps 1%% low, worst %.1f ms, %d of %d frames over 33 ms, peak actors %d, peak niagara %d"),
			1000.f / FMath::Max(0.01f, Avg), 1000.f / FMath::Max(0.01f, P99), S.Last(), Over33, S.Num(), GMaxActors, GMaxNiagara);
		GAllMs.Reset();
	}

	static FDelayedAutoRegisterHelper GReg(EDelayedRegisterRunPhase::EndOfEngineInit, []()
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick), 0.f); // b325: always (preload + DEV overlay)
		if (!FParse::Param(FCommandLine::Get(), TEXT("ZoogiPerfLog"))) return;
		FCoreDelegates::OnPreExit.AddStatic(&Summary);
		UE_LOG(LogZoogi, Log, TEXT("PERF log on (every 5 s + a summary at exit)"));
	});
}
