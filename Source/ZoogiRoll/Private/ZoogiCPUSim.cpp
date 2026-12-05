// b288: the CPU shot planner that tests shots before taking them - see ZoogiCPUSim.h
#include "ZoogiCPUSim.h"
#include "ZoogiRoll.h"
#include "ZoogiTypes.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiArena.h"
#include "ZoogiRaid.h"
#include "ZoogiParty.h"
#include "ZoogiIceWall.h"
#include "ZoogiBossAttack.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformTime.h"

namespace ZoogiCPUSim
{
	namespace
	{
		int32 GLevel = -1;
		enum class EGoal : uint8 { Classic, Koth, HotOrb, Raid, Trick };
		const TCHAR* GoalName(EGoal G) { switch (G) { case EGoal::Koth: return TEXT("king of the hill"); case EGoal::HotOrb: return TEXT("hot orb"); case EGoal::Raid: return TEXT("raid"); case EGoal::Trick: return TEXT("trick course"); default: return TEXT("classic"); } }
		enum EKind : uint8 { KShooter, KOrb, KRival, KAlly, KHand };
		struct FBody { FVector2D P, V; float R = 50.f, M = 1.f; uint8 Kind = KOrb; bool bStar = false, bBomb = false, bTarget = false, bOut = false, bInRing = false; AActor* Actor = nullptr; };
		struct FWorld
		{
			TArray<FBody> B; int32 Me = 0; float Decel = 300.f, Z = 0.f, KR = 1800.f, RingR = 0.f; FVector2D Ctr = FVector2D::ZeroVector, Hole = FVector2D::ZeroVector;
			TArray<AZoogiIceWall::FSeg2D> Segs; bool Walled[72] = {}; EGoal Goal = EGoal::Classic; int32 Fuse = 9; const AZoogiGameMode* G = nullptr;
		};
		struct FResult { int32 Orbs = 0, Stars = 0, Rivals = 0, Allies = 0, RingPush = 0, WallHits = 0; bool bMeOut = false, bBombTouch = false, bBombOut = false, bTargetOut = false; float HandV = 0.f; FVector2D MeEnd, BombEnd, TargetEnd; };

		float InvLaunch(float Speed)
		{
			float Lo = 0.f, Hi = 1.f;
			for (int32 i = 0; i < 28; ++i) { const float Mid = 0.5f * (Lo + Hi); if (ZoogiConst::LaunchSpeedForPull(Mid) < Speed) Lo = Mid; else Hi = Mid; }
			return 0.5f * (Lo + Hi);
		}
		bool IsOutAt(const FWorld& W, const FVector2D& P) { return AZoogiArena::IsRingOut(FVector(P.X, P.Y, W.Z)); }
		int32 AngIdx(const FWorld& W, const FVector2D& P) { const FVector2D D = P - W.Ctr; float A = FMath::Atan2(D.Y, D.X); if (A < 0.f) A += 2.f * PI; return FMath::Clamp((int32)(A / (2.f * PI) * 72.f), 0, 71); }

