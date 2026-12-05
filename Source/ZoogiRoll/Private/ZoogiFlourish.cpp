// b408: see ZoogiFlourish.h
// b429 (Evan Dec 2: "combat flourish system ... every powerful attack feel like a playable cinematic"): the MOMENTUM BURST is now a layered
// COMBAT FLOURISH in six phases that plays inside the fight - ANTICIPATION (energy gathers, the camera starts to rise), ACTIVATION (flash +
// hit-stop), EXPANSION (the element's own attack crosses the court), CHAIN REACTION (knocked-out minions set off secondary pops; frozen
// ones shatter in a cascade), CLIMAX (the waves overlap) and RECOVERY (particles fade, the camera settles back).
// Six elements, each with its own expansion + climax + on-collision proc: LIGHT (rings + beams), FIRE (eruptions + burning ground),
// ICE (freeze, then shatter), EARTH (fissures + flying rock), DARK (implosion, then blast), LIGHTNING (bolts jumping minion to minion).
// The camera sits closer in normal play and pulls back + up with the crowd, the momentum and the flourish (CamZoom / CamPitchAdd / CamShake,
// read by RoyaleCamera). Everything is instanced meshes with hard caps; the effect density drops when the frame time climbs (S.Density).
// Tiers 1-3 grow with the level. -ZoogiFlourishElem=N (0 light 1 fire 2 ice 3 earth 4 dark 5 lightning), -ZoogiFlourishElemCycle (next
// element every flourish), -ZoogiFlourishTier=N, -ZoogiFlourishFast (momentum fills 3x faster) for tests.
#include "ZoogiFlourish.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiArena.h"
#include "ZoogiFX.h"
#include "ZoogiTypes.h"
#include "ZoogiRoyale.h"
#include "ZoogiPlayerController.h"
#include "ZoogiHaptics.h"
#include "ZoogiFilm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiFlourish
{
	namespace
	{
		struct FFoe { FVector2D P = FVector2D::ZeroVector, V = FVector2D::ZeroVector; float HP = 100.f, R = 34.f, Speed = 260.f, Cool = 0.f, Flash = 0.f, Die = -1.f, Ph = 0.f; bool bBrute = false; float Squash = 0.f, Slow = 0.f, Fuse = -1.f; bool bSeq = false; FVector2D Lat = FVector2D::ZeroVector; /* b429d: its place in the lightning lattice */ /* b429: stagger squash, frozen / slowed, a delayed shatter, already struck by this flourish */ };
		struct FGem { FVector P = FVector::ZeroVector, V = FVector::ZeroVector; float T = 0.f; bool bGold = false; };
		struct FRing { FVector2D C = FVector2D::ZeroVector; float R1 = 800.f, T = 0.f, Len = 0.5f, Dmg = 400.f, Prev = 0.f; bool bCrit = true; int32 Depth = 0; bool bFreeze = false; };
		struct FTrail { FVector P = FVector::ZeroVector; float T = 0.f; bool bDash = false; };
		// b429
		struct FDeb { FVector P = FVector::ZeroVector, V = FVector::ZeroVector; float T = 0.f, Life = 0.8f, Sc = 0.1f; bool bRock = false; };
		struct FBolt { FVector A = FVector::ZeroVector, B = FVector::ZeroVector; float T = 0.f, Life = 0.22f, W = 0.14f; bool bJag = true; };
		struct FPatch { FVector2D C = FVector2D::ZeroVector; float R = 150.f, T = 0.f, Life = 2.f, Dps = 0.f, Slow = 0.f, Acc = 0.f; };
		struct FSec { FVector2D C = FVector2D::ZeroVector, From = FVector2D::ZeroVector; float Delay = 0.f, R = 170.f, Dmg = 140.f; int32 Depth = 0; bool bBolt = false; };
		enum { ElLight, ElFire, ElIce, ElEarth, ElDark, ElLightning, NumElem };
		enum { PhNone, PhAnticipate, PhActivate, PhExpand, PhChain, PhClimax, PhRecover };
		enum { CardDash, CardBurst, CardChain, CardShards, CardMagnet, CardSpeed, CardAfter, CardKeeper, NumCards };
		const TCHAR* GCardName[NumCards] = { TEXT("EXTRA DASH"), TEXT("WIDE BURST"), TEXT("CHAIN SPARK"), TEXT("ORBIT SHARDS"), TEXT("GEM MAGNET"), TEXT("OVERDRIVE"), TEXT("AFTERSHOCK"), TEXT("MOMENTUM KEEPER") };
		const TCHAR* GCardDesc[NumCards] = { TEXT("+1 DASH CHARGE"), TEXT("BURST REACHES 30% FURTHER"), TEXT("KNOCKOUTS ARC TO THE NEXT MINION"), TEXT("+1 SHARD CIRCLING YOU"), TEXT("GEMS FLY TO YOU FROM FURTHER"), TEXT("+12% TOP SPEED"), TEXT("EVERY DASH ENDS IN A SHOCKWAVE"), TEXT("MOMENTUM FILLS FASTER, DRAINS SLOWER") };
		const TCHAR* GCardTier[NumCards] = { TEXT("FINE"), TEXT("RARE"), TEXT("RARE"), TEXT("FINE"), TEXT("NORMAL"), TEXT("NORMAL"), TEXT("FINE"), TEXT("RARE") };
		struct FState
		{
			int32 ArmGoal = 0; bool bQuiet = false, bSwarmIn = false, bOn = false, bWon = false, bOverSeen = false, bFightSeen = false, bCards = false;
			TWeakObjectPtr<AZoogiGameMode> G; TWeakObjectPtr<AActor> Actor;
			TWeakObjectPtr<UInstancedStaticMeshComponent> Body, Brute, Eye, Flash, GemB, GemG, Shard, Trail;
			TArray<FFoe> Foes; TArray<FGem> Gems; TArray<FRing> Rings; TArray<FTrail> Trails; TArray<FNum> Nums;
			float Momentum = 0.f, T = 0.f, SpawnAcc = 0.f, DashT = 0.f, DashRegen = 0.f, Invuln = 0.f, Fx = 6.f, TrailAcc = 0.f, GatherAcc = 0.f, SfxAcc = 0.f, ShardAng = 0.f, FloorZ = 0.f, BurstAt = -99.f, AutoDash = 1.f, AutoTurn = 0.f, NextShot = 5.f;
			double CardAt = 0.0, SlowUntil = 0.0;
			int32 Kills = 0, Goal = 150, Level = 1, Xp = 0, XpNeed = 22, Dash = 1, DashMax = 1, Max = 150, ChainDepth = 0, Shots = 0;
			int32 Lv[NumCards] = { 0, 0, 0, 0, 0, 0, 0, 0 }, Pick[3] = { 0, 1, 2 };
			FHudData Hud;
			// b429: the combat flourish
			TWeakObjectPtr<UInstancedStaticMeshComponent> Deb, Rock, Bolt, Patch, Ice, Dim; float DimR = 0.f; // Dim: the dark field the flourish spreads over the court so the element reads (Evan's reference: glowing web on a dark ground)
			TArray<FDeb> Debs; TArray<FBolt> Bolts; TArray<FPatch> Patches; TArray<FSec> Secs;
			int32 El = ElLightning, Phase = PhNone, Tier = 1, SeqKills0 = 0, SeqStep = 0, ChainLeft = 0, CurDepth = 0, SeqCount = 0;
			float PhT = 0.f, SeqR = 860.f, StepAcc = 0.f, Zoom = 0.84f, Shake = 0.f, Density = 1.f, FrameAvg = 0.016f, ProcCool = 0.f;
			FVector2D SeqC = FVector2D::ZeroVector, ChainP = FVector2D::ZeroVector; double LastReal = 0.0;
			TArray<int32> Web; int32 WebAt = 0, WebHit = 0;
			FVector2D Goal2 = FVector2D::ZeroVector; bool bGoal = false; // b429c: tap-to-dash - the point the marble is heading for // b429b: the lightning web - the minions in spiral order, how far the arc has run
		};
		FState S;
		bool Auto() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiFlourishAuto")); return b; }
		void SetDil(AZoogiGameMode* G, float D) { if (G && G->GetWorld()) UGameplayStatics::SetGlobalTimeDilation(G->GetWorld(), D); }
		FVector2D Ctr(const AZoogiGameMode* G) { return G->Arena ? FVector2D(G->Arena->GetActorLocation()) : FVector2D::ZeroVector; }
		float Rk(const AZoogiGameMode* G) { return G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f; }
		AZoogiBall* Human(const AZoogiGameMode* G)
		{
			const int32 Hi = G->Royale.HumanIndex;
			if (!G->Balls.IsValidIndex(Hi) || !G->Royale.P.IsValidIndex(Hi)) return nullptr;
			AZoogiBall* B = G->Balls[Hi].Get();
			return (B && !B->bOut && G->Royale.P[Hi].IsIn() && G->Royale.P[Hi].RespawnIn < 0.f) ? B : nullptr;
		}
		FLinearColor ElemCol(int32 E)
		{
			switch (E) { case ElLight: return FLinearColor(1.f, 0.92f, 0.55f); case ElFire: return FLinearColor(1.f, 0.42f, 0.08f); case ElIce: return FLinearColor(0.5f, 0.9f, 1.f);
				case ElEarth: return FLinearColor(0.85f, 0.6f, 0.25f); case ElDark: return FLinearColor(0.62f, 0.22f, 1.f); default: return FLinearColor(0.35f, 0.8f, 1.f); }
		}
		FLinearColor Elem() { return ElemCol(S.El); }
		const TCHAR* ElemName(int32 E) { static const TCHAR* N[NumElem] = { TEXT("RADIANT PULSE!"), TEXT("ERUPTION!"), TEXT("FROST WAVE!"), TEXT("SEISMIC BREAK!"), TEXT("IMPLOSION!"), TEXT("CHAIN LIGHTNING!") }; return N[FMath::Clamp(E, 0, NumElem - 1)]; }
		const TCHAR* ElemKey(int32 E) { static const TCHAR* N[NumElem] = { TEXT("light"), TEXT("fire"), TEXT("ice"), TEXT("earth"), TEXT("dark"), TEXT("lightning") }; return N[FMath::Clamp(E, 0, NumElem - 1)]; }
		const TCHAR* ElemBurst(int32 E) { static const TCHAR* N[NumElem] = { TEXT("NS_Burst_Yellow"), TEXT("NS_Burst_Red"), TEXT("NS_Burst_White"), TEXT("NS_Burst_Gold"), TEXT("NS_Burst_Purple"), TEXT("NS_Burst_Blue") }; return N[FMath::Clamp(E, 0, NumElem - 1)]; }
		int32 ElemFor(const AZoogiGameMode* G)
		{	// each Zoogi's combat identity (by name); -ZoogiFlourishElem=N forces one
			int32 Fo = -1; if (FParse::Value(FCommandLine::Get(), TEXT("ZoogiFlourishElem="), Fo) && Fo >= 0) return Fo % NumElem;
			const int32 Hi = G->Royale.HumanIndex; const FString N = G->Balls.IsValidIndex(Hi) && G->Balls[Hi].Get() ? G->Balls[Hi].Get()->Def.Name.ToLower() : FString();
			auto Has = [&N](std::initializer_list<const TCHAR*> Ks) { for (const TCHAR* K : Ks) if (N.Contains(K)) return true; return false; };
			if (Has({ TEXT("blue"), TEXT("frost"), TEXT("ice"), TEXT("glac") })) return ElIce;
			if (Has({ TEXT("tavi"), TEXT("ember"), TEXT("blaze"), TEXT("fire"), TEXT("magma") })) return ElFire;
			if (Has({ TEXT("moss"), TEXT("orin"), TEXT("terra"), TEXT("rock"), TEXT("stone") })) return ElEarth;
			if (Has({ TEXT("vex"), TEXT("night"), TEXT("shade"), TEXT("dark"), TEXT("void"), TEXT("shadow") })) return ElDark;
			if (Has({ TEXT("sera"), TEXT("sol"), TEXT("lumi"), TEXT("pinpoint"), TEXT("halo"), TEXT("star") })) return ElLight;
			return ElLightning; // Bolt and anyone unlisted
		}
		void Sfx(AZoogiGameMode* G, const TCHAR* N, float Vol, float Pitch = 1.f) { ZoogiUtil::PlaySfx(G, N, Vol, Pitch); }
		UInstancedStaticMeshComponent* MakeISM(AStaticMeshActor* A, UStaticMesh* Mesh, UMaterialInterface* Mat)
		{
			UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(A);
			I->SetStaticMesh(Mesh); I->SetMaterial(0, Mat);
			I->SetMobility(EComponentMobility::Movable); I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->SetCastShadow(false);
			I->SetupAttachment(A->GetStaticMeshComponent()); I->RegisterComponent();
			return I;
		}
		void Build(AZoogiGameMode* G)
		{
			UWorld* W = G->GetWorld(); if (!W) return;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform::Identity, Sp);
			if (!A) return;
			A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			UStaticMesh* Sph = ZoogiUtil::BasicShape(TEXT("Sphere")); UStaticMesh* Cube = ZoogiUtil::BasicShape(TEXT("Cube")); UStaticMesh* Cone = ZoogiUtil::BasicShape(TEXT("Cone"));
			S.Actor = A;
			S.Body = MakeISM(A, Sph, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#2A1238")), 0.45f, FLinearColor(0.55f, 0.1f, 0.9f), 0.35f));
			S.Brute = MakeISM(A, Sph, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#4A0E1C")), 0.4f, FLinearColor(1.f, 0.2f, 0.25f), 0.45f));
			S.Eye = MakeISM(A, Sph, ZoogiUtil::GlowMID(A, FLinearColor(1.f, 0.25f, 0.85f), 9.f));
			S.Flash = MakeISM(A, Sph, ZoogiUtil::GlowMID(A, FLinearColor::White, 14.f));
			S.GemB = MakeISM(A, Cube, ZoogiUtil::GlowMID(A, FLinearColor(0.45f, 0.85f, 1.f), 8.f));
			S.GemG = MakeISM(A, Cube, ZoogiUtil::GlowMID(A, FLinearColor(1.f, 0.85f, 0.2f), 9.f));
			S.Shard = MakeISM(A, Cone, ZoogiUtil::GlowMID(A, Elem(), 10.f));
			S.Trail = MakeISM(A, Cube, ZoogiUtil::GlowMID(A, Elem(), 13.f)); // b429: the streak wears the element
			S.Deb = MakeISM(A, Cube, ZoogiUtil::GlowMID(A, Elem(), 5.f));
			S.Rock = MakeISM(A, Cube, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#5A4632")), 0.9f));
			S.Bolt = MakeISM(A, Cube, ZoogiUtil::GlowMID(A, FMath::Lerp(Elem(), FLinearColor::White, 0.35f), 7.f));
			S.Patch = MakeISM(A, ZoogiUtil::BasicShape(TEXT("Cylinder")), ZoogiUtil::FxMID(A, Elem(), 0.3f));
			S.Dim = MakeISM(A, ZoogiUtil::BasicShape(TEXT("Cylinder")), ZoogiUtil::SurfaceMID(A, Elem() * 0.035f + FLinearColor(0.012f, 0.008f, 0.03f), 1.f));
			S.Ice = MakeISM(A, Sph, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#BFEFFF")), 0.15f, FLinearColor(0.6f, 0.9f, 1.f), 0.5f));
		}
		void ApplyElem()
		{	// a new element: recolour the element-coloured instance sets
			AActor* A = S.Actor.Get(); if (!A) return;
			if (UInstancedStaticMeshComponent* I = S.Shard.Get()) I->SetMaterial(0, ZoogiUtil::GlowMID(A, Elem(), 10.f));
			if (UInstancedStaticMeshComponent* I = S.Trail.Get()) I->SetMaterial(0, ZoogiUtil::GlowMID(A, Elem(), 13.f));
			if (UInstancedStaticMeshComponent* I = S.Deb.Get()) I->SetMaterial(0, ZoogiUtil::GlowMID(A, Elem(), 5.f));
			if (UInstancedStaticMeshComponent* I = S.Bolt.Get()) I->SetMaterial(0, ZoogiUtil::GlowMID(A, FMath::Lerp(Elem(), FLinearColor::White, 0.35f), 7.f));
			if (UInstancedStaticMeshComponent* I = S.Patch.Get()) I->SetMaterial(0, ZoogiUtil::FxMID(A, Elem(), 0.3f));
			if (UInstancedStaticMeshComponent* I = S.Dim.Get()) I->SetMaterial(0, ZoogiUtil::SurfaceMID(A, Elem() * 0.035f + FLinearColor(0.012f, 0.008f, 0.03f), 1.f));
		}
		void Put(UInstancedStaticMeshComponent* I, const TArray<FTransform>& X) { if (!I) return; I->ClearInstances(); if (X.Num()) I->AddInstances(X, false, true); }
		void Render(AZoogiGameMode* G)
		{
			if (!S.Actor.IsValid()) return;
			static TArray<FTransform> Bd, Br, Ey, Fl, Gb, Gg, Sh, Tr, Db, Rk2, Bo, Pa, Ic;
			Bd.Reset(); Br.Reset(); Ey.Reset(); Fl.Reset(); Gb.Reset(); Gg.Reset(); Sh.Reset(); Tr.Reset(); Db.Reset(); Rk2.Reset(); Bo.Reset(); Pa.Reset(); Ic.Reset();
			const FVector2D Tgt = Human(G) ? FVector2D(Human(G)->BallLocation()) : Ctr(G);
			for (const FFoe& F : S.Foes)
			{
				const float Hop = FMath::Abs(FMath::Sin(F.Ph + S.T * 9.f)) * 7.f;
				const FVector L(F.P.X, F.P.Y, S.FloorZ + F.R + Hop);
				if (F.Die >= 0.f)
				{	// knocked out: a white silhouette that swells and is gone
					const float a = FMath::Clamp(F.Die / 0.16f, 0.f, 1.f);
					Fl.Add(FTransform(FRotator::ZeroRotator, L + FVector(0, 0, 30.f * a), FVector(F.R * 2.f / 100.f * (1.f + 0.7f * a) * (1.f - a * a * 0.6f))));
					continue;
				}
				const float Sq = FMath::Clamp(F.Squash / 0.14f, 0.f, 1.f); // b429: the stagger - squashed flat for a beat on every hit
				const FVector Sc = FVector(1.f + 0.35f * Sq, 1.f + 0.35f * Sq, 1.f - 0.42f * Sq) * (F.R * 2.f / 100.f);
				if (F.Flash > 0.f || (F.bSeq && S.El == ElLightning && S.Phase != PhNone)) { Fl.Add(FTransform(FRotator::ZeroRotator, L, Sc * 1.12f)); continue; }
				(F.Slow > 0.f ? Ic : (F.bBrute ? Br : Bd)).Add(FTransform(FRotator::ZeroRotator, L, Sc)); // frozen / slowed = ice
				FVector2D D = (Tgt - F.P).GetSafeNormal(); if (D.IsNearlyZero()) D = FVector2D(1.f, 0.f);
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
				Ey.Add(FTransform(FRotator(0.f, Yaw, 0.f), L + FVector(D.X, D.Y, 0.f) * F.R * 0.78f + FVector(0, 0, F.R * 0.22f), FVector(0.16f, 0.62f, 0.14f) * (F.R / 34.f)));
			}
			for (const FGem& Ge : S.Gems)
			{
				const float Sc = (Ge.bGold ? 0.2f : 0.15f) * FMath::Min(1.f, (14.f - Ge.T) * 2.f);
				(Ge.bGold ? Gg : Gb).Add(FTransform(FRotator(45.f, S.T * 200.f + Ge.P.X, 45.f), Ge.P, FVector(FMath::Max(0.02f, Sc))));
			}
			if (AZoogiBall* H = Human(G))
			{
				const int32 N = S.Lv[CardShards] > 0 ? 1 + S.Lv[CardShards] : 0; const FVector HL = H->BallLocation();
				for (int32 k = 0; k < N; ++k)
				{
					const float A = S.ShardAng + k * 2.f * PI / N;
					Sh.Add(FTransform(FRotator(-90.f, FMath::RadiansToDegrees(A) + 90.f, 0.f), FVector(HL.X + FMath::Cos(A) * 150.f, HL.Y + FMath::Sin(A) * 150.f, S.FloorZ + 45.f), FVector(0.28f, 0.28f, 0.6f)));
				}
			}
			for (int32 i = 1; i < S.Trails.Num(); ++i)
			{	// the luminous streak: stretched glow boxes between the trail points, thinner with age
				const FTrail& A = S.Trails[i - 1]; const FTrail& B = S.Trails[i];
				const FVector D = B.P - A.P; const float Len = D.Size(); if (Len < 2.f || Len > 400.f) continue;
				const float Life = B.bDash ? 0.55f : 0.36f, a = 1.f - FMath::Clamp(B.T / Life, 0.f, 1.f); if (a <= 0.02f) continue;
				Tr.Add(FTransform(D.Rotation(), (A.P + B.P) * 0.5f, FVector(Len / 100.f * 1.05f, (B.bDash ? 0.34f : 0.2f) * a * (0.7f + 0.9f * S.Momentum), 0.04f))); // b429: wider with the momentum
			}
			for (const FDeb& D : S.Debs) { const float a = 1.f - FMath::Clamp(D.T / D.Life, 0.f, 1.f); (D.bRock ? Rk2 : Db).Add(FTransform(FRotator(D.T * 500.f, D.P.X * 3.f + D.T * 380.f, D.P.Y), D.P, FVector(D.Sc * (0.3f + 0.7f * a)))); }
			int32 Bi = 0;
			for (const FBolt& Bt : S.Bolts)
			{	// bolts / beams / fissures: glow boxes, the jagged ones in three kinked pieces that re-kink every few frames
				const float a = 1.f - FMath::Clamp(Bt.T / Bt.Life, 0.f, 1.f); const FVector Dv = Bt.B - Bt.A; const float Ln = Dv.Size(); ++Bi; if (Ln < 4.f) continue;
				const int32 Ns = Bt.bJag ? 3 : 1; const FVector Dn = Dv / Ln; FVector Side = FVector::CrossProduct(Dn, FVector(0, 0, 1)); if (Side.IsNearlyZero()) Side = FVector(1, 0, 0); Side.Normalize();
				FVector P0 = Bt.A;
				for (int32 k = 1; k <= Ns; ++k)
				{
					FVector P1 = Bt.A + Dv * ((float)k / Ns);
					if (k < Ns) P1 += Side * (FMath::Sin((float)(Bi * 37 + k * 11 + FMath::FloorToInt(S.T * 24.f) * 13)) * FMath::Min(60.f, Ln * 0.14f));
					const FVector Sg = P1 - P0; const float Sl = Sg.Size();
					if (Sl > 1.f) Bo.Add(FTransform(Sg.Rotation(), (P0 + P1) * 0.5f, FVector(Sl / 100.f * 1.04f, Bt.W * a, Bt.W * a * 0.6f)));
					P0 = P1;
				}
			}
			for (const FPatch& Pt : S.Patches)
			{
				const float a = FMath::Clamp(Pt.T / 0.25f, 0.f, 1.f) * FMath::Clamp((Pt.Life - Pt.T) / 0.5f, 0.f, 1.f), Pu = 1.f + 0.05f * FMath::Sin(S.T * 9.f + Pt.C.X);
				Pa.Add(FTransform(FRotator::ZeroRotator, FVector(Pt.C.X, Pt.C.Y, S.FloorZ + 3.f), FVector(Pt.R * 2.f / 100.f * a * Pu, Pt.R * 2.f / 100.f * a * Pu, 0.02f)));
			}
			{ static TArray<FTransform> Dm; Dm.Reset(); if (S.DimR > 20.f) Dm.Add(FTransform(FRotator::ZeroRotator, FVector(S.SeqC.X, S.SeqC.Y, S.FloorZ + 1.5f), FVector(S.DimR * 2.f / 100.f, S.DimR * 2.f / 100.f, 0.01f))); Put(S.Dim.Get(), Dm); }
			Put(S.Deb.Get(), Db); Put(S.Rock.Get(), Rk2); Put(S.Bolt.Get(), Bo); Put(S.Patch.Get(), Pa); Put(S.Ice.Get(), Ic);
			Put(S.Body.Get(), Bd); Put(S.Brute.Get(), Br); Put(S.Eye.Get(), Ey); Put(S.Flash.Get(), Fl); Put(S.GemB.Get(), Gb); Put(S.GemG.Get(), Gg); Put(S.Shard.Get(), Sh); Put(S.Trail.Get(), Tr);
		}
		void AddNum(AZoogiGameMode* G, const FVector& At, float Dmg, bool bCrit)
		{
			if (S.Nums.Num() > (bCrit ? 90 : 60)) return;
			FNum N; N.World = At; N.Amount = FMath::RoundToInt(Dmg * 100.f) * 10; N.bCrit = bCrit; N.Born = G->GetWorld()->GetTimeSeconds();
			N.Jit = FVector2D(FMath::FRandRange(-34.f, 34.f), FMath::FRandRange(-26.f, 10.f));
			S.Nums.Add(N);
		}
		void Hit(AZoogiGameMode* G, int32 i, float Dmg, bool bCrit, const FVector2D& From);
		void Debris(const FVector& At, int32 N, float Speed, bool bRock, float Up = 1.f)
		{	// pooled: a capped array drawn as one instanced mesh
			N = FMath::Max(1, FMath::RoundToInt(N * S.Density));
			for (int32 k = 0; k < N && S.Debs.Num() < 260; ++k)
			{
				FDeb D; D.P = At; const float A = FMath::FRandRange(0.f, 2.f * PI), Rs = FMath::FRandRange(0.3f, 1.f);
				D.V = FVector(FMath::Cos(A) * Speed * Rs, FMath::Sin(A) * Speed * Rs, FMath::FRandRange(220.f, 640.f) * Up);
				D.Life = FMath::FRandRange(0.5f, 1.f); D.Sc = FMath::FRandRange(0.07f, 0.16f) * (bRock ? 1.5f : 1.f); D.bRock = bRock; S.Debs.Add(D);
			}
		}
		void AddBolt(const FVector& A, const FVector& B, float Life, float Wd, bool bJag) { if (S.Bolts.Num() >= 300) return; FBolt Bt; Bt.A = A; Bt.B = B; Bt.Life = Life; Bt.W = Wd; Bt.bJag = bJag; S.Bolts.Add(Bt); }
		FVector F3(const FVector2D& P, float Z) { return FVector(P.X, P.Y, S.FloorZ + Z); }
		void Kill(AZoogiGameMode* G, int32 i, const FVector2D& From)
		{
			FFoe& F = S.Foes[i];
			F.Die = 0.f; ++S.Kills;
			Debris(F3(F.P, F.R), F.bBrute ? 7 : 3, 380.f, FMath::RandBool() || S.El == ElEarth); // b429: it bursts apart
			if (S.Phase >= PhExpand && S.Phase <= PhClimax && S.CurDepth < 2 && S.Secs.Num() < FMath::RoundToInt(34.f * S.Density) && FMath::FRand() < 0.55f)
			{	// CHAIN REACTION: a minion knocked out by the flourish sets off a secondary pop a moment later
				FSec Sc; Sc.C = F.P; Sc.From = From; Sc.Delay = FMath::FRandRange(0.12f, 0.45f); Sc.Depth = S.CurDepth + 1; Sc.bBolt = S.El == ElLightning; S.Secs.Add(Sc);
			}
			if (S.Phase == PhNone) S.Momentum = FMath::Min(1.f, S.Momentum + (FParse::Param(FCommandLine::Get(), TEXT("ZoogiFlourishFast")) ? 0.03f : 0.011f) * (1.f + 0.25f * S.Lv[CardKeeper]));
			const FVector L(F.P.X, F.P.Y, S.FloorZ + F.R);
			FVector2D Out = (F.P - From).GetSafeNormal(); if (Out.IsNearlyZero()) Out = FVector2D(1.f, 0.f);
			const int32 NG = F.bBrute ? 4 : 1;
			for (int32 k = 0; k < NG && S.Gems.Num() < 260; ++k)
			{
				FGem Ge; Ge.P = L; Ge.bGold = F.bBrute ? k == 0 : FMath::FRand() < 0.14f;
				const FVector2D Dv = Out.GetRotated(FMath::FRandRange(-70.f, 70.f)) * FMath::FRandRange(120.f, 420.f);
				Ge.V = FVector(Dv.X, Dv.Y, FMath::FRandRange(260.f, 520.f));
				S.Gems.Add(Ge);
			}
			if (S.Fx >= 1.f) { S.Fx -= 1.f; AZoogiFX::Spawn(G->GetWorld(), L, FLinearColor(0.9f, 0.95f, 1.f, 0.9f), F.bBrute ? 150.f : 80.f, 0.2f, false, 9.f); }
			if (S.SfxAcc <= 0.f) { S.SfxAcc = 0.06f; Sfx(G, TEXT("Zap"), 0.22f, 1.f + 0.6f * S.Momentum); }
			if (S.Lv[CardChain] > 0 && S.ChainDepth < S.Lv[CardChain])
			{	// CHAIN SPARK: the knockout arcs on to the nearest minion
				int32 Best = -1; float Bd = 340.f;
				for (int32 j = 0; j < S.Foes.Num(); ++j) { if (j == i || S.Foes[j].Die >= 0.f) continue; const float D = FVector2D::Distance(S.Foes[j].P, F.P); if (D < Bd) { Bd = D; Best = j; } }
				if (Best >= 0)
				{
					const FVector2D Fp = F.P;
					++S.ChainDepth; Hit(G, Best, 90.f + 40.f * S.Lv[CardChain], false, Fp); --S.ChainDepth;
				}
			}
		}
		void Hit(AZoogiGameMode* G, int32 i, float Dmg, bool bCrit, const FVector2D& From)
		{
			if (!S.Foes.IsValidIndex(i)) return;
			FFoe& F = S.Foes[i]; if (F.Die >= 0.f) return;
			if (bCrit) Dmg *= FMath::FRandRange(1.7f, 2.3f); else Dmg *= FMath::FRandRange(0.85f, 1.15f);
			F.HP -= Dmg; F.Flash = 0.1f; F.Squash = 0.14f;
			if (!S.bQuiet) AddNum(G, FVector(F.P.X, F.P.Y, S.FloorZ + F.R * 2.f + 20.f), Dmg, bCrit);
			if (F.HP <= 0.f) Kill(G, i, From);
			else { FVector2D Out = (F.P - From).GetSafeNormal(); F.V += Out * 520.f; F.Cool = FMath::Max(F.Cool, 0.45f); }
		}
		void AddRing(const FVector2D& C, float R1, float Len, float Dmg, bool bCrit, int32 Depth = 0, bool bFreeze = false) { FRing Rg; Rg.C = C; Rg.R1 = R1; Rg.Len = Len; Rg.Dmg = Dmg; Rg.bCrit = bCrit; Rg.Depth = Depth; Rg.bFreeze = bFreeze; S.Rings.Add(Rg); }
		// ================= b429: the layered combat flourish =================
		void Slow(AZoogiGameMode* G, float Dil, float RealSecs) { SetDil(G, Dil); S.SlowUntil = FPlatformTime::Seconds() + RealSecs; }
		void Go(int32 Ph) { S.Phase = Ph; S.PhT = 0.f; S.SeqStep = 0; S.StepAcc = 0.f; }
		float D0() { return 320.f + 40.f * S.Level; }
		void WaveFx(UWorld* W, const FVector2D& C, float R)
		{
			const FLinearColor Cl = Elem();
			for (int32 k = 0; k < 3; ++k) AZoogiFX::Spawn(W, F3(C, 5.f), Cl.CopyWithNewOpacity(0.85f), R * (0.55f + 0.225f * k), 0.42f + 0.1f * k, true, 6.f);
		}
		void BeamHit(AZoogiGameMode* G, const FVector2D& A, const FVector2D& B, float HalfW, float Dmg)
		{
			const FVector2D Dv = B - A; const float L2 = Dv.SizeSquared(); if (L2 < 1.f) return;
			for (int32 i = 0; i < S.Foes.Num(); ++i)
			{
				const FFoe& F = S.Foes[i]; if (F.Die >= 0.f) continue;
				const float t = FMath::Clamp((float)(FVector2D::DotProduct(F.P - A, Dv) / L2), 0.f, 1.f);
				if (FVector2D::DistSquared(F.P, A + Dv * t) < FMath::Square(HalfW + F.R)) { S.bQuiet = FMath::FRand() > 0.5f; Hit(G, i, Dmg, true, A); S.bQuiet = false; }
			}
		}
		void StartSeq(AZoogiGameMode* G, AZoogiBall* H)
		{
			static const bool bCycle = FParse::Param(FCommandLine::Get(), TEXT("ZoogiFlourishElemCycle"));
			if (bCycle && S.SeqCount > 0) { S.El = (S.El + 1) % NumElem; ApplyElem(); }
			++S.SeqCount;
			Go(PhAnticipate);
			S.SeqC = FVector2D(H->BallLocation()); S.SeqKills0 = S.Kills; S.CurDepth = 0;
			S.Tier = S.Level >= 6 ? 3 : (S.Level >= 3 ? 2 : 1); FParse::Value(FCommandLine::Get(), TEXT("ZoogiFlourishTier="), S.Tier); S.Tier = FMath::Clamp(S.Tier, 1, 3);
			S.SeqR = 860.f * (1.f + 0.3f * S.Lv[CardBurst]) * (1.f + 0.22f * (S.Tier - 1));
			for (FFoe& F : S.Foes) F.bSeq = false;
			S.Invuln = 2.6f; Slow(G, 0.55f, 0.5);
			ZoogiHaptics::Kick(0.35f, G->GetWorld(), TEXT("flourish_gather"));
			Sfx(G, TEXT("Rumble"), 0.6f, 1.4f);
			ZoogiFilm::Begin(FString::Printf(TEXT("flourish_%s"), ElemKey(S.El)), 5.2f);
			UE_LOG(LogZoogi, Log, TEXT("FLOURISH sequence %d: %s tier %d radius %.0f at %.1f s"), S.SeqCount, ElemKey(S.El), S.Tier, S.SeqR, S.T);
		}
		void Expand(AZoogiGameMode* G, const FVector2D& C)
		{	// EXPANSION: the element's own attack leaves the marble
			UWorld* W = G->GetWorld(); const float R = S.SeqR, Dm = D0();
			if (S.El != ElLightning) WaveFx(W, C, R); // (the web wants the dark ground)
			switch (S.El)
			{
			case ElLight:
			{	// expanding luminous rings + radial beams
				AddRing(C, R, 0.5f, Dm, true);
				for (int32 k = 1; k <= 2; ++k) { FSec Sc; Sc.C = C; Sc.Delay = 0.2f * k; Sc.R = R * (1.f - 0.12f * k); Sc.Dmg = Dm * 0.6f; Sc.Depth = 2; S.Secs.Add(Sc); }
				const int32 Nb = 6 + 2 * S.Tier; const float A0 = FMath::FRandRange(0.f, 2.f * PI);
				for (int32 k = 0; k < Nb; ++k) { const float A = A0 + 2.f * PI * k / Nb; const FVector2D E = C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R; AddBolt(F3(C, 45.f), F3(E, 45.f), 0.5f, 0.3f, false); BeamHit(G, C, E, 40.f, Dm * 0.8f); }
				break;
			}
			case ElFire:
			{	// an expanding explosion, then eruptions under the thickest clumps that leave the ground burning
				AddRing(C, R * 0.7f, 0.45f, Dm, true); AZoogiFX::Niagara(W, TEXT("NS_Explosion"), F3(C, 40.f), FRotator::ZeroRotator, 2.2f);
				const int32 Ne = 4 + 2 * S.Tier;
				for (int32 k = 0; k < Ne; ++k)
				{
					int32 j = S.Foes.Num() ? FMath::RandRange(0, S.Foes.Num() - 1) : -1; FVector2D P = C + FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * R * 0.7f;
					if (j >= 0 && S.Foes[j].Die < 0.f && FVector2D::Distance(S.Foes[j].P, C) < R) P = S.Foes[j].P;
					FSec Sc; Sc.C = P; Sc.From = C; Sc.Delay = 0.1f + 0.1f * k; Sc.R = 250.f; Sc.Dmg = Dm * 0.9f; Sc.Depth = 1; S.Secs.Add(Sc);
					if (S.Patches.Num() < 12) { FPatch Pt; Pt.C = P; Pt.R = 170.f; Pt.Life = 2.6f; Pt.Dps = 160.f; Pt.T = -(0.1f + 0.1f * k); S.Patches.Add(Pt); }
				}
				break;
			}
			case ElIce:
			{	// a slow frost wave: it freezes what it touches (they shatter in the chain reaction)
				AddRing(C, R, 0.7f, Dm * 0.3f, false, 0, true);
				if (S.Patches.Num() < 12) { FPatch Pt; Pt.C = C; Pt.R = R * 0.55f; Pt.Life = 3.f; Pt.Slow = 1.f; S.Patches.Add(Pt); }
				Debris(F3(C, 40.f), 26, 900.f, false, 0.5f);
				break;
			}
			case ElEarth:
			{	// the ground fractures: fissures race out, rock flies, aftershocks along each crack
				AddRing(C, R, 0.4f, Dm, true);
				const int32 Nf = 5 + S.Tier; const float A0 = FMath::FRandRange(0.f, 2.f * PI);
				for (int32 k = 0; k < Nf; ++k)
				{
					const float A = A0 + 2.f * PI * k / Nf + FMath::FRandRange(-0.2f, 0.2f); const FVector2D Dr(FMath::Cos(A), FMath::Sin(A));
					AddBolt(F3(C, 4.f), F3(C + Dr * R, 4.f), 1.6f, 0.5f, true);
					for (int32 j = 1; j <= 3; ++j) { FSec Sc; Sc.C = C + Dr * R * (j / 3.f); Sc.From = C; Sc.Delay = 0.12f * j; Sc.R = 200.f; Sc.Dmg = Dm * 0.6f; Sc.Depth = 1; S.Secs.Add(Sc); }
				}
				Debris(F3(C, 20.f), 34, 700.f, true, 1.5f);
				for (FFoe& F : S.Foes) if (F.Die < 0.f && FVector2D::Distance(F.P, C) < R) F.V += (F.P - C).GetSafeNormal() * 700.f;
				break;
			}
			case ElDark: break; // the implosion runs in the tick: everything is dragged in, then the blast
			default:
			{	// LIGHTNING: a short ring, then the bolt jumps minion to minion (in the tick)
				// b429b (Evan's reference, Dec 2: "the electricity appears to propagate between enemies, creating an interconnected network"):
				// the arc runs out from the marble ring by ring, linking every minion it passes into one glowing web that stays lit;
				// each link pops a climbing number and the count ticks up; the whole web detonates outward at the climax
				S.Web.Reset(); S.WebAt = 0; S.WebHit = 0; S.ChainP = C + FVector2D(-170.f, 0.f);
				const float Band = 170.f, Reach = R * 1.45f;
				TArray<TPair<float, int32>> Ord;
				for (int32 j = 0; j < S.Foes.Num(); ++j)
				{
					const FFoe& F = S.Foes[j]; if (F.Die >= 0.f) continue;
					const FVector2D Dv = F.P - C; const float Ds = Dv.Size(); if (Ds > Reach) continue;
					const float An = FMath::Atan2((float)Dv.Y, (float)Dv.X) + PI; // 0 .. 2 pi
					// b429d: the arc seizes each minion onto the nearest ring round the marble, so the links draw nested rings (Evan's reference)
					const float Rg = FMath::Max(1.f, FMath::RoundToFloat(Ds / Band));
					S.Foes[j].Lat = C + (Ds > 1.f ? Dv / Ds : FVector2D(1.f, 0.f)) * (Rg * Band);
					Ord.Add(TPair<float, int32>(Rg * 7.f + An, j)); // ring by ring, round each ring
				}
				Ord.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
				const int32 Cap = FMath::RoundToInt((150.f + 45.f * S.Tier) * S.Density);
				for (int32 k = 0; k < Ord.Num() && k < Cap; ++k) S.Web.Add(Ord[k].Value);
				S.ChainLeft = S.Web.Num();
				break;
			}
			}
		}
		void Climax(AZoogiGameMode* G, AZoogiBall* H, const FVector2D& C)
		{	// CLIMAX: the last wave lands on top of everything still going
			UWorld* W = G->GetWorld(); const float R = S.SeqR * 1.25f, Dm = D0();
			S.CurDepth = 2; if (S.El != ElLightning) AddRing(C, R, 0.4f, Dm * 1.4f, true, 2); // (lightning: the web itself is the last wave)
			WaveFx(W, C, R); AZoogiFX::Niagara(W, ElemBurst(S.El), F3(C, 50.f), FRotator::ZeroRotator, 3.2f);
			AZoogiFX::ShockwaveByMag(W, F3(C, 5.f), 80000.f, nullptr, false, false);
			Debris(F3(C, 40.f), 24, 900.f, S.El == ElEarth, 1.3f);
			switch (S.El)
			{
			case ElLight: AddBolt(F3(C, 0.f), F3(C, 2600.f), 0.6f, 1.3f, false); break; // a pillar of light
			case ElFire: for (int32 k = 0; k < 3; ++k) { const float A = 2.f * PI * k / 3.f; AZoogiFX::Niagara(W, TEXT("NS_Explosion"), F3(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R * 0.45f, 40.f), FRotator::ZeroRotator, 1.8f); } break;
			case ElIce: for (FFoe& F : S.Foes) if (F.Die < 0.f && F.Slow > 0.f && F.Fuse < 0.f) F.Fuse = FMath::FRandRange(0.f, 0.25f); break; // whatever is still frozen shatters at once
			case ElEarth: Debris(F3(C, 20.f), 40, 1100.f, true, 1.8f); break;
			case ElDark: { FSec Sc; Sc.C = C; Sc.Delay = 0.16f; Sc.R = R * 0.7f; Sc.Dmg = Dm; Sc.Depth = 2; S.Secs.Add(Sc); break; }
			default:
			{	// the web detonates from the marble outward, then a storm of strikes from above
				for (FFoe& F : S.Foes) if (F.Die < 0.f && F.bSeq && F.Fuse < 0.f) F.Fuse = 0.02f + 0.5f * FMath::Clamp((float)FVector2D::Distance(F.P, C) / (S.SeqR * 1.45f), 0.f, 1.f);
				for (FBolt& Bt : S.Bolts) if (!Bt.bJag) { Bt.Life = FMath::Min(Bt.Life, Bt.T + 0.55f); Bt.W *= 1.8f; } // the links flare and burn out
				int32 N = 8 + 4 * S.Tier;
				for (int32 i = 0; i < S.Foes.Num() && N > 0; ++i) { const FFoe& F = S.Foes[i]; if (F.Die >= 0.f || FMath::FRand() > 0.35f) continue; AddBolt(F3(F.P, 1500.f), F3(F.P, F.R), 0.22f, 0.22f, true); Hit(G, i, Dm * 1.2f, true, C); --N; }
				break;
			}
			}
			if (H) H->PulseCore(1.f);
			if (AZoogiPlayerController* PC = Cast<AZoogiPlayerController>(W->GetFirstPlayerController())) PC->OnImpact(1.f);
			S.Shake = 1.4f; Slow(G, 0.3f, 0.1); ZoogiHaptics::Rumble(0.5f, 1.f, W, TEXT("flourish_climax"));
			Sfx(G, TEXT("CritBoom"), 0.9f, 0.75f); ZoogiFilm::Mark(TEXT("flourish_climax"));
		}
		void TickSeq(AZoogiGameMode* G, AZoogiBall* H, float RealDt, float Dt)
		{
			UWorld* W = G->GetWorld();
			if (H) S.SeqC = FVector2D(H->BallLocation());
			const FVector2D C = S.SeqC; const FVector HL = H ? H->BallLocation() : F3(C, 50.f);
			S.PhT += RealDt; S.StepAcc += RealDt;
			switch (S.Phase)
			{
			case PhAnticipate:
			{	// ANTICIPATION: the element gathers on the marble
				if (S.StepAcc > 0.07f)
				{
					S.StepAcc = 0.f; const float k = FMath::Clamp(S.PhT / 0.5f, 0.f, 1.f);
					AZoogiFX::Spawn(W, F3(C, 5.f), Elem().CopyWithNewOpacity(0.7f), 460.f - 360.f * k, 0.22f, true, 8.f, H);
					for (int32 m = 0; m < 4 && S.Debs.Num() < 260; ++m)
					{	// motes streaming in
						const float A = FMath::FRandRange(0.f, 2.f * PI), Rd = FMath::FRandRange(300.f, 520.f); const FVector Dr(FMath::Cos(A), FMath::Sin(A), 0.f);
						FDeb D; D.P = HL + Dr * Rd + FVector(0, 0, FMath::FRandRange(0.f, 120.f)); D.V = -Dr * (Rd / 0.28f) + FVector(0, 0, 420.f); D.Life = 0.28f; D.Sc = 0.09f; S.Debs.Add(D);
					}
				}
				for (FFoe& F : S.Foes) if (F.Die < 0.f) { const FVector2D To = C - F.P; const float Ds = To.Size(); if (Ds < 560.f && Ds > 1.f) F.V += To / Ds * (S.El == ElDark ? 900.f : 240.f) * Dt; }
				if (S.PhT >= 0.5f) Go(PhActivate);
				break;
			}
			case PhActivate:
			{	// ACTIVATION: the flash that announces it
				if (S.SeqStep == 0)
				{
					S.SeqStep = 1;
					AZoogiFX::Spawn(W, HL, FLinearColor(1.f, 1.f, 1.f, 0.95f), 300.f, 0.25f, false, 13.f);
					AZoogiFX::Niagara(W, ElemBurst(S.El), HL, FRotator::ZeroRotator, 2.6f);
					if (H) H->PulseCore(1.f);
					if (AZoogiPlayerController* PC = Cast<AZoogiPlayerController>(W->GetFirstPlayerController())) PC->OnImpact(1.f);
					S.Shake = 1.f; ZoogiHaptics::Rumble(0.3f, 1.f, W, TEXT("flourish_activate"));
					Sfx(G, TEXT("CritBoom"), 0.8f, 0.95f);
					G->BigText = ElemName(S.El); G->BigColor = Elem(); G->BigAge = 0.f;
					S.BurstAt = W->GetTimeSeconds(); Slow(G, 0.25f, 0.12);
					ZoogiFilm::Mark(TEXT("flourish_activate"));
					if (S.Shots++ < 3) G->TakeShotDelayed(FString::Printf(TEXT("flourish_burst_%d"), S.Shots), 0.12f);
				}
				if (S.PhT >= 0.12f) { Go(PhExpand); Expand(G, C); }
				break;
			}
			case PhExpand:
			{
				if (S.El == ElDark)
				{	// IMPLOSION: dragged to the centre, then blown back out
					if (S.PhT < 0.5f)
					{
						for (FFoe& F : S.Foes) if (F.Die < 0.f) { const FVector2D To = C - F.P; const float Ds = To.Size(); if (Ds < S.SeqR * 1.25f && Ds > 40.f) F.V = FMath::Lerp(F.V, To / Ds * 1150.f, FMath::Min(1.f, Dt * 9.f)); }
						if (S.StepAcc > 0.09f) { S.StepAcc = 0.f; AZoogiFX::Spawn(W, F3(C, 5.f), Elem().CopyWithNewOpacity(0.8f), S.SeqR * (1.f - S.PhT / 0.5f) + 80.f, 0.2f, true, 9.f); }
					}
					else if (S.SeqStep == 0)
					{
						S.SeqStep = 1; AddRing(C, S.SeqR, 0.25f, D0() * 1.5f, true); WaveFx(W, C, S.SeqR);
						AZoogiFX::Spawn(W, HL, FLinearColor(1.f, 1.f, 1.f, 0.9f), 340.f, 0.25f, false, 12.f); S.Shake = FMath::Max(S.Shake, 1.1f); ZoogiHaptics::Kick(0.8f, W, TEXT("implosion_blast")); Sfx(G, TEXT("CritBoom"), 0.8f, 0.6f);
					}
				}
				else if (S.El == ElLightning && S.WebAt < S.Web.Num() && S.StepAcc > 0.03f)
				{	// the arc links the next minions of the spiral (the whole web is drawn in about 0.9 s whatever its size)
					S.StepAcc = 0.f;
					const int32 Per = FMath::Max(2, FMath::CeilToInt(S.Web.Num() / 28.f));
					for (int32 n = 0; n < Per && S.WebAt < S.Web.Num(); ++n)
					{
						const int32 j = S.Web[S.WebAt++]; if (!S.Foes.IsValidIndex(j) || S.Foes[j].Die >= 0.f) continue;
						FFoe& F = S.Foes[j]; const FVector2D To = F.Lat;
						AddBolt(F3(S.ChainP, 46.f), F3(To, 46.f), 2.4f, 0.11f, false); // the link stays lit until the detonation
						F.bSeq = true; F.Squash = 0.14f; F.Slow = FMath::Max(F.Slow, 2.6f); F.V *= 0.2f; // held in the web
						++S.WebHit;
						if (S.WebHit % FMath::Max(1, S.Web.Num() / 40) == 0) AddNum(G, FVector(To.X, To.Y, S.FloorZ + F.R * 2.f + 20.f), 180.f + 3.f * S.WebHit * (1.f + 0.2f * S.Level), true);
						S.ChainP = To;
					}
					S.ChainLeft = S.Web.Num() - S.WebAt;
					G->BigText = FString::Printf(TEXT("CHAIN REACTION x%d"), S.WebHit); G->BigColor = Elem(); G->BigAge = 0.25f;
					S.Shake = FMath::Max(S.Shake, 0.3f);
					if (S.SfxAcc <= 0.f) { S.SfxAcc = 0.05f; Sfx(G, TEXT("Zap"), 0.5f, 0.9f + 0.9f * (float)S.WebAt / FMath::Max(1, S.Web.Num())); ZoogiHaptics::Kick(0.25f, W, TEXT("web_link")); }
				}
				if (S.PhT >= (S.El == ElLightning ? 1.05f : 0.75f)) Go(PhChain);
				break;
			}
			case PhChain:
			{	// CHAIN REACTION: the secondary pops are already queued by the knockouts; ice shatters outward from the marble
				if (S.SeqStep == 0)
				{
					S.SeqStep = 1;
					if (S.El == ElIce) for (FFoe& F : S.Foes) if (F.Die < 0.f && F.Slow > 0.f) F.Fuse = 0.05f + 0.55f * FMath::Clamp((float)FVector2D::Distance(F.P, C) / S.SeqR, 0.f, 1.f);
					if (S.El == ElLightning)
					{	// a second pulse races round the finished web
						ZoogiFilm::Mark(FString::Printf(TEXT("web_complete %d targets"), S.WebHit));
						AZoogiFX::Spawn(W, F3(C, 5.f), Elem().CopyWithNewOpacity(0.35f), S.SeqR * 1.3f, 0.5f, true, 4.f);
						Sfx(G, TEXT("AwakenCharge"), 0.7f, 1.3f);
					}
					ZoogiFilm::Mark(TEXT("flourish_chain"));
				}
				if (S.PhT >= (S.El == ElLightning ? 0.45f : 0.7f)) { Go(PhClimax); Climax(G, H, C); }
				break;
			}
			case PhClimax:
				if (S.PhT >= (S.El == ElLightning ? 0.75f : 0.45f))
				{
					const int32 N = S.Kills - S.SeqKills0;
					G->BigText = FString::Printf(TEXT("x%d KNOCKOUTS"), N); G->BigColor = FLinearColor(1.f, 0.84f, 0.29f); G->BigAge = 0.f;
					UE_LOG(LogZoogi, Log, TEXT("FLOURISH sequence %d done: %d knocked out"), S.SeqCount, N);
					Go(PhRecover);
				}
				break;
			default: // RECOVERY: the particles fade, the camera settles, the momentum starts again
				if (S.PhT >= 0.9f) { S.Phase = PhNone; S.Momentum = 0.18f; S.CurDepth = 0; for (FFoe& F : S.Foes) F.bSeq = false; }
				break;
			}
		}
		void Proc(AZoogiGameMode* G, int32 i, const FVector2D& From, const FVector2D& Vel)
		{	// a fast collision at high momentum sets off the element's small secondary effect
			if (!S.Foes.IsValidIndex(i)) return;
			const FVector2D P = S.Foes[i].P; S.ProcCool = 0.35f;
			switch (S.El)
			{
			case ElLight: { const FVector2D Dr = Vel.GetSafeNormal(), E = P + Dr * 520.f; AddBolt(F3(P, 45.f), F3(E, 45.f), 0.18f, 0.16f, false); BeamHit(G, P, E, 30.f, 80.f); break; }
			case ElFire: if (S.Patches.Num() < 12) { FPatch Pt; Pt.C = P; Pt.R = 110.f; Pt.Life = 1.6f; Pt.Dps = 140.f; S.Patches.Add(Pt); } break;
			case ElIce: for (FFoe& F : S.Foes) if (F.Die < 0.f && FVector2D::DistSquared(F.P, P) < 190.f * 190.f) F.Slow = FMath::Max(F.Slow, 1.4f); break;
			case ElEarth: AddRing(P, 180.f, 0.18f, 90.f, false); Debris(F3(P, 10.f), 5, 420.f, true, 1.2f); break;
			case ElDark: for (FFoe& F : S.Foes) if (F.Die < 0.f) { const FVector2D To = P - F.P; const float Ds = To.Size(); if (Ds < 260.f && Ds > 1.f) F.V += To / Ds * 600.f; } break;
			default:
				for (int32 k = 0, Last = i; k < 2; ++k)
				{
					int32 Best = -1; float Bd = 300.f * 300.f;
					for (int32 j = 0; j < S.Foes.Num(); ++j) { if (j == i || j == Last || S.Foes[j].Die >= 0.f) continue; const float D = FVector2D::DistSquared(S.Foes[j].P, P); if (D < Bd) { Bd = D; Best = j; } }
					if (Best < 0) break;
					AddBolt(F3(P, 40.f), F3(S.Foes[Best].P, 40.f), 0.16f, 0.12f, true); Hit(G, Best, 70.f, false, From); Last = Best;
				}
				break;
			}
		}
		void OpenCards(AZoogiGameMode* G)
		{
			TArray<int32> Pool; for (int32 k = 0; k < NumCards; ++k) Pool.Add(k);
			for (int32 k = 0; k < 3; ++k) { const int32 j = FMath::RandRange(0, Pool.Num() - 1); S.Pick[k] = Pool[j]; Pool.RemoveAtSwap(j); }
			S.bCards = true; S.CardAt = FPlatformTime::Seconds(); S.SlowUntil = 0.0;
			SetDil(G, 0.03f); Sfx(G, TEXT("UiConfirm"), 0.9f); G->BigAge = 99.f;
			UE_LOG(LogZoogi, Log, TEXT("FLOURISH level %d: cards %s / %s / %s"), S.Level, GCardName[S.Pick[0]], GCardName[S.Pick[1]], GCardName[S.Pick[2]]);
			if (S.Level <= 3) G->TakeShotDelayed(FString::Printf(TEXT("flourish_cards_%d"), S.Level), 0.02f);
		}
		void PickCard(AZoogiGameMode* G, int32 k)
		{
			if (!S.bCards || k < 0 || k > 2) return;
			const int32 Id = S.Pick[k]; ++S.Lv[Id];
			if (Id == CardDash) { ++S.DashMax; ++S.Dash; }
			S.bCards = false; SetDil(G, 1.f); S.Invuln = FMath::Max(S.Invuln, 0.8f);
			G->BigText = GCardName[Id]; G->BigColor = FLinearColor(1.f, 0.84f, 0.29f); G->BigAge = 0.f;
			Sfx(G, TEXT("Score"), 0.8f, 1.2f);
			UE_LOG(LogZoogi, Log, TEXT("FLOURISH card picked: %s (now level %d)"), GCardName[Id], S.Lv[Id]);
		}
		bool SpawnFoe(AZoogiGameMode* G, const FVector2D& Avoid)
		{
			const FVector2D C = Ctr(G); const float R = Rk(G);
			for (int32 t = 0; t < 8; ++t)
			{
				const float A = FMath::FRandRange(0.f, 2.f * PI); const FVector2D D(FMath::Cos(A), FMath::Sin(A));
				for (float K = 0.9f; K > 0.35f; K -= 0.12f)
				{
					const FVector2D P = C + D * R * K;
					if (G->Arena && G->Arena->IsOffCourt(P)) continue;
					if (FVector2D::Distance(P, Avoid) < 520.f) break;
					FFoe F; F.P = P; F.Ph = FMath::FRandRange(0.f, 6.f);
					F.bBrute = S.Kills > S.Goal * 0.3f && FMath::FRand() < 0.1f;
					F.R = F.bBrute ? 52.f : FMath::FRandRange(30.f, 37.f); F.HP = F.bBrute ? 420.f : 100.f; F.Speed = F.bBrute ? 190.f : FMath::FRandRange(230.f, 330.f) + FMath::Min(90.f, S.T * 0.8f);
					S.Foes.Add(F); return true;
				}
			}
			return false;
		}
		void Finish(AZoogiGameMode* G)
		{
			S.bWon = true;
			const int32 Hi = G->Royale.HumanIndex;
			for (int32 i = 0; i < G->Royale.P.Num(); ++i) if (i != Hi && G->Royale.P[i].Place == 0) G->Royale.P[i].Place = 2;
			SetDil(G, 1.f);
			G->RoyaleFinish();
			G->BigText = TEXT("FLOURISH COMPLETE!"); G->Banner = TEXT("FLOURISH COMPLETE!"); G->BigColor = FLinearColor(1.f, 0.84f, 0.29f); G->BigAge = 0.f;
			UE_LOG(LogZoogi, Log, TEXT("FLOURISH clear: %d knocked out in %.1f s, level %d"), S.Kills, S.T, S.Level);
		}
		void FillHud(AZoogiGameMode* G)
		{
			FHudData& H = S.Hud;
			H.Momentum = S.Momentum; H.Xp01 = S.XpNeed > 0 ? FMath::Clamp((float)S.Xp / S.XpNeed, 0.f, 1.f) : 0.f; H.DashRegen01 = FMath::Clamp(S.DashRegen / 1.5f, 0.f, 1.f);
			H.Kills = S.Kills; H.Goal = S.Goal; H.Level = S.Level; H.Dash = S.Dash; H.DashMax = S.DashMax; H.bCards = S.bCards;
			H.CardAge = S.bCards ? (float)(FPlatformTime::Seconds() - S.CardAt) : 0.f;
			H.BurstAge = (G->GetWorld() ? G->GetWorld()->GetTimeSeconds() - S.BurstAt : 99.f);
			for (int32 k = 0; k < 3; ++k) { H.CardName[k] = GCardName[S.Pick[k]]; H.CardDesc[k] = GCardDesc[S.Pick[k]]; H.CardTier[k] = GCardTier[S.Pick[k]]; }
		}
	}

	void Arm(int32 Goal) { S.ArmGoal = FMath::Max(0, Goal); if (S.ArmGoal == 0) Clear(); }
	bool On() { return S.bOn; }
	void Clear()
	{
		if (AActor* A = S.Actor.Get()) A->Destroy();
		if (S.bOn && S.G.IsValid()) SetDil(S.G.Get(), 1.f);
		const int32 Keep = S.ArmGoal; S = FState(); S.ArmGoal = Keep;
	}
	void OnStart(AZoogiGameMode* G)
	{
		Clear();
		if (!G || S.ArmGoal <= 0) return;
		S.bOn = true; S.G = G; S.Goal = S.ArmGoal;
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiFlourishGoal="), S.Goal);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiFlourishMax="), S.Max);
		S.FloorZ = G->RoyaleFloorZ;
		S.El = ElemFor(G); S.LastReal = FPlatformTime::Seconds(); // b429: this Zoogi's element
		Build(G);
		G->BigText = TEXT("MOMENTUM FLOURISH"); G->BigColor = Elem(); G->BigAge = 0.f;
		UE_LOG(LogZoogi, Log, TEXT("FLOURISH start: knock out %d, up to %d minions at once, floor %.0f"), S.Goal, S.Max, S.FloorZ);
	}
	float SpeedMul(const AZoogiGameMode* G, int32 Idx) { if (!S.bOn || !G) return 1.f; return Idx == G->Royale.HumanIndex ? 1.25f + 0.4f * S.Momentum + 0.12f * S.Lv[CardSpeed] : 1.1f; }
	float AccelMul(const AZoogiGameMode* G, int32 Idx) { if (!S.bOn || !G) return 1.f; return Idx == G->Royale.HumanIndex ? 1.6f : 1.2f; }

	// b429c (Evan Dec 2: "For momentum mode no joystick control just tap to momentum dash in that direction and point if possible"):
	// a tap anywhere dashes the marble at that spot on the court and it rolls on to it. No stick, no DASH button. A dash charge makes
	// it a POWER dash (faster, shielded); with no charge it is still a dash.
	void DashAt(AZoogiGameMode* G, FVector2D T)
	{
		if (!S.bOn || !G || S.bCards || G->Royale.Step != EZoogiRoyaleStep::Fight) return;
		AZoogiBall* H = Human(G); if (!H || !H->Sphere) return;
		const FVector HL = H->BallLocation(); const FVector2D H2(HL), C = Ctr(G);
		const float Rm = Rk(G) * 0.92f; if (FVector2D::Distance(T, C) > Rm) T = C + (T - C).GetSafeNormal() * Rm; // never aim off the court
		FVector2D D = T - H2; const float Dist = D.Size(); if (Dist < 30.f) return;
		D /= Dist;
		const bool bPower = S.Dash > 0;
		float Sp = FMath::Min(bPower ? 2300.f : 1750.f, FMath::Max(800.f, Dist * 3.4f)); // a short tap = a short hop
		for (float Dd = 120.f; Dd <= 760.f; Dd += 80.f) if (G->RoyaleDanger(H2 + D * Dd)) { Sp = FMath::Clamp(Dd * 2.6f, 500.f, Sp); break; } // edge brake
		S.DashT = FMath::Clamp(Dist / Sp, 0.16f, 0.36f);
		if (bPower) { --S.Dash; S.Invuln = FMath::Max(S.Invuln, 0.4f); S.Momentum = FMath::Min(1.f, S.Momentum + 0.035f); }
		S.Goal2 = T; S.bGoal = true;
		H->Sphere->WakeRigidBody();
		H->Sphere->SetPhysicsLinearVelocity(FVector(D.X, D.Y, 0.f) * Sp + FVector(0.f, 0.f, 30.f));
		H->AimYaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
		AZoogiFX::Spawn(G->GetWorld(), FVector(HL.X, HL.Y, S.FloorZ + 4.f), Elem().CopyWithNewOpacity(0.85f), bPower ? 170.f : 110.f, 0.28f, true, 8.f);
		AZoogiFX::Spawn(G->GetWorld(), FVector(T.X, T.Y, S.FloorZ + 4.f), FLinearColor(1.f, 1.f, 1.f, 0.8f), 70.f, 0.35f, true, 7.f); // where you tapped
		Sfx(G, TEXT("Dash"), bPower ? 0.8f : 0.5f, bPower ? 1.1f : 1.35f);
		if (bPower) ZoogiHaptics::Kick(0.3f, G->GetWorld(), TEXT("power_dash"));
	}
	void DashTap(AZoogiGameMode* G)
	{	// Space / gamepad: straight ahead
		if (!S.bOn || !G) return;
		AZoogiBall* H = Human(G); if (!H) return;
		const FVector HV = H->GetBallVelocity(); FVector2D D(HV.X, HV.Y);
		if (D.Size() < 1.f) { const float Y = FMath::DegreesToRadians(H->AimYaw); D = FVector2D(FMath::Cos(Y), FMath::Sin(Y)); }
		DashAt(G, FVector2D(H->BallLocation()) + D.GetSafeNormal() * 650.f);
	}
	FBox2D CardRect(int32 i, const FVector2D& View)
	{
		const bool bPort = View.Y > View.X;
		const float U = FMath::Min(View.X, View.Y) / 1080.f;
		const float Cw = (bPort ? 300.f : 330.f) * U, Ch = (bPort ? 430.f : 470.f) * U, Gap = (bPort ? 18.f : 36.f) * U;
		const float X0 = View.X * 0.5f - (3.f * Cw + 2.f * Gap) * 0.5f + i * (Cw + Gap), Y0 = View.Y * 0.5f - Ch * 0.5f;
		return FBox2D(FVector2D(X0, Y0), FVector2D(X0 + Cw, Y0 + Ch));
	}
	bool Tap(AZoogiGameMode* G, const FVector2D& Pt, const FVector2D& View)
	{
		if (!S.bOn || !G) return false;
		if (S.bCards)
		{
			if (FPlatformTime::Seconds() - S.CardAt > 0.35) for (int32 k = 0; k < 3; ++k) if (CardRect(k, View).IsInside(Pt)) { PickCard(G, k); break; }
			return true;
		}
		if (G->Royale.Step == EZoogiRoyaleStep::Fight)
		{	// b429c: the tapped point on the court
			APlayerController* PC = G->GetWorld() ? G->GetWorld()->GetFirstPlayerController() : nullptr; FVector O, Dr;
			if (PC && PC->DeprojectScreenPositionToWorld(Pt.X, Pt.Y, O, Dr) && Dr.Z < -0.05f) { const FVector P = O + Dr * ((S.FloorZ + 40.f - O.Z) / Dr.Z); DashAt(G, FVector2D(P)); }
			return true; // the whole screen is the dash (no stick)
		}
		return false;
	}
	bool Drive(AZoogiGameMode* G, int32 Idx, FVector2D& Move)
	{
		if (!S.bOn || !G || !G->Balls.IsValidIndex(Idx) || !G->Balls[Idx]) return false;
		const bool bHuman = Idx == G->Royale.HumanIndex;
		const FVector L3 = G->Balls[Idx]->BallLocation(); const FVector2D L(L3);
		if (bHuman)
		{	// b429c: no stick - the marble rolls on to the tapped point, then coasts
			Move = FVector2D::ZeroVector;
			if (S.bGoal) { const FVector2D To = S.Goal2 - L; if (To.Size() < 110.f) S.bGoal = false; else Move = To.GetSafeNormal(); }
			if (!Auto()) return true;
		}
		// roll at the thickest part of the swarm (the average of the 8 nearest minions)
		TArray<TPair<float, int32>> Near;
		for (int32 j = 0; j < S.Foes.Num(); ++j) if (S.Foes[j].Die < 0.f) Near.Add(TPair<float, int32>(FVector2D::DistSquared(S.Foes[j].P, L), j));
		Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
		FVector2D T = Ctr(G); const int32 N = FMath::Min(8, Near.Num());
		if (N > 0) { T = FVector2D::ZeroVector; for (int32 k = 0; k < N; ++k) T += S.Foes[Near[k].Value].P; T /= N; }
		FVector2D D = (T - L).GetSafeNormal();
		if (bHuman) { S.AutoTurn += 0.016f; D = D.GetRotated(35.f * FMath::Sin(S.AutoTurn * 2.2f)); } // weave: direction changes keep the momentum up
		if (D.IsNearlyZero()) D = (Ctr(G) - L).GetSafeNormal();
		if (G->RoyaleDanger(L + D * 260.f)) D = (Ctr(G) - L).GetSafeNormal();
		if (!bHuman) Move = D * 0.85f;
		else if (!S.bCards && (S.AutoDash -= 0.016f) <= 0.f) { S.AutoDash = FMath::FRandRange(0.45f, 0.9f); DashAt(G, L + D * FMath::FRandRange(380.f, 760.f)); } // the test bot plays by taps too
		return true;
	}

	void Tick(AZoogiGameMode* G, float Dt)
	{
		if (!S.bOn || !G || !G->GetWorld()) return;
		UWorld* W = G->GetWorld();
		const float Now = W->GetTimeSeconds();
		// b429: real time (the flourish uses slow motion), the frame-time watch and the camera
		const double RealNow = FPlatformTime::Seconds(); const float RealDt = FMath::Clamp((float)(RealNow - S.LastReal), 0.f, 0.1f); S.LastReal = RealNow;
		S.FrameAvg = FMath::Lerp(S.FrameAvg, RealDt, 0.05f);
		S.Density = FMath::Clamp(1.f - (S.FrameAvg - 0.022f) / 0.02f * 0.55f, 0.45f, 1.f); // slower frames = fewer particles
		S.Shake = FMath::Max(0.f, S.Shake - RealDt * 2.2f);
		{
			int32 Alive = 0; for (const FFoe& F : S.Foes) if (F.Die < 0.f) ++Alive;
			float Want = 0.84f + 0.2f * FMath::Clamp((float)Alive / FMath::Max(1, S.Max), 0.f, 1.f) + 0.1f * S.Momentum; // close in normal play, wider with the crowd
			if (S.Phase == PhAnticipate) Want = 1.22f;
			else if (S.Phase >= PhActivate && S.Phase <= PhClimax) Want = 1.42f + 0.16f * S.Tier; // the elevated wide view for the attack
			S.Zoom = FMath::FInterpTo(S.Zoom, Want, RealDt, Want > S.Zoom ? 3.4f : 1.7f);
			const float DimWant = (S.Phase >= PhAnticipate && S.Phase <= PhClimax) ? S.SeqR * 1.7f : 0.f; // spreads from the marble, drains back in the recovery
			S.DimR = FMath::FInterpTo(S.DimR, DimWant, RealDt, DimWant > S.DimR ? 5.f : 3.f);
		}
		S.Nums.RemoveAll([Now](const FNum& N) { return Now - N.Born > 0.95f; });
		if (S.SlowUntil > 0.0 && FPlatformTime::Seconds() >= S.SlowUntil) { S.SlowUntil = 0.0; if (!S.bCards) SetDil(G, 1.f); }
		if (G->Royale.Step == EZoogiRoyaleStep::Over)
		{
			if (!S.bOverSeen)
			{
				S.bOverSeen = true; S.bCards = false; SetDil(G, 1.f);
				if (!S.bWon) { G->BigText = TEXT("OVERRUN!"); G->Banner = TEXT("OVERRUN!"); G->BigColor = FLinearColor(1.f, 0.3f, 0.3f); G->BigAge = 0.f; UE_LOG(LogZoogi, Log, TEXT("FLOURISH failed: %d / %d knocked out"), S.Kills, S.Goal); }
			}
			for (int32 i = S.Foes.Num() - 1; i >= 0; --i) { FFoe& F = S.Foes[i]; if (S.bWon && F.Die < 0.f && FMath::FRand() < Dt * 6.f) F.Die = 0.f; if (F.Die >= 0.f && (F.Die += Dt) > 0.16f) S.Foes.RemoveAtSwap(i); }
			FillHud(G); Render(G); return;
		}
		if (G->Royale.Step != EZoogiRoyaleStep::Fight) { FillHud(G); Render(G); return; }
		if (!S.bFightSeen) { S.bFightSeen = true; G->BigText = TEXT("ROLL!"); G->BigColor = Elem(); G->BigAge = 0.f; }
		if (S.bCards)
		{	// the skill cards are up: the world waits (tap a card; the bot / a 14 s timeout takes the middle one)
			const double Up = FPlatformTime::Seconds() - S.CardAt;
			if ((Auto() && Up > 1.5) || Up > 14.0) PickCard(G, 1);
			FillHud(G); Render(G); return;
		}
		S.T += Dt;
		S.ProcCool = FMath::Max(0.f, S.ProcCool - Dt);
		S.Fx = FMath::Min(6.f, S.Fx + Dt * 14.f); S.SfxAcc -= Dt; S.Invuln = FMath::Max(0.f, S.Invuln - Dt); S.ShardAng += Dt * 4.2f;
		AZoogiBall* H = Human(G);
		const int32 Hi = G->Royale.HumanIndex;
		const FVector HL = H ? H->BallLocation() : FVector(Ctr(G), S.FloorZ + 50.f), HV = H ? H->GetBallVelocity() : FVector::ZeroVector;
		const FVector2D H2(HL), HV2(HV);
		const float Speed = HV2.Size(), Sp01 = FMath::Clamp((Speed - 350.f) / 900.f, 0.f, 1.f);
		const float Gain = 1.f + 0.25f * S.Lv[CardKeeper], Decay = 1.f / (1.f + 0.6f * S.Lv[CardKeeper]);
		// b429: rapid direction changes - a hard turn on the stick swings the roll round instead of fighting it to a stop
		if (H && H->Sphere && Speed > 380.f && S.DashT <= 0.f)
		{
			const FVector2D Mv = S.bGoal ? (S.Goal2 - H2).GetSafeNormal() : FVector2D::ZeroVector;
			if (Mv.Size() > 0.35f)
			{
				const FVector2D Wd = Mv.GetSafeNormal(), Vd = HV2 / Speed;
				if (FVector2D::DotProduct(Wd, Vd) < 0.25f) { const FVector2D Nv = FMath::Lerp(HV2, Wd * Speed * 0.9f, FMath::Min(1.f, Dt * 7.f)); H->Sphere->SetPhysicsLinearVelocity(FVector(Nv.X, Nv.Y, HV.Z)); }
			}
		}
		// ---- the dash
		const bool bWasDash = S.DashT > 0.f;
		S.DashT = FMath::Max(0.f, S.DashT - Dt);
		if (bWasDash && S.DashT <= 0.f && S.Lv[CardAfter] > 0 && H)
		{
			AddRing(H2, 300.f + 60.f * S.Lv[CardAfter], 0.28f, 150.f + 40.f * S.Lv[CardAfter], false);
			AZoogiFX::Spawn(W, FVector(HL.X, HL.Y, S.FloorZ + 4.f), Elem().CopyWithNewOpacity(0.8f), 300.f + 60.f * S.Lv[CardAfter], 0.3f, true, 9.f);
		}
		if (S.Dash < S.DashMax) { S.DashRegen += Dt; if (S.DashRegen >= 1.5f) { S.DashRegen = 0.f; ++S.Dash; } } else S.DashRegen = 0.f;
		// ---- momentum: speed fills it, standing still drains it; full = the burst
		if (H)
		{
			static const bool bFast = FParse::Param(FCommandLine::Get(), TEXT("ZoogiFlourishFast"));
			if (S.Phase == PhNone)
			{
				S.Momentum += Dt * 0.04f * Sp01 * Gain * (bFast ? 3.f : 1.f);
				if (Speed < 300.f) S.Momentum -= Dt * 0.1f * Decay;
				S.Momentum = FMath::Clamp(S.Momentum, 0.f, 1.f);
			}
			else S.Momentum = S.Phase == PhRecover ? FMath::Max(0.18f, 1.f - S.PhT / 0.9f) : 1.f; // held full while the flourish plays
			if (S.Phase == PhNone && S.Momentum >= 1.f) StartSeq(G, H); // b429: the layered flourish (was one burst)
			else if (S.Phase == PhNone && S.Momentum > 0.72f && (S.GatherAcc += Dt) > 0.24f)
			{	// energy accumulation: purple rings closing in on the marble
				S.GatherAcc = 0.f;
				AZoogiFX::Spawn(W, FVector(HL.X, HL.Y, S.FloorZ + 5.f), Elem().CopyWithNewOpacity(0.6f), 210.f - 120.f * (S.Momentum - 0.72f) / 0.28f, 0.26f, true, 7.f, H);
			}
			// the streak behind a fast marble
			if (Speed > 420.f || S.DashT > 0.f) // b429: the streak starts sooner
			{
				if (S.Trails.Num() == 0 || FVector::Dist(S.Trails.Last().P, FVector(HL.X, HL.Y, S.FloorZ + 14.f)) > 26.f) { FTrail Tp; Tp.P = FVector(HL.X, HL.Y, S.FloorZ + 14.f); Tp.bDash = S.DashT > 0.f; S.Trails.Add(Tp); }
			}
		}
		if (S.Phase != PhNone) TickSeq(G, H, RealDt, Dt);
		for (int32 i = S.Trails.Num() - 1; i >= 0; --i) if ((S.Trails[i].T += Dt) > 0.6f) S.Trails.RemoveAt(i);
		if (S.Trails.Num() > 90) S.Trails.RemoveAt(0, S.Trails.Num() - 90);
		// ---- the swarm converges
		{
			int32 Alive = 0; for (const FFoe& F : S.Foes) if (F.Die < 0.f) ++Alive;
			if (!S.bSwarmIn) { S.bSwarmIn = true; S.SpawnAcc = 110.f; } // the opening swarm
			S.SpawnAcc += Dt * FMath::Min(16.f, 9.f + 0.05f * S.T);
			while (S.SpawnAcc >= 1.f) { S.SpawnAcc -= 1.f; if (Alive < S.Max && Alive + S.Kills < S.Goal + 40) { if (SpawnFoe(G, H2)) ++Alive; } }
		}
		const FVector2D C0 = Ctr(G);
		for (int32 i = 0; i < S.Foes.Num(); ++i)
		{
			FFoe& F = S.Foes[i];
			if (F.Die >= 0.f) continue;
			F.Cool = FMath::Max(0.f, F.Cool - Dt); F.Flash = FMath::Max(0.f, F.Flash - Dt);
			F.Squash = FMath::Max(0.f, F.Squash - Dt); F.Slow = FMath::Max(0.f, F.Slow - Dt);
			if (F.Fuse >= 0.f && (F.Fuse -= Dt) < 0.f)
			{	// b429: a frozen minion shatters (the cascade runs outward, never all at once)
				F.Fuse = -1.f; Debris(F3(F.P, F.R), 6, 520.f, false, 1.2f); S.CurDepth = 1; S.bQuiet = FMath::FRand() > 0.5f; Hit(G, i, 99999.f, true, C0); S.bQuiet = false; S.CurDepth = 0;
				if (S.SfxAcc <= 0.f) { S.SfxAcc = 0.05f; Sfx(G, S.El == ElLightning ? TEXT("Zap") : TEXT("RockShatter"), 0.35f, 1.7f + 0.4f * FMath::FRand()); }
				continue;
			}
			if (F.bSeq && S.El == ElLightning && S.Phase != PhNone) { F.P = FMath::Vector2DInterpTo(F.P, F.Lat, Dt, 10.f); F.V = FVector2D::ZeroVector; continue; } // held on its ring of the web
			const FVector2D To = (H ? H2 : C0) - F.P; const float Dist = To.Size();
			const FVector2D Want = Dist > 1.f ? To / Dist * F.Speed * (F.Slow > 0.f ? 0.12f : 1.f) : FVector2D::ZeroVector;
			F.V = FMath::Lerp(F.V, Want, FMath::Min(1.f, Dt * 4.f));
			for (int32 j = i + 1; j < S.Foes.Num(); ++j)
			{
				FFoe& O = S.Foes[j]; if (O.Die >= 0.f) continue;
				const FVector2D Dv = O.P - F.P; const float Rr = (F.R + O.R) * 0.92f, D2 = Dv.SizeSquared();
				if (D2 >= Rr * Rr || D2 < 0.01f) continue;
				const float Dd = FMath::Sqrt(D2); const FVector2D Push = Dv / Dd * (Rr - Dd) * 0.5f;
				F.P -= Push; O.P += Push;
			}
			F.P += F.V * Dt;
			if (G->Arena && G->Arena->IsOffCourt(F.P)) { F.P += (C0 - F.P).GetSafeNormal() * 400.f * Dt; F.V *= 0.5f; }
		}
		// ---- the ring is closed in a flourish stop: nobody rolls off the edge
		for (int32 b = 0; b < G->Balls.Num(); ++b)
		{
			AZoogiBall* B = G->Balls[b].Get();
			if (!B || B->bOut || !B->Sphere || !G->Arena) continue;
			const FVector BL = B->BallLocation(); const FVector2D P2(BL); const FVector2D Out = (P2 - C0).GetSafeNormal();
			if (Out.IsNearlyZero() || !G->Arena->IsOffCourt(P2 + Out * 120.f)) continue;
			FVector V = B->GetBallVelocity(); const float Vo = V.X * Out.X + V.Y * Out.Y;
			if (Vo > -200.f) { V.X -= Out.X * (Vo + 320.f); V.Y -= Out.Y * (Vo + 320.f); B->Sphere->SetPhysicsLinearVelocity(V); }
		}
		// ---- collisions: speed is the weapon
		for (int32 b = 0; b < G->Balls.Num() && b < G->Royale.P.Num(); ++b)
		{
			AZoogiBall* B = G->Balls[b].Get();
			if (!B || B->bOut || !G->Royale.P[b].IsIn() || G->Royale.P[b].RespawnIn >= 0.f) continue;
			const bool bMe = b == Hi;
			const FVector BL = B->BallLocation(); const FVector2D B2(BL); const float Bs = FVector2D(B->GetBallVelocity()).Size();
			if (BL.Z > S.FloorZ + 230.f) continue;
			for (int32 i = 0; i < S.Foes.Num(); ++i)
			{
				FFoe& F = S.Foes[i];
				if (F.Die >= 0.f || F.Flash > 0.f) continue;
				if (FVector2D::DistSquared(F.P, B2) > FMath::Square(F.R + 54.f)) continue;
				if (!bMe) { if (Bs > 220.f) Hit(G, i, 110.f, false, B2); continue; }
				const bool bDash = S.DashT > 0.f;
				if (Speed > 480.f || bDash || S.Invuln > 0.f)
				{
					const float Dmg = (70.f + 90.f * Sp01 + 150.f * S.Momentum) * (bDash ? 2.f : 1.f) * (1.f + 0.12f * (S.Level - 1));
					Hit(G, i, Dmg, bDash || S.Momentum > 0.7f || FMath::FRand() < 0.12f, B2);
					if ((bDash || S.Momentum > 0.5f) && S.ProcCool <= 0.f && S.Phase == PhNone) Proc(G, i, B2, HV2); // b429: the element's on-collision effect
				}
				else if (F.Cool <= 0.f)
				{	// too slow: the swarm bites
					F.Cool = 0.9f; F.V -= (B2 - F.P).GetSafeNormal() * 300.f;
					G->RoyaleDamage(Hi, -1, F.bBrute ? 90 : 45, false, BL);
					S.Momentum = FMath::Max(0.f, S.Momentum - 0.04f);
				}
			}
		}
		// ---- orbit shards
		if (H && S.Lv[CardShards] > 0)
		{
			const int32 N = 1 + S.Lv[CardShards];
			for (int32 k = 0; k < N; ++k)
			{
				const float A = S.ShardAng + k * 2.f * PI / N; const FVector2D Sp(H2.X + FMath::Cos(A) * 150.f, H2.Y + FMath::Sin(A) * 150.f);
				for (int32 i = 0; i < S.Foes.Num(); ++i) { const FFoe& F = S.Foes[i]; if (F.Die < 0.f && F.Flash <= 0.f && FVector2D::DistSquared(F.P, Sp) < FMath::Square(F.R + 34.f)) Hit(G, i, 120.f, false, H2); }
			}
		}
		// ---- shockwave rings sweep outward
		for (int32 r = S.Rings.Num() - 1; r >= 0; --r)
		{
			FRing& Rg = S.Rings[r];
			Rg.T += Dt; const float a = FMath::Clamp(Rg.T / Rg.Len, 0.f, 1.f), Rad = Rg.R1 * (1.f - (1.f - a) * (1.f - a));
			for (int32 i = 0; i < S.Foes.Num(); ++i) { const FFoe& F = S.Foes[i]; if (F.Die >= 0.f) continue; const float D = FVector2D::Distance(F.P, Rg.C); if (D <= Rad + F.R && D > Rg.Prev - F.R * 0.5f) { if (Rg.bFreeze) S.Foes[i].Slow = 3.5f; S.CurDepth = Rg.Depth; S.bQuiet = FMath::FRand() > 0.4f; Hit(G, i, Rg.Dmg, Rg.bCrit, Rg.C); S.bQuiet = false; S.CurDepth = 0; } }
			Rg.Prev = Rad;
			if (a >= 1.f) S.Rings.RemoveAtSwap(r);
		}
		// ---- b429: the queued secondary pops, burning / frozen ground, bolts and debris
		for (int32 q = S.Secs.Num() - 1; q >= 0; --q)
		{
			if ((S.Secs[q].Delay -= Dt) > 0.f) continue;
			const FSec Sc = S.Secs[q]; S.Secs.RemoveAtSwap(q);
			AddRing(Sc.C, Sc.R, 0.2f, Sc.Dmg, false, Sc.Depth);
			if (S.Fx >= 1.f) { S.Fx -= 1.f; AZoogiFX::Spawn(W, F3(Sc.C, 5.f), Elem().CopyWithNewOpacity(0.8f), Sc.R, 0.24f, true, 9.f); }
			Debris(F3(Sc.C, 20.f), 3, 360.f, S.El == ElEarth || S.El == ElFire);
			if (Sc.bBolt && !Sc.From.IsNearlyZero()) AddBolt(F3(Sc.From, 40.f), F3(Sc.C, 40.f), 0.16f, 0.12f, true);
			S.Shake = FMath::Max(S.Shake, 0.25f);
			if (S.SfxAcc <= 0.f) { S.SfxAcc = 0.06f; Sfx(G, S.El == ElLightning ? TEXT("Zap") : TEXT("HitCrack"), 0.4f, 1.f + 0.5f * FMath::FRand()); }
		}
		for (int32 q = S.Patches.Num() - 1; q >= 0; --q)
		{
			FPatch& Pt = S.Patches[q]; Pt.T += Dt; if (Pt.T < 0.f) continue;
			if (Pt.T > Pt.Life) { S.Patches.RemoveAtSwap(q); continue; }
			if ((Pt.Acc += Dt) < 0.25f) continue;
			Pt.Acc = 0.f;
			for (int32 i = 0; i < S.Foes.Num(); ++i)
			{
				FFoe& F = S.Foes[i]; if (F.Die >= 0.f || FVector2D::DistSquared(F.P, Pt.C) > FMath::Square(Pt.R + F.R)) continue;
				if (Pt.Slow > 0.f) F.Slow = FMath::Max(F.Slow, 0.5f);
				if (Pt.Dps > 0.f) { S.bQuiet = FMath::FRand() > 0.3f; Hit(G, i, Pt.Dps * 0.25f, false, Pt.C); S.bQuiet = false; }
			}
		}
		for (int32 q = S.Bolts.Num() - 1; q >= 0; --q) if ((S.Bolts[q].T += Dt) > S.Bolts[q].Life) S.Bolts.RemoveAtSwap(q);
		for (int32 q = S.Debs.Num() - 1; q >= 0; --q)
		{
			FDeb& D = S.Debs[q]; if ((D.T += Dt) > D.Life) { S.Debs.RemoveAtSwap(q); continue; }
			D.V.Z -= 1500.f * Dt; D.P += D.V * Dt; if (D.P.Z < S.FloorZ + 6.f) { D.P.Z = S.FloorZ + 6.f; if (D.V.Z < 0.f) D.V.Z *= -0.4f; D.V.X *= 0.7f; D.V.Y *= 0.7f; }
		}
		// ---- knocked out minions fade; gems scatter, then fly to the marble
		for (int32 i = S.Foes.Num() - 1; i >= 0; --i) if (S.Foes[i].Die >= 0.f && (S.Foes[i].Die += Dt) > 0.16f) S.Foes.RemoveAtSwap(i);
		const float Mag = 250.f * (1.f + 0.6f * S.Lv[CardMagnet]);
		for (int32 i = S.Gems.Num() - 1; i >= 0; --i)
		{
			FGem& Ge = S.Gems[i];
			Ge.T += Dt;
			const float D = H ? FVector2D::Distance(FVector2D(Ge.P), H2) : 1e9f;
			if (H && Ge.T > 0.25f && D < Mag) { const FVector To = (HL - Ge.P).GetSafeNormal(); Ge.V = To * FMath::Max(900.f, Speed * 1.4f); }
			else { Ge.V.Z -= 1500.f * Dt; Ge.V.X *= FMath::Max(0.f, 1.f - 2.5f * Dt); Ge.V.Y *= FMath::Max(0.f, 1.f - 2.5f * Dt); }
			Ge.P += Ge.V * Dt;
			if (Ge.P.Z < S.FloorZ + 16.f) { Ge.P.Z = S.FloorZ + 16.f; if (Ge.V.Z < 0.f) Ge.V.Z *= -0.35f; }
			if (H && Ge.T > 0.25f && D < 75.f)
			{
				S.Xp += Ge.bGold ? 3 : 1;
				if (S.SfxAcc <= 0.f) { S.SfxAcc = 0.05f; Sfx(G, TEXT("UiClick"), 0.25f, 1.3f + 0.4f * FMath::FRand()); }
				S.Gems.RemoveAtSwap(i); continue;
			}
			if (Ge.T > 14.f) S.Gems.RemoveAtSwap(i);
		}
		if (S.Kills >= S.Goal) { Finish(G); FillHud(G); Render(G); return; }
		if (S.Xp >= S.XpNeed && S.Phase == PhNone) { S.Xp -= S.XpNeed; ++S.Level; S.XpNeed = 14 + 14 * S.Level; OpenCards(G); }
		if (Auto() && S.T >= S.NextShot && S.NextShot < 60.f) { G->TakeShot(FString::Printf(TEXT("flourish_t%02d"), FMath::RoundToInt(S.NextShot))); S.NextShot += 6.f; }
		FillHud(G); Render(G);
	}
	float CamZoom() { return S.bOn ? S.Zoom : 1.f; }
	float CamPitchAdd() { return S.bOn ? FMath::Clamp((S.Zoom - 1.f) * 16.f, 0.f, 11.f) : 0.f; }
	FVector CamShake() { if (!S.bOn || S.Shake <= 0.01f) return FVector::ZeroVector; return FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * 26.f * S.Shake; }
	const FHudData& Hud() { return S.Hud; }
	const TArray<FNum>& Nums() { return S.Nums; }
}
