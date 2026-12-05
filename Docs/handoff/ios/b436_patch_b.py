import io, os
os.chdir(os.path.expanduser('~/mnt/dev/ZoogiRollUnreal-p5style/Source/ZoogiRoll'))
def patch(P, reps):
    s = io.open(P, encoding='utf-8', newline='').read(); nl = '\r\n' if '\r\n' in s else '\n'; s = s.replace('\r\n', '\n')
    for a, b in reps:
        assert s.count(a) == 1, (P, a[:90], s.count(a)); s = s.replace(a, b, 1)
    io.open(P, 'w', encoding='utf-8', newline='').write(s.replace('\n', nl)); print('ok', P)

patch('Private/ZoogiRedirect.cpp', [
 ('#include "ZoogiCrackFX.h" // b338\n', '#include "ZoogiCrackFX.h" // b338\n#include "ZoogiReactChain.h" // b436\n#include "ZoogiStormCombo.h" // b436\n'),
 ('		void Close() { bPick = false; PickBall.Reset(); bCpuPick = false; CpuGoal.Reset(); }',
  '''		void Close() { bPick = false; PickBall.Reset(); bCpuPick = false; CpuGoal.Reset(); }
		// b436 (Evan: "a bar meter that appears to shrink, that's your time ... before you automatically lose momentum"): -ZoogiOldReactClock = 30 s, no penalty
		bool OldClock() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldReactClock")); return b; }
		double PickSecs() { if (OldClock()) return 30.0; static double S = 0.0; if (S <= 0.0) { S = 9.0; FParse::Value(FCommandLine::Get(), TEXT("ZoogiMomentumSecs="), S); } return S; }
		void LoseMomentum(AZoogiGameMode* G)
		{
			AZoogiBall* Pb = PickBall.Get(); if (!G || !Pb) return;
			const FVector V = Pb->GetBallVelocity();
			Pb->SetPlanarVelocity(FVector(V.X, V.Y, 0.f) * 0.1f);
			G->PublicPopup(TEXT("MOMENTUM LOST"), Pb->BallLocation() + FVector(0, 0, 170.f), FLinearColor(1.f, 0.4f, 0.3f));
			ZoogiUtil::PlaySfx(G, TEXT("UiCancel"), 0.9f, 0.75f);
			if (ZoogiStory::InMission() && ZoogiStory::MissionId().StartsWith(TEXT("c7_"))) ZoogiBanter::Script(TEXT("Blue"), TEXT("Aww... I lost my roll."), FLinearColor(0.25f, 0.78f, 1.f), 0.f, 2.6f);
			UE_LOG(LogZoogi, Log, TEXT("REDIRECT momentum ran out: P%d slows %.0f -> %.0f cm/s"), Pb->PlayerIndex + 1, V.Size2D(), V.Size2D() * 0.1f);
		}'''),
 ('	int32 Combo() { return ComboN; }', '	int32 Combo() { return ComboN; }\n	float MomentumFrac() { return bPick && !bCpuPick ? FMath::Clamp(1.f - (float)((Now() - PickT0) / PickSecs()), 0.f, 1.f) : 1.f; }\n	void Refill() { if (bPick) PickT0 = Now(); }'),
 ('		if (!bPick || bCpuPick || !G || !PC) return;\n',
  '		if (!bPick || bCpuPick || !G || !PC) return;\n		if (ZoogiReactChain::Input(G, PC, Ptr, bPress, bRelease) || ZoogiStormCombo::Active()) { bPend = false; return; } // b436: the combination list / a blast playing\n'),
 ('			else if (ZoogiSkills::Picking()) PickT0 += RealDt; // b393',
  '			else if (ZoogiSkills::Picking() || ZoogiReactChain::Holds()) PickT0 += RealDt; // b436: + the blast show / combination list // b393'),
 ('			else if (Now() - PickT0 > 30.0) { Close(); UE_LOG(LogZoogi, Log, TEXT("REDIRECT pick timed out (nothing spent)")); }',
  '			else if (Now() - PickT0 > PickSecs()) { if (!OldClock()) LoseMomentum(G); Close(); UE_LOG(LogZoogi, Log, TEXT("REDIRECT pick timed out (nothing spent)")); }'),
 ('		if (!G || !C || !PC || Off()) return;\n		const float Wd = C->ClipX, Ht = C->ClipY, U = FMath::Min(Wd, Ht) / 1080.f;\n		const float Pulse',
  '		if (!G || !C || !PC || Off()) return;\n		const float Wd = C->ClipX, Ht = C->ClipY, U = FMath::Min(Wd, Ht) / 1080.f;\n		struct FChainDraw { AZoogiGameMode* G; UCanvas* C; APlayerController* PC; ~FChainDraw() { ZoogiReactChain::Draw(G, C, PC); } } ChainDraw{ G, C, PC }; // b436: drawn last, on top\n		const float Pulse'),
 ('		ZoogiFunCanvasText(C, FString::Printf(TEXT("REDIRECT  -  TAP A GLOWING TARGET   %d"), FMath::Max(0, FMath::CeilToInt(30.0 - (Now() - PickT0)))), Wd * 0.5f, Ht * 0.085f - 16.f * U, 38.f * U, FLinearColor::White, 1, 0);',
  '''		if (OldClock()) ZoogiFunCanvasText(C, FString::Printf(TEXT("REDIRECT  -  TAP A GLOWING TARGET   %d"), FMath::Max(0, FMath::CeilToInt(30.0 - (Now() - PickT0)))), Wd * 0.5f, Ht * 0.085f - 16.f * U, 38.f * U, FLinearColor::White, 1, 0);
		else
		{	// b436: MOMENTUM bar
			if (ZoogiReactChain::ShowOn()) return;
			ZoogiFunCanvasText(C, TEXT("REACTION  -  TAP A TARGET OR SUPERPOWER"), Wd * 0.5f, Ht * 0.085f - 16.f * U, 34.f * U, FLinearColor::White, 1, 0);
			const float F = MomentumFrac(), Bw = 560.f * U, Bh = 16.f * U, Bx = Wd * 0.5f - Bw * 0.5f, By = Ht * 0.085f + 62.f * U;
			FCanvasTileItem Bg(FVector2D(Bx - 4.f * U, By - 4.f * U), FVector2D(Bw + 8.f * U, Bh + 8.f * U), FLinearColor(0.f, 0.f, 0.f, 0.8f)); Bg.BlendMode = SE_BLEND_Translucent; C->DrawItem(Bg);
			const FLinearColor Fc = F > 0.5f ? FLinearColor(0.3f, 1.f, 0.45f) : F > 0.25f ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor(1.f, 0.25f + 0.25f * Pulse, 0.2f);
			FCanvasTileItem Fl2(FVector2D(Bx + Bw * 0.5f * (1.f - F), By), FVector2D(Bw * F, Bh), Fc); C->DrawItem(Fl2); // shrinks toward the middle
			ZoogiFunCanvasText(C, TEXT("MOMENTUM"), Wd * 0.5f, By + Bh + 16.f * U, 18.f * U, Fc, 1, 0);
		}'''),
])
# ---- StormCombo: the chain's combination
patch('Public/ZoogiStormCombo.h', [
 ('	ZOOGIROLL_API bool Holds(const AZoogiBall* B);', '	ZOOGIROLL_API bool Holds(const AZoogiBall* B);\n	/** b436: a REACTION chain fired both powers - K 0 = FIRE then WATER (STEAM BURST), 1 = WATER then FIRE (GEYSER FLARE) */\n	ZOOGIROLL_API void ChainCombination(AZoogiGameMode* G, int32 K);'),
])
patch('Private/ZoogiStormCombo.cpp', [
 ('	bool Holds(const AZoogiBall* B) { return B && C.bOn && C.Tgt.Get() == B; }',
  '''	bool Holds(const AZoogiBall* B) { return B && C.bOn && C.Tgt.Get() == B; }

	void ChainCombination(AZoogiGameMode* G, int32 K)
	{	// b436: the real combination in a REACTION chain plays its storm combo (stop 1) / hits Dark Bolt hard (stop 2)
		if (Off() || !G || M.G.Get() != G || C.bOn) return;
		if (M.Mode == 1) { UE_LOG(LogZoogi, Log, TEXT("STORM chain combination -> combo %d"), K + 1); Start(G, K); return; }
		if (M.Mode != 2 || M.bFreed) return;
		AZoogiBall* Bs = Boss(G); if (!Bs || Bs->bOut) return;
		const int32 Dmg = 60, Before = M.Hp; M.Hp = FMath::Max(0, M.Hp - Dmg); M.LastDmg = Dmg; M.Flash = 0.6f;
		G->PublicPopup(FString::Printf(TEXT("-%d COMBINATION"), Dmg), Bs->BallLocation() + Up * 220.f, ColDark);
		AZoogiFX::Spawn(G->GetWorld(), Bs->BallLocation(), ColDark, 320.f, 0.5f, true, 10.f);
		UE_LOG(LogZoogi, Log, TEXT("DARK BOLT combination hit: %d (%d / %d)"), Dmg, M.Hp, M.MaxHp);
		const int32 T1 = M.MaxHp * 2 / 3, T2 = M.MaxHp / 3;
		int32 Kind = -1;
		if (M.Hp <= 0 && M.Done < 3) Kind = 2; else if (Before > T2 && M.Hp <= T2 && M.Done < 2) Kind = 1; else if (Before > T1 && M.Hp <= T1 && M.Done < 1) Kind = 0;
		if (Kind >= 0) Start(G, Kind);
		else Say(TEXT("Dark Bolt"), TEXT("Hey! Two powers at once is CHEATING!"), ColDark, 0.4f, 2.6f);
	}'''),
])
# ---- ActionFun: tick + full-speed world during the blast
patch('Private/ZoogiActionFun.cpp', [
 ('#include "ZoogiStormCombo.h" // b435\n', '#include "ZoogiStormCombo.h" // b435\n#include "ZoogiReactChain.h" // b436\n'),
 ('	ZoogiStormCombo::Tick(G, RealDt); // b435: Chapter 7 storm combos + the Dark Bolt boss\n', '	ZoogiStormCombo::Tick(G, RealDt); // b435: Chapter 7 storm combos + the Dark Bolt boss\n	ZoogiReactChain::Tick(G, RealDt); // b436: REACTION -> SUPERPOWER -> COMBINATION\n'),
 ('			else if (ZoogiP5Cmd::WallShowOn(G)) Want = 1.f;', '			else if (ZoogiReactChain::ShowOn()) Want = 1.f; // b436: a superpower blast plays out in the REACTION pause (the Zoogis are held)\n			else if (ZoogiP5Cmd::WallShowOn(G)) Want = 1.f;'),
])
# ---- GameMode: never settle mid-blast
patch('Private/ZoogiGameMode.cpp', [
 ('#include "ZoogiStormCombo.h" // b435\n', '#include "ZoogiStormCombo.h" // b435\n#include "ZoogiReactChain.h" // b436\n'),
 ('|| ZoogiBossAttack::Hold(this) || ZoogiGattling::Active(); // b146: the boss attack lands first;', '|| ZoogiBossAttack::Hold(this) || ZoogiGattling::Active() || ZoogiReactChain::ShowOn(); // b436 // b146: the boss attack lands first;'),
 ('|| ZoogiBossAttack::Hold(this) || ZoogiGattling::Active(); // b195: + a mid-roll SHOWTIME;', '|| ZoogiBossAttack::Hold(this) || ZoogiGattling::Active() || ZoogiReactChain::ShowOn(); // b436 // b195: + a mid-roll SHOWTIME;'),
])
# ---- Skills: the water cannon splashes the orbs round its target
patch('Private/ZoogiSkills.cpp', [
 ('					else if (AZoogiOrb* O = Cast<AZoogiOrb>(Tt)) { Kick(O->Sphere, (Dir * Vo + FVector(0, 0, 100.f)) * Undo); O->LastHitBy = Pi; }\n				});',
  '					else if (AZoogiOrb* O = Cast<AZoogiOrb>(Tt)) { Kick(O->Sphere, (Dir * Vo + FVector(0, 0, 100.f)) * Undo); O->LastHitBy = Pi; }\n					static const bool bNoSplash = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoCannonSplash"));\n					if (!bNoSplash) { const int32 Nsp = Blast(Gm, ActorPos(Tt), 380.f, 850.f, 180.f, Cast<AZoogiBall>(Tt), Pi); UE_LOG(LogZoogi, Log, TEXT("SKILL water_cannon splash: %d around the target scattered"), Nsp); } // b436 (Evan: "the targeted orb shoots and surrounding orbs scatter")\n				});'),
])
