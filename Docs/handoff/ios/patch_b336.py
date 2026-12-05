import sys
base = sys.argv[1]
def rep(p, pairs):
    p = base + '/' + p
    s = open(p, encoding='utf-8').read()
    for a, b in pairs:
        assert s.count(a) == 1, (p, a[:70], s.count(a)); s = s.replace(a, b)
    open(p, 'w', encoding='utf-8').write(s)
rep('Private/ZoogiSkills.cpp', [
 ("			bool bFreeCast = false; int32 FreeCost = 0; // b334", "			bool bFreeCast = false; int32 FreeCost = 0; bool bAwakenPick = false; // b334; b336: an Awaken's own target pick"),
 ("		if (S.bOn) UE_LOG(LogZoogi, Log, TEXT(\"SKILL pick %s cancelled (%s)\"), *S.Id.ToString(), Why);",
  "		if (S.bOn) UE_LOG(LogZoogi, Log, TEXT(\"SKILL pick %s cancelled (%s)\"), *S.Id.ToString(), Why);\n		if (S.bOn && !S.bConfirmed && S.bAwakenPick)\n		{	// b336: an Awaken is never wasted - cancel / time up = it lands on the nearest target\n			const FName Aid = S.Id; AZoogiBall* Ab = S.Caster.Get(); AZoogiGameMode* Ag = Ab ? Ab->GetWorld()->GetAuthGameMode<AZoogiGameMode>() : nullptr;\n			Reset();\n			if (Ag) { GAwakenNext = true; if (!AutoCast(Ag, Aid)) GAwakenNext = false; }\n			return;\n		}"),
 ("		GAwakenNext = true;\n		if (!AutoCast(G, Id)) GAwakenNext = false;\n	}",
  "		GAwakenNext = true;\n		const FDef* Da = Find(Id);\n		if (!B->bCPU && Da && Da->Aim != EAim::Self && !FParse::Param(FCommandLine::Get(), TEXT(\"ZoogiAwakenAuto\")) && BeginFreeCast(G, B, Id, 0))\n		{	// b336 (Evan): choose where your Awaken lands - the world waits for the pick, FIRE casts it at full strength\n			S.bAwakenPick = true;\n			if (UZoogiFunSys* F = UZoogiFunSys::Get(G)) F->PublicCallout(TEXT(\"AWAKEN!\"), TEXT(\"PICK WHERE IT LANDS - THEN FIRE\"), FLinearColor(1.f, 0.6f, 0.2f), 2.f, 1.1f);\n			return;\n		}\n		if (!AutoCast(G, Id)) GAwakenNext = false;\n	}"),
])
rep('Private/ZoogiGattling.cpp', [
 ("		bool ModeOk(const AZoogiGameMode* G) { return G && G->Arena && !G->bRoyaleMode && !G->bComboMode; }",
  "		bool ModeOk(const AZoogiGameMode* G) { return G && G->Arena && !G->bComboMode && (ZoogiRaid::Active() || G->bRoyaleMode || FParse::Param(FCommandLine::Get(), TEXT(\"ZoogiShowtimeAnywhere\"))); } // b336 (Evan): SHOWTIME only in raids and battle royale"),
 ("		if (!ZoogiUnlocks::Showtime()) return; // b292: no SHOWTIME meter until SHOWTIME is unlocked",
  "		if (!ZoogiUnlocks::Showtime() || !ModeOk(G)) return; // b292: no SHOWTIME meter until SHOWTIME is unlocked; b336: raids + battle royale only"),
])
rep('Private/ZoogiFront.cpp', [('{ TEXT("B335"),', '{ TEXT("B336"), TEXT("AIM YOUR AWAKEN + SHOWTIME"), TEXT("After the Awaken cinematic you choose where it lands again: the game waits, pick the spot / line / target and tap FIRE. CANCEL or running out of time drops it on the nearest target - it is never wasted. SHOWTIME now only shows up in raids and battle royale.") },\n{ TEXT("B335"),')])
print('ok')
