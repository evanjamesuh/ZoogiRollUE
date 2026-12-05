#include "ZoogiFaceOff.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiArena.h"
#include "ZoogiFX.h"
#include "ZoogiTypes.h"
#include "ZoogiActionFun.h"
#include "ZoogiSkills.h"
#include "ZoogiRedirect.h"
#include "ZoogiDrill.h"
#include "ZoogiMapCritters.h"
#include "ZoogiEdgeHang.h"
#include "ZoogiAnimeSubsystem.h"
#include "ZoogiExpressionComponent.h"
#include "ZoogiPlayerController.h"
#include "ZoogiEpisodeCameraDirector.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "CollisionQueryParams.h"

namespace ZoogiFaceOff
{
	namespace
	{
		double Now() { return FPlatformTime::Seconds(); }
		bool Off() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoFaceOff")); return b; }
		bool Test() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiFaceOffTest")); return b; }
		struct FCamS { TWeakObjectPtr<ACameraActor> Cam; bool bOn = false; float Lift = 0.f; double T0 = 0.0; float Len = 0.f, Dil = 1.f, DilLen = 0.f; int32 Kind = 0; TWeakObjectPtr<AZoogiBall> A, B; FVector Side = FVector(0, 1, 0); FVector Last = FVector::ZeroVector; };
		FCamS GC;
		struct FLater { double At = 0.0; TWeakObjectPtr<AZoogiBall> B; FName Face; float Secs = 1.f; };
		TArray<FLater> GLater;
		struct FShot
		{
			TWeakObjectPtr<AZoogiBall> A, T; int32 Turn = -1; double LaunchAt = 0.0, ContactAt = 0.0;
			bool bOn = false, bStare = false, bContact = false, bWhiff = false, bAfter = false, bGrudge = false, bAlly = false, bHang = false, bGrudgeCheck = false;
			float MinD = 1e9f, MassA = 1.f, MassT = 1.f; double HangUntil = 0.0;
		};
		FShot S;
		TMap<int32, int32> GKOBy; // victim player -> the player who knocked them out
		TSet<int32> GOut;
		TWeakObjectPtr<AZoogiGameMode> GG;
		EZoogiPhase LastPhase = EZoogiPhase::Menu; int32 LastTurn = -1;
		int32 LastOrbRound = -1; TWeakObjectPtr<AZoogiOrb> LastOrb; TWeakObjectPtr<AZoogiBall> LastOrbRival; bool bLastOrbWatch = false;
		bool bWasClash = false; TWeakObjectPtr<AZoogiBall> ClashA, ClashB; double ClashEndAt = 0.0;

