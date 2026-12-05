// b391: see ZoogiPenguins.h
#include "ZoogiPenguins.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiArena.h"
#include "ZoogiFX.h"
#include "ZoogiTypes.h"
#include "ZoogiDrill.h"
#include "ZoogiBrawlClassic.h"
#include "ZoogiGattling.h"
#include "ZoogiCardSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ZoogiPenguins
{
	namespace
	{
		enum ERole : int32 { RSlider, RPin, RWall, RFan, RRescuer, RFish };
		struct FPeng
		{
			TWeakObjectPtr<AActor> A; int32 Role = RPin, Mode = 0; // pins: 0 up, 1 tumbling, 2 down
			FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector, From = FVector::ZeroVector, To = FVector::ZeroVector;
			float T = 0.f, Ph = 0.f, Yaw = 0.f; TWeakObjectPtr<AActor> Target; int32 Who = -1;
		};
		struct FState
		{
			TWeakObjectPtr<AZoogiGameMode> G; TWeakObjectPtr<AZoogiBall> First; int32 Seed = -1;
			TArray<FPeng> P; TWeakObjectPtr<AActor> Streak;
			int32 Round = -1, LastPhaseTurn = -1, Launches = 0, SlideState = 0; float SlideT = 0.f; TArray<TWeakObjectPtr<AActor>> SlideHit;
			float WallAng = 0.f; TMap<int32, int32> WallTurn; TArray<int32> PinsByTurn; int32 PinTurn = -1, PinDown = 0;
			TSet<int32> Grudge; TMap<TWeakObjectPtr<AZoogiBall>, int32> EdgeTurn; int32 BigTurn = -1, OutsThisRoll = 0;
			TArray<TWeakObjectPtr<AZoogiOrb>> SeenOut; TArray<TWeakObjectPtr<AZoogiBall>> SeenBallOut; bool bWasRolling = false, bPinRoll = false;
		};
		FState S;
		float FloorZ(AZoogiGameMode* G) { for (const AZoogiBall* B : G->Balls) if (B && !B->bOut && !B->IsHidden()) return B->BallLocation().Z - ZoogiConst::ZoogiRadius; return G->Arena ? G->Arena->GetActorLocation().Z : 0.f; }
		FVector Ctr(AZoogiGameMode* G) { return G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector; }
		float Rk(AZoogiGameMode* G) { return G->Arena ? G->Arena->GetKnockoffRadius() : 1500.f; }
		void Sq(AZoogiGameMode* G, float Vol = 0.8f, float Pitch = 1.f) { ZoogiUtil::PlaySfx(G, TEXT("CritPenguin"), Vol, Pitch); }

		AActor* MakePenguin(UWorld* W, float Scale)
		{	// the b362 ambient penguin's shapes (navy body, white belly, orange beak + feet, flippers), at play size
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, FVector(0, 0, -5000.f), FVector(Scale)), Sp);
			if (!A) return nullptr;
			UStaticMeshComponent* Root = A->GetStaticMeshComponent();
			Root->SetMobility(EComponentMobility::Movable); Root->SetCollisionEnabled(ECollisionEnabled::NoCollision); Root->SetStaticMesh(nullptr);
			static TWeakObjectPtr<UMaterialInstanceDynamic> Navy, White, Orange, Black;
			auto Mk = [](TWeakObjectPtr<UMaterialInstanceDynamic>& M, const TCHAR* Hx, float R) { if (!M.IsValid()) { UMaterialInstanceDynamic* X = ZoogiUtil::SurfaceMID(GetTransientPackage(), ZoogiUtil::Hex(Hx), R); X->AddToRoot(); M = X; } return M.Get(); };
			UMaterialInstanceDynamic* Nv = Mk(Navy, TEXT("#141828"), 0.5f); UMaterialInstanceDynamic* Wh = Mk(White, TEXT("#F5F5FA"), 0.6f);
			UMaterialInstanceDynamic* Or = Mk(Orange, TEXT("#FFA014"), 0.5f); UMaterialInstanceDynamic* Bk = Mk(Black, TEXT("#0A0A0A"), 0.3f);
			auto Part = [&](const TCHAR* Shape, const FVector& L, const FVector& Sc, const FRotator& R, UMaterialInterface* M)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
				C->SetStaticMesh(ZoogiUtil::BasicShape(Shape)); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
				C->SetupAttachment(Root); C->SetRelativeLocation(L); C->SetRelativeScale3D(Sc); C->SetRelativeRotation(R); C->SetMaterial(0, M); C->RegisterComponent();
			};
			Part(TEXT("Sphere"), FVector(0, 0, 30), FVector(0.36f, 0.34f, 0.55f), FRotator::ZeroRotator, Nv);
			Part(TEXT("Sphere"), FVector(8, 0, 28), FVector(0.26f, 0.28f, 0.45f), FRotator::ZeroRotator, Wh);
			Part(TEXT("Sphere"), FVector(2, 0, 62), FVector(0.24f), FRotator::ZeroRotator, Nv);
			Part(TEXT("Cone"), FVector(16, 0, 62), FVector(0.06f, 0.06f, 0.1f), FRotator(-90.f, 0, 0), Or);
			for (int32 sd = -1; sd <= 1; sd += 2)
			{
				Part(TEXT("Sphere"), FVector(12, sd * 6.f, 68), FVector(0.035f), FRotator::ZeroRotator, Wh);
				Part(TEXT("Sphere"), FVector(14, sd * 6.f, 68), FVector(0.018f), FRotator::ZeroRotator, Bk);
				Part(TEXT("Cube"), FVector(6, sd * 9.f, 2), FVector(0.14f, 0.07f, 0.02f), FRotator::ZeroRotator, Or);
				Part(TEXT("Sphere"), FVector(0, sd * 17.f, 36), FVector(0.06f, 0.05f, 0.28f), FRotator(0.f, 0.f, sd * 12.f), Nv);
			}
			return A;
		}
		AActor* MakeFish(UWorld* W)
		{
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, FVector(0, 0, -5000.f), FVector(1.f)), Sp);
			if (!A) return nullptr;
			UStaticMeshComponent* Root = A->GetStaticMeshComponent();
			Root->SetMobility(EComponentMobility::Movable); Root->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Root->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Sphere"))); Root->SetRelativeScale3D(FVector(0.5f, 0.2f, 0.22f));
			Root->SetMaterial(0, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#9FC7E0")), 0.2f));
			UStaticMeshComponent* Tail = NewObject<UStaticMeshComponent>(A);
			Tail->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Cone"))); Tail->SetCollisionEnabled(ECollisionEnabled::NoCollision); Tail->SetupAttachment(Root);
			Tail->SetRelativeLocation(FVector(-60.f, 0.f, 0.f)); Tail->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f)); Tail->SetRelativeScale3D(FVector(0.9f, 0.3f, 0.5f));
			Tail->SetMaterial(0, ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#FF8A3C")), 0.4f)); Tail->RegisterComponent();
			UStaticMeshComponent* Glow = NewObject<UStaticMeshComponent>(A);
			Glow->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Sphere"))); Glow->SetCollisionEnabled(ECollisionEnabled::NoCollision); Glow->SetupAttachment(Root);
			Glow->SetRelativeScale3D(FVector(2.2f, 4.f, 3.6f)); Glow->SetMaterial(0, ZoogiUtil::FxMID(A, FLinearColor(0.4f, 0.85f, 1.f), 0.5f)); Glow->RegisterComponent();
			return A;
		}
		void Clear()
		{
			for (FPeng& Pg : S.P) if (AActor* A = Pg.A.Get()) A->Destroy();
			if (AActor* St = S.Streak.Get()) St->Destroy();
			S = FState();
		}
		bool Wanted(AZoogiGameMode* G)
		{
			static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoPenguinPlay"));
			return !bOff && G && G->Arena && G->MenuArena == EZoogiArena::Frozen && G->Phase != EZoogiPhase::Menu && !G->bRoyaleMode && !ZoogiDrill::On() && !ZoogiBrawl::On();
		}
		FVector ClearSpot(AZoogiGameMode* G, float MinR, float MaxR, float Gap)
		{
			for (int32 k = 0; k < 60; ++k)
			{
				const float Ang = FMath::FRandRange(0.f, 2.f * PI), D = FMath::FRandRange(MinR, MaxR) * Rk(G);
				FVector P = Ctr(G) + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * D; P.Z = FloorZ(G);
				if (G->Arena->IsOffCourt(FVector2D(P))) continue;
				bool bBad = false;
				for (const AZoogiBall* B : G->Balls) if (B && !B->bOut && FVector::Dist2D(B->BallLocation(), P) < Gap) bBad = true;
				for (const AZoogiOrb* O : G->Orbs) if (O && !O->bOut && FVector::Dist2D(O->OrbLocation(), P) < Gap * 0.5f) bBad = true;
				if (!bBad) return P;
			}
			FVector P = Ctr(G) + FVector(Rk(G) * 0.45f, 0.f, 0.f); P.Z = FloorZ(G); return P;
		}
		FPeng& Add(AZoogiGameMode* G, int32 Role, float Scale)
		{
			FPeng Pg; Pg.Role = Role; Pg.Ph = FMath::FRand(); Pg.A = Role == RFish ? MakeFish(G->GetWorld()) : MakePenguin(G->GetWorld(), Scale);
			S.P.Add(Pg); return S.P.Last();
		}
		void Place(FPeng& Pg) { if (AActor* A = Pg.A.Get()) { A->SetActorHiddenInGame(false); A->SetActorLocationAndRotation(Pg.Pos, FRotator(0.f, Pg.Yaw, 0.f)); } }

		void SetupMatch(AZoogiGameMode* G)
		{
			// waddle wall: 5 penguins marching round the edge
			for (int32 k = 0; k < 5; ++k) Add(G, RWall, 1.15f);
			// fans: 8 round the outside of the court
			for (int32 k = 0; k < 8; ++k) { FPeng& F = Add(G, RFan, 1.f); const float Ang = 2.f * PI * (k + 0.5f) / 8.f; F.Pos = Ctr(G) + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * Rk(G) * 1.07f; F.Pos.Z = FloorZ(G); F.Yaw = FMath::RadiansToDegrees(Ang) + 180.f; F.From = F.Pos; Place(F); }
			S.WallAng = FMath::FRandRange(0.f, 360.f);
			UE_LOG(LogZoogi, Log, TEXT("PENGUINS: Frozen Ring penguins in play (wall, fans, pins, slider, fish, rescuers)"));
		}
		void NewRound(AZoogiGameMode* G)
		{
			// pins: 6 in a triangle, pointing at the centre
			for (int32 i = S.P.Num() - 1; i >= 0; --i) if (S.P[i].Role == RPin || S.P[i].Role == RFish) { if (AActor* A = S.P[i].A.Get()) A->Destroy(); S.P.RemoveAt(i); }
			const FVector Spot = ClearSpot(G, 0.3f, 0.6f, 320.f);
			const FVector In = (Ctr(G) - Spot).GetSafeNormal2D(), Side = FVector::CrossProduct(FVector::UpVector, In);
			int32 n = 0;
			for (int32 Row = 0; Row < 3; ++Row) for (int32 c = 0; c <= Row; ++c)
			{
				FPeng& Pg = Add(G, RPin, 0.95f);
				Pg.Pos = Spot - In * (Row * 62.f) + Side * ((c - Row * 0.5f) * 66.f); Pg.Pos.Z = FloorZ(G); Pg.Yaw = In.Rotation().Yaw + 180.f; Pg.From = Pg.Pos; Pg.Mode = 0; Place(Pg); ++n;
			}
			S.Grudge.Reset();
			// fish: tossed in from the edge
			FPeng& Fi = Add(G, RFish, 1.f);
			Fi.To = ClearSpot(G, 0.2f, 0.65f, 260.f); Fi.To.Z = FloorZ(G) + 10.f;
			const float Ang = FMath::FRandRange(0.f, 2.f * PI); Fi.From = Ctr(G) + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * Rk(G) * 1.05f; Fi.From.Z = FloorZ(G) + 60.f;
			Fi.Pos = Fi.From; Fi.Mode = 0; Fi.T = 0.f; Place(Fi);
			Sq(G, 0.7f, 1.2f);
			UE_LOG(LogZoogi, Log, TEXT("PENGUINS: round %d - %d pins up, a fish tossed in"), G->RoundNumber, n);
		}
		void Bump(AZoogiGameMode* G, AActor* Obj, const FVector& Imp)
		{
			if (AZoogiBall* B = Cast<AZoogiBall>(Obj)) { if (B->Sphere) { B->Sphere->WakeAllRigidBodies(); B->Sphere->SetPhysicsLinearVelocity(B->GetBallVelocity() + Imp); } }
			else if (AZoogiOrb* O = Cast<AZoogiOrb>(Obj)) { if (O->Sphere && O->Sphere->IsSimulatingPhysics()) { O->Sphere->WakeAllRigidBodies(); O->Sphere->SetPhysicsLinearVelocity(O->GetVelocity() + Imp); } }
		}
		FVector ObjPos(AActor* A) { if (const AZoogiBall* B = Cast<AZoogiBall>(A)) return B->BallLocation(); if (const AZoogiOrb* O = Cast<AZoogiOrb>(A)) return O->OrbLocation(); return A->GetActorLocation(); }

		void TickSlider(AZoogiGameMode* G, float Dt)
		{	// every 3rd launch: warn, then a belly slide straight across the court
			const bool bRolling = G->Phase == EZoogiPhase::Rolling;
			if (bRolling && !S.bWasRolling) { ++S.Launches; if (S.Launches % 3 == 0 && S.SlideState == 0) S.SlideState = 1; }
			S.bWasRolling = bRolling;
			if (S.SlideState == 0) return;
			FPeng* Sl = nullptr; for (FPeng& Pg : S.P) if (Pg.Role == RSlider) Sl = &Pg;
			if (S.SlideState == 1)
			{	// pick a line across that passes near the action
				if (!Sl) Sl = &Add(G, RSlider, 1.2f);
				const float Ang = FMath::FRandRange(0.f, 2.f * PI);
				const FVector Dir(FMath::Cos(Ang), FMath::Sin(Ang), 0.f); const FVector Off = FVector::CrossProduct(FVector::UpVector, Dir) * FMath::FRandRange(-0.35f, 0.35f) * Rk(G);
				Sl->From = Ctr(G) + Off - Dir * Rk(G) * 1.05f; Sl->To = Ctr(G) + Off + Dir * Rk(G) * 1.05f; Sl->From.Z = Sl->To.Z = FloorZ(G) + 6.f;
				Sl->Pos = Sl->From; Sl->Yaw = Dir.Rotation().Yaw; Place(*Sl);
				if (!S.Streak.IsValid())
				{
					FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					AStaticMeshActor* X = G->GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FVector(0, 0, -5000.f)), Sp);
					if (X) { UStaticMeshComponent* Xm = X->GetStaticMeshComponent(); Xm->SetMobility(EComponentMobility::Movable); Xm->SetCollisionEnabled(ECollisionEnabled::NoCollision); Xm->SetCastShadow(false); Xm->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Cube"))); Xm->SetMaterial(0, ZoogiUtil::FxMID(X, FLinearColor(0.3f, 0.8f, 1.f), 1.6f)); S.Streak = X; }
				}
				if (AActor* X = S.Streak.Get()) { const FVector D = Sl->To - Sl->From; X->SetActorHiddenInGame(false); X->SetActorLocationAndRotation((Sl->From + Sl->To) * 0.5f + FVector(0, 0, 2.f), D.Rotation()); X->SetActorScale3D(FVector(D.Size() / 100.f, 0.9f, 0.02f)); }
				G->PublicPopup(TEXT("PENGUIN BELLY SLIDE!"), Sl->From + FVector(0, 0, 200.f), FLinearColor(0.4f, 0.85f, 1.f));
				Sq(G, 1.f, 1.3f); S.SlideHit.Reset(); S.SlideT = 0.f; S.SlideState = 2;
				UE_LOG(LogZoogi, Log, TEXT("PENGUINS: belly slide warned"));
				return;
			}
			if (!Sl) { S.SlideState = 0; return; }
			S.SlideT += Dt;
			if (S.SlideState == 2) { if (S.SlideT > 1.2f) { S.SlideState = 3; S.SlideT = 0.f; Sq(G, 1.f, 0.9f); } return; }
			// sliding
			const FVector D = (Sl->To - Sl->From); const float L = D.Size(); const FVector Dn = D / FMath::Max(1.f, L);
			const float K = FMath::Clamp(S.SlideT * 1100.f / FMath::Max(1.f, L), 0.f, 1.f);
			Sl->Pos = Sl->From + D * K;
			if (AActor* A = Sl->A.Get()) { A->SetActorHiddenInGame(false); A->SetActorLocationAndRotation(Sl->Pos, FRotator(-80.f, Sl->Yaw, 0.f)); } // flat on its belly
			auto Try = [&](AActor* Obj, float R)
			{
				if (!Obj || S.SlideHit.Contains(Obj)) return;
				if (FVector::Dist2D(ObjPos(Obj), Sl->Pos) > R) return;
				S.SlideHit.Add(Obj);
				const FVector Away = (ObjPos(Obj) - Sl->Pos).GetSafeNormal2D();
				Bump(G, Obj, Dn * 650.f + Away * 450.f + FVector(0, 0, 80.f));
				AZoogiFX::Spawn(G->GetWorld(), ObjPos(Obj), FLinearColor(0.7f, 0.95f, 1.f), 110.f, 0.3f, false, 8.f);
				ZoogiUtil::PlaySfx(G, TEXT("HitCrack"), 0.7f, 1.6f);
				if (AZoogiBall* B = Cast<AZoogiBall>(Obj)) { G->PublicPopup(TEXT("BONKED BY A PENGUIN!"), B->BallLocation() + FVector(0, 0, 200.f), FLinearColor(0.4f, 0.85f, 1.f)); UE_LOG(LogZoogi, Log, TEXT("PENGUINS: the belly slide bumps P%d"), B->PlayerIndex + 1); }
			};
			for (AZoogiBall* B : G->Balls) if (B && !B->bOut && !B->IsHidden()) Try(B, ZoogiConst::ZoogiRadius + 45.f);
			for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut) Try(O, ZoogiConst::OrbRadius + 45.f);
			if (K >= 1.f) { if (AActor* A = Sl->A.Get()) A->SetActorHiddenInGame(true); if (AActor* X = S.Streak.Get()) X->SetActorHiddenInGame(true); S.SlideState = 0; }
		}
		void TickPins(AZoogiGameMode* G, float Dt)
		{
			const int32 Turn = G->TurnCounter;
			if (S.PinTurn != Turn) { S.PinTurn = Turn; S.PinDown = 0; }
			int32 Up = 0, Total = 0;
			for (FPeng& Pg : S.P)
			{
				if (Pg.Role != RPin) continue;
				++Total;
				AActor* A = Pg.A.Get(); if (!A) continue;
				if (Pg.Mode == 0)
				{
					++Up;
					A->SetActorRotation(FRotator(0.f, Pg.Yaw + 6.f * FMath::Sin((float)FPlatformTime::Seconds() * 3.f + Pg.Ph * 6.f), 0.f)); // a little wobble
					for (AZoogiBall* B : G->Balls) if (B && !B->bOut && B->GetBallVelocity().Size2D() > 140.f && FVector::Dist2D(B->BallLocation(), Pg.Pos) < ZoogiConst::ZoogiRadius + 32.f)
					{	// bonk
						Pg.Mode = 1; Pg.T = 0.f; Pg.Vel = B->GetBallVelocity().GetSafeNormal2D() * FMath::FRandRange(500.f, 800.f) + FVector(0, 0, 450.f); Pg.Who = G->ActivePlayer;
						++S.PinDown; S.Grudge.Add(B->PlayerIndex); --Up;
						Sq(G, 0.9f, FMath::FRandRange(0.9f, 1.4f)); ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.6f, 0.8f);
						break;
					}
					if (Pg.Mode == 0) for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut && O->GetVelocity().Size2D() > 140.f && FVector::Dist2D(O->OrbLocation(), Pg.Pos) < ZoogiConst::OrbRadius + 30.f)
					{
						Pg.Mode = 1; Pg.T = 0.f; Pg.Vel = O->GetVelocity().GetSafeNormal2D() * 500.f + FVector(0, 0, 380.f); ++S.PinDown; --Up; Sq(G, 0.8f, 1.3f); break;
					}
				}
				else if (Pg.Mode == 1)
				{	// tumbling
					Pg.T += Dt; Pg.Vel.Z -= 1600.f * Dt; Pg.Pos += Pg.Vel * Dt;
					if (Pg.Pos.Z < FloorZ(G) && Pg.Vel.Z < 0.f) { Pg.Pos.Z = FloorZ(G); Pg.Vel *= FVector(0.5f, 0.5f, -0.3f); if (Pg.T > 0.9f) Pg.Mode = 2; }
					A->SetActorLocationAndRotation(Pg.Pos, FRotator(-85.f * FMath::Min(1.f, Pg.T * 2.f), Pg.Yaw + Pg.T * 400.f, 0.f));
				}
			}
			const bool bRollNow = G->Phase == EZoogiPhase::Rolling;
			const bool bRollEnded = S.bPinRoll && !bRollNow; S.bPinRoll = bRollNow;
			if (Total == 6 && S.PinDown > 0 && (bRollEnded || Up == 0) && !bRollNow)
			{	// the roll is over: score the pins knocked in it
				AZoogiBall* Sh = G->Balls.IsValidIndex(G->ActivePlayer) ? G->Balls[G->ActivePlayer].Get() : nullptr;
				const int32 Pts = S.PinDown >= 6 ? 200 : S.PinDown >= 4 ? 80 : 0;
				if (Sh && Pts > 0) { Sh->Score += Pts; G->PublicPopup(FString::Printf(TEXT("%s +%d"), S.PinDown >= 6 ? TEXT("PENGUIN STRIKE!") : TEXT("PENGUIN PINS"), Pts), Sh->BallLocation() + FVector(0, 0, 240.f), FLinearColor(0.4f, 0.85f, 1.f)); ZoogiUtil::PlaySfx(G, TEXT("Score"), 0.9f, 1.f); }
				UE_LOG(LogZoogi, Log, TEXT("PENGUINS: %d pins down in one roll (+%d)"), S.PinDown, Pts);
				S.PinDown = -100; // scored for this round
			}
		}
		void TickWall(AZoogiGameMode* G, float Dt)
		{	// 5 penguins march round the edge; that stretch of edge bounces marbles back in
			S.WallAng = FMath::Fmod(S.WallAng + 7.f * Dt, 360.f);
			const float Span = 44.f, R = Rk(G) * 0.93f;
			int32 k = 0; const float Now = (float)FPlatformTime::Seconds();
			for (FPeng& Pg : S.P) if (Pg.Role == RWall)
			{
				const float A0 = FMath::DegreesToRadians(S.WallAng + Span * (k / 4.f - 0.5f));
				Pg.Pos = Ctr(G) + FVector(FMath::Cos(A0), FMath::Sin(A0), 0.f) * R; Pg.Pos.Z = FloorZ(G) + FMath::Abs(FMath::Sin(Now * 6.f + k)) * 4.f;
				Pg.Yaw = FMath::RadiansToDegrees(A0) + 90.f;
				if (AActor* A = Pg.A.Get()) { A->SetActorHiddenInGame(false); A->SetActorLocationAndRotation(Pg.Pos, FRotator(0.f, Pg.Yaw, 7.f * FMath::Sin(Now * 6.f + k))); }
				++k;
			}
			for (AZoogiBall* B : G->Balls)
			{
				if (!B || B->bOut || !B->Sphere) continue;
				FVector D = B->BallLocation() - Ctr(G); D.Z = 0.f; const float Dist = D.Size(); if (Dist < Rk(G) * 0.84f) continue;
				const FVector N = D / FMath::Max(1.f, Dist);
				float Ang = FMath::RadiansToDegrees(FMath::Atan2(N.Y, N.X)); float Rel = FMath::Fmod(Ang - S.WallAng + 540.f, 360.f) - 180.f;
				if (FMath::Abs(Rel) > Span * 0.5f + 6.f) continue;
				const FVector V = B->GetBallVelocity(); const float Vr = FVector::DotProduct(V, N);
				if (Vr < 60.f) continue;
				B->Sphere->SetPhysicsLinearVelocity(V - N * Vr * 1.7f);
				const int32* Tk = S.WallTurn.Find(B->PlayerIndex);
				if (!Tk || *Tk != G->TurnCounter) { S.WallTurn.Add(B->PlayerIndex, G->TurnCounter); G->PublicPopup(TEXT("PENGUIN WALL!"), B->BallLocation() + FVector(0, 0, 200.f), FLinearColor(0.4f, 0.85f, 1.f)); Sq(G, 1.f, 1.1f); UE_LOG(LogZoogi, Log, TEXT("PENGUINS: the waddle wall bounces P%d back in"), B->PlayerIndex + 1); }
			}
		}
		void TickFish(AZoogiGameMode* G, float Dt)
		{
			for (int32 i = S.P.Num() - 1; i >= 0; --i)
			{
				FPeng& Pg = S.P[i]; if (Pg.Role != RFish) continue;
				AActor* A = Pg.A.Get(); if (!A) continue;
				Pg.T += Dt; const float Now = (float)FPlatformTime::Seconds();
				if (Pg.Mode == 0)
				{	// flying in
					const float K = FMath::Clamp(Pg.T / 1.0f, 0.f, 1.f);
					Pg.Pos = FMath::Lerp(Pg.From, Pg.To, K) + FVector(0, 0, FMath::Sin(K * PI) * 300.f);
					A->SetActorLocationAndRotation(Pg.Pos, FRotator(Pg.T * 500.f, (Pg.To - Pg.From).Rotation().Yaw, 0.f));
					if (K >= 1.f) { Pg.Mode = 1; ZoogiUtil::PlaySfx(G, TEXT("OrbClink"), 0.6f, 1.5f); }
					continue;
				}
				A->SetActorLocationAndRotation(Pg.To + FVector(0, 0, 4.f + FMath::Abs(FMath::Sin(Now * 7.f)) * 10.f), FRotator(0.f, Now * 30.f, 25.f * FMath::Sin(Now * 14.f))); // flopping
				for (AZoogiBall* B : G->Balls) if (B && !B->bOut && FVector::Dist2D(B->BallLocation(), Pg.To) < ZoogiConst::ZoogiRadius + 30.f)
				{
					if (UZoogiCardSubsystem* CS = UZoogiCardSubsystem::Get(G)) CS->AddEnergyNow(B->PlayerIndex, 1);
					G->PublicPopup(TEXT("FISH! +1 SP"), Pg.To + FVector(0, 0, 200.f), FLinearColor(1.f, 0.6f, 0.25f));
					ZoogiUtil::PlaySfx(G, TEXT("UiConfirm"), 0.9f, 1.3f); Sq(G, 0.8f, 1.5f);
					AZoogiFX::Spawn(G->GetWorld(), Pg.To, FLinearColor(1.f, 0.6f, 0.25f), 140.f, 0.4f, false, 10.f);
					UE_LOG(LogZoogi, Log, TEXT("PENGUINS: P%d grabs the fish (+1 SP)"), B->PlayerIndex + 1);
					A->Destroy(); S.P.RemoveAt(i); break;
				}
			}
		}
		void TickRescue(AZoogiGameMode* G, float Dt)
		{
			// a marble that comes to rest at the edge: a penguin pops up and shoves it - back in, or (grudge) off
			if (G->Phase == EZoogiPhase::Rolling) // only as a roll settles - never shoves you while you aim
				for (AZoogiBall* B : G->Balls)
				{
					if (!B || B->bOut || B->IsHidden() || !B->Sphere) continue;
					FVector D = B->BallLocation() - Ctr(G); D.Z = 0.f;
					if (D.Size() < Rk(G) * 0.88f || B->GetBallVelocity().Size2D() > 70.f) continue;
					if (const int32* Tk = S.EdgeTurn.Find(B)) if (*Tk == G->TurnCounter) continue;
					S.EdgeTurn.Add(B, G->TurnCounter);
					bool bBusy = false; for (const FPeng& Pg : S.P) if (Pg.Role == RRescuer && Pg.Target.Get() == B) bBusy = true;
					if (bBusy || FMath::FRand() > 0.6f) continue;
					FPeng& R = Add(G, RRescuer, 1.f);
					const FVector N = D.GetSafeNormal();
					const bool bRevenge = S.Grudge.Contains(B->PlayerIndex) && FMath::FRand() < 0.35f;
					R.Target = B; R.Mode = bRevenge ? 1 : 0; R.T = 0.f;
					R.Pos = B->BallLocation() + (bRevenge ? -N : N) * (ZoogiConst::ZoogiRadius + 40.f); R.Pos.Z = FloorZ(G); R.Yaw = (bRevenge ? N : -N).Rotation().Yaw; Place(R);
					Sq(G, 1.f, bRevenge ? 0.8f : 1.3f);
				}
			for (int32 i = S.P.Num() - 1; i >= 0; --i)
			{
				FPeng& Pg = S.P[i]; if (Pg.Role != RRescuer) continue;
				Pg.T += Dt;
				AActor* A = Pg.A.Get(); AZoogiBall* B = Cast<AZoogiBall>(Pg.Target.Get());
				if (A) A->SetActorLocation(Pg.Pos + FVector(0, 0, Pg.T < 0.5f ? FMath::Abs(FMath::Sin(Pg.T * 20.f)) * 8.f : 0.f));
				if (Pg.T > 0.5f && Pg.T - Dt <= 0.5f && B && !B->bOut && B->Sphere)
				{
					FVector N = B->BallLocation() - Ctr(G); N.Z = 0.f; N.Normalize();
					B->Sphere->WakeAllRigidBodies();
					B->Sphere->SetPhysicsLinearVelocity(Pg.Mode == 0 ? -N * 420.f : N * 480.f);
					G->PublicPopup(Pg.Mode == 0 ? TEXT("PENGUIN SAVE!") : TEXT("PENGUIN REVENGE!"), B->BallLocation() + FVector(0, 0, 200.f), Pg.Mode == 0 ? FLinearColor(0.4f, 0.9f, 1.f) : FLinearColor(1.f, 0.45f, 0.3f));
					UE_LOG(LogZoogi, Log, TEXT("PENGUINS: %s for P%d"), Pg.Mode == 0 ? TEXT("an edge rescue") : TEXT("penguin revenge"), B->PlayerIndex + 1);
				}
				if (Pg.T > 1.6f) { if (A) A->Destroy(); S.P.RemoveAt(i); }
			}
		}
		void TickFans(AZoogiGameMode* G, float Dt)
		{
			const bool bRolling = G->Phase == EZoogiPhase::Rolling;
			for (AZoogiOrb* O : G->Orbs) if (O && O->bOut && !S.SeenOut.Contains(O)) { S.SeenOut.Add(O); if (bRolling) ++S.OutsThisRoll; }
			for (AZoogiBall* B : G->Balls) if (B && B->bOut && !S.SeenBallOut.Contains(B)) { S.SeenBallOut.Add(B); if (bRolling && B->PlayerIndex != G->ActivePlayer) S.OutsThisRoll += 2; }
			if (!bRolling) S.OutsThisRoll = 0;
			if (S.OutsThisRoll >= 2 && S.BigTurn != G->TurnCounter)
			{
				S.BigTurn = G->TurnCounter;
				ZoogiGattling::AddMeter(G->ActivePlayer, 0.15f);
				G->PublicPopup(TEXT("THE PENGUINS GO WILD! +SHOWTIME"), Ctr(G) + FVector(0, 0, 320.f), FLinearColor(0.4f, 0.85f, 1.f));
				Sq(G, 1.f, 1.2f); Sq(G, 0.8f, 1.5f);
				for (FPeng& Pg : S.P) if (Pg.Role == RFan) Pg.T = 0.f, Pg.Mode = 1;
				UE_LOG(LogZoogi, Log, TEXT("PENGUINS: the fans cheer for P%d (+15%% SHOWTIME)"), G->ActivePlayer + 1);
			}
			for (FPeng& Pg : S.P) if (Pg.Role == RFan)
			{
				AActor* A = Pg.A.Get(); if (!A) continue;
				float Hop = 0.f;
				if (Pg.Mode == 1) { Pg.T += Dt; Hop = FMath::Abs(FMath::Sin(Pg.T * 9.f + Pg.Ph * 3.f)) * 45.f; if (Pg.T > 2.f) Pg.Mode = 0; }
				A->SetActorLocationAndRotation(Pg.From + FVector(0, 0, Hop), FRotator(0.f, Pg.Yaw + (Pg.Mode == 1 ? 20.f * FMath::Sin(Pg.T * 12.f) : 0.f), 0.f));
			}
		}
	}

	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (!Wanted(G)) { if (S.P.Num() || S.Streak.IsValid()) Clear(); return; }
		AZoogiBall* First = G->Balls.Num() ? G->Balls[0].Get() : nullptr;
		if (S.G.Get() != G || S.First.Get() != First || S.Seed != G->GameSeed) { Clear(); S.G = G; S.First = First; S.Seed = G->GameSeed; SetupMatch(G); }
		UWorld* W = G->GetWorld(); if (!W) return;
		const float Dt = FMath::Min(W->GetDeltaSeconds(), 0.05f);
		if (S.Round != G->RoundNumber && G->Phase == EZoogiPhase::Aiming) { S.Round = G->RoundNumber; NewRound(G); }
		TickSlider(G, Dt);
		TickPins(G, Dt);
		TickWall(G, Dt);
		TickFish(G, Dt);
		TickRescue(G, Dt);
		TickFans(G, Dt);
	}
}
