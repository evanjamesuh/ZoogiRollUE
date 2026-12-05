// b288 (Evan: "make them properly smart"): the CPU shot planner that TESTS shots before taking them.
//  1) On its turn the CPU simulates many candidate shots (lines at every orb / rival / the boss at three hit speeds, plus open
//     angles for banks) in a fast 2D model of the court: rolling friction, ball-on-ball hits by mass, the ring-out edge, the
//     arena's rim walls (one sweep table per plan) and ice walls.
//  2) Each outcome is scored for the mode being played: Classic (orbs, knockouts, never falling), King of the Hill (end in the
//     ring, push rivals out, knock the fort walls), Hot Orb (never touch the bomb last, clear it or leave it by a rival), Raid
//     (orb volleys + weak-point hits, stay out of the red zone, never cost a team life) and Trick Course (marked orb to the hole).
//  3) Skills on purpose: QuickBest() tells the CPU's skill picker how good its best plain shot is, so it saves SP when the shot
//     alone is great and spends it (or picks a safety skill) when the shot is weak or risky.
//  4) Levels: EASY tests 12 shots with a shaky aim, NORMAL 32, HARD 60 with an almost perfect aim.
//     -ZoogiCPULevel=0|1|2 (or GameUserSettings [ZoogiRoll.CPU] Level), -ZoogiOldCPU = the old planner only.
#pragma once
#include "CoreMinimal.h"

class AZoogiGameMode;
class AZoogiBall;

namespace ZoogiCPUSim
{
	/** 0 easy, 1 normal, 2 hard */
	ZOOGIROLL_API int32 Level();
	ZOOGIROLL_API void SetLevel(int32 L);
	ZOOGIROLL_API const TCHAR* LevelName(int32 L);
	ZOOGIROLL_API bool On();
	/** Tests the current plan against many candidates; replaces it when a tested shot scores better. Then adds the level's aim wobble. */
	ZOOGIROLL_API bool Improve(AZoogiGameMode* G, AZoogiBall* Me, FVector2D& InOutDir, float& InOutFrac, AActor*& InOutLock);
	/** The best plain-shot score this turn (a quick 16-shot test) and how many of the good shots risk falling off (0..1). */
	ZOOGIROLL_API float QuickBest(AZoogiGameMode* G, const AZoogiBall* Me, float* OutFallRisk = nullptr);
}