		void Face(AZoogiBall* B, const TCHAR* F, float Secs) { if (B && B->Expression) B->Expression->FaceOverride(FName(F), Secs); }
		void FaceLater(AZoogiBall* B, float Delay, const TCHAR* F, float Secs) { FLater L; L.At = Now() + Delay; L.B = B; L.Face = FName(F); L.Secs = Secs; GLater.Add(L); }
		FVector Ctr(AZoogiGameMode* G) { return G->Arena ? G->Arena->GetActorLocation() : FVector::ZeroVector; }
		float Rk(AZoogiGameMode* G) { return G->Arena ? G->Arena->GetKnockoffRadius() : ZoogiConst::KnockoffRadius; }
		float EdgeDist(AZoogiGameMode* G, const AZoogiBall* B) { return Rk(G) - FVector::Dist2D(B->BallLocation(), Ctr(G)); }
		float Mass(const AZoogiBall* B) { return (B && B->Sphere) ? FMath::Max(B->Sphere->GetMass(), 0.01f) : 1.f; }
		bool OtherCam(AZoogiGameMode* G)
		{
			if (ZoogiSkills::Picking() || ZoogiRedirect::Picking() || ZoogiDrill::CamActive() || ZoogiMapCritters::CamActive() || ZoogiEdgeHang::Active()) return true;
			if (UZoogiFunSys* F = UZoogiFunSys::Get(G)) if (F->SpecialCamOn()) return true;
			if (UZoogiAnimeSubsystem* An = G->GetWorld()->GetSubsystem<UZoogiAnimeSubsystem>()) if (An->IsBusy()) return true;
			return false;
		}
		void EndCam(AZoogiGameMode* G)
		{
			if (!GC.bOn) return;
			GC.bOn = false;
			ACameraActor* Cm = GC.Cam.Get();
			APlayerController* Pc = G && G->GetWorld() ? G->GetWorld()->GetFirstPlayerController() : nullptr;
			if (Cm && Pc && Pc->GetViewTarget() == Cm)
			{
				AActor* Back = nullptr;
				if (const AZoogiPlayerController* Z = Cast<AZoogiPlayerController>(Pc)) Back = (AActor*)Z->MainCam();
				Pc->SetViewTargetWithBlend(Back ? Back : Pc->GetPawn(), 0.3f, VTBlend_Cubic);
			}
			if (Cm) Cm->SetLifeSpan(0.8f);
			GC.Cam.Reset();
		}
		// Kind 0 = the two of them side by side, 1 = a close single on A (the edge behind it), 2 = wide on both
		bool StartCam(AZoogiGameMode* G, int32 Kind, float Len, AZoogiBall* A, AZoogiBall* B, float Dil, float DilLen, const TCHAR* Why)
		{
			if (!G || !A || Off()) return false;
			if (GC.bOn || OtherCam(G)) { UE_LOG(LogZoogi, Log, TEXT("FACEOFF %s (faces only - another camera is busy)"), Why); return false; }
			UWorld* W = G->GetWorld(); APlayerController* Pc = W->GetFirstPlayerController(); if (!Pc) return false;
			if (UZoogiEpisodeCameraDirector* CD = UZoogiEpisodeCameraDirector::Get(G)) CD->StopAllShots(true);
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACameraActor* Cm = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(), Sp); if (!Cm) return false;
			if (UCameraComponent* Cc = Cm->GetCameraComponent()) { Cc->SetFieldOfView(50.f); Cc->SetConstraintAspectRatio(false); }
			// the side the match camera already looks from, so the shot doesn't flip the court
			FVector Main = Pc->PlayerCameraManager ? Pc->PlayerCameraManager->GetCameraLocation() : A->BallLocation() + FVector(-800, 0, 600);
			const FVector P0 = A->BallLocation(), P1 = B ? B->BallLocation() : P0 + FVector(100, 0, 0);
			FVector Line = (P1 - P0).GetSafeNormal2D(); if (Line.IsNearlyZero()) Line = FVector(1, 0, 0);
			FVector Side = FVector::CrossProduct(Line, FVector::UpVector).GetSafeNormal();
			if (FVector::DotProduct(Side, Main - (P0 + P1) * 0.5f) < 0.f) Side = -Side;
			if (Kind == 1) { Side = (P0 - Ctr(G)).GetSafeNormal2D().RotateAngleAxis(-75.f, FVector::UpVector); if (FVector::DotProduct(Side, Main - P0) < 0.f) Side = (P0 - Ctr(G)).GetSafeNormal2D().RotateAngleAxis(75.f, FVector::UpVector); }
			float Lift = 0.f;
			{	// crystals and props: try this side, the other side, then higher, until the lens sees both marbles
				FCollisionQueryParams Q(SCENE_QUERY_STAT(ZoogiFaceOff), false); Q.AddIgnoredActor(A); if (B) Q.AddIgnoredActor(B); Q.AddIgnoredActor(Cm);
				const FVector Foc = (P0 + P1) * 0.5f; const float Sep = FVector::Dist2D(P0, P1);
				const float D = Kind == 0 ? Sep * 1.05f + 260.f : Kind == 1 ? 340.f : 760.f;
				bool bOk = false;
				for (int32 Try = 0; Try < 6 && !bOk; ++Try)
				{
					const FVector Sd = (Try % 2 == 0) ? Side : -Side; const float Lf = (Try / 2) * 180.f;
					const FVector C = (Kind == 0 && Sep > 700.f) ? P0 + Sd * 330.f - Line * 160.f + FVector(0.f, 0.f, 140.f + Lf) : Foc + Sd * D + FVector(0.f, 0.f, 120.f + Lf);
					if (Try < 4 && FVector::Dist2D(C, Ctr(G)) > Rk(G) + 120.f) continue; // never behind the crowd
					bool bClear = true;
					for (const FVector& Tgt : { P0, P1 }) { FHitResult Hr; if (W->LineTraceSingleByChannel(Hr, C, Tgt, ECC_Camera, Q) || W->LineTraceSingleByChannel(Hr, C, Tgt, ECC_Visibility, Q)) { bClear = false; break; } }
					if (bClear) { Side = Sd; Lift = Lf; bOk = true; }
				}
				if (!bOk) { Lift = 360.f; if (FVector::Dist2D(Foc + Side * D, Ctr(G)) > FVector::Dist2D(Foc - Side * D, Ctr(G))) Side = -Side; }
			}
			GC = FCamS(); GC.Lift = Lift; GC.Cam = Cm; GC.bOn = true; GC.T0 = Now(); GC.Len = Len; GC.Dil = Dil; GC.DilLen = DilLen; GC.Kind = Kind; GC.A = A; GC.B = B; GC.Side = Side;
			Pc->SetViewTargetWithBlend(Cm, 0.f);
			UE_LOG(LogZoogi, Log, TEXT("FACEOFF %s: P%d%s (cam %d, %.1f s, slow %.2f)"), Why, A->PlayerIndex + 1, B ? *FString::Printf(TEXT(" vs P%d"), B->PlayerIndex + 1) : TEXT(""), Kind, Len, Dil);
			G->TakeShotDelayed(FString::Printf(TEXT("faceoff_%s"), Why), 0.05f);
			G->TakeShotDelayed(FString::Printf(TEXT("faceoff_%s_b"), Why), FMath::Max(0.3f, Len * 0.6f) * (Dil < 0.999f ? Dil : 1.f));
			return true;
		}
		void TickCam(AZoogiGameMode* G)
		{
			if (!GC.bOn) return;
			ACameraActor* Cm = GC.Cam.Get(); AZoogiBall* A = GC.A.Get(); AZoogiBall* B = GC.B.Get();
			const float Tc = (float)(Now() - GC.T0);
			if (!Cm || !A || Tc > GC.Len || OtherCam(G)) { EndCam(G); return; } // a REACTION / skill pick takes the screen back
			const float a = FMath::Clamp(Tc / GC.Len, 0.f, 1.f), E = a * a * (3.f - 2.f * a);
			const FVector P0 = A->BallLocation(), P1 = B ? B->BallLocation() : P0;
			FVector Foc, At;
			if (GC.Kind == 0 && FVector::Dist2D(P0, P1) > 700.f)
			{	// far apart: over A's shoulder toward the rival - A big in front, the rival waiting down the line
				const FVector Ln = (P1 - P0).GetSafeNormal2D();
				Foc = FMath::Lerp(P0, P1, 0.35f);
				At = P0 + GC.Side * FMath::Lerp(330.f, 290.f, E) - Ln * 160.f + FVector(0.f, 0.f, 140.f + GC.Lift);
			}
			else if (GC.Kind == 0)
			{
				Foc = (P0 + P1) * 0.5f; const float Sep = FVector::Dist2D(P0, P1);
				const float D = (Sep * 1.05f + 260.f) * FMath::Lerp(1.f, 0.9f, E); // both marbles whole in frame (FOV 50)
				At = Foc + GC.Side * D + FVector(0.f, 0.f, 120.f + Sep * 0.12f + GC.Lift);
			}
			else if (GC.Kind == 1) { Foc = P0; At = P0 + GC.Side * FMath::Lerp(360.f, 290.f, E) + FVector(0.f, 0.f, 110.f + GC.Lift); }
			else { Foc = (P0 + P1) * 0.5f; At = Foc + GC.Side * 760.f + FVector(0.f, 0.f, FMath::Lerp(380.f, 520.f, E) + GC.Lift); }
			Cm->SetActorLocationAndRotation(At, (Foc + FVector(0.f, 0.f, 12.f) - At).Rotation());
			GC.Last = At;
			// both faces turn to the lens for the shot
			if (A->Expression) A->Expression->LookOverride(At, 0.25f);
			if (B && B->Expression) B->Expression->LookOverride(At, 0.25f);
		}
		AZoogiBall* PickTarget(AZoogiGameMode* G, AZoogiBall* A)
		{
			if (AZoogiBall* L = Cast<AZoogiBall>(G->TargetLock.Get())) if (L != A && !L->bOut) return L;
			const FVector V = A->GetBallVelocity(); const FVector Dir = V.GetSafeNormal2D(); if (Dir.IsNearlyZero()) return nullptr;
			AZoogiBall* Best = nullptr; float Bs = -1.f;
			for (AZoogiBall* O : G->Balls)
			{
				if (!O || O == A || O->bOut) continue;
				const FVector D = O->BallLocation() - A->BallLocation(); const float L = D.Size2D(); if (L > 2800.f || L < 1.f) continue;
				const float C = FVector::DotProduct(D / L, Dir); if (C < 0.9f) continue; // within ~25 degrees
				const float Sc = C * 2.f - L / 2800.f; if (Sc > Bs) { Bs = Sc; Best = O; }
			}
			return Best;
		}
		void OnLaunch(AZoogiGameMode* G, AZoogiBall* A)
		{
			S = FShot();
			if (!A || A->bOut) return;
			const bool bTargeted = Cast<AZoogiBall>(G->TargetLock.Get()) != nullptr;
			if (A->bCPU && !Test() && !bTargeted && FMath::FRand() > 0.35f) return;
			AZoogiBall* T = PickTarget(G, A); if (!T) return;
			S.A = A; S.T = T; S.Turn = G->TurnCounter; S.bOn = true; S.LaunchAt = Now(); S.MassA = Mass(A); S.MassT = Mass(T);
			S.bAlly = G->IsAlly(A, T);
			S.bGrudge = !S.bAlly && GKOBy.Contains(T->PlayerIndex) && GKOBy[T->PlayerIndex] == A->PlayerIndex;
			if (S.bGrudge) { Face(A, TEXT("angry"), 2.5f); Face(T, TEXT("scared"), 2.5f); UE_LOG(LogZoogi, Log, TEXT("FACEOFF grudge: P%d comes back for P%d"), A->PlayerIndex + 1, T->PlayerIndex + 1); }
			UE_LOG(LogZoogi, Log, TEXT("FACEOFF launch P%d -> P%d (ally %d, grudge %d, mass %.0f vs %.0f)"), A->PlayerIndex + 1, T->PlayerIndex + 1, S.bAlly ? 1 : 0, S.bGrudge ? 1 : 0, S.MassA, S.MassT);
		}
		void TickShot(AZoogiGameMode* G)
		{
			if (!S.bOn) return;
			AZoogiBall* A = S.A.Get(); AZoogiBall* T = S.T.Get();
			if (!A || !T || G->TurnCounter != S.Turn || Now() - S.LaunchAt > 12.0) { S.bOn = false; return; }
			const float R2 = ZoogiConst::ZoogiRadius * 2.f;
			const float D = FVector::Dist(A->BallLocation(), T->BallLocation()) - R2;
			if (!S.bContact)
			{
				S.MinD = FMath::Min(S.MinD, D);
				const FVector Ln = (T->BallLocation() - A->BallLocation()).GetSafeNormal();
				const float Vc = FVector::DotProduct(A->GetBallVelocity() - T->GetBallVelocity(), Ln);
				// 1 STARE-DOWN (+7 grudge / 8 friendly / 4 goliath flavours): slow-mo right before contact
				if (!S.bStare && !A->bOut && !T->bOut && Vc > 150.f && D / Vc < 0.16f && D > 2.f)
				{
					S.bStare = true;
					const bool bGoliath = S.MassT > S.MassA * 1.6f;
					if (S.bAlly) { Face(A, TEXT("surprised"), 1.6f); Face(T, TEXT("surprised"), 1.6f); }
					else
					{
						Face(A, S.bGrudge ? TEXT("angry") : TEXT("determined"), 1.6f);
						Face(T, bGoliath ? TEXT("smug") : TEXT("scared"), 1.6f);
					}
					StartCam(G, 0, 1.3f, A, T, 0.07f, 1.1f, S.bAlly ? TEXT("friendly_bump") : S.bGrudge ? TEXT("grudge") : bGoliath ? TEXT("goliath") : TEXT("staredown"));
				}
				if (D < 8.f)
				{
					S.bContact = true; S.ContactAt = Now();
					if (S.bAlly) { Face(A, TEXT("sad"), 2.f); Face(T, TEXT("surprised"), 0.8f); FaceLater(T, 0.8f, TEXT("wink"), 1.6f); UE_LOG(LogZoogi, Log, TEXT("FACEOFF friendly bump P%d -> P%d"), A->PlayerIndex + 1, T->PlayerIndex + 1); }
					else { Face(A, TEXT("laughing"), 0.9f); Face(T, TEXT("hurt_dizzy"), 1.2f); }
				}
				// 2 WHIFF: missed by a hair and moving apart
				else if (!S.bWhiff && S.MinD < 70.f && D > S.MinD + 90.f && Vc < 0.f)
				{
					S.bWhiff = true;
					Face(T, TEXT("smug"), 2.2f); Face(A, TEXT("surprised"), 1.0f);
					if (EdgeDist(G, A) < 380.f) FaceLater(A, 1.0f, TEXT("scared"), 1.4f);
					StartCam(G, 0, 1.5f, A, T, 0.25f, 1.0f, TEXT("whiff"));
				}
				return;
			}
			const double Since = Now() - S.ContactAt;
			if (S.bAlly) { if (Since > 3.0) S.bOn = false; return; }
			// after the hit: one of 6 / 4 / 5 / 3, at most one scene a shot
			if (!S.bAfter && Since < 3.0)
			{
				if (A->bOut && T->bOut)
				{	// 6 DOUBLE KO
					S.bAfter = true; Face(A, TEXT("crying"), 1.1f); Face(T, TEXT("crying"), 1.1f); FaceLater(A, 1.1f, TEXT("hurt_dizzy"), 1.6f); FaceLater(T, 1.1f, TEXT("hurt_dizzy"), 1.6f);
					StartCam(G, 2, 1.9f, A, T, 0.3f, 1.2f, TEXT("double_ko"));
				}
				else if (T->bOut && S.MassT > S.MassA * 1.6f)
				{	// 4 DAVID & GOLIATH
					S.bAfter = true; Face(T, TEXT("smug"), 0.45f); FaceLater(T, 0.45f, TEXT("surprised"), 0.5f); FaceLater(T, 0.95f, TEXT("crying"), 1.5f); Face(A, TEXT("laughing"), 2.2f);
					StartCam(G, 0, 1.7f, A, T, 0.35f, 1.1f, TEXT("david_goliath"));
				}
				else if (!A->bOut && !T->bOut && EdgeDist(G, A) < 200.f && FVector::DotProduct(A->GetBallVelocity(), (A->BallLocation() - Ctr(G)).GetSafeNormal2D()) > 200.f)
				{	// 5 REBOUND - the shooter is the one heading off
					S.bAfter = true; Face(A, TEXT("scared"), 1.8f); Face(T, TEXT("laughing"), 1.8f);
					StartCam(G, 1, 1.5f, A, T, 0.35f, 1.0f, TEXT("rebound"));
				}
				else if (!T->bOut && EdgeDist(G, T) < 130.f && T->PlanarSpeed() < 260.f)
				{	// 3 EDGE HANG on the target
					S.bAfter = true; S.bHang = true; S.HangUntil = Now() + 2.4;
					Face(T, TEXT("scared"), 0.8f); FaceLater(T, 0.8f, TEXT("crying"), 1.4f);
					StartCam(G, 1, 2.2f, T, A, 0.4f, 1.6f, TEXT("edge_hang"));
				}
			}
			if (S.bHang && Now() > S.HangUntil)
			{
				S.bHang = false;
				if (T->bOut) { Face(A, TEXT("laughing"), 2.f); UE_LOG(LogZoogi, Log, TEXT("FACEOFF edge hang: P%d fell"), T->PlayerIndex + 1); }
				else { Face(T, TEXT("laughing"), 1.8f); Face(A, TEXT("surprised"), 1.4f); UE_LOG(LogZoogi, Log, TEXT("FACEOFF edge hang: P%d held on"), T->PlayerIndex + 1); }
			}
			// 7 GRUDGE payoff: you survived the comeback
			if (S.bGrudge && !S.bGrudgeCheck && Since > 2.5) { S.bGrudgeCheck = true; if (!T->bOut) { Face(T, TEXT("smug"), 2.f); UE_LOG(LogZoogi, Log, TEXT("FACEOFF grudge: P%d survived"), T->PlayerIndex + 1); } }
			if (Since > 4.0) S.bOn = false;
		}
		void TickKOs(AZoogiGameMode* G)
		{
			for (AZoogiBall* B : G->Balls)
			{
				if (!B) continue;
				if (B->bOut && !GOut.Contains(B->PlayerIndex))
				{
					GOut.Add(B->PlayerIndex);
					if (B->LastHitPlayer >= 0 && B->LastHitPlayer != B->PlayerIndex) GKOBy.Add(B->PlayerIndex, B->LastHitPlayer);
				}
				else if (!B->bOut) GOut.Remove(B->PlayerIndex);
			}
		}
		void TickClash(AZoogiGameMode* G)
		{	// 9 POWER CLASH
			UZoogiFunSys* F = UZoogiFunSys::Get(G); const bool bClash = F && F->ClashOn();
			if (bClash)
			{
				if (!bWasClash)
				{
					AZoogiBall* A = G->GetActiveBall(); AZoogiBall* B = S.T.Get();
					if (A && (!B || B == A)) { float Bd = 1e9f; for (AZoogiBall* O : G->Balls) if (O && O != A && !O->bOut) { const float Dd = FVector::Dist(O->BallLocation(), A->BallLocation()); if (Dd < Bd) { Bd = Dd; B = O; } } }
					ClashA = A; ClashB = B; UE_LOG(LogZoogi, Log, TEXT("FACEOFF power clash: P%d vs P%d"), A ? A->PlayerIndex + 1 : 0, B ? B->PlayerIndex + 1 : 0);
				}
				Face(ClashA.Get(), TEXT("angry"), 0.4f); Face(ClashB.Get(), TEXT("angry"), 0.4f);
			}
			else if (bWasClash) ClashEndAt = Now() + 0.6;
			bWasClash = bClash;
			if (ClashEndAt > 0.0 && Now() > ClashEndAt)
			{
				ClashEndAt = 0.0;
				AZoogiBall* A = ClashA.Get(); AZoogiBall* B = ClashB.Get();
				if (A && B)
				{
					const bool bAWins = !A->bOut && (B->bOut || EdgeDist(G, A) > EdgeDist(G, B));
					Face(bAWins ? A : B, TEXT("laughing"), 2.f); Face(bAWins ? B : A, TEXT("hurt_dizzy"), 2.f);
					UE_LOG(LogZoogi, Log, TEXT("FACEOFF clash result: P%d wins"), (bAWins ? A : B)->PlayerIndex + 1);
				}
			}
		}
		void TickLastOrb(AZoogiGameMode* G, bool bNewTurn)
		{	// 10 LAST ORB
			int32 N = 0; AZoogiOrb* One = nullptr;
			for (AZoogiOrb* O : G->Orbs) if (O && !O->bOut) { ++N; One = O; }
			if (bLastOrbWatch)
			{
				AZoogiOrb* L = LastOrb.Get();
				if (!L || L->bOut)
				{
					bLastOrbWatch = false;
					AZoogiBall* Sc = G->GetActiveBall();
					if (Sc && !Sc->bOut)
					{
						Face(Sc, TEXT("laughing"), 2.6f);
						for (AZoogiBall* O : G->Balls) if (O && O != Sc && !O->bOut) Face(O, TEXT("sad"), 2.2f);
						const FVector P = Sc->BallLocation();
						static const FLinearColor Cols[] = { FLinearColor(1.f, 0.85f, 0.2f), FLinearColor(0.3f, 0.8f, 1.f), FLinearColor(1.f, 0.35f, 0.6f), FLinearColor(0.5f, 1.f, 0.4f) };
						for (int32 i = 0; i < 8; ++i) AZoogiFX::Spawn(G->GetWorld(), P + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(60.f, 220.f)), Cols[i % 4], 90.f, 0.7f, true, 10.f);
						UE_LOG(LogZoogi, Log, TEXT("FACEOFF last orb scored by P%d"), Sc->PlayerIndex + 1);
					}
				}
			}
			if (N == 1 && One && bNewTurn && LastOrbRound != G->RoundNumber && G->Phase == EZoogiPhase::Aiming)
			{
				AZoogiBall* A = G->GetActiveBall(); if (!A || A->bOut) return;
				AZoogiBall* Rv = nullptr; float Bd = 1e9f;
				for (AZoogiBall* O : G->Balls) if (O && O != A && !O->bOut && !G->IsAlly(A, O)) { const float Dd = FVector::Dist2D(O->BallLocation(), One->OrbLocation()); if (Dd < Bd) { Bd = Dd; Rv = O; } }
				LastOrbRound = G->RoundNumber; LastOrb = One; bLastOrbWatch = true;
				Face(A, TEXT("determined"), 2.f); if (Rv) Face(Rv, TEXT("scared"), 2.f);
				if (Rv) StartCam(G, 0, 1.4f, A, Rv, 1.f, 0.f, TEXT("last_orb"));
			}
		}
	}

	namespace
	{
		int32 DemoIdx = 0;
		void Demo(AZoogiGameMode* G)
		{	// -ZoogiFaceOffDemo: each new turn plays the next of the 10 scenes on the shooter + the nearest rival (preview / check)
			AZoogiBall* A = G->GetActiveBall(); if (!A || A->bOut) return;
			AZoogiBall* R = nullptr; AZoogiBall* Al = nullptr; float Bd = 1e9f;
			for (AZoogiBall* O : G->Balls) if (O && O != A && !O->bOut)
			{
				if (G->IsAlly(A, O)) { Al = O; continue; }
				const float Dd = FVector::Dist2D(O->BallLocation(), A->BallLocation()); if (Dd < Bd) { Bd = Dd; R = O; }
			}
			if (!R) return;
			const int32 K = DemoIdx++ % 10;
			switch (K)
			{
			case 0: Face(A, TEXT("determined"), 2.4f); Face(R, TEXT("scared"), 2.4f); StartCam(G, 0, 2.4f, A, R, 1.f, 0.f, TEXT("demo1_staredown")); break;
			case 1: Face(R, TEXT("smug"), 2.4f); Face(A, TEXT("surprised"), 1.2f); FaceLater(A, 1.2f, TEXT("scared"), 1.2f); StartCam(G, 0, 2.4f, A, R, 1.f, 0.f, TEXT("demo2_whiff")); break;
			case 2: Face(R, TEXT("scared"), 1.1f); FaceLater(R, 1.1f, TEXT("crying"), 1.3f); StartCam(G, 1, 2.4f, R, A, 1.f, 0.f, TEXT("demo3_edgehang")); break;
			case 3: Face(R, TEXT("smug"), 0.7f); FaceLater(R, 0.7f, TEXT("surprised"), 0.7f); FaceLater(R, 1.4f, TEXT("crying"), 1.2f); Face(A, TEXT("laughing"), 2.6f); StartCam(G, 0, 2.6f, A, R, 1.f, 0.f, TEXT("demo4_goliath")); break;
			case 4: Face(A, TEXT("scared"), 2.4f); Face(R, TEXT("laughing"), 2.4f); StartCam(G, 1, 2.4f, A, R, 1.f, 0.f, TEXT("demo5_rebound")); break;
			case 5: Face(A, TEXT("crying"), 1.2f); Face(R, TEXT("crying"), 1.2f); FaceLater(A, 1.2f, TEXT("hurt_dizzy"), 1.3f); FaceLater(R, 1.2f, TEXT("hurt_dizzy"), 1.3f); StartCam(G, 2, 2.5f, A, R, 1.f, 0.f, TEXT("demo6_doubleko")); break;
			case 6: Face(A, TEXT("angry"), 2.5f); Face(R, TEXT("scared"), 1.2f); FaceLater(R, 1.2f, TEXT("smug"), 1.3f); StartCam(G, 0, 2.5f, A, R, 1.f, 0.f, TEXT("demo7_grudge")); break;
			case 7: { AZoogiBall* F = Al ? Al : R; Face(A, TEXT("sad"), 2.4f); Face(F, TEXT("surprised"), 1.f); FaceLater(F, 1.f, TEXT("wink"), 1.4f); StartCam(G, 0, 2.4f, A, F, 1.f, 0.f, TEXT("demo8_friendly")); } break;
			case 8: Face(A, TEXT("angry"), 1.3f); Face(R, TEXT("angry"), 1.3f); FaceLater(A, 1.3f, TEXT("laughing"), 1.2f); FaceLater(R, 1.3f, TEXT("hurt_dizzy"), 1.2f); StartCam(G, 0, 2.5f, A, R, 1.f, 0.f, TEXT("demo9_clash")); break;
			default:
			{
				Face(A, TEXT("determined"), 1.3f); Face(R, TEXT("scared"), 1.3f); FaceLater(A, 1.3f, TEXT("laughing"), 1.3f); FaceLater(R, 1.3f, TEXT("sad"), 1.3f);
				const FVector P = A->BallLocation();
				static const FLinearColor Cols[] = { FLinearColor(1.f, 0.85f, 0.2f), FLinearColor(0.3f, 0.8f, 1.f), FLinearColor(1.f, 0.35f, 0.6f), FLinearColor(0.5f, 1.f, 0.4f) };
				for (int32 i = 0; i < 8; ++i) AZoogiFX::Spawn(G->GetWorld(), P + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(60.f, 220.f)), Cols[i % 4], 90.f, 0.7f, true, 10.f);
				StartCam(G, 0, 2.6f, A, R, 1.f, 0.f, TEXT("demo10_lastorb"));
			}
			}
		}
	}

	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (!G || Off() || G->bRoyaleMode) { if (G) EndCam(G); return; }
		if (GG.Get() != G) { GG = G; S = FShot(); GKOBy.Reset(); GOut.Reset(); GLater.Reset(); LastOrbRound = -1; bLastOrbWatch = false; bWasClash = false; EndCam(G); }
		for (int32 i = GLater.Num() - 1; i >= 0; --i) if (Now() >= GLater[i].At) { Face(GLater[i].B.Get(), *GLater[i].Face.ToString(), GLater[i].Secs); GLater.RemoveAt(i); }
		const bool bNewTurn = G->TurnCounter != LastTurn;
		if (LastPhase == EZoogiPhase::Aiming && G->Phase == EZoogiPhase::Rolling) OnLaunch(G, G->GetActiveBall());
		LastPhase = G->Phase; LastTurn = G->TurnCounter;
		static const bool bDemo = FParse::Param(FCommandLine::Get(), TEXT("ZoogiFaceOffDemo"));
		if (bDemo && bNewTurn && G->Phase == EZoogiPhase::Aiming) Demo(G);
		TickKOs(G);
		TickShot(G);
		TickClash(G);
		TickLastOrb(G, bNewTurn);
		TickCam(G);
	}
	float SlowMo() { return (GC.bOn && GC.Dil < 0.999f && Now() - GC.T0 < GC.DilLen) ? GC.Dil : 0.f; }
	bool CamActive() { return GC.bOn; }
}