		bool Build(AZoogiGameMode* G, const AZoogiBall* Me, FWorld& W)
		{
			if (!G || !Me || !G->Arena) return false;
			W.G = G; W.Decel = G->Arena->GetRollingDecel(); W.Z = Me->BallLocation().Z; W.KR = G->Arena->GetKnockoffRadius(); W.Ctr = FVector2D(G->Arena->GetActorLocation());
			const ZoogiParty::EKind Pk = ZoogiParty::Kind();
			W.Goal = Pk == ZoogiParty::EKind::Koth ? EGoal::Koth : Pk == ZoogiParty::EKind::HotOrb ? EGoal::HotOrb : Pk == ZoogiParty::EKind::TrickCourse ? EGoal::Trick : ZoogiRaid::Active() ? EGoal::Raid : EGoal::Classic;
			W.RingR = W.KR * 0.3f;
			AZoogiOrb* Bomb = W.Goal == EGoal::HotOrb ? ZoogiParty::CpuBomb(W.Fuse) : nullptr;
			FVector HoleP = FVector::ZeroVector; AZoogiOrb* Target = W.Goal == EGoal::Trick ? ZoogiParty::CpuTrick(HoleP) : nullptr; W.Hole = FVector2D(HoleP);
			FBody S; S.P = FVector2D(Me->BallLocation()); S.R = ZoogiConst::ZoogiRadius; S.M = Me->Def.MassRatio(); S.Kind = KShooter; S.Actor = const_cast<AZoogiBall*>(Me);
			W.B.Add(S); W.Me = 0;
			for (AZoogiBall* O : G->Balls)
			{
				if (!O || O == Me || O->bOut || O->bKnockedOut) continue;
				FBody Bd; Bd.P = FVector2D(O->BallLocation()); Bd.R = ZoogiConst::ZoogiRadius; Bd.M = O->Def.MassRatio(); Bd.Kind = G->IsAlly(Me, O) ? KAlly : KRival; Bd.Actor = O;
				Bd.bInRing = FVector2D::Distance(Bd.P, W.Ctr) < W.RingR; W.B.Add(Bd);
			}
			for (AZoogiOrb* O : G->Orbs)
			{
				if (!O || O->bOut) continue;
				FBody Bd; Bd.P = FVector2D(O->OrbLocation()); Bd.R = ZoogiConst::OrbRadius; Bd.M = ZoogiConst::OrbMassRatio; Bd.Kind = KOrb; Bd.bStar = O->bStar; Bd.bBomb = O == Bomb; Bd.bTarget = O == Target; Bd.Actor = O;
				W.B.Add(Bd);
			}
			if (AActor* H = ZoogiRaid::HandActor(); H && ZoogiRaid::Active()) { FBody Bd; Bd.P = FVector2D(H->GetActorLocation()); Bd.R = 150.f; Bd.M = 1e6f; Bd.Kind = KHand; Bd.Actor = H; W.B.Add(Bd); }
			AZoogiIceWall::LiveSegments(G->GetWorld(), W.Segs);
			// the rim walls: one sweep per 5 degrees across the edge band
			if (UWorld* Wd = G->GetWorld())
			{
				FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic);
				FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUSimRim), false); QP.AddIgnoredActor(Me);
				for (int32 k = 0; k < 72; ++k)
				{
					const float A = (k + 0.5f) / 72.f * 2.f * PI; const FVector2D D(FMath::Cos(A), FMath::Sin(A));
					const FVector2D P0 = W.Ctr + D * (W.KR - 240.f), P1 = W.Ctr + D * (W.KR + 140.f);
					FHitResult Hr;
					W.Walled[k] = Wd->SweepSingleByObjectType(Hr, FVector(P0.X, P0.Y, W.Z), FVector(P1.X, P1.Y, W.Z), FQuat::Identity, OQ, FCollisionShape::MakeSphere(40.f), QP);
				}
			}
			return true;
		}

		FResult Run(const FWorld& W0, const FVector2D& Dir, float Speed)
		{
			TArray<FBody> B = W0.B;
			B[W0.Me].V = Dir * Speed;
			FResult R;
			const float Dt = 1.f / 60.f; // b289: restitution per pair as the Chaos materials combine (Zoogi-Zoogi 0.75, Zoogi-orb 0.68, orb-orb 0.6)
			for (int32 Step = 0; Step < 330; ++Step)
			{
				bool bAny = false;
				for (int32 i = 0; i < B.Num(); ++i)
				{
					FBody& A = B[i];
					if (A.bOut || A.Kind == KHand) continue;
					const float Sp = A.V.Size();
					if (Sp < ZoogiConst::RestSpeed) { A.V = FVector2D::ZeroVector; continue; } // b289: the game snaps a body to rest below 30 cm/s
					bAny = true;
					const float NewSp = FMath::Max(0.f, Sp - W0.Decel * Dt);
					A.V *= NewSp / Sp;
					A.P += A.V * Dt;
					if (IsOutAt(W0, A.P))
					{
						if (W0.Walled[AngIdx(W0, A.P)])
						{	// the rim wall holds it: bounce back in
							FVector2D N = (A.P - W0.Ctr).GetSafeNormal(); const float Vn = FVector2D::DotProduct(A.V, N);
							if (Vn > 0.f) A.V -= N * Vn * 1.6f;
							A.P -= N * 12.f;
						}
						else { A.bOut = true; A.V = FVector2D::ZeroVector; continue; }
					}
					for (const AZoogiIceWall::FSeg2D& Sg : W0.Segs)
					{
						const FVector2D AB = Sg.B - Sg.A; const float L2 = AB.SizeSquared(); if (L2 < 1.f) continue;
						const float T = FMath::Clamp(FVector2D::DotProduct(A.P - Sg.A, AB) / L2, 0.f, 1.f);
						const FVector2D Q = Sg.A + AB * T, D = A.P - Q; const float Dd = D.Size();
						if (Dd < A.R + Sg.Half && Dd > 0.1f)
						{
							const FVector2D N = D / Dd; const float Vn = FVector2D::DotProduct(A.V, N);
							if (Vn < 0.f) { A.V -= N * Vn * 1.7f; if (i == W0.Me) ++R.WallHits; }
							A.P = Q + N * (A.R + Sg.Half);
						}
					}
				}
				if (!bAny) break;
				// hits: every moving body against everything still on the court
				for (int32 i = 0; i < B.Num(); ++i)
				{
					FBody& A = B[i];
					if (A.bOut || A.V.IsNearlyZero()) continue;
					for (int32 j = 0; j < B.Num(); ++j)
					{
						if (j == i) continue;
						FBody& C = B[j];
						if (C.bOut) continue;
						const FVector2D D = C.P - A.P; const float Rr = A.R + C.R; const float D2 = D.SizeSquared();
						if (D2 >= Rr * Rr || D2 < 0.01f) continue;
						const float Dd = FMath::Sqrt(D2); const FVector2D N = D / Dd;
						const float Rel = FVector2D::DotProduct(A.V - C.V, N);
						if (Rel <= 0.f) continue;
						const bool bOa = A.Kind == KOrb, bOc = C.Kind == KOrb;
						const float E = (bOa && bOc) ? 0.6f : (bOa || bOc) ? 0.68f : 0.75f;
						const float Jm = (1.f + E) * Rel / (1.f / A.M + 1.f / C.M);
						A.V -= N * (Jm / A.M); if (C.Kind != KHand) C.V += N * (Jm / C.M);
						const float Push = (Rr - Dd) * 0.5f; A.P -= N * Push; if (C.Kind != KHand) C.P += N * Push;
						if ((i == W0.Me && C.bBomb) || (j == W0.Me && A.bBomb)) R.bBombTouch = true;
						if ((i == W0.Me && C.Kind == KHand) || (j == W0.Me && A.Kind == KHand)) R.HandV = FMath::Max(R.HandV, Rel);
					}
				}
			}
			for (const FBody& A : B)
			{
				if (A.Kind == KShooter) { R.bMeOut = A.bOut; R.MeEnd = A.P; }
				else if (A.Kind == KOrb) { if (A.bOut) { ++R.Orbs; if (A.bStar) ++R.Stars; } if (A.bBomb) { R.bBombOut = A.bOut; R.BombEnd = A.P; } if (A.bTarget) { R.bTargetOut = A.bOut; R.TargetEnd = A.P; } }
				else if (A.Kind == KRival) { if (A.bOut) ++R.Rivals; else if (A.bInRing && FVector2D::Distance(A.P, W0.Ctr) > W0.RingR) ++R.RingPush; }
				else if (A.Kind == KAlly && A.bOut) ++R.Allies;
			}
			return R;
		}

		float Score(const FWorld& W, const FResult& R)
		{
			const float Edge = W.KR - FVector2D::Distance(R.MeEnd, W.Ctr);
			const float Safety = R.bMeOut ? 0.f : -40.f * FMath::Clamp(1.f - Edge / 400.f, 0.f, 1.f) * (W.Walled[AngIdx(W, R.MeEnd)] ? 0.3f : 1.f);
			switch (W.Goal)
			{
			case EGoal::Raid:
			{
				const float HandDmg = R.HandV > 150.f ? FMath::Min(20.f, 6.f + R.HandV / 120.f) : 0.f;
				float S = 30.f * FMath::Min(R.Orbs, 5) + 10.f * HandDmg - 250.f * R.bMeOut - 250.f * R.Allies + Safety;
				if (!R.bMeOut && W.G && ZoogiBossAttack::InDangerZone(W.G, FVector(R.MeEnd.X, R.MeEnd.Y, W.Z))) S -= 150.f;
				return S;
			}
			case EGoal::Trick:
			{
				if (R.bTargetOut) return -150.f - 100.f * R.bMeOut;
				const float D = FVector2D::Distance(R.TargetEnd, W.Hole);
				return (D < 170.f ? 300.f : 0.f) + 200.f - FMath::Min(200.f, D * 0.15f) - 100.f * R.bMeOut;
			}
			default: break;
			}
			float S = 50.f * R.Orbs + 25.f * R.Stars + 100.f * R.Rivals - 150.f * R.bMeOut - 150.f * R.Allies + Safety;
			if (W.Goal == EGoal::Koth)
			{
				if (!R.bMeOut && FVector2D::Distance(R.MeEnd, W.Ctr) < W.RingR) S += 120.f;
				S += 60.f * R.RingPush + 10.f * R.WallHits;
			}
			else if (W.Goal == EGoal::HotOrb)
			{
				if (R.bBombTouch) S -= (W.Fuse <= 1 ? 90.f : 20.f);
				if (R.bBombOut) S += 40.f;
				else for (const FBody& A : W.B) if (A.Kind == KRival && FVector2D::Distance(A.P, R.BombEnd) < 300.f) { S += 15.f; break; }
			}
			return S;
		}
	}

	int32 Level()
	{
		if (GLevel < 0)
		{
			int32 L = 1;
			if (GConfig) GConfig->GetInt(TEXT("ZoogiRoll.CPU"), TEXT("Level"), L, GGameUserSettingsIni);
			FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPULevel="), L);
			GLevel = FMath::Clamp(L, 0, 2);
		}
		return GLevel;
	}
	void SetLevel(int32 L)
	{
		GLevel = FMath::Clamp(L, 0, 2);
		if (GConfig) { GConfig->SetInt(TEXT("ZoogiRoll.CPU"), TEXT("Level"), GLevel, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
	}
	const TCHAR* LevelName(int32 L) { return L <= 0 ? TEXT("EASY") : L == 1 ? TEXT("NORMAL") : TEXT("HARD"); }
	bool On() { static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldCPU")); return !bOld; }

	bool Improve(AZoogiGameMode* G, AZoogiBall* Me, FVector2D& InOutDir, float& InOutFrac, AActor*& InOutLock)
	{
		if (!On() || !G || !Me) return false;
		const double T0 = FPlatformTime::Seconds();
		FWorld W; if (!Build(G, Me, W)) return false;
		const int32 Lv = Level();
		const int32 N = Lv == 0 ? 12 : Lv == 1 ? 32 : 60;
		FRandomStream Rng(HashCombine(GetTypeHash(G->GameSeed), GetTypeHash(G->TurnCounter * 31 + Me->PlayerIndex)));
		struct FCand { FVector2D D; float F; AActor* Lock; };
		TArray<FCand> C;
		if (!InOutDir.IsNearlyZero()) C.Add({ InOutDir.GetSafeNormal(), InOutFrac, InOutLock });
		// lines at the nearest targets, three hit speeds each
		TArray<int32> Tg;
		for (int32 i = 1; i < W.B.Num(); ++i) if (W.B[i].Kind != KAlly) Tg.Add(i);
		const FVector2D P0 = W.B[0].P;
		Tg.Sort([&](int32 A, int32 Bb) { const float Pa = (W.B[A].bTarget || W.B[A].bBomb || W.B[A].Kind == KHand) ? -1e6f : 0.f, Pb = (W.B[Bb].bTarget || W.B[Bb].bBomb || W.B[Bb].Kind == KHand) ? -1e6f : 0.f; return Pa + FVector2D::Distance(W.B[A].P, P0) < Pb + FVector2D::Distance(W.B[Bb].P, P0); });
		const int32 NT = FMath::Min(Tg.Num(), FMath::Max(3, (N * 2 / 3) / 3));
		for (int32 k = 0; k < NT; ++k)
		{
			const FBody& T = W.B[Tg[k]];
			const FVector2D To = T.P - P0; const float D = FMath::Max(0.f, To.Size() - T.R - W.B[0].R);
			for (float VHit : { 800.f, 1500.f, 2300.f }) C.Add({ To.GetSafeNormal(), FMath::Clamp(InvLaunch(FMath::Sqrt(VHit * VHit + 2.f * W.Decel * D)), 0.15f, 1.f), T.Kind == KOrb && !T.bTarget ? nullptr : T.Actor });
		}
		while (C.Num() < N + 1) { const float A = Rng.FRandRange(0.f, 2.f * PI); C.Add({ FVector2D(FMath::Cos(A), FMath::Sin(A)), (float)Rng.FRandRange(0.3f, 1.f), nullptr }); }
		float Best = -1e9f, Plan = -1e9f; int32 Bi = -1; FResult Br;
		for (int32 i = 0; i < C.Num(); ++i)
		{
			const FResult R = Run(W, C[i].D, ZoogiConst::LaunchSpeedForPull(C[i].F));
			const float S = Score(W, R) + Rng.FRandRange(0.f, 2.f); // tiny tie-break
			if (i == 0 && !InOutDir.IsNearlyZero()) Plan = S;
			if (S > Best) { Best = S; Bi = i; Br = R; }
		}
		bool bSwap = false;
		if (Bi >= 0 && (Bi != 0 || InOutDir.IsNearlyZero()) && Best > Plan + 5.f) { InOutDir = C[Bi].D; InOutFrac = C[Bi].F; InOutLock = C[Bi].Lock; bSwap = true; }
		// the level's hand: EASY shakes, HARD is near perfect
		const float AimErr = Lv == 0 ? 7.f : Lv == 1 ? 2.5f : 0.6f, PowErr = Lv == 0 ? 0.15f : Lv == 1 ? 0.06f : 0.02f;
		InOutDir = InOutDir.GetRotated(Rng.FRandRange(-AimErr, AimErr));
		InOutFrac = FMath::Clamp(InOutFrac * (1.f + Rng.FRandRange(-PowErr, PowErr)), 0.12f, 1.f);
		UE_LOG(LogZoogi, Log, TEXT("CPU SIM P%d (%s, %s): %d shots tested in %.1f ms - best %.0f (%d orbs, %d KOs%s%s) vs plan %.0f -> %s"),
			Me->PlayerIndex + 1, GoalName(W.Goal), LevelName(Lv), C.Num(), (FPlatformTime::Seconds() - T0) * 1000.0, Best, Br.Orbs, Br.Rivals,
			Br.bMeOut ? TEXT(", falls") : TEXT(""), Br.HandV > 150.f ? TEXT(", boss hit") : TEXT(""), Plan, bSwap ? TEXT("TESTED SHOT") : TEXT("keeps plan"));
		return bSwap;
	}

	float QuickBest(AZoogiGameMode* G, const AZoogiBall* Me, float* OutFallRisk)
	{
		if (OutFallRisk) *OutFallRisk = 0.f;
		FWorld W; if (!On() || !Build(G, Me, W)) return 0.f;
		FRandomStream Rng(HashCombine(GetTypeHash(G->GameSeed ^ 0x51A), GetTypeHash(G->TurnCounter)));
		float Best = -1e9f; int32 Good = 0, Risky = 0;
		for (int32 i = 0; i < 16; ++i)
		{
			FVector2D D; float F;
			if (i < W.B.Num() - 1 && i < 10) { const FBody& T = W.B[i + 1]; D = (T.P - W.B[0].P).GetSafeNormal(); F = FMath::Clamp(InvLaunch(FMath::Sqrt(1500.f * 1500.f + 2.f * W.Decel * FMath::Max(0.f, FVector2D::Distance(T.P, W.B[0].P) - 100.f))), 0.15f, 1.f); }
			else { const float A = Rng.FRandRange(0.f, 2.f * PI); D = FVector2D(FMath::Cos(A), FMath::Sin(A)); F = Rng.FRandRange(0.4f, 1.f); }
			const FResult R = Run(W, D, ZoogiConst::LaunchSpeedForPull(F));
			const float S = Score(W, R);
			Best = FMath::Max(Best, S);
			if (R.Orbs + R.Rivals > 0) { ++Good; if (R.bMeOut) ++Risky; }
		}
		if (OutFallRisk) *OutFallRisk = Good ? (float)Risky / Good : 0.f;
		return Best;
	}
}
