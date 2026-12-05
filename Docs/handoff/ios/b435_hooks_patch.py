import io, os
os.chdir(os.path.expanduser('~/mnt/dev/ZoogiRollUnreal-p5style/Source/ZoogiRoll'))
def patch(P, reps):
    s = io.open(P, encoding='utf-8', newline='').read(); nl = '\r\n' if '\r\n' in s else '\n'; s = s.replace('\r\n', '\n')
    for a, b in reps:
        assert s.count(a) == 1, (P, a[:80], s.count(a)); s = s.replace(a, b, 1)
    io.open(P, 'w', encoding='utf-8', newline='').write(s.replace('\n', nl)); print('ok', P)
patch('Private/ZoogiActionFun.cpp', [
 ('#include "ZoogiBanter.h"\n', '#include "ZoogiBanter.h"\n#include "ZoogiStormCombo.h" // b435\n'),
 ('	if (!G) return;\n	if (G->Phase == EZoogiPhase::Menu && (Players.Num() > 0 || bFinalAnnounced))', '	if (!G) return;\n	ZoogiStormCombo::Tick(G, RealDt); // b435: Chapter 7 storm combos + the Dark Bolt boss\n	if (G->Phase == EZoogiPhase::Menu && (Players.Num() > 0 || bFinalAnnounced))'),
 ('	if (ZoogiWallCine::Active()) { ZoogiWallCine::DrawHud(C,', '	if (ZoogiStormCombo::Active()) { ZoogiStormCombo::DrawHud(C); return; } // b435\n	if (ZoogiWallCine::Active()) { ZoogiWallCine::DrawHud(C,'),
 ('	ZoogiRaid::Draw(G, C); // b151', '	ZoogiStormCombo::DrawBar(G, C); // b435: DARK BOLT health bar\n	ZoogiRaid::Draw(G, C); // b151'),
])
patch('Private/ZoogiPowers.cpp', [
 ('#include "ZoogiScreenSmash.h" // b433\n', '#include "ZoogiScreenSmash.h" // b433\n#include "ZoogiStormCombo.h" // b435\n'),
 ('ZoogiScreenSmash::OnPowerHit(this, Shooter, PwV, ShotSpeed); // b433', 'ZoogiScreenSmash::OnPowerHit(this, Shooter, PwV, ShotSpeed); // b433\n	if (Shooter) if (AZoogiBall* StV = Cast<AZoogiBall>(Other)) ZoogiStormCombo::OnContact(this, Shooter, StV, ShotSpeed); // b435: Dark Bolt takes damage\n	// (b433)'),
])
patch('Private/ZoogiWallCine.cpp', [
 ('#include "ZoogiWeakCine.h" // b433\n', '#include "ZoogiWeakCine.h" // b433\n#include "ZoogiStormCombo.h" // b435\n'),
 ('|| ZoogiWeakCine::Active(); }', '|| ZoogiWeakCine::Active() || ZoogiStormCombo::Active(); } // b435: the storm combos'),
])
patch('Private/ZoogiGameMode.cpp', [
 ('#include "ZoogiScreenSmash.h" // b423\n', '#include "ZoogiScreenSmash.h" // b423\n#include "ZoogiStormCombo.h" // b435\n'),
 ('		if (ZoogiScreenSmash::Holds(B)) continue;', '		if (ZoogiStormCombo::Holds(B)) continue; // b435: a combo shot is carrying him\n		if (ZoogiScreenSmash::Holds(B)) continue;'),
])
patch('Private/ZoogiBanter.cpp', [
 ('ZoogiP5::Portrait(L.Name), L.Name.ToUpper()', 'ZoogiP5::Portrait(L.Name.StartsWith(TEXT("Dark ")) ? L.Name.Mid(5) : L.Name), L.Name.ToUpper()'),
])
