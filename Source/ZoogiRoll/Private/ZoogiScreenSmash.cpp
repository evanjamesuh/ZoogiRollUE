// b428: glowing hint spots (rim arc + impact spot), vibration on the impacts, the arena boss kept out of the shots.
// b423 / b424 / b425 (kit models) / b426 (destruction layers) / b427 (demo: alt landmarks, small props, action shots, impact frame + faces): the arena LANDMARKS and the knockout smash - see ZoogiScreenSmash.h
#include "ZoogiScreenSmash.h"
#include "ZoogiRoll.h"
#include "ZoogiGameMode.h"
#include "ZoogiArena.h"
#include "ZoogiBall.h"
#include "ZoogiTypes.h"
#include "ZoogiFX.h"
#include "ZoogiFabFX.h"
#include "ZoogiFilm.h"
#include "ZoogiWallCine.h"
#include "ZoogiWyrmCine.h"
#include "ZoogiExpressionComponent.h"
#include "ZoogiHaptics.h"
#include "ZoogiCosmosBoss.h"
#include "ZoogiWeakCine.h" // b433
#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ImageUtils.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "EngineUtils.h"
#include "Containers/Ticker.h" // b435

namespace ZoogiScreenSmash
{
	namespace
	{
		// a part of a landmark, in the landmark's frame: X = right (along the rim), Y = toward the arena, Z = up (0 = the court floor)
		enum EKind : uint8 { KStay, KFly, KHide, KShow, KDark, KFall /* b427: topples about its base */ };
		struct FPart
		{
			const TCHAR* Shape = TEXT("Cube"); FString Hex; float Glow = 0.f; float Metal = 0.f;
			FVector Pos = FVector::ZeroVector, Size = FVector(100.f); FRotator Rot = FRotator::ZeroRotator; EKind Kind = KStay;
			bool bSpin = false; float Arm = 0.f, Phase = 0.f; bool bCycle = false, bLogo = false;
			// b425: a real model from the arena kits (Mesh / BrokenMesh = an /Game path), H = the height of its group (parts with the same Group
			// share one scale + pivot, like a model split into pieces); Pos = where the group's bottom-centre stands. MatPath = a kit material on a shape.
			FString Mesh, BrokenMesh, MatPath, MidMesh; int32 Layer = 2; /* b426: the layer its break happens on (1 crack, 2 break, 3 collapse); MidMesh = the damaged model worn from layer 1 */ int32 Group = 0; float H = 0.f; float MeshScale = 1.f; FVector MeshOff = FVector::ZeroVector;
			FRotator FallTo = FRotator::ZeroRotator, Rot0 = FRotator::ZeroRotator; float Fall = -1.f; // b427 KFall
			TWeakObjectPtr<AStaticMeshActor> A; TWeakObjectPtr<UMaterialInstanceDynamic> M;
		};
		struct FLmk
		{
			FString Name, Title, Verb, Flash, CrackHex; float Dist = 1250.f, MidZ = 900.f;
			FVector Impact = FVector::ZeroVector, Hub = FVector::ZeroVector; float SpinRate = 0.f;
			TArray<FString> ShardHex; int32 Shards = 40; float ShardMin = 30.f, ShardMax = 120.f, ShardGlow = 0.f;
			int32 Fx = 0; // 0 dust burst, 1 electric (screen), 2 fire, 3 ice / snow, 4 sparkle
			TArray<FPart> Parts;
			TArray<FString> Debris; int32 DebrisN = 0; float DebrisMin = 60.f, DebrisMax = 200.f; // b425: real rock / ice / crystal chunks
			bool bCracksGo = false; FString DebrisHex; // b425: tints the debris models (the ice kit's own material renders black out here)
			TArray<FString> ShardMat; // b425: kit materials for the shard burst (petals, wood ...) - empty = ShardHex colours
		};
		typedef TWeakObjectPtr<AStaticMeshActor> FP;
		struct FFrozen { TWeakObjectPtr<AZoogiBall> B; FVector Lin = FVector::ZeroVector, Ang = FVector::ZeroVector; bool bSim = false; };
		struct FWid { TWeakObjectPtr<UUserWidget> Wd; ESlateVisibility Vis = ESlateVisibility::Visible; };
		struct FState
		{
			TWeakObjectPtr<AZoogiGameMode> G; bool bBuilt = false, bHas = false; FLmk L; int32 Key = -1;
			FVector Base = FVector::ZeroVector, Dir = FVector(1, 0, 0), Sd = FVector(0, 1, 0), Ctr = FVector::ZeroVector; FQuat Q = FQuat::Identity; float Floor = 0.f;
			bool bBroken = false; float T = 0.f, SpinAng = 0.f; TArray<FP> Cracks; TWeakObjectPtr<UMaterialInstanceDynamic> DeadM;
			// the cinematic
			bool bCine = false; float Tl = 0.f; double Last = 0.0; int32 Ev = 0; float Shake = 0.f; int32 Attacker = -1;
			TWeakObjectPtr<AActor> Flyer, OldView; TWeakObjectPtr<ACameraActor> Cam; TWeakObjectPtr<AZoogiBall> Victim; bool bVicHid = false;
			FVector From = FVector::ZeroVector, Imp = FVector::ZeroVector, CamFrom = FVector::ZeroVector; FString VicName, AttName;
			TArray<FFrozen> Frozen; TArray<FWid> Wids;
			// b427 demo: action shots (-ZoogiSmashShot=N), small props, the impact frame
			int32 Shot = 0; struct FProp { FP A; FString Broken; FVector Loc = FVector::ZeroVector; bool bDone = false; };
			TArray<FProp> Props; int32 Combo = 0, ComboPts = 0, Next = 0, Rico = -1, Target = -1; float ComboAt = -10.f;
			TWeakObjectPtr<AActor> Flyer2; TWeakObjectPtr<AZoogiBall> Victim2, Att; bool bVic2Hid = false; FVector From2 = FVector::ZeroVector;
			struct FPair { TWeakObjectPtr<UStaticMeshComponent> N, Src; };
			TArray<FPair> Pairs; TArray<FP> Bk, BkHid, Mark; bool bBk = false;
			TArray<FP> Hint; TArray<FVector> HintSc; bool bHintOn = true; float LmkAng = 0.f; // b428: the glowing hint - an arc on the rim + a spot on the landmark
			struct FBal { FP A; FVector V = FVector::ZeroVector; FRotator Spin = FRotator::ZeroRotator; float Life = 8.f; };
			TArray<FBal> Bal; // b425: kit models fly on a hand-rolled arc (they have no physics bodies)
		};
		FState S;
		float Len = 5.7f; /* b427: per shot, +1 s for the attacker's celebration */ const float tImp = 1.05f, tL2 = 1.6f, tL3 = 2.25f, tHit = 0.2f, tCel = 1.f; // b426: the three destruction layers - CRACK on the impact, BREAK, COLLAPSE
		float Ease(float x) { x = FMath::Clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
		float Seg(float t, float a, float b) { return FMath::Clamp((t - a) / FMath::Max(0.001f, b - a), 0.f, 1.f); }
		// b435 (Evan Dec 4: "when I hit the windmill the vibration was there was good, but I didn't hear any crumbling - I need those sound
		// effects to be more real"): a real collapse is not one bang - it is a crack, the big crash, then pieces landing for a second or two.
		// CRUMBLE plays that as a cascade of the recorded rock / plaster / debris / wood-knock sounds at natural pitch (they were pitched
		// up to 1.3-1.9 = chirpy), wood landmarks (windmill, target board, carpet, stands) get the wooden knocks. Strength 0..1.
		bool LmkWood() { const FString& N = S.L.Name; return N.Contains(TEXT("WINDMILL")) || N.Contains(TEXT("BOARD")) || N.Contains(TEXT("CARPET")) || N.Contains(TEXT("STAND")) || N.Contains(TEXT("GATE")); } // b435
		void Crumble(AZoogiGameMode* G, bool bWood, float Strength, float Secs)
		{
			if (!G) return;
			TWeakObjectPtr<AZoogiGameMode> Gw = G; const double T0 = FPlatformTime::Seconds(); int32 Next = 0;
			const int32 N = FMath::Clamp(FMath::RoundToInt(5.f + 9.f * Strength), 4, 14);
			TArray<float> At; for (int32 i = 0; i < N; ++i) At.Add(Secs * FMath::Pow((i + FMath::FRandRange(0.f, 0.6f)) / N, 1.35f)); // dense at first, then thinning out
			ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 0.6f + 0.3f * Strength, FMath::FRandRange(0.82f, 0.92f));
			// b437: the recorded crumble - a crack for a small hit, the whole collapse (wood or stone) for a big one, then the rubble settling
			if (Strength < 0.5f) ZoogiUtil::PlaySfx(G, TEXT("CrumbleCrack"), 0.9f + 0.4f * Strength, FMath::FRandRange(0.95f, 1.05f));
			else
			{
				ZoogiUtil::PlaySfx(G, bWood ? TEXT("CrumbleWood") : TEXT("CrumbleStone"), 0.8f + 0.3f * Strength, FMath::FRandRange(0.94f, 1.02f));
				if (bWood) ZoogiUtil::PlaySfx(G, TEXT("CrumbleStone"), 0.35f, 1.1f); // the stone base under the timber
				TWeakObjectPtr<AZoogiGameMode> Gd = G;
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Gd, Strength](float) -> bool { if (AZoogiGameMode* G3 = Gd.Get()) ZoogiUtil::PlaySfx(G3, TEXT("CrumbleDebris"), 0.6f + 0.4f * Strength, 1.f); return false; }), FMath::Max(1.f, Secs * 0.7f));
			}
			ZoogiUtil::PlaySfx(G, TEXT("Debris"), 0.5f + 0.3f * Strength, 0.95f);
			if (Strength > 0.6f) ZoogiUtil::PlaySfx(G, TEXT("Rumble"), 0.7f * Strength, 0.85f);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Gw, T0, At, Next, bWood, Strength](float) mutable -> bool
			{
				AZoogiGameMode* G2 = Gw.Get(); if (!G2) return false;
				const float t = (float)(FPlatformTime::Seconds() - T0);
				while (Next < At.Num() && t >= At[Next])
				{
					const float k = (1.f - (float)Next / At.Num()) * 0.6f; // later pieces are smaller / quieter (b437: under the recorded crumble)
					switch ((Next + (bWood ? 1 : 0)) % 4)
					{
					case 0: ZoogiUtil::PlaySfx(G2, TEXT("RockShatter"), (0.45f + 0.5f * k) * (0.6f + 0.4f * Strength), FMath::FRandRange(0.9f, 1.05f)); break;
					case 1: ZoogiUtil::PlaySfx(G2, bWood ? TEXT("WallKnock") : TEXT("RockCrack"), (0.5f + 0.5f * k) * (0.6f + 0.4f * Strength), bWood ? FMath::FRandRange(0.7f, 0.9f) : FMath::FRandRange(0.85f, 1.f)); break;
					case 2: ZoogiUtil::PlaySfx(G2, TEXT("Debris"), (0.4f + 0.5f * k) * (0.6f + 0.4f * Strength), FMath::FRandRange(0.9f, 1.1f)); break;
					default: ZoogiUtil::PlaySfx(G2, bWood ? TEXT("FloorWood") : TEXT("FloorStone"), (0.5f + 0.4f * k), FMath::FRandRange(0.75f, 0.95f)); break;
					}
					++Next;
				}
				return Next < At.Num();
			}));
		}
		void Once(int32 Id, TFunctionRef<void()> Fn) { if (!(S.Ev & (1 << Id))) { S.Ev |= (1 << Id); Fn(); } }
		FRotator Toward(const FVector& LocalDir) { return FRotationMatrix::MakeFromZ(LocalDir.GetSafeNormal()).Rotator(); } // a cylinder / cone's axis along LocalDir
		const FRotator FaceArena = FRotationMatrix::MakeFromZ(FVector(0, 1, 0)).Rotator();
		FPart P(const TCHAR* Shape, const TCHAR* Hex, const FVector& Pos, const FVector& Size, EKind K = KStay, float Glow = 0.f, const FRotator& Rot = FRotator::ZeroRotator)
		{ FPart Pt; Pt.Shape = Shape; Pt.Hex = Hex; Pt.Pos = Pos; Pt.Size = Size; Pt.Kind = K; Pt.Glow = Glow; Pt.Rot = Rot; return Pt; }
		// a shape wearing a kit material
		FPart PM(const TCHAR* Shape, const FString& Mat, const FVector& Pos, const FVector& Size, EKind K = KStay, const FRotator& Rot = FRotator::ZeroRotator)
		{ FPart Pt = P(Shape, TEXT("#FFFFFF"), Pos, Size, K, 0.f, Rot); Pt.MatPath = Mat; return Pt; }
		// a kit model: Rel = "Env/Incoming/volcanic/.../SM_X" (no extension)
		FString GP(const FString& R) { return FString::Printf(TEXT("/Game/%s.%s"), *R, *FPaths::GetBaseFilename(R)); }
		FPart PMesh(const FString& Rel, const FVector& Pos, float H, int32 Group = 0, EKind K = KStay, float Yaw = 0.f, const FString& BrokenRel = FString())
		{ FPart Pt; Pt.Mesh = GP(Rel); if (!BrokenRel.IsEmpty()) Pt.BrokenMesh = GP(BrokenRel); Pt.Pos = Pos; Pt.H = H; Pt.Group = Group; Pt.Kind = K; Pt.Rot = FRotator(0.f, Yaw, 0.f); return Pt; }
		FPart AtL(FPart Pt, int32 L) { Pt.Layer = L; return Pt; }
		FPart Falls(FPart Pt, const FRotator& To, int32 L = 2) { Pt.Kind = KFall; Pt.FallTo = To; Pt.Layer = L; return Pt; }
		int32 ShotArg() { static int32 V = -1; if (V < 0) { V = 0; FParse::Value(FCommandLine::Get(), TEXT("ZoogiSmashShot="), V); } return V; }
		int32 BonusPts() { switch (S.Shot) { case 1: return 200; case 2: return 250; case 4: case 5: return 150; default: return ZoogiConst::ScorePlayer; } }
		const TCHAR* ShotLabel() { switch (S.Shot) { case 1: return TEXT("BULLSEYE  x2"); case 2: return TEXT("DOUBLE SMASH"); case 3: return TEXT("CHAIN REACTION"); case 4: return TEXT("RICOCHET SHOT"); case 5: return TEXT("ICE WALL FINISH"); case 6: return TEXT("DEMOLITION RUN"); case 7: return TEXT("RIDER CAM"); case 8: return TEXT("PROP SMASH"); default: return TEXT("LANDMARK BONUS"); } }
		FPart WithMid(FPart Pt, const FString& Rel) { Pt.MidMesh = GP(Rel); return Pt; }
		FString MR(const TCHAR* N) { return FString::Printf(TEXT("/Game/Env/MeadowRef/M_RefMeadow_%s.M_RefMeadow_%s"), N, N); }
		FString Inf(const TCHAR* N) { return FString::Printf(TEXT("Inferno_World_Free/Meshes/Rocks/%s"), N); }

		// ---- the ten landmarks
		bool Define(const AZoogiGameMode* G, FLmk& L)
		{
			const EZoogiArena Th = AZoogiArena::bAncientActive ? EZoogiArena::Ancient : G->Arena->GetTheme(); // the Ancient islands report Meadow
			const bool bUnder = Th == EZoogiArena::Cosmic && ZoogiUnderrealm::On();
			TArray<FPart>& Ps = L.Parts;
			const TCHAR* Inc = TEXT("Env/Incoming");
			auto K = [&](const TCHAR* Kit, const TCHAR* N) { return FString::Printf(TEXT("%s/%s/%s/%s/StaticMeshes/%s"), Inc, Kit, N, N, N); };
			auto KS = [&](const TCHAR* Kit, const TCHAR* Folder, const TCHAR* N) { return FString::Printf(TEXT("%s/%s/%s/%s/StaticMeshes/%s"), Inc, Kit, Folder, Folder, N); };
			static int32 Alt = -1; if (Alt < 0) { Alt = 0; FParse::Value(FCommandLine::Get(), TEXT("ZoogiLmkAlt="), Alt); }
			if (Alt > 0)
			{	// b427 demo (-ZoogiLmkAlt=N): a second showpiece landmark per arena
				auto TR = [&](const TCHAR* N, const TCHAR* St) { return FString::Printf(TEXT("%s/training/SM_%s/SM_%s/StaticMeshes/SM_%s_%s"), Inc, N, N, N, St); };
				const TArray<FString> Rocks = { Inf(TEXT("SM_RockMid_001")), Inf(TEXT("SM_RockMid_002")), Inf(TEXT("SM_RockSmall_001")), Inf(TEXT("SM_Stone_001")), Inf(TEXT("SM_Stone_002")) };
				const TArray<FString> Boulders = { K(TEXT("tomb"), TEXT("SM_Boulder_A_Broken")), K(TEXT("tomb"), TEXT("SM_Boulder_B_Broken")), K(TEXT("tomb"), TEXT("SM_Boulder_C_Broken")) };
				if (bUnder)
				{
					L.Name = TEXT("SHADOW GATE"); L.Title = TEXT("THE GATE GOES DARK!"); L.Verb = TEXT("BREAKS THE SHADOW GATE"); L.Dist = 1500.f; L.MidZ = 900.f;
					L.Impact = FVector(0, 200, 1000); L.ShardHex = { TEXT("#B04AFF"), TEXT("#6A3AFF"), TEXT("#FFFFFF") }; L.Shards = 40; L.ShardGlow = 4.f; L.Fx = 4;
					L.Debris = { K(TEXT("neon"), TEXT("SM_NC_Crystal_s0")), FString(TEXT("Env/AlienCrystal/SM_AlienCrystal")) }; L.DebrisN = 12;
					Ps.Add(PMesh(TEXT("Env/ShadowRealm/SM_Shadow_Architecture"), FVector(0, 0, -200), 2200.f, 1, KStay));
					Ps.Add(PMesh(TEXT("Env/ShadowRealm/SM_Shadow_Emblem"), FVector(0, 160, 700), 700.f, 2, KFly));
					Ps.Add(PMesh(TEXT("Env/ShadowRealm/SM_Shadow_Energy"), FVector(0, 0, -200), 2200.f, 3, KHide));
					return true;
				}
				switch (Th)
				{
				case EZoogiArena::Training:
					if (Alt == 2)
					{
						L.Name = TEXT("ROPE BRIDGE"); L.Title = TEXT("BRIDGE OUT!"); L.Verb = TEXT("SNAPS THE ROPE BRIDGE"); L.Dist = 1300.f; L.MidZ = 500.f;
						L.Impact = FVector(0, 150, 520); L.ShardHex = { TEXT("#8A5A2C"), TEXT("#C89A5A") }; L.Shards = 50; L.ShardMin = 30.f; L.ShardMax = 110.f; L.ShardMat = { MR(TEXT("BarkBrown")), MR(TEXT("GrowthRings")) };
						Ps.Add(WithMid(PMesh(TR(TEXT("Bridge_Training"), TEXT("Intact")), FVector(0, 0, 250), -2600.f, 1, KStay, 0.f, TR(TEXT("Bridge_Training"), TEXT("Destroyed"))), TR(TEXT("Bridge_Training"), TEXT("Damaged"))));
						return true;
					}
					L.Name = TEXT("PAGODA"); L.Title = TEXT("PAGODA DOWN!"); L.Verb = TEXT("BRINGS DOWN THE PAGODA"); L.Dist = 1400.f; L.MidZ = 900.f;
					L.Impact = FVector(0, 320, 1000); L.ShardHex = { TEXT("#C83A32"), TEXT("#8A5A2C"), TEXT("#2CA79F") }; L.Shards = 60; L.ShardMin = 30.f; L.ShardMax = 100.f;
					L.Debris = Rocks; L.DebrisN = 10; L.DebrisMin = 60.f; L.DebrisMax = 200.f;
					Ps.Add(WithMid(PMesh(TR(TEXT("PagodaA_Training"), TEXT("Intact")), FVector(0, 0, -200), 2400.f, 1, KStay, 0.f, TR(TEXT("PagodaA_Training"), TEXT("Destroyed"))), TR(TEXT("PagodaA_Training"), TEXT("Damaged"))));
					Ps.Add(AtL(WithMid(PMesh(TR(TEXT("PagodaB_Training"), TEXT("Intact")), FVector(1150, -200, -300), 1700.f, 2, KStay, 0.f, TR(TEXT("PagodaB_Training"), TEXT("Destroyed"))), TR(TEXT("PagodaB_Training"), TEXT("Damaged"))), 3));
					return true;
				case EZoogiArena::Cosmic:
				{
					L.Name = TEXT("HALO RING"); L.Title = TEXT("HALO RING BROKEN!"); L.Verb = TEXT("BREAKS THE HALO RING"); L.Dist = 1900.f; L.MidZ = 600.f;
					L.Impact = FVector(0, 1000, 620); L.ShardHex = { TEXT("#FFFFFF"), TEXT("#6AD8FF"), TEXT("#B98CFF") }; L.Shards = 45; L.ShardGlow = 5.f; L.Fx = 4;
					L.Debris = { K(TEXT("neon"), TEXT("SM_NC_Crystal_s0")) }; L.DebrisN = 10;
					Ps.Add(PM(TEXT("Sphere"), TEXT("/Game/Env/Cosmic/M_CosmicPlanet.M_CosmicPlanet"), FVector(0, -900, 1800), FVector(1700)));
					static const TCHAR* Yw[] = { TEXT("023"), TEXT("067"), TEXT("113"), TEXT("157"), TEXT("203"), TEXT("247"), TEXT("293"), TEXT("337") };
					for (int32 i = 0; i < 8; ++i) Ps.Add(AtL(PMesh(KS(TEXT("cosmic"), TEXT("SM_HaloRing"), *FString::Printf(TEXT("SM_CosmicHaloRing_Chunk_Yaw%s_01"), Yw[i])), FVector(0, 0, 500), -2300.f, 1, KFly), 1 + (i % 3)));
					return true;
				}
				case EZoogiArena::Volcanic:
				{
					L.Name = TEXT("RIM SPIRE"); L.Title = TEXT("THE SPIRE TOPPLES!"); L.Verb = TEXT("TOPPLES THE RIM SPIRE"); L.Dist = 1400.f; L.MidZ = 900.f;
					L.Impact = FVector(0, 260, 1000); L.ShardHex = { TEXT("#FF7A1A"), TEXT("#FFB030") }; L.Shards = 25; L.ShardGlow = 6.f; L.Fx = 2; L.Debris = Rocks; L.DebrisN = 18; L.DebrisMin = 90.f; L.DebrisMax = 320.f;
					// the kit's rim spire is a wide rim piece - a tall crag reads as a spire and topples clearly; the lava pours where it stood
					Ps.Add(Falls(PMesh(Inf(TEXT("SM_Crag_001")), FVector(0, 0, -400), 2700.f, 1), FRotator(-82.f, 0.f, 0.f)));
					Ps.Add(PMesh(Inf(TEXT("SM_RockBig_001")), FVector(-500, -100, -400), 900.f, 2));
					Ps.Add(PMesh(Inf(TEXT("SM_RockBig_003")), FVector(520, -150, -400), 700.f, 3));
					Ps.Add(AtL(PMesh(K(TEXT("volcanic"), TEXT("SM_VolcanicLavaFall_Intact")), FVector(0, -250, -700), 2400.f, 4, KShow), 3));
					return true;
				}
				case EZoogiArena::Arabian:
					L.Name = TEXT("MINARET"); L.Title = TEXT("THE MINARET FALLS!"); L.Verb = TEXT("TOPPLES THE MINARET"); L.Dist = 1400.f; L.MidZ = 900.f;
					L.Impact = FVector(-700, 260, 1200); L.ShardHex = { TEXT("#E0B040"), TEXT("#F5D36A"), TEXT("#FFFFFF") }; L.Shards = 50; L.ShardGlow = 0.5f; L.Debris = Boulders; L.DebrisN = 12; L.DebrisMin = 70.f; L.DebrisMax = 220.f;
					Ps.Add(Falls(WithMid(PMesh(K(TEXT("arabian"), TEXT("SM_AN_Tower_s0")), FVector(-700, 0, -400), 3000.f, 1), K(TEXT("arabian"), TEXT("SM_AN_Tower_s1"))), FRotator(-58.f, 0.f, 0.f)));
					Ps.Add(AtL(PMesh(K(TEXT("arabian"), TEXT("SM_AN_DomeHall_s0")), FVector(800, 0, -300), 1700.f, 2, KStay, 0.f, K(TEXT("arabian"), TEXT("SM_AN_DomeHall_s2"))), 3)); // crushed by the falling tower
					return true;
				case EZoogiArena::Tomb:
					L.Name = TEXT("CAPSTONE"); L.Title = TEXT("CAPSTONE BLOWN OFF!"); L.Verb = TEXT("BLOWS THE CAPSTONE OFF THE PYRAMID"); L.Dist = 1900.f; L.MidZ = 1300.f;
					L.Impact = FVector(0, 250, 2050); L.ShardHex = { TEXT("#E8B830"), TEXT("#D9B26A"), TEXT("#FFF0A0") }; L.Shards = 50; L.ShardGlow = 1.f; L.Debris = Boulders; L.DebrisN = 16; L.DebrisMin = 70.f; L.DebrisMax = 260.f;
					Ps.Add(PMesh(K(TEXT("tomb"), TEXT("SM_Pyramid")), FVector(0, 0, -500), 2700.f, 1, KStay));
					Ps.Add(P(TEXT("Cone"), TEXT("#E8B830"), FVector(0, 0, 2120), FVector(560, 560, 460), KFly, 1.2f));
					Ps.Add(AtL(PMesh(K(TEXT("tomb"), TEXT("SM_SunOrb")), FVector(0, 0, 2400), 340.f, 2, KFly), 3));
					for (int32 sd = -1; sd <= 1; sd += 2) Ps.Add(PMesh(K(TEXT("tomb"), TEXT("SM_Obelisk")), FVector(sd * 1500.f, 700.f, -300.f), 1500.f, 3 + (sd > 0), KStay));
					return true;
				case EZoogiArena::Frozen:
				{
					L.Name = TEXT("FROZEN FALLS"); L.Title = TEXT("FROZEN FALLS SHATTERED!"); L.Verb = TEXT("SHATTERS THE FROZEN FALLS"); L.Dist = 1300.f; L.MidZ = 1000.f;
					L.Impact = FVector(0, 260, 1100); L.ShardHex = { TEXT("#E8FBFF"), TEXT("#BFEFFF"), TEXT("#FFFFFF") }; L.Shards = 50; L.ShardGlow = 1.f; L.Fx = 3;
					L.Debris = { TEXT("IceAttack/IceAttack/Models/SM_IceWall01"), TEXT("IceAttack/IceAttack/Models/SM_IceWall05"), TEXT("IceAttack/IceAttack/Models/SM_Debris02"), TEXT("IceAttack/IceAttack/Models/SM_Spike04") }; L.DebrisN = 20; L.DebrisMin = 90.f; L.DebrisMax = 320.f; L.DebrisHex = TEXT("#BFEFFF");
					auto Ice = [](FPart Pt, const TCHAR* Hx = TEXT("#9FE4FF")) { Pt.Hex = Hx; Pt.Glow = 0.4f; Pt.Metal = 0.1f; return Pt; };
					Ps.Add(AtL(Ice(PMesh(TEXT("IceAttack/IceAttack/Models/SM_IceWall01"), FVector(-620, 0, -300), 2300.f, 1, KHide)), 3));
					Ps.Add(Ice(PMesh(TEXT("IceAttack/IceAttack/Models/SM_IceWall05"), FVector(0, -40, -300), 2700.f, 2, KHide), TEXT("#7AD4FF")));
					Ps.Add(AtL(Ice(PMesh(TEXT("IceAttack/IceAttack/Models/SM_IceWall06"), FVector(620, 0, -300), 2200.f, 3, KHide)), 3));
					static const float Sx[] = { -700.f, -350.f, 0.f, 330.f, 690.f };
					for (int32 i = 0; i < 5; ++i) Ps.Add(AtL(Ice(PMesh(i % 2 ? TEXT("IceAttack/IceAttack/Models/SM_IceSpikes01_Spike02") : TEXT("IceAttack/IceAttack/Models/SM_IceSpikes01_Spike01"), FVector(Sx[i], 40.f * (i % 3), -300), 600.f + 130.f * (i % 3), 4 + i, KShow, 70.f * i)), i == 2 ? 2 : 3));
					return true;
				}
				case EZoogiArena::Meadow:
				{
					L.Name = TEXT("WATERMILL"); L.Title = TEXT("WATERMILL WRECKED!"); L.Verb = TEXT("WRECKS THE WATERMILL"); L.Dist = 1350.f; L.MidZ = 700.f;
					L.Hub = FVector(420, 260, 650); L.Impact = L.Hub; L.SpinRate = 35.f;
					L.ShardHex = { TEXT("#8A5A2C"), TEXT("#C89A5A"), TEXT("#6AC8F0") }; L.Shards = 70; L.ShardMin = 20.f; L.ShardMax = 80.f; L.ShardMat = { MR(TEXT("BarkBrown")), MR(TEXT("GrowthRings")), MR(TEXT("BarkBrown")), MR(TEXT("Leaf_0")) };
					Ps.Add(PM(TEXT("Cube"), MR(TEXT("PaleCarvedStone")), FVector(-520, 0, 300), FVector(1000, 800, 1200)));
					Ps.Add(AtL(PM(TEXT("Cone"), MR(TEXT("DistantCoralRoof")), FVector(-520, 0, 1180), FVector(1400, 1200, 560), KFly), 3));
					Ps.Add(PM(TEXT("Cube"), MR(TEXT("BarkBrown")), FVector(-520, 405, 120), FVector(220, 20, 380)));
					Ps.Add(PM(TEXT("Cube"), MR(TEXT("BarkBrown")), FVector(-40, 200, 650), FVector(900, 70, 70)));
					Ps.Add(P(TEXT("Cube"), TEXT("#4AB8E8"), FVector(420, 260, -60), FVector(520, 900, 60), KStay, 0.4f));
					Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("BarkBrown")), L.Hub, FVector(1300, 1300, 110), KFly, FaceArena));
					Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("GrowthRings")), L.Hub + FVector(0, 4, 0), FVector(1080, 1080, 126), KFly, FaceArena));
					for (int32 i = 0; i < 8; ++i) { FPart Pd = PM(TEXT("Cube"), MR(TEXT("BarkBrown")), L.Hub, FVector(60, 260, 230), KFly); Pd.bSpin = true; Pd.Arm = 660.f; Pd.Phase = 45.f * i; Pd.Layer = 1 + (i % 2); Ps.Add(Pd); }
					return true;
				}
				case EZoogiArena::Neon:
				{
					L.Name = TEXT("NEON PAGODA"); L.Title = TEXT("PAGODA SMASHED!"); L.Verb = TEXT("SMASHES THE NEON PAGODA"); L.Flash = TEXT("LIGHTS OUT"); L.Dist = 1400.f; L.MidZ = 1000.f;
					L.Impact = FVector(0, 320, 1100); L.ShardHex = { TEXT("#FF1E8C"), TEXT("#3FE0FF"), TEXT("#FFE14A"), TEXT("#FFFFFF") }; L.Shards = 60; L.ShardGlow = 6.f; L.Fx = 1;
					L.Debris = { K(TEXT("neon"), TEXT("SM_NC_Crystal_s0")) }; L.DebrisN = 10;
					Ps.Add(WithMid(PMesh(K(TEXT("neon"), TEXT("SM_NC_Pagoda_s0")), FVector(0, 0, -200), 2500.f, 1, KStay, 0.f, K(TEXT("neon"), TEXT("SM_NC_Pagoda_s2"))), K(TEXT("neon"), TEXT("SM_NC_Pagoda_s1"))));
					Ps.Add(P(TEXT("Cube"), TEXT("#0A0C14"), FVector(1150, 0, 900), FVector(460, 60, 2300)));
					static const TCHAR* Lc[] = { TEXT("#FF1E8C"), TEXT("#3FE0FF"), TEXT("#FFE14A"), TEXT("#7CFF5A"), TEXT("#B06AFF") };
					static const int32 Ll[] = { 1, 2, 2, 3, 3 };
					for (int32 i = 0; i < 5; ++i) Ps.Add(AtL(P(TEXT("Cube"), Lc[i], FVector(1150, 40, 1820.f - 430.f * i), FVector(340, 40, 330), KFly, 10.f), Ll[i])); // the sign's letters drop one by one
					return true;
				}
				default: break;
				}
			}
			if (bUnder)
			{	// UNDERREALM (b425): the kit's crystal cluster (cracks to its dmg2 model) on a shadow-stone rock, alien crystals either side
				L.Name = TEXT("GEODE"); L.Title = TEXT("GEODE SHATTERED!"); L.Verb = TEXT("SHATTERS THE CRYSTAL GEODE"); L.Dist = 1300.f; L.MidZ = 600.f;
				L.Impact = FVector(0, 250, 600); L.ShardHex = { TEXT("#B04AFF"), TEXT("#FF4AD8"), TEXT("#6A3AFF"), TEXT("#FFFFFF") }; L.Shards = 40; L.ShardMin = 30.f; L.ShardMax = 110.f; L.ShardGlow = 4.f; L.Fx = 4;
				L.Debris = { K(TEXT("neon"), TEXT("SM_NC_Crystal_s0")), FString(TEXT("Env/AlienCrystal/SM_AlienCrystal")) }; L.DebrisN = 12; L.DebrisMin = 60.f; L.DebrisMax = 220.f;
				Ps.Add(PM(TEXT("Sphere"), TEXT("/Game/Env/ShadowRealm/M_Shadow_Cliff.M_Shadow_Cliff"), FVector(0, -250, 200), FVector(2000, 1100, 1500)));
				Ps.Add(WithMid(PMesh(*K(TEXT("cosmic"), TEXT("SM_CrystalCluster")), FVector(0, 120, -150), 1500.f, 1, KStay, 0.f, *K(TEXT("cosmic"), TEXT("SM_CrystalCluster_dmg2"))), K(TEXT("cosmic"), TEXT("SM_CrystalCluster_dmg1"))));
				Ps.Add(PMesh(TEXT("Env/AlienCrystal/SM_AlienCrystal"), FVector(-750, 250, -100), 800.f, 2, KFly, 20.f));
				Ps.Add(AtL(PMesh(TEXT("Env/AlienCrystal/SM_AlienCrystal"), FVector(760, 200, -100), 650.f, 3, KFly, 140.f), 3));
				return true;
			}
			switch (Th)
			{
			case EZoogiArena::Meadow:
			{	// MEADOW (b425): the windmill in the arena's own materials - carved stone tower, coral roof, oak sails, white canvas
				L.Name = TEXT("WINDMILL"); L.Title = TEXT("WINDMILL WRECKED!"); L.Verb = TEXT("WRECKS THE WINDMILL"); L.Dist = 1350.f; L.MidZ = 800.f;
				L.Hub = FVector(0, 360, 1000); L.Impact = L.Hub; L.SpinRate = 45.f;
				L.ShardHex = { TEXT("#FF8FB8"), TEXT("#FFE066"), TEXT("#FFFFFF"), TEXT("#9BE36A") }; L.Shards = 70; L.ShardMin = 18.f; L.ShardMax = 50.f; L.Fx = 0;
								L.ShardMat = { MR(TEXT("PetalPink")), MR(TEXT("PetalWhite")), MR(TEXT("PetalLilac")), MR(TEXT("Leaf_0")), MR(TEXT("BarkBrown")) };
				Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("FineStoneJoints")), FVector(0, 0, -150), FVector(860, 860, 500)));
				Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("PaleCarvedStone")), FVector(0, 0, -200), FVector(620, 620, 2600)));
				Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("BarkBrown")), FVector(0, 0, 1090), FVector(700, 700, 40)));
				Ps.Add(AtL(PM(TEXT("Cone"), MR(TEXT("DistantCoralRoof")), FVector(0, 0, 1300), FVector(780, 780, 440), KFly), 3)); // the roof slides off last
				Ps.Add(PM(TEXT("Cube"), MR(TEXT("BarkBrown")), FVector(0, 305, 120), FVector(200, 20, 320)));
				Ps.Add(PM(TEXT("Cube"), MR(TEXT("BarkBrown")), FVector(0, 305, 650), FVector(140, 20, 160)));
				Ps.Add(PM(TEXT("Cube"), MR(TEXT("BarkBrown")), FVector(0, 290, 400), FVector(500, 30, 30)));
				Ps.Add(PM(TEXT("Sphere"), MR(TEXT("BarkBrown")), L.Hub, FVector(170)));
				for (int32 i = 0; i < 4; ++i)
				{
					FPart Sl = PM(TEXT("Cube"), MR(TEXT("BarkBrown")), L.Hub + FVector(0, 15, 0), FVector(60, 30, 1000), i < 2 ? KFly : KStay);
					Sl.bSpin = true; Sl.Arm = 560.f; Sl.Phase = 90.f * i; Ps.Add(Sl);
					for (int32 r = 0; r < 4; ++r) { FPart Rg = PM(TEXT("Cube"), MR(TEXT("BarkBrown")), L.Hub + FVector(0, 20, 0), FVector(260, 20, 18), i < 2 ? KFly : KStay); Rg.bSpin = true; Rg.Arm = 300.f + 170.f * r; Rg.Phase = 90.f * i; Ps.Add(Rg); } // the lattice
					FPart Cl = PM(TEXT("Cube"), MR(TEXT("CloudWhite")), L.Hub + FVector(0, 32, 0), FVector(230, 6, 680), i < 2 ? KFly : KStay);
					Cl.bSpin = true; Cl.Arm = 640.f; Cl.Phase = 90.f * i + 4.f; Cl.Kind = KFly; Cl.Layer = i < 2 ? 1 : 3; Ps.Add(Cl); // the canvas
				}
				return true;
			}
			case EZoogiArena::Frozen:
			{	// FROZEN RING (b425): the kit's ice obelisk with a penguin statue - it shatters to a jagged stump of real ice spikes
				L.Name = TEXT("ICE PILLAR"); L.Title = TEXT("ICE PILLAR SHATTERED!"); L.Verb = TEXT("SHATTERS THE ICE PILLAR"); L.Dist = 1250.f; L.MidZ = 1000.f;
				L.Impact = FVector(0, 260, 1000); L.ShardHex = { TEXT("#E8FBFF"), TEXT("#BFEFFF"), TEXT("#FFFFFF") }; L.Shards = 40; L.ShardMin = 20.f; L.ShardMax = 70.f; L.ShardGlow = 1.f; L.Fx = 3;
				L.Debris = { TEXT("IceAttack/IceAttack/Models/SM_IceWall01"), TEXT("IceAttack/IceAttack/Models/SM_IceWall05"), TEXT("IceAttack/IceAttack/Models/SM_IceWall06"), TEXT("IceAttack/IceAttack/Models/SM_Debris02"), TEXT("IceAttack/IceAttack/Models/SM_Spike04"), TEXT("IceAttack/IceAttack/Models/SM_Spike05") };
				L.DebrisN = 16; L.DebrisMin = 90.f; L.DebrisMax = 300.f; L.DebrisHex = TEXT("#BFEFFF");
				auto Ice = [](FPart Pt) { Pt.Hex = TEXT("#B8ECFF"); Pt.Glow = 0.35f; Pt.Metal = 0.1f; return Pt; };
				Ps.Add(Ice(PMesh(TEXT("Frozen/RR2/Meshes/SM_Frozen_IceObelisk_s0"), FVector(0, 0, -250), 2300.f, 1, KHide)));
				Ps.Add(Ice(PMesh(TEXT("IceAttack/IceAttack/Models/SM_IceSpikes01_Spike01"), FVector(0, 0, -250), 900.f, 2, KShow)));
				Ps.Add(Ice(PMesh(TEXT("IceAttack/IceAttack/Models/SM_IceSpikes01_Spike02"), FVector(-230, 80, -250), 650.f, 3, KShow, 70.f)));
				Ps.Add(Ice(PMesh(TEXT("IceAttack/IceAttack/Models/SM_Spike03"), FVector(240, -40, -250), 750.f, 4, KShow, 200.f)));
				const float Tz = 2050.f; // the penguin on top
				Ps.Add(P(TEXT("Cylinder"), TEXT("#E8FBFF"), FVector(0, 0, Tz), FVector(520, 520, 60), KFly, 0.8f));
				Ps.Add(P(TEXT("Sphere"), TEXT("#14161C"), FVector(0, 0, Tz + 190), FVector(280, 250, 360), KFly));
				Ps.Add(P(TEXT("Sphere"), TEXT("#F4F6FA"), FVector(0, 70, Tz + 170), FVector(210, 130, 290), KFly));
				Ps.Add(P(TEXT("Sphere"), TEXT("#14161C"), FVector(0, 20, Tz + 410), FVector(190), KFly));
				Ps.Add(P(TEXT("Cone"), TEXT("#FF9A1A"), FVector(0, 130, Tz + 405), FVector(60, 60, 100), KFly, 0.f, FaceArena));
				for (int32 sd = -1; sd <= 1; sd += 2) Ps.Add(P(TEXT("Sphere"), TEXT("#FF9A1A"), FVector(sd * 70.f, 60, Tz + 40), FVector(90, 120, 30), KFly));
				for (FPart& Pt : Ps) if (Pt.Kind == KFly) Pt.Layer = 1; // the shock knocks the penguin off first
				return true;
			}
			case EZoogiArena::Volcanic:
			{	// VOLCANIC PIT (b425): the kit's fortress wall holding back the lava - it shatters (its Shattered model) and the kit's lava fall pours through
				L.Name = TEXT("LAVA DAM"); L.Title = TEXT("THE DAM BURSTS!"); L.Verb = TEXT("BURSTS THE LAVA DAM"); L.Dist = 1300.f; L.MidZ = 600.f;
				L.Impact = FVector(0, 250, 500); L.ShardHex = { TEXT("#FF7A1A"), TEXT("#FFB030") }; L.Shards = 25; L.ShardMin = 20.f; L.ShardMax = 60.f; L.ShardGlow = 6.f; L.Fx = 2;
				L.Debris = { Inf(TEXT("SM_RockMid_001")), Inf(TEXT("SM_RockMid_002")), Inf(TEXT("SM_RockMid_003")), Inf(TEXT("SM_RockSmall_001")), Inf(TEXT("SM_RockSmall_002")), Inf(TEXT("SM_Stone_001")), Inf(TEXT("SM_Stone_002")) };
				L.DebrisN = 18; L.DebrisMin = 90.f; L.DebrisMax = 320.f;
				const TCHAR* Fw = TEXT("SM_VolcanicFortressWall_Intact");
				const TCHAR* Fc = TEXT("SM_VolcanicFortressWall_Cracked");
				Ps.Add(WithMid(PMesh(*KS(TEXT("volcanic"), Fw, Fw), FVector(0, 0, -300), 1600.f, 1, KStay, 0.f, *K(TEXT("volcanic"), TEXT("SM_VolcanicFortressWall_Shattered"))), KS(TEXT("volcanic"), Fc, Fc)));
				Ps.Add(WithMid(PMesh(*KS(TEXT("volcanic"), Fw, TEXT("SM_VolcanicFortressWall_Intact_Cracks")), FVector(0, 0, -300), 1600.f, 1, KHide), KS(TEXT("volcanic"), Fc, TEXT("SM_VolcanicFortressWall_Cracked_Cracks"))));
				Ps.Add(WithMid(PMesh(*KS(TEXT("volcanic"), Fw, TEXT("SM_VolcanicFortressWall_Intact_Obsidian")), FVector(0, 0, -300), 1600.f, 1, KHide), KS(TEXT("volcanic"), Fc, TEXT("SM_VolcanicFortressWall_Cracked_Obsidian"))));
				Ps.Add(AtL(PMesh(*K(TEXT("volcanic"), TEXT("SM_VolcanicLavaFall_Intact")), FVector(0, -150, -700), 2600.f, 2, KShow), 3)); // the lava pours once the wall is down
				const TCHAR* Sp = TEXT("SM_VolcanicRimSpire_A_Intact");
				for (int32 sd = -1; sd <= 1; sd += 2)
				{
					const int32 Gp = sd < 0 ? 3 : 4; const FVector At(sd * 1350.f, 0.f, -500.f); const float Yw = sd < 0 ? 0.f : 180.f;
					Ps.Add(PMesh(*KS(TEXT("volcanic"), Sp, Sp), At, 2400.f, Gp, KStay, Yw));
					Ps.Add(PMesh(*KS(TEXT("volcanic"), Sp, TEXT("SM_VolcanicRimSpire_A_Intact_Cracks")), At, 2400.f, Gp, KStay, Yw));
					Ps.Add(PMesh(*KS(TEXT("volcanic"), Sp, TEXT("SM_VolcanicRimSpire_A_Intact_Obsidian")), At, 2400.f, Gp, KStay, Yw));
				}
				return true;
			}
			case EZoogiArena::Cosmic:
			{	// COSMIC (b425): the kit's satellite pad on a floating rock, an emitter pylon (cracks to dmg2), a textured planet behind
				L.Name = TEXT("SATELLITE"); L.Title = TEXT("SATELLITE DOWN!"); L.Verb = TEXT("WRECKS THE SATELLITE"); L.Dist = 1500.f; L.MidZ = 1000.f;
				L.Impact = FVector(0, 200, 1150); L.ShardHex = { TEXT("#FFFFFF"), TEXT("#FFE66A"), TEXT("#B98CFF"), TEXT("#6AD8FF") }; L.Shards = 45; L.ShardMin = 20.f; L.ShardMax = 60.f; L.ShardGlow = 5.f; L.Fx = 4;
				L.Debris = { K(TEXT("neon"), TEXT("SM_NC_Crystal_s0")), Inf(TEXT("SM_RockSmall_003")), Inf(TEXT("SM_Stone_004")) }; L.DebrisN = 10; L.DebrisMin = 60.f; L.DebrisMax = 180.f;
				FPart Pl = PM(TEXT("Sphere"), TEXT("/Game/Env/Cosmic/M_CosmicPlanet.M_CosmicPlanet"), FVector(0, -900, 1700), FVector(1700)); Ps.Add(Pl);
				Ps.Add(PMesh(Inf(TEXT("SM_RockBig_001")), FVector(0, 0, 200), 550.f, 1, KStay));
				static const TCHAR* Chunks[] = { TEXT("SM_CosmicSatellitePad_Chunk_BackLeft_01"), TEXT("SM_CosmicSatellitePad_Chunk_BackRight_01"), TEXT("SM_CosmicSatellitePad_Chunk_FrontLeft_01"), TEXT("SM_CosmicSatellitePad_Chunk_FrontRight_01") };
				for (const TCHAR* Ch : Chunks) Ps.Add(PMesh(*KS(TEXT("cosmic"), TEXT("SM_SatellitePad"), Ch), FVector(0, 0, 720), -900.f, 2, KFly)); // the pad is flat: fit its width
				Ps.Add(WithMid(PMesh(*K(TEXT("cosmic"), TEXT("SM_EmitterPylon")), FVector(700, -150, -300), 1300.f, 3, KStay, 0.f, *K(TEXT("cosmic"), TEXT("SM_EmitterPylon_dmg2"))), K(TEXT("cosmic"), TEXT("SM_EmitterPylon_dmg1"))));
				Ps.Add(AtL(PMesh(*K(TEXT("cosmic"), TEXT("SM_CrystalCluster")), FVector(-520, 120, 640), 420.f, 4, KFly, 40.f), 1));
				return true;
			}
			case EZoogiArena::Arabian:
			{	// ARABIAN NIGHTS (b425): the kit's domed hall (caves in to its s2 model), a kit tower, the flying carpet
				L.Name = TEXT("PALACE DOME"); L.Title = TEXT("DOME SMASHED!"); L.Verb = TEXT("CAVES IN THE PALACE DOME"); L.Dist = 1400.f; L.MidZ = 800.f;
				L.Impact = FVector(0, 500, 1000); L.ShardHex = { TEXT("#E0B040"), TEXT("#F5D36A"), TEXT("#3FA0E0"), TEXT("#FFFFFF") }; L.Shards = 50; L.ShardMin = 30.f; L.ShardMax = 90.f; L.ShardGlow = 0.5f; L.Fx = 0;
				L.Debris = { K(TEXT("tomb"), TEXT("SM_Boulder_A_Broken")), K(TEXT("tomb"), TEXT("SM_Boulder_B_Broken")), K(TEXT("tomb"), TEXT("SM_Boulder_C_Broken")) }; L.DebrisN = 12; L.DebrisMin = 70.f; L.DebrisMax = 220.f;
				Ps.Add(WithMid(PMesh(*K(TEXT("arabian"), TEXT("SM_AN_DomeHall_s0")), FVector(0, 0, -300), 2000.f, 1, KStay, 0.f, *K(TEXT("arabian"), TEXT("SM_AN_DomeHall_s2"))), K(TEXT("arabian"), TEXT("SM_AN_DomeHall_s1"))));
				Ps.Add(AtL(PMesh(*K(TEXT("arabian"), TEXT("SM_AN_Tower_s0")), FVector(1250, -150, -500), 2800.f, 2, KStay, 0.f, *K(TEXT("arabian"), TEXT("SM_AN_Tower_s1"))), 3)); // the tower takes damage as the dome comes down
				Ps.Add(PMesh(*K(TEXT("arabian"), TEXT("SM_AN_Tower_s0")), FVector(-1250, -150, -500), 2400.f, 3, KStay, 90.f));
				Ps.Add(AtL(P(TEXT("Cube"), TEXT("#C0263A"), FVector(-300, 560, 1350), FVector(420, 280, 25), KFly, 0.3f, FRotator(0.f, 0.f, -12.f)), 1)); // the carpet
				Ps.Add(AtL(P(TEXT("Cube"), TEXT("#E0B040"), FVector(-300, 560, 1364), FVector(380, 240, 6), KFly, 0.6f, FRotator(0.f, 0.f, -12.f)), 1));
				return true;
			}
			case EZoogiArena::Tomb:
			{	// PHARAOH'S TOMB (b425): the kit's obelisk (breaks to its Broken model) crowned with the sun orb, the pyramid behind
				L.Name = TEXT("OBELISK"); L.Title = TEXT("THE OBELISK FALLS!"); L.Verb = TEXT("TOPPLES THE OBELISK"); L.Dist = 1300.f; L.MidZ = 900.f;
				L.Impact = FVector(0, 150, 1200); L.ShardHex = { TEXT("#D9B26A"), TEXT("#E2C27A"), TEXT("#B08A48") }; L.Shards = 35; L.ShardMin = 20.f; L.ShardMax = 70.f; L.Fx = 0;
				L.Debris = { K(TEXT("tomb"), TEXT("SM_Boulder_A_Broken")), K(TEXT("tomb"), TEXT("SM_Boulder_C_Broken")), K(TEXT("tomb"), TEXT("SM_ClayJar_A_Broken")) }; L.DebrisN = 14; L.DebrisMin = 70.f; L.DebrisMax = 240.f;
				Ps.Add(PMesh(*K(TEXT("tomb"), TEXT("SM_Pyramid")), FVector(0, -1600, -500), 2800.f, 1, KStay));
				Ps.Add(WithMid(PMesh(*K(TEXT("tomb"), TEXT("SM_Obelisk")), FVector(0, 0, -300), 2500.f, 2, KStay, 0.f, *K(TEXT("tomb"), TEXT("SM_Obelisk_Broken"))), K(TEXT("tomb"), TEXT("SM_Obelisk_Damaged"))));
				Ps.Add(AtL(PMesh(*K(TEXT("tomb"), TEXT("SM_SunOrb")), FVector(0, 0, 2200), 300.f, 3, KFly), 1)); // the sun orb is shaken off first
				for (int32 sd = -1; sd <= 1; sd += 2) Ps.Add(PMesh(*K(TEXT("tomb"), TEXT("SM_TombPillar")), FVector(sd * 900.f, 100.f, -300.f), 1300.f, 4 + (sd > 0), KStay));
				return true;
			}
			case EZoogiArena::Neon:
			{	// NIGHT CIRCUIT: the big screen (b423)
				L.Name = TEXT("BIG SCREEN"); L.Title = TEXT("SCREEN SMASH!"); L.Verb = TEXT("SMASHES THE BIG SCREEN"); L.Flash = TEXT("SIGNAL LOST"); L.Dist = 1250.f; L.MidZ = 920.f; L.CrackHex = TEXT("#E8F4FF");
				L.Impact = FVector(0, 30, 920); L.ShardHex = { TEXT("#3FE0FF"), TEXT("#FF1E8C"), TEXT("#9FB4FF"), TEXT("#FFFFFF") }; L.Shards = 40; L.ShardMin = 50.f; L.ShardMax = 170.f; L.ShardGlow = 2.5f; L.Fx = 1;
				FPart Fr = P(TEXT("Cube"), TEXT("#12121C"), FVector(0, -30, 920), FVector(1920, 50, 1120)); Fr.Metal = 0.6f; Ps.Add(Fr);
				FPart Pn = P(TEXT("Cube"), TEXT("#1A2A7A"), FVector(0, 2, 920), FVector(1800, 10, 1000), KDark, 2.5f); Pn.bCycle = true; Ps.Add(Pn);
				for (int32 sd = -1; sd <= 1; sd += 2) Ps.Add(P(TEXT("Cube"), TEXT("#1A1A24"), FVector(sd * 630.f, -40, -540), FVector(80, 80, 1920)));
				Ps.Add(AtL(P(TEXT("Cube"), TEXT("#FF1E8C"), FVector(0, 8, 1460), FVector(1900, 20, 22), KFly, 12.f), 3)); // the top + right neon strips drop off last
				Ps.Add(P(TEXT("Cube"), TEXT("#3FE0FF"), FVector(0, 8, 380), FVector(1900, 20, 22), KStay, 12.f));
				Ps.Add(P(TEXT("Cube"), TEXT("#FF1E8C"), FVector(-940, 8, 920), FVector(22, 20, 1100), KStay, 12.f));
				Ps.Add(AtL(P(TEXT("Cube"), TEXT("#3FE0FF"), FVector(940, 8, 920), FVector(22, 20, 1100), KFly, 12.f), 3));
				FPart Lg; Lg.Shape = TEXT("Plane"); Lg.bLogo = true; Lg.Kind = KHide; Lg.Pos = FVector(0, 14, 920); Ps.Add(Lg);
				return true;
			}
			case EZoogiArena::Training:
			{	// TRAINING (b425): an archery target - a log-ring wooden back, painted rings, oak legs, the kit's banners either side (shredded on the hit)
				L.Name = TEXT("TARGET"); L.Title = TEXT("BULLSEYE!"); L.Verb = TEXT("SMASHES THE BULLSEYE"); L.Dist = 1250.f; L.MidZ = 900.f;
				L.Impact = FVector(0, 130, 1000); L.ShardHex = { TEXT("#FF3A6A"), TEXT("#3AA0FF"), TEXT("#FFD21F"), TEXT("#5AD25A"), TEXT("#FFFFFF") }; L.Shards = 80; L.ShardMin = 18.f; L.ShardMax = 45.f; L.ShardGlow = 1.5f; L.Fx = 4;
				for (int32 sd = -1; sd <= 1; sd += 2) Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("BarkBrown")), FVector(sd * 460.f, -70, -600), FVector(130, 130, 2400), KStay, FRotator(0.f, 0.f, sd * 6.f)));
				Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("GrowthRings")), FVector(0, -25, 1000), FVector(1400, 1400, 60), KStay, FaceArena));
				Ps.Add(PM(TEXT("Cylinder"), MR(TEXT("BarkBrown")), FVector(0, -30, 1000), FVector(1440, 1440, 40), KStay, FaceArena));
				static const TCHAR* Rc[] = { TEXT("#E23A3A"), TEXT("#F4F0E6"), TEXT("#E23A3A"), TEXT("#F4F0E6"), TEXT("#FFD21F") };
				for (int32 i = 0; i < 5; ++i) { const float R = 620.f - 124.f * i; FPart Rg = P(TEXT("Cylinder"), Rc[i], FVector(0, 14.f + 12.f * i, 1000), FVector(2 * R, 2 * R, 40.f + 12.f * i), KFly, i == 4 ? 2.f : 0.f, FaceArena); Rg.Layer = i >= 3 ? 1 : 2; Ps.Add(Rg); } // the bullseye pops first
				const FString Bn = KS(TEXT("training"), TEXT("SM_Banner_Training"), TEXT("SM_Banner_Training_Intact")), Bd = KS(TEXT("training"), TEXT("SM_Banner_Training"), TEXT("SM_Banner_Training_Destroyed"));
				const FString Bm = KS(TEXT("training"), TEXT("SM_Banner_Training"), TEXT("SM_Banner_Training_Damaged"));
				Ps.Add(AtL(WithMid(PMesh(*Bn, FVector(-1150, 0, -200), 1500.f, 1, KStay, 0.f, *Bd), Bm), 3)); // torn, then shredded
				Ps.Add(AtL(WithMid(PMesh(*Bn, FVector(1150, 0, -200), 1500.f, 2, KStay, 0.f, *Bd), Bm), 3));
				return true;
			}
			case EZoogiArena::Ancient:
			{	// ANCIENT MEADOWS: a carved stone arch hung with vines - the Ancient map is Battle Royale only (an open island map with no rim),
				// so the arch stands only in a dev classic match there (-ZoogiAncientClassic)
				if (!FParse::Param(FCommandLine::Get(), TEXT("ZoogiAncientClassic"))) return false;
				L.Name = TEXT("STONE ARCH"); L.Title = TEXT("THE ARCH FALLS!"); L.Verb = TEXT("TOPPLES THE ANCIENT ARCH"); L.Dist = 1300.f; L.MidZ = 700.f; L.CrackHex = TEXT("#4A463E");
				L.Impact = FVector(300, 175, 1150); L.ShardHex = { TEXT("#9A9488"), TEXT("#7E786C"), TEXT("#3E8A3A") }; L.Shards = 45; L.ShardMin = 50.f; L.ShardMax = 180.f; L.Fx = 0;
				Ps.Add(P(TEXT("Cube"), TEXT("#9A9488"), FVector(-620, 0, -150), FVector(320, 320, 2700)));
				Ps.Add(AtL(P(TEXT("Cube"), TEXT("#928C80"), FVector(620, 0, -150), FVector(320, 320, 2700), KFly), 3));
				Ps.Add(P(TEXT("Cube"), TEXT("#A8A296"), FVector(0, 0, 1360), FVector(1700, 340, 300), KFly));
				for (int32 sd = -1; sd <= 1; sd += 2) for (int32 k = 0; k < 3; ++k) Ps.Add(P(TEXT("Cube"), TEXT("#3AE0A0"), FVector(sd * 620.f, 168, 250.f + 380.f * k), FVector(110, 20, 110), sd > 0 ? KFly : KStay, 4.f));
				static const float Vx[] = { -420.f, -150.f, 120.f, 360.f, 560.f };
				for (int32 k = 0; k < 5; ++k) Ps.Add(AtL(P(TEXT("Cylinder"), TEXT("#3E8A3A"), FVector(Vx[k], 180, 1200.f - 150.f * (k % 3)), FVector(34, 34, 300.f + 150.f * (k % 3)), KFly), 1));
				return true;
			}
			default: return false;
			}
		}

		// ---- building and placing
		FVector W(const FVector& Local) { return S.Base + S.Q.RotateVector(Local); }
		UStaticMesh* Shape(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet); }
		AStaticMeshActor* Spawn(UWorld* Wd, const TCHAR* Sh, UMaterialInterface* Mt, bool bShadow)
		{
			UStaticMesh* Mesh = Shape(Sh); if (!Mesh) return nullptr;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = Wd->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FVector(0, 0, -5000.f)), Sp);
			if (!A) return nullptr;
			A->SetMobility(EComponentMobility::Movable); A->Tags.Add(TEXT("ScreenSmash"));
			UStaticMeshComponent* Smc = A->GetStaticMeshComponent();
			Smc->SetStaticMesh(Mesh); Smc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Smc->SetCastShadow(bShadow);
			if (Mt) Smc->SetMaterial(0, Mt);
			return A;
		}
		AStaticMeshActor* SpawnMesh(UWorld* Wd, UStaticMesh* Mesh, bool bShadow)
		{
			if (!Mesh) return nullptr;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = Wd->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FVector(0, 0, -5000.f)), Sp);
			if (!A) return nullptr;
			A->SetMobility(EComponentMobility::Movable); A->Tags.Add(TEXT("ScreenSmash"));
			UStaticMeshComponent* Smc = A->GetStaticMeshComponent();
			Smc->SetStaticMesh(Mesh); Smc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Smc->SetCastShadow(bShadow);
			return A;
		}
		UStaticMesh* LoadMesh(const FString& Path)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M) UE_LOG(LogZoogi, Warning, TEXT("LANDMARK: missing model %s"), *Path);
			return M;
		}
		UMaterialInterface* LoadMat(const FString& Path)
		{
			static TMap<FString, TWeakObjectPtr<UMaterialInterface>> Cache;
			if (UMaterialInterface* C = Cache.FindRef(Path).Get()) return C;
			UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M) UE_LOG(LogZoogi, Warning, TEXT("LANDMARK: missing material %s"), *Path);
			Cache.Add(Path, M); return M;
		}
		// a model scaled so its largest side is Sz
		void FitSize(AStaticMeshActor* A, float Sz)
		{
			UStaticMesh* M = A->GetStaticMeshComponent()->GetStaticMesh(); if (!M) return;
			const FVector Ext = M->GetBoundingBox().GetSize(); A->SetActorScale3D(FVector(Sz / FMath::Max(1.f, (float)Ext.GetMax())));
		}
		void Throw(AStaticMeshActor* A, const FVector& V, float Life)
		{
			FState::FBal B; B.A = A; B.V = V; B.Life = Life;
			B.Spin = FRotator(FMath::FRandRange(-240.f, 240.f), FMath::FRandRange(-240.f, 240.f), FMath::FRandRange(-240.f, 240.f));
			S.Bal.Add(B);
		}
		void Place(FPart& Pt)
		{
			AStaticMeshActor* A = Pt.A.Get(); if (!A) return;
			if (!Pt.Mesh.IsEmpty())
			{	// a kit model: its group's bottom-centre stands on Pos, turned by Rot, uniformly scaled to the group height
				A->SetActorLocationAndRotation(W(Pt.Pos + Pt.Rot.RotateVector(Pt.MeshOff)), (S.Q * Pt.Rot.Quaternion()).Rotator());
				A->SetActorScale3D(FVector(Pt.MeshScale)); return;
			}
			FVector Pos = Pt.Pos; FRotator Rot = Pt.Rot;
			if (Pt.bSpin) { const FRotator Sr(S.SpinAng + Pt.Phase, 0.f, 0.f); Pos = Pt.Pos + Sr.RotateVector(FVector(0, 0, Pt.Arm)); Rot = Sr; }
			A->SetActorLocationAndRotation(W(Pos), (S.Q * Rot.Quaternion()).Rotator());
			if (!Pt.bLogo) A->SetActorScale3D(Pt.Size / 100.f);
		}
		int32 KeyOf(const AZoogiGameMode* G) { return (int32)G->Arena->GetTheme() * 4 + (AZoogiArena::bAncientActive ? 1 : 0) + (ZoogiUnderrealm::On() ? 2 : 0); }
		void BuildProps(AZoogiGameMode* G);
		void Build(AZoogiGameMode* G)
		{
			UWorld* Wd = G->GetWorld();
			for (TActorIterator<AStaticMeshActor> It(Wd); It; ++It) if (*It && It->Tags.Contains(TEXT("ScreenSmash"))) It->Destroy(); // a rebuild (the arena changed under it)
			const FState Fresh; S = Fresh; S.G = G; S.bBuilt = true; S.Key = KeyOf(G);
			if (!Define(G, S.L)) { ZoogiCosmosBoss::Avoid(false, 0.f, 0.f); return; }
			S.bHas = true;
			S.Ctr = G->Arena->GetActorLocation();
			S.Floor = S.Ctr.Z; for (AZoogiBall* B : G->Balls) if (B) { S.Floor = B->BallLocation().Z - ZoogiConst::ZoogiRadius; break; }
			static float Ang = -9999.f; if (Ang < -9000.f) { Ang = 0.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiScreenAng="), Ang); }
			S.Dir = FRotator(0.f, Ang, 0.f).Vector(); S.Sd = FVector(-S.Dir.Y, S.Dir.X, 0.f);
			S.Q = FRotationMatrix::MakeFromXZ(S.Sd, FVector(0, 0, 1)).ToQuat(); // X = along the rim, Y = toward the arena, Z = up
			S.Base = FVector(S.Ctr.X, S.Ctr.Y, S.Floor) + S.Dir * (G->Arena->GetKnockoffRadius() + S.L.Dist);
			for (FPart& Pt : S.L.Parts)
			{
				UMaterialInstanceDynamic* M = nullptr;
				if (Pt.bLogo)
				{	// the ZOOGI ROLL ARENA logo
					static UTexture2D* LogoT = nullptr; static bool bTried = false;
					if (!bTried) { bTried = true; const FString Pth = FPaths::ProjectContentDir() / TEXT("Data/MenuArt/zoogi-roll-arena-logo.png"); if (FPaths::FileExists(Pth)) { LogoT = FImageUtils::ImportFileAsTexture2D(Pth); if (LogoT) LogoT->AddToRoot(); } }
					UMaterialInterface* DecalBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Env/Arenas/M_AncientDecal.M_AncientDecal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
					if (!LogoT || !DecalBase) continue;
					M = UMaterialInstanceDynamic::Create(DecalBase, Wd); M->SetTextureParameterValue(TEXT("Tex"), LogoT); M->SetScalarParameterValue(TEXT("EmissiveStrength"), 3.f);
					AStaticMeshActor* A = Spawn(Wd, TEXT("Plane"), M, false); if (!A) continue;
					const float Asp = (float)LogoT->GetSizeX() / FMath::Max(1, LogoT->GetSizeY()), Lw = FMath::Min(1440.f, 800.f * Asp), Lh = Lw / Asp;
					Pt.Rot = FRotationMatrix::MakeFromZX(FVector(0, 1, 0), FVector(1, 0, 0)).Rotator(); A->SetActorScale3D(FVector(Lw / 100.f, Lh / 100.f, 1.f)); // the text reads left to right
					Pt.A = A; Place(Pt); continue;
				}
				if (!Pt.Mesh.IsEmpty())
				{
					AStaticMeshActor* A = SpawnMesh(Wd, LoadMesh(Pt.Mesh), Pt.Kind != KShow);
					if (A && !Pt.Hex.IsEmpty())
					{	// a tint over the kit's materials
						const FLinearColor Tc = ZoogiUtil::Hex(*Pt.Hex);
						UMaterialInstanceDynamic* Tm = ZoogiUtil::SurfaceMID(Wd, Tc, 0.25f, Tc, Pt.Glow, Pt.Metal); Pt.M = Tm;
						UStaticMeshComponent* Smc = A->GetStaticMeshComponent(); for (int32 m = 0; m < Smc->GetNumMaterials(); ++m) Smc->SetMaterial(m, Tm);
					}
					Pt.A = A; if (A && Pt.Kind == KShow) A->SetActorHiddenInGame(true);
					continue; // placed below, once the group's size is known
				}
				if (!Pt.MatPath.IsEmpty())
				{	// a shape wearing a kit material (the planet gets its texture)
					if (UMaterialInterface* Base = LoadMat(Pt.MatPath))
					{
						M = UMaterialInstanceDynamic::Create(Base, Wd);
						if (Pt.MatPath.Contains(TEXT("M_CosmicPlanet")))
							if (UTexture* Tx = LoadObject<UTexture>(nullptr, TEXT("/Game/Env/Cosmic/T_CosmicPlanetA.T_CosmicPlanetA"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { M->SetTextureParameterValue(TEXT("Tex"), Tx); M->SetScalarParameterValue(TEXT("Bright"), 1.3f); }
						AStaticMeshActor* A = Spawn(Wd, Pt.Shape, M, Pt.Kind != KShow);
						Pt.A = A; Pt.M = M; if (A && Pt.Kind == KShow) A->SetActorHiddenInGame(true);
						Place(Pt); continue;
					}
				}
				const FLinearColor Cl = ZoogiUtil::Hex(*Pt.Hex);
				M = Pt.Glow >= 2.f ? ZoogiUtil::GlowMID(Wd, Cl, Pt.Glow) : ZoogiUtil::SurfaceMID(Wd, Cl, Pt.Metal > 0.f ? 0.25f : 0.6f, Pt.Glow > 0.f ? Cl : FLinearColor::Black, Pt.Glow, Pt.Metal);
				AStaticMeshActor* A = Spawn(Wd, Pt.Shape, M, Pt.Glow < 2.f && Pt.Kind != KShow);
				Pt.A = A; Pt.M = M;
				if (A && Pt.Kind == KShow) A->SetActorHiddenInGame(true);
				Place(Pt);
			}
			{	// the kit models: each group shares one scale and pivot (bottom-centre of the union of its pieces)
				TMap<int32, FBox> Boxes;
				for (FPart& Pt : S.L.Parts) if (!Pt.Mesh.IsEmpty()) if (AStaticMeshActor* A = Pt.A.Get()) if (UStaticMesh* Ms = A->GetStaticMeshComponent()->GetStaticMesh())
				{ FBox& Bx = Boxes.FindOrAdd(Pt.Group, FBox(ForceInit)); Bx += Ms->GetBoundingBox(); }
				for (FPart& Pt : S.L.Parts) if (!Pt.Mesh.IsEmpty() && Pt.A.IsValid())
				{
					const FBox* Bp = Boxes.Find(Pt.Group); if (!Bp || !Bp->IsValid) continue; const FBox Bx = *Bp;
					Pt.MeshScale = Pt.H >= 0.f ? Pt.H / FMath::Max(1.f, (float)Bx.GetSize().Z) : -Pt.H / FMath::Max(1.f, (float)Bx.GetSize().GetMax()); // H < 0: fit the largest side
					Pt.MeshOff = -FVector(Bx.GetCenter().X, Bx.GetCenter().Y, Bx.Min.Z) * Pt.MeshScale;
					Place(Pt);
				}
			}
			BuildProps(G);
			{	// b428 (Evan Dec 2: "create glowing spots or areas of impact to hint areas to trigger the animated shot clips"): a gold arc on the
				// rim where a knockout sends the rival into the landmark, and a glowing spot on the landmark where they will hit
				S.LmkAng = Ang;
				UMaterialInstanceDynamic* Hm = ZoogiUtil::GlowMID(Wd, FLinearColor(1.f, 0.72f, 0.12f), 6.f);
				const FVector C0(S.Ctr.X, S.Ctr.Y, S.Floor + 8.f); const int32 N = 20; TArray<FVector> Pts;
				for (int32 i = 0; i <= N; ++i) { const FVector D = FRotator(0.f, Ang - 50.f + 100.f * i / N, 0.f).Vector(); Pts.Add(C0 + D * G->Arena->DistanceToEdge(FVector2D(S.Ctr), FVector2D(D.X, D.Y))); }
				for (int32 i = 0; i < N; ++i)
				{
					if (i % 2) continue; // dashes
					AStaticMeshActor* Sg = Spawn(Wd, TEXT("Cube"), Hm, false); if (!Sg) continue;
					Sg->SetActorLocationAndRotation((Pts[i] + Pts[i + 1]) * 0.5f, (Pts[i + 1] - Pts[i]).Rotation());
					const FVector Sc(((float)(Pts[i + 1] - Pts[i]).Size()) / 100.f, 0.3f, 0.08f); Sg->SetActorScale3D(Sc); S.Hint.Add(Sg); S.HintSc.Add(Sc);
				}
				static const float Rs[] = { 300.f, 170.f };
				for (int32 i = 0; i < 2; ++i) if (AStaticMeshActor* Sp2 = Spawn(Wd, TEXT("Cylinder"), i ? ZoogiUtil::GlowMID(Wd, FLinearColor(1.f, 0.95f, 0.6f), 5.f) : Hm, false))
				{	// the spot: two flat glowing discs facing the court
					Sp2->SetActorLocationAndRotation(W(S.L.Impact + FVector(0, 34.f + 6.f * i, 0)), (S.Q * FaceArena.Quaternion()).Rotator());
					const FVector Sc(Rs[i] / 100.f, Rs[i] / 100.f, 0.04f); Sp2->SetActorScale3D(Sc); S.Hint.Add(Sp2); S.HintSc.Add(Sc);
				}
				ZoogiCosmosBoss::Avoid(true, Ang, 95.f); // the arena boss keeps off the landmark's side
			}
			UE_LOG(LogZoogi, Log, TEXT("LANDMARK: %s past the rim at yaw %.0f (%d parts)"), *S.L.Name, Ang, S.L.Parts.Num());
		}
		void HideWidgets(UWorld* Wd, TArray<FWid>& Into = S.Wids)
		{
			TArray<UUserWidget*> Ws; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Wd, Ws, UUserWidget::StaticClass(), true);
			for (UUserWidget* Uw : Ws)
			{
				if (!Uw || !Uw->IsInViewport()) continue;
				const ESlateVisibility Vz = Uw->GetVisibility();
				if (Vz == ESlateVisibility::Hidden || Vz == ESlateVisibility::Collapsed) continue;
				if (!Into.ContainsByPredicate([Uw](const FWid& X) { return X.Wd.Get() == Uw; })) { FWid F; F.Wd = Uw; F.Vis = Vz; Into.Add(F); }
				Uw->SetVisibility(ESlateVisibility::Hidden);
			}
		}
		AActor* CloneBall(UWorld* Wd, AZoogiBall* B, bool bPairs = false)
		{	// a stand-in that looks like the knocked-out Zoogi, free to fly into the landmark
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* F = Wd->SpawnActor<AActor>(AActor::StaticClass(), B->GetActorTransform(), Sp);
			if (!F) return nullptr;
			USceneComponent* Root = NewObject<USceneComponent>(F); Root->SetMobility(EComponentMobility::Movable); F->SetRootComponent(Root); Root->RegisterComponent();
			F->SetActorTransform(B->GetActorTransform());
			int32 N = 0;
			TInlineComponentArray<UStaticMeshComponent*> Sms(B);
			for (UStaticMeshComponent* Smc : Sms)
			{
				if (!Smc || Smc == B->Ring.Get() || !Smc->GetStaticMesh() || !Smc->IsVisible()) continue; // b426: not the ground ring (it flew along as a disc)
				UStaticMeshComponent* Nc = NewObject<UStaticMeshComponent>(F);
				Nc->SetStaticMesh(Smc->GetStaticMesh()); Nc->SetMobility(EComponentMobility::Movable); Nc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				for (int32 m = 0; m < Smc->GetNumMaterials(); ++m) Nc->SetMaterial(m, Smc->GetMaterial(m));
				Nc->SetupAttachment(Root); Nc->SetRelativeTransform(Smc->GetComponentTransform().GetRelativeTransform(B->GetActorTransform())); Nc->RegisterComponent();
				if (bPairs) { FState::FPair Pr; Pr.N = Nc; Pr.Src = Smc; S.Pairs.Add(Pr); }
				++N;
			}
			if (!N)
			{
				UStaticMeshComponent* Nc = NewObject<UStaticMeshComponent>(F);
				Nc->SetStaticMesh(Shape(TEXT("Sphere"))); Nc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Nc->SetMaterial(0, ZoogiUtil::GlowMID(Wd, ZoogiUtil::PlayerColor(B->PlayerIndex), 3.f));
				Nc->SetupAttachment(Root); Nc->RegisterComponent();
			}
			return F;
		}
		void Launch(UStaticMeshComponent* Smc, const FVector& Vel)
		{
			Smc->SetCollisionProfileName(TEXT("PhysicsActor")); Smc->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
			Smc->SetSimulatePhysics(true); Smc->SetEnableGravity(true);
			Smc->SetPhysicsLinearVelocity(Vel);
			Smc->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f)));
		}
		// ---- b427 demo: small breakable props
		struct FPropDef { FString Mesh, Broken; float H; const TCHAR* Hex; };
		void PropKit(const AZoogiGameMode* G, TArray<FPropDef>& Out)
		{
			const EZoogiArena Th = AZoogiArena::bAncientActive ? EZoogiArena::Ancient : G->Arena->GetTheme();
			auto K = [](const TCHAR* Kit, const TCHAR* N) { return FString::Printf(TEXT("Env/Incoming/%s/%s/%s/StaticMeshes/%s"), Kit, N, N, N); };
			auto TR = [](const TCHAR* N, const TCHAR* St) { return FString::Printf(TEXT("Env/Incoming/training/SM_%s_Training/SM_%s_Training/StaticMeshes/SM_%s_Training_%s"), N, N, N, St); };
			auto Add = [&](const FString& M, const FString& Br, float H, const TCHAR* Hx = nullptr) { FPropDef D; D.Mesh = GP(M); D.Broken = Br.IsEmpty() ? FString() : GP(Br); D.H = H; D.Hex = Hx; Out.Add(D); };
			switch (Th)
			{
			case EZoogiArena::Tomb: Add(K(TEXT("tomb"), TEXT("SM_ClayJar_A")), K(TEXT("tomb"), TEXT("SM_ClayJar_A_Broken")), 260.f); Add(K(TEXT("tomb"), TEXT("SM_ClayJar_B")), K(TEXT("tomb"), TEXT("SM_ClayJar_B_Broken")), 300.f);
				Add(K(TEXT("tomb"), TEXT("SM_Boulder_A")), K(TEXT("tomb"), TEXT("SM_Boulder_A_Broken")), 300.f); Add(K(TEXT("tomb"), TEXT("SM_Cactus")), K(TEXT("tomb"), TEXT("SM_Cactus_Broken")), 420.f); break;
			case EZoogiArena::Arabian: Add(K(TEXT("arabian"), TEXT("SM_AN_Barrel_s0")), K(TEXT("arabian"), TEXT("SM_AN_Barrel_s2")), 240.f); Add(K(TEXT("arabian"), TEXT("SM_AN_Lantern_s0")), K(TEXT("arabian"), TEXT("SM_AN_Lantern_s2")), 340.f);
				Add(K(TEXT("arabian"), TEXT("SM_AN_LampPost_s0")), K(TEXT("arabian"), TEXT("SM_AN_LampPost_s2")), 520.f); break;
			case EZoogiArena::Neon: Add(K(TEXT("neon"), TEXT("SM_NC_Crystal_s0")), K(TEXT("neon"), TEXT("SM_NC_Crystal_s2")), 360.f); Add(K(TEXT("neon"), TEXT("SM_NC_Bonsai_s0")), K(TEXT("neon"), TEXT("SM_NC_Bonsai_s2")), 320.f);
				Add(K(TEXT("neon"), TEXT("SM_NC_HoloProp_s0")), K(TEXT("neon"), TEXT("SM_NC_HoloProp_s2")), 380.f); break;
			case EZoogiArena::Cosmic: Add(K(TEXT("cosmic"), TEXT("SM_CrystalCluster")), K(TEXT("cosmic"), TEXT("SM_CrystalCluster_dmg2")), 340.f); Add(K(TEXT("cosmic"), TEXT("SM_EmitterPylon")), K(TEXT("cosmic"), TEXT("SM_EmitterPylon_dmg2")), 460.f); break;
			case EZoogiArena::Frozen: Add(TEXT("IceAttack/IceAttack/Models/SM_Spike01Centered"), FString(), 420.f, TEXT("#B8ECFF")); Add(TEXT("IceAttack/IceAttack/Models/SM_IceSpikes01_Spike02"), FString(), 360.f, TEXT("#B8ECFF")); break;
			case EZoogiArena::Volcanic: Add(Inf(TEXT("SM_RockMid_001")), FString(), 300.f); Add(Inf(TEXT("SM_RockMid_003")), FString(), 280.f); Add(Inf(TEXT("SM_Crag_001")), FString(), 420.f); break;
			default: Add(TR(TEXT("Barrel"), TEXT("Intact")), TR(TEXT("Barrel"), TEXT("Destroyed")), 230.f); Add(TR(TEXT("Lantern"), TEXT("Intact")), TR(TEXT("Lantern"), TEXT("Destroyed")), 380.f);
				Add(TR(TEXT("CherryTree"), TEXT("Intact")), TR(TEXT("CherryTree"), TEXT("Destroyed")), 620.f); Add(TR(TEXT("Pine"), TEXT("Intact")), TR(TEXT("Pine"), TEXT("Destroyed")), 640.f); break;
			}
		}
		int32 SpawnProp(UWorld* Wd, const FPropDef& D, const FVector& Loc, float Yaw)
		{	// a small prop on a stone plinth, its bottom-centre on Loc
			AStaticMeshActor* A = SpawnMesh(Wd, LoadMesh(D.Mesh), true); if (!A) return -1;
			const FBox Bx = A->GetStaticMeshComponent()->GetStaticMesh()->GetBoundingBox(); const float Sc = D.H / FMath::Max(1.f, (float)Bx.GetSize().Z); const FRotator R(0.f, Yaw, 0.f);
			A->SetActorScale3D(FVector(Sc)); A->SetActorLocationAndRotation(Loc - R.RotateVector(FVector(Bx.GetCenter().X, Bx.GetCenter().Y, Bx.Min.Z)) * Sc, R);
			if (D.Hex) { const FLinearColor Tc = ZoogiUtil::Hex(D.Hex); UMaterialInstanceDynamic* Tm = ZoogiUtil::SurfaceMID(Wd, Tc, 0.25f, Tc, 0.35f, 0.1f); UStaticMeshComponent* Smc = A->GetStaticMeshComponent(); for (int32 m = 0; m < Smc->GetNumMaterials(); ++m) Smc->SetMaterial(m, Tm); }
			if (AStaticMeshActor* Pl = Spawn(Wd, TEXT("Cylinder"), ZoogiUtil::SurfaceMID(Wd, ZoogiUtil::Hex(TEXT("#6E6A62")), 0.9f), true)) { Pl->SetActorLocation(Loc - FVector(0, 0, 150.f)); Pl->SetActorScale3D(FVector(2.2f, 2.2f, 3.f)); }
			FState::FProp Pr; Pr.A = A; Pr.Broken = D.Broken; Pr.Loc = Loc; return S.Props.Add(Pr);
		}
		void BuildProps(AZoogiGameMode* G)
		{
			static const bool bRingArg = FParse::Param(FCommandLine::Get(), TEXT("ZoogiSmallProps"));
			const int32 Sh = ShotArg(); const bool bRing = bRingArg || Sh == 6 || Sh == 8;
			if (!bRing && Sh != 3 && Sh != 4) return;
			UWorld* Wd = G->GetWorld(); TArray<FPropDef> Kit; PropKit(G, Kit); if (!Kit.Num()) return;
			int32 n = 0;
			if (Sh == 3) { static const float Xs[] = { -660.f, -230.f, 210.f, 650.f }; for (float X : Xs) { SpawnProp(Wd, Kit[n % Kit.Num()], W(FVector(X, 620.f, 0.f)), 40.f * n); ++n; } } // under the landmark: the chain reaction
			if (Sh == 4) S.Rico = SpawnProp(Wd, Kit[0], W(FVector(-900.f, 950.f, 0.f)), 0.f);
			if (bRing)
			{	// round the rim, clear of the landmark
				const float R = G->Arena->GetKnockoffRadius() + 150.f; const FVector C(S.Ctr.X, S.Ctr.Y, S.Floor);
				for (int32 i = 1; i < 12; ++i) { const FVector D = FRotator(0.f, 30.f * i, 0.f).RotateVector(S.Dir); const int32 Ix = SpawnProp(Wd, Kit[n % Kit.Num()], C + D * R, 30.f * i + 90.f); ++n; if (i == 1) S.Target = Ix; }
			}
		}
		void BreakProp(AZoogiGameMode* G, int32 i)
		{
			if (!S.Props.IsValidIndex(i) || S.Props[i].bDone) return;
			FState::FProp& Pr = S.Props[i]; Pr.bDone = true; UWorld* Wd = G->GetWorld();
			if (AStaticMeshActor* A = Pr.A.Get()) { UStaticMesh* Bm = Pr.Broken.IsEmpty() ? nullptr : LoadMesh(Pr.Broken); if (Bm) A->GetStaticMeshComponent()->SetStaticMesh(Bm); else A->SetActorHiddenInGame(true); }
			for (int32 k = 0; k < 6; ++k)
			{
				AStaticMeshActor* D = SpawnMesh(Wd, LoadMesh(GP(S.L.Debris.Num() ? S.L.Debris[FMath::RandHelper(S.L.Debris.Num())] : Inf(k % 2 ? TEXT("SM_StoneSmall_001") : TEXT("SM_StoneSmall_002")))), false); if (!D) continue;
				D->SetActorLocationAndRotation(Pr.Loc + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(60.f, 200.f)), FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f));
				FitSize(D, FMath::FRandRange(35.f, 100.f)); Throw(D, FVector(FMath::FRandRange(-380.f, 380.f), FMath::FRandRange(-380.f, 380.f), FMath::FRandRange(300.f, 700.f)), 5.f);
			}
			AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), Pr.Loc + FVector(0, 0, 110.f), FRotator::ZeroRotator, 1.1f);
			AZoogiFX::SpawnConfetti(Wd, Pr.Loc + FVector(0, 0, 160.f), FLinearColor(1.f, 0.85f, 0.3f), 10);
			ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 0.6f, 1.5f + 0.07f * S.Combo);
			++S.Combo; S.ComboPts += 15; S.ComboAt = S.T; S.Shake = FMath::Max(S.Shake, 0.35f);
			if (G->Balls.IsValidIndex(S.Attacker)) { FZoogiLedgerEntry E; E.Player = S.Attacker; E.Points = 15; G->Ledger.Add(E); }
			ZoogiFilm::Mark(TEXT("prop_smash")); ZoogiHaptics::Kick(0.45f, Wd, TEXT("prop_smash"));
		}
		// ---- b427 demo: faces + the impact frame (the screen blacks out behind the Zoogi with a white splash)
		void Face(AZoogiBall* B, const TCHAR* Nm, EZoogiExpr E, float Secs) { if (B && B->Expression) { B->Expression->FaceOverride(FName(Nm), Secs); B->Expression->Trigger(E, Secs, TEXT("landmark")); } }
		void BlackoutOn(AZoogiGameMode* G, const FVector& Fp, const FVector& Eye)
		{
			UWorld* Wd = G->GetWorld(); S.bBk = true;
			const FVector D = (Fp - Eye).GetSafeNormal();
			for (FPart& Pt : S.L.Parts) if (AStaticMeshActor* A = Pt.A.Get()) if (!A->IsHidden()) { A->SetActorHiddenInGame(true); S.BkHid.Add(A); }
			for (FState::FProp& Pr : S.Props) if (AStaticMeshActor* A = Pr.A.Get()) if (!A->IsHidden()) { A->SetActorHiddenInGame(true); S.BkHid.Add(A); }
			if (AStaticMeshActor* Wl = Spawn(Wd, TEXT("Plane"), ZoogiUtil::SurfaceMID(Wd, FLinearColor::Black, 1.f), false))
			{ Wl->SetActorLocationAndRotation(Fp + D * 260.f, FRotationMatrix::MakeFromZ(-D).Rotator()); Wl->SetActorScale3D(FVector(600.f)); S.Bk.Add(Wl); }
			const FVector Rt = FVector::CrossProduct(FVector(0, 0, 1), D).GetSafeNormal(), Uq = FVector::CrossProduct(D, Rt);
			UMaterialInstanceDynamic* Wh = ZoogiUtil::GlowMID(Wd, FLinearColor::White, 2.5f);
			UMaterialInstanceDynamic* Pc = ZoogiUtil::GlowMID(Wd, ZoogiUtil::PlayerColor(FMath::Max(0, S.Attacker)), 3.f);
			auto Blob = [&](UMaterialInstanceDynamic* M, const FVector& Rad, float Dist, float Ln, float Th, float Back)
			{	// a flat blob in the frame's plane, its long side along Rad
				AStaticMeshActor* A = Spawn(Wd, TEXT("Sphere"), M, false); if (!A) return;
				A->SetActorLocationAndRotation(Fp + D * Back + Rad * Dist, FRotationMatrix::MakeFromXZ(Rad, -D).Rotator()); A->SetActorScale3D(FVector(Ln, Th, 4.f) / 100.f); S.Bk.Add(A);
			};
			const float Sf = FMath::Clamp((float)(Fp - Eye).Size() / 1150.f, 0.4f, 1.6f); // the same size on screen from any camera distance
			Blob(Pc, Rt, 0.f, 470.f * Sf, 470.f * Sf, 240.f); Blob(Wh, Rt, 0.f, 390.f * Sf, 390.f * Sf, 220.f);
			for (int32 i = 0; i < 18; ++i)
			{
				const float Aa = 2.f * PI * (i + FMath::FRandRange(-0.3f, 0.3f)) / 18.f; const FVector Rad = Rt * FMath::Cos(Aa) + Uq * FMath::Sin(Aa);
				const float Ln = FMath::FRandRange(180.f, 560.f) * Sf, Th = FMath::FRandRange(34.f, 90.f) * Sf;
				Blob(i % 4 == 3 ? Pc : Wh, Rad, 150.f * Sf + Ln * 0.5f, Ln, Th, 220.f); // the splash's arms
				if (i % 2) { const float Ds = FMath::FRandRange(30.f, 80.f) * Sf; Blob(Wh, Rad, 190.f * Sf + Ln + FMath::FRandRange(50.f, 220.f) * Sf, Ds, Ds, 220.f); } // droplets
			}
			ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 0.9f, 1.4f);
		}
		void BlackoutOff()
		{
			for (const FP& A : S.Bk) if (AStaticMeshActor* X = A.Get()) X->Destroy();
			for (const FP& A : S.BkHid) if (AStaticMeshActor* X = A.Get()) X->SetActorHiddenInGame(false);
			S.Bk.Reset(); S.BkHid.Reset(); S.bBk = false;
		}
		void FreezeAll(UWorld* Wd)
		{	// the skill finish: the whole landmark freezes solid before it shatters
			UMaterialInstanceDynamic* Im = ZoogiUtil::SurfaceMID(Wd, ZoogiUtil::Hex(TEXT("#9FE4FF")), 0.15f, ZoogiUtil::Hex(TEXT("#BFEFFF")), 0.6f, 0.2f);
			for (FPart& Pt : S.L.Parts) if (AStaticMeshActor* A = Pt.A.Get()) { UStaticMeshComponent* Smc = A->GetStaticMeshComponent(); for (int32 m = 0; m < Smc->GetNumMaterials(); ++m) Smc->SetMaterial(m, Im); }
			S.L.Debris = { TEXT("IceAttack/IceAttack/Models/SM_IceWall01"), TEXT("IceAttack/IceAttack/Models/SM_IceWall05"), TEXT("IceAttack/IceAttack/Models/SM_Debris02"), TEXT("IceAttack/IceAttack/Models/SM_Spike04") };
			S.L.DebrisN = 20; S.L.DebrisMin = 90.f; S.L.DebrisMax = 300.f; S.L.DebrisHex = TEXT("#BFEFFF"); S.L.Fx = 3; S.L.ShardHex = { TEXT("#E8FBFF"), TEXT("#BFEFFF"), TEXT("#FFFFFF") }; S.L.ShardMat.Reset(); S.L.ShardGlow = 1.f;
		}
		// the small pieces (colours or kit materials), i in [From, To)
		void Shards(UWorld* Wd, int32 From, int32 To)
		{
			const FVector Up(0, 0, 1), Ta = S.Q.RotateVector(FVector(0, 1, 0));
			for (int32 i = From; i < To && S.L.ShardHex.Num(); ++i)
			{
				const FLinearColor Cl = ZoogiUtil::Hex(*S.L.ShardHex[i % S.L.ShardHex.Num()]);
				UMaterialInterface* ShM = S.L.ShardMat.Num() ? LoadMat(S.L.ShardMat[i % S.L.ShardMat.Num()]) : nullptr;
				if (!ShM) ShM = S.L.ShardGlow >= 2.f ? (UMaterialInterface*)ZoogiUtil::GlowMID(Wd, Cl, S.L.ShardGlow) : (UMaterialInterface*)ZoogiUtil::SurfaceMID(Wd, Cl, 0.5f, Cl, S.L.ShardGlow);
				AStaticMeshActor* Sh = Spawn(Wd, i % 5 == 0 ? TEXT("Sphere") : TEXT("Cube"), ShM, false);
				if (!Sh) continue;
				const float Rr = FMath::Sqrt(FMath::FRand()) * 450.f, Aa = FMath::FRandRange(0.f, 2.f * PI);
				const FVector Pq = S.Imp + S.Q.RotateVector(FVector(FMath::Cos(Aa) * Rr, 20.f, FMath::Sin(Aa) * Rr * 0.7f));
				const float Sz = FMath::FRandRange(S.L.ShardMin, S.L.ShardMax);
				Sh->SetActorLocationAndRotation(Pq, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f)));
				Sh->SetActorScale3D(FVector(Sz, Sz * FMath::FRandRange(0.4f, 1.f), FMath::Max(6.f, Sz * FMath::FRandRange(0.1f, 0.7f))) / 100.f);
				Launch(Sh->GetStaticMeshComponent(), Ta * FMath::FRandRange(150.f, 650.f) + (Pq - S.Imp).GetSafeNormal() * FMath::FRandRange(100.f, 500.f) + Up * FMath::FRandRange(50.f, 400.f));
				Sh->SetLifeSpan(7.f);
			}
		}
		// real chunks of rock / ice / crystal from the kits: a burst out of the impact, or (bRain) the collapse coming down from above
		void Chunks(UWorld* Wd, int32 N, float Scale, bool bRain)
		{
			const FVector Up(0, 0, 1), Ta = S.Q.RotateVector(FVector(0, 1, 0));
			for (int32 i = 0; i < N && S.L.Debris.Num(); ++i)
			{
				AStaticMeshActor* D = SpawnMesh(Wd, LoadMesh(GP(S.L.Debris[FMath::RandHelper(S.L.Debris.Num())])), true); if (!D) continue;
				const float Rr = FMath::Sqrt(FMath::FRand()) * 380.f, Aa = FMath::FRandRange(0.f, 2.f * PI);
				const FVector Pq = bRain ? S.Imp + S.Q.RotateVector(FVector(FMath::FRandRange(-550.f, 550.f), FMath::FRandRange(0.f, 260.f), FMath::FRandRange(250.f, 900.f)))
					: S.Imp + S.Q.RotateVector(FVector(FMath::Cos(Aa) * Rr, 40.f, FMath::Sin(Aa) * Rr * 0.7f));
				D->SetActorLocationAndRotation(Pq, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f)));
				FitSize(D, FMath::FRandRange(S.L.DebrisMin, S.L.DebrisMax) * Scale);
				if (!S.L.DebrisHex.IsEmpty())
				{
					static TWeakObjectPtr<UMaterialInstanceDynamic> DtM; const FLinearColor Tc = ZoogiUtil::Hex(*S.L.DebrisHex);
					if (!DtM.IsValid()) DtM = ZoogiUtil::SurfaceMID(Wd, Tc, 0.25f, Tc, 0.35f, 0.f);
					UStaticMeshComponent* Smc = D->GetStaticMeshComponent(); for (int32 m = 0; m < Smc->GetNumMaterials(); ++m) Smc->SetMaterial(m, DtM.Get());
				}
				Throw(D, bRain ? Ta * FMath::FRandRange(40.f, 260.f) + FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), -FMath::FRandRange(0.f, 250.f))
					: Ta * FMath::FRandRange(250.f, 800.f) + (Pq - S.Imp).GetSafeNormal() * FMath::FRandRange(150.f, 550.f) + Up * FMath::FRandRange(150.f, 600.f), 8.f);
			}
		}
		// the parts whose turn it is on this layer
		void PartsLayer(UWorld* Wd, int32 Ly)
		{
			const FVector Up(0, 0, 1), Ta = S.Q.RotateVector(FVector(0, 1, 0));
			for (FPart& Pt : S.L.Parts)
			{
				AStaticMeshActor* A = Pt.A.Get(); if (!A) continue;
				if (Ly == 1 && Pt.Layer > 1 && !Pt.MidMesh.IsEmpty()) if (UStaticMesh* Mm = LoadMesh(Pt.MidMesh)) A->GetStaticMeshComponent()->SetStaticMesh(Mm); // the kit's damaged model
				if (Pt.Layer != Ly) continue;
				if (!Pt.BrokenMesh.IsEmpty()) if (UStaticMesh* Bm = LoadMesh(Pt.BrokenMesh)) A->GetStaticMeshComponent()->SetStaticMesh(Bm); // the kit's own broken model
				if (Pt.Kind == KFall) { Pt.Rot0 = Pt.Rot; Pt.Fall = 0.f; continue; }
				const float Force = Ly == 2 ? 1.f : 0.6f;
				if (Pt.Kind == KFly && !Pt.Mesh.IsEmpty())
				{
					const FVector Away = (A->GetActorLocation() - S.Imp); const float Dd = FMath::Max(100.f, (float)Away.Size());
					Throw(A, (Away / Dd * 600.f + Ta * 450.f + Up * 500.f) * Force + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(0.f, 200.f)), 9.f);
					continue;
				}
				switch (Pt.Kind)
				{
				case KFly:
				{
					const FVector Away = (A->GetActorLocation() - S.Imp); const float Dd = FMath::Max(100.f, (float)Away.Size());
					const float Push = FMath::Clamp(1.4f - Dd / 1500.f, 0.3f, 1.4f) * Force;
					Launch(A->GetStaticMeshComponent(), (Away / Dd * 700.f + Ta * 300.f + Up * 350.f) * Push + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(0.f, 200.f)));
					A->SetLifeSpan(9.f);
					break;
				}
				case KHide: A->SetActorHiddenInGame(true); break;
				case KShow: A->SetActorHiddenInGame(false); break;
				case KDark:
				{
					UMaterialInstanceDynamic* Dm = ZoogiUtil::SurfaceMID(Wd, ZoogiUtil::Hex(TEXT("#08080C")), 0.15f, ZoogiUtil::Hex(TEXT("#101830")), 0.4f, 0.f);
					S.DeadM = Dm; A->GetStaticMeshComponent()->SetMaterial(0, Dm); break;
				}
				default: break;
				}
			}
		}
		void Break(AZoogiGameMode* G, int32 Ly)
		{	// b426: the landmark breaks in three layers - 1 CRACK (the impact), 2 BREAK, 3 COLLAPSE - and stays broken for the rest of the match
			UWorld* Wd = G->GetWorld();
			S.bBroken = true;
			const FVector Ta = S.Q.RotateVector(FVector(0, 1, 0));
			const FVector Fp = S.Imp + Ta * 40.f;
			PartsLayer(Wd, Ly);
			if (Ly == 1)
			{	// CRACK: the damaged model, fracture lines, the first chips and a puff of dust
				if (S.Shot == 5) { FreezeAll(Wd); ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 1.f, 1.9f); }
				Shards(Wd, 0, S.L.Shards / 3);
				Chunks(Wd, S.L.DebrisN / 4, 0.55f, false);
				if (!S.L.CrackHex.IsEmpty())
				{	// cracks spread from the impact
					UMaterialInstanceDynamic* CrM = S.L.Fx == 1 ? ZoogiUtil::GlowMID(Wd, ZoogiUtil::Hex(*S.L.CrackHex), 6.f) : ZoogiUtil::SurfaceMID(Wd, ZoogiUtil::Hex(*S.L.CrackHex), 0.9f);
					for (int32 i = 0; i < 11; ++i)
					{
						AStaticMeshActor* Cr = Spawn(Wd, TEXT("Cube"), CrM, false); if (!Cr) continue;
						const float Aa = 2.f * PI * i / 11.f + FMath::FRandRange(-0.2f, 0.2f), Ln = FMath::FRandRange(200.f, S.L.Fx == 1 ? 800.f : 450.f);
						const FVector Dv(FMath::Cos(Aa), 0.f, FMath::Sin(Aa));
						const FVector Lp = S.L.Impact + Dv * Ln * 0.5f + FVector(0, S.L.Fx == 1 ? -16.f : -60.f, 0);
						Cr->SetActorLocationAndRotation(W(Lp), (S.Q * FRotationMatrix::MakeFromXY(Dv, FVector(0, 1, 0)).ToQuat()).Rotator());
						Cr->SetActorScale3D(FVector(Ln, 8.f, 10.f) / 100.f);
						S.Cracks.Add(Cr);
					}
				}
				AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), Fp, FRotator::ZeroRotator, 1.6f); // real dust (a glow ball whited the shot out, Smoke_v2 is purple magic smoke)
				AZoogiFabFX::Play(Wd, TEXT("/Game/Voyager/Addons/VoyagerVFX/StylizedVFX/Effects/Particles/Impacts/NS_ImpactConcrete.NS_ImpactConcrete"), Fp, 3.f, 2.f);
				if (S.L.Fx == 1) { AZoogiFX::Stylized(Wd, TEXT("ElectricShock"), Fp, 0.4f); ZoogiUtil::PlaySfx(G, TEXT("Zap"), 0.8f, 1.1f); }
				ZoogiUtil::PlaySfx(G, TEXT("RockCrack"), 1.f, 0.9f); Crumble(G, LmkWood(), 0.35f, 0.9f); // b435: a real crack + a few bits falling (was a pitched-up shatter)
				S.Shake = 0.8f; ZoogiFilm::Mark(TEXT("landmark_crack")); ZoogiHaptics::Rumble(0.22f, 0.7f, Wd, TEXT("landmark_crack")); // b428: vibration on every impact
				return;
			}
			if (Ly == 3)
			{	// COLLAPSE: what was left hanging comes down, with a rolling cloud of dust
				Chunks(Wd, FMath::Max(4, S.L.DebrisN / 2), 0.85f, true);
				AZoogiFabFX::Play(Wd, TEXT("/Game/VFX/TitanFX/NS_TitanDust.NS_TitanDust"), W(FVector(0, 240, S.L.MidZ * 0.35f)), 1.6f, 3.f);
				AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), W(FVector(-250, 240, S.L.MidZ * 0.5f)), FRotator::ZeroRotator, 2.6f);
				AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), W(FVector(280, 260, S.L.MidZ * 0.9f)), FRotator::ZeroRotator, 2.2f);
				Crumble(G, LmkWood(), 0.85f, 2.2f); // b435: the collapse rumbles down
				S.Shake = FMath::Max(S.Shake, 0.7f); ZoogiFilm::Mark(TEXT("landmark_collapse")); ZoogiHaptics::Rumble(0.4f, 0.75f, Wd, TEXT("landmark_collapse"));
				return;
			}
			// BREAK: the broken model, the big burst
			if (S.L.bCracksGo) { for (const FP& Cr : S.Cracks) if (AStaticMeshActor* Ca = Cr.Get()) Ca->Destroy(); S.Cracks.Reset(); }
			Shards(Wd, S.L.Shards / 3, S.L.Shards);
			Chunks(Wd, S.L.DebrisN, 1.f, false);
			switch (S.L.Fx)
			{
			case 1: AZoogiFX::Stylized(Wd, TEXT("ElectricShock"), Fp, 0.7f); AZoogiFX::Stylized(Wd, TEXT("Mid_Explosion_v2"), Fp, 0.35f); ZoogiUtil::PlaySfx(G, TEXT("Zap"), 1.f, 0.8f); ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 1.f, 1.4f); break;
			case 2: AZoogiFX::Stylized(Wd, TEXT("Fire_v2"), Fp, 0.6f); AZoogiFabFX::Play(Wd, TEXT("/Game/StylizedToonVFX3/Effects/NS_Meteor_hit.NS_Meteor_hit"), Fp, 1.6f, 3.f); ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 1.f, 0.7f); break;
			case 3: AZoogiFX::Stylized(Wd, TEXT("Mid_Explosion_v2"), Fp, 0.3f); AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), Fp, FRotator::ZeroRotator, 2.6f); ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 1.f, 1.5f); break;
			case 4: AZoogiFX::Stylized(Wd, TEXT("Mid_Explosion"), Fp, 0.35f); AZoogiFX::SpawnConfetti(Wd, Fp, FLinearColor(1.f, 0.9f, 1.f), 36); ZoogiUtil::PlaySfx(G, TEXT("RockShatter"), 0.8f, 1.6f); break;
			default: AZoogiFX::Stylized(Wd, TEXT("Mid_Explosion"), Fp, 0.4f); AZoogiFX::Niagara(Wd, TEXT("NS_Debris"), Fp, FRotator::ZeroRotator, 2.4f); AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), Fp, FRotator::ZeroRotator, 2.6f); ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 1.f, 1.f); break;
			}
			ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 1.f, 1.f);
			Crumble(G, LmkWood(), 1.f, 2.0f); // b435: the break - crash + pieces raining down
			// the bonus
			if (G->Balls.IsValidIndex(S.Attacker))
			{
				FZoogiLedgerEntry E; E.Player = S.Attacker; E.Points = BonusPts(); G->Ledger.Add(E);
				G->PublicFeed(FString::Printf(TEXT("P%d %s  %s  %s  +%d"), S.Attacker + 1, *S.AttName, ShotLabel(), *S.L.Name, BonusPts()), FLinearColor(1.f, 0.82f, 0.25f));
				UE_LOG(LogZoogi, Log, TEXT("LANDMARK BONUS: P%d +%d for the %s"), S.Attacker + 1, ZoogiConst::ScorePlayer, *S.L.Name);
			}
			S.Shake = 1.5f; ZoogiFilm::Mark(TEXT("landmark_smash")); ZoogiHaptics::Rumble(0.5f, 1.f, Wd, TEXT("landmark_break"));
		}
		// b433 (Evan Dec 3: "allow any time a player knocks another player in to that area on purpose at 60% or higher power"):
		// a shot at 60%+ power whose first hit sends a rival toward the landmark side plays the landmark smash as the rival reaches the
		// rim - no need to wait for the knockout. After the cinematic the rival is carried out past the rim (the attacker's knockout).
		// -ZoogiLandmarkPower=<0..1> sets the power needed, -ZoogiNoLandmarkPower = knockouts only (the b424 rule).
		struct FPw { TWeakObjectPtr<AZoogiGameMode> G; TWeakObjectPtr<AZoogiBall> V, A; double Until = 0.0; bool bCine = false; float Frac = 0.f, BestEdge = 1.e9f, BestDeg = 999.f, MaxSp = 0.f; };
		FPw Pw;
		void SendOut()
		{
			AZoogiBall* V = S.Victim.Get(); AZoogiGameMode* G = S.G.Get();
			if (!V || !G || !G->Arena || V->bOut) return;
			const float K = G->Arena->GetKnockoffRadius();
			FVector P = S.Ctr + S.Dir * (K + 260.f); P.Z = V->GetActorLocation().Z;
			V->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
			if (V->Sphere && !V->Sphere->IsSimulatingPhysics()) V->Sphere->SetSimulatePhysics(true);
			V->SetPlanarVelocity(S.Dir * 1400.f, 0.f);
			if (S.Attacker >= 0) V->LastHitPlayer = S.Attacker;
			UE_LOG(LogZoogi, Log, TEXT("LANDMARK: power hit - %s carried out past the rim (P%d's knockout)"), *V->Def.Name, S.Attacker + 1);
		}
		void Finish()
		{
			for (const FFrozen& F : S.Frozen)
				if (AZoogiBall* B = F.B.Get()) if (B->Sphere && F.bSim) { B->Sphere->SetSimulatePhysics(true); B->Sphere->SetPhysicsLinearVelocity(F.Lin); B->Sphere->SetPhysicsAngularVelocityInRadians(F.Ang); }
			if (AZoogiBall* V = S.Victim.Get()) if (!S.bVicHid) V->SetActorHiddenInGame(false);
			if (Pw.bCine) { Pw.bCine = false; SendOut(); } // b433
			for (const FWid& Fw : S.Wids) if (UUserWidget* Uw = Fw.Wd.Get()) Uw->SetVisibility(Fw.Vis);
			if (AZoogiGameMode* G = S.G.Get()) if (UWorld* Wd = G->GetWorld()) if (APlayerController* Pc = Wd->GetFirstPlayerController()) if (AActor* Ov = S.OldView.Get()) Pc->SetViewTargetWithBlend(Ov, 0.3f);
			if (AActor* Fl = S.Flyer.Get()) Fl->Destroy();
			if (AActor* F2 = S.Flyer2.Get()) F2->Destroy();
			if (AZoogiBall* V2 = S.Victim2.Get()) if (!S.bVic2Hid) V2->SetActorHiddenInGame(false);
			BlackoutOff(); for (const FP& Mk : S.Mark) if (AStaticMeshActor* X = Mk.Get()) X->Destroy(); S.Mark.Reset(); S.Pairs.Reset();
			if (ACameraActor* Cm = S.Cam.Get()) Cm->SetLifeSpan(0.6f);
			S.bCine = false; S.Frozen.Reset(); S.Wids.Reset();
			UE_LOG(LogZoogi, Log, TEXT("LANDMARK: cinematic done (%s stays broken)"), *S.L.Name);
		}
		// b428 (Evan Dec 2 17:51: "Optimize action clip quality from showing the ball phase through like a ghost"): the flyer used to aim at a
		// guessed point that could sit inside the model, so it sank into the landmark. This finds the landmark's real surface on the flyer's
		// line of approach (a trace against the landmark's own meshes) and stops the ball ON it.
		FVector SurfacePoint(UWorld* Wd, const FVector& From, const FVector& Guess, float BallR)
		{
			FVector Dir = (Guess - From).GetSafeNormal2D(); if (Dir.IsNearlyZero()) return Guess;
			TArray<UStaticMeshComponent*> On;
			for (FPart& Pt : S.L.Parts) if (AStaticMeshActor* A = Pt.A.Get()) if (!A->IsHidden())
			{
				UStaticMeshComponent* Smc = A->GetStaticMeshComponent();
				Smc->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Smc->SetCollisionResponseToAllChannels(ECR_Ignore); Smc->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); On.Add(Smc);
			}
			FVector Out = Guess; bool bHit = false;
			FCollisionQueryParams Qp(FName(TEXT("LandmarkSurface")), /*bTraceComplex*/ true);
			const FVector P1 = Guess - Dir * 1600.f, P2 = Guess + Dir * 500.f;
			for (int32 Try = 0; Try < 10; ++Try)
			{
				FHitResult Hr; if (!Wd->LineTraceSingleByChannel(Hr, P1, P2, ECC_Visibility, Qp)) break;
				AActor* Ha = Hr.GetActor();
				if (Ha && Ha->Tags.Contains(TEXT("ScreenSmash"))) { Out = Hr.ImpactPoint - Dir * (BallR * 0.6f); bHit = true; break; } // sits on the surface, a little pressed in
				if (!Ha) break;
				Qp.AddIgnoredActor(Ha); // something else in the way (arena dressing) - look past it
			}
			for (UStaticMeshComponent* Smc : On) Smc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			UE_LOG(LogZoogi, Log, TEXT("LANDMARK: impact surface %s (%.0f cm from the designed point)"), bHit ? TEXT("found") : TEXT("not found - designed point"), (float)(Out - Guess).Size());
			return Out;
		}
		bool Start(AZoogiGameMode* G, AZoogiBall* Attacker, AZoogiBall* Victim, const FVector& KOAt)
		{
			if (!S.bHas || S.bBroken || S.bCine || !Victim || ZoogiWallCine::Active()) return false;
			UWorld* Wd = G->GetWorld();
			ZoogiCosmosBoss::ClearView(S.LmkAng, 130.f); // b428: the arena boss steps round to the far side - never between the camera and the landmark
			S.Shot = ShotArg(); if (S.Shot == 8 && !S.Props.IsValidIndex(S.Target)) S.Shot = 0;
			S.Combo = 0; S.ComboPts = 0; S.ComboAt = -10.f; S.Next = 0; S.Att = Attacker; S.Pairs.Reset(); S.Victim2 = nullptr; S.Flyer2 = nullptr;
			Len = (S.Shot == 8 ? 2.6f : 4.7f) + tCel + ((S.Shot == 3 || S.Shot == 6) ? 1.4f : 0.f);
			S.bCine = true; S.Tl = 0.f; S.Ev = 0; S.Last = FPlatformTime::Seconds(); S.Victim = Victim; S.bVicHid = Victim->IsHidden(); S.VicName = Victim->Def.Name;
			S.Attacker = Attacker ? Attacker->PlayerIndex : -1; S.AttName = Attacker ? Attacker->Def.Name : FString();
			S.From = KOAt + FVector(0, 0, 60.f);
			S.Imp = S.Shot == 8 ? S.Props[S.Target].Loc + FVector(0, 0, 150.f) : SurfacePoint(Wd, S.From, W(S.L.Impact), ZoogiConst::ZoogiRadius * 1.6f);
			Face(Victim, TEXT("scared"), EZoogiExpr::Worried, 2.f); Face(Attacker, TEXT("determined"), EZoogiExpr::Determined, 2.f);
			S.Flyer = CloneBall(Wd, Victim, true);
			if (S.Shot == 2 && G->Balls.Num() > 2 && G->Balls[2] && G->Balls[2] != Victim && G->Balls[2] != Attacker)
			{	// the double smash: a second rival follows the first one in
				AZoogiBall* V2 = G->Balls[2]; S.Victim2 = V2; S.bVic2Hid = V2->IsHidden(); S.From2 = V2->BallLocation() + FVector(0, 0, 60.f);
				Face(V2, TEXT("scared"), EZoogiExpr::Worried, 3.f); S.Flyer2 = CloneBall(Wd, V2);
				if (AActor* F2 = S.Flyer2.Get()) { F2->SetActorLocation(S.From2); F2->SetActorScale3D(FVector(1.6f)); } V2->SetActorHiddenInGame(true);
			}
			if (S.Shot == 1)
			{	// the bullseye: the weak point is marked
				static const TCHAR* Rc[] = { TEXT("#FFD21F"), TEXT("#FF3A3A"), TEXT("#FFD21F") }; static const float Rs[] = { 300.f, 200.f, 90.f };
				for (int32 i = 0; i < 3; ++i) if (AStaticMeshActor* Mk = Spawn(Wd, TEXT("Cylinder"), ZoogiUtil::GlowMID(Wd, ZoogiUtil::Hex(Rc[i]), 4.f), false))
				{ Mk->SetActorLocationAndRotation(S.Imp + S.Q.RotateVector(FVector(0, 30.f + 8.f * i, 0)), (S.Q * FaceArena.Quaternion()).Rotator()); Mk->SetActorScale3D(FVector(Rs[i], Rs[i], 6.f) / 100.f); S.Mark.Add(Mk); }
			}
			if (AActor* Fl = S.Flyer.Get()) { Fl->SetActorLocation(S.From); Fl->SetActorScale3D(FVector(1.6f)); }
			Victim->SetActorHiddenInGame(true);
			for (AZoogiBall* B : G->Balls) if (B)
			{
				FFrozen F; F.B = B;
				if (B->Sphere) { F.bSim = B->Sphere->IsSimulatingPhysics(); if (F.bSim) { F.Lin = B->Sphere->GetPhysicsLinearVelocity(); F.Ang = B->Sphere->GetPhysicsAngularVelocityInRadians(); B->Sphere->SetSimulatePhysics(false); } }
				S.Frozen.Add(F);
			}
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector ToT = (S.Imp - S.From).GetSafeNormal2D(), Side = FVector::CrossProduct(FVector(0, 0, 1), ToT).GetSafeNormal();
			S.CamFrom = S.From - ToT * 520.f + Side * 260.f + FVector(0, 0, 160.f);
			if (ACameraActor* Ca = Wd->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(S.CamFrom), Sp)) { Ca->GetCameraComponent()->SetFieldOfView(62.f); Ca->GetCameraComponent()->bConstrainAspectRatio = false; S.Cam = Ca; }
			if (APlayerController* Pc = Wd->GetFirstPlayerController()) { S.OldView = Pc->GetViewTarget(); if (S.Cam.IsValid()) Pc->SetViewTarget(S.Cam.Get()); }
			HideWidgets(Wd);
			ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 0.8f);
			ZoogiFilm::Begin(TEXT("landmark_smash"), Len + 3.5f);
			UE_LOG(LogZoogi, Log, TEXT("LANDMARK: %s flies into the %s"), *S.VicName, *S.L.Name);
			return true;
		}
		// ---- b427 (Evan Dec 2: "Edge Save Active: Arena Edge flash green; action animation of zoogi anchoring on the edge and pulling or
		// swinging itself back"): while an EDGE SAVE is armed the whole rim pulses green; the save itself is a short action shot - the Zoogi
		// goes over the edge, a vine anchors on the rim, it swings out on it and hauls itself back in.
		struct FEdge
		{
			TWeakObjectPtr<AZoogiGameMode> G; TArray<FP> Ring; double ArmedAt = -100.0; float Flash = 0.f; bool bRingOn = false;
			bool bCine = false; float T = 0.f; double Last = 0.0; int32 Ev = 0; float Shake = 0.f;
			TWeakObjectPtr<AZoogiBall> B; FVector P0 = FVector::ZeroVector, A = FVector::ZeroVector, O = FVector(1, 0, 0); FString Name;
			bool bRingVis = false; FP Vine, Hook; TWeakObjectPtr<AActor> Anchor; TArray<FP> Links; FVector AnchorAt = FVector::ZeroVector; FVector LandAt = FVector::ZeroVector; TWeakObjectPtr<ACameraActor> Cam; TWeakObjectPtr<AActor> OldView; TArray<FFrozen> Frozen; TArray<FWid> Wids;
		};
		FEdge Ed;
		// b434 (Evan Dec 4: "more action swing and I want a better looking anchor and chain"): a longer, bigger swing - over the edge, the
		// anchor is thrown and bites the rim, the chain snaps taut, two building pendulum swings out under the rim (side to side too), then it
		// launches up over the top in a somersault and slams down on the court. A real iron anchor (shaft, stock, ring, crown, flukes) and
		// a gold link chain (/Game/Story/EdgeChain/SM_ChainLink) replace the green vine.
		const float EdLen = 3.3f, eT0 = 0.3f, eT1 = 0.75f, eT2 = 2.05f, eT3 = 2.65f, eTA = 0.55f, eTL = 3.1f;
		void EdOnce(int32 Id, TFunctionRef<void()> Fn) { if (!(Ed.Ev & (1 << Id))) { Ed.Ev |= (1 << Id); Fn(); } }
		void EdgeRing(AZoogiGameMode* G)
		{	// the rim as a loop of glowing segments (any arena shape: sampled from the centre)
			if (Ed.G.Get() == G && Ed.Ring.Num() && Ed.Ring[0].IsValid()) return;
			for (const FP& R : Ed.Ring) if (AStaticMeshActor* X = R.Get()) X->Destroy();
			Ed.Ring.Reset(); Ed.G = G; Ed.bRingOn = false;
			UWorld* Wd = G->GetWorld(); const FVector C = G->Arena->GetActorLocation(); float Fz = C.Z;
			for (AZoogiBall* B : G->Balls) if (B && !B->bOut) { Fz = B->BallLocation().Z - ZoogiConst::ZoogiRadius; break; }
			UMaterialInstanceDynamic* Gm = ZoogiUtil::GlowMID(Wd, FLinearColor(0.15f, 1.f, 0.3f), 7.f);
			const int32 N = 72; TArray<FVector> Pts;
			for (int32 i = 0; i < N; ++i) { const FVector D = FRotator(0.f, 360.f * i / N, 0.f).Vector(); Pts.Add(FVector(C.X, C.Y, Fz + 8.f) + D * G->Arena->DistanceToEdge(FVector2D(C), FVector2D(D.X, D.Y))); }
			for (int32 i = 0; i < N; ++i)
			{
				const FVector P1 = Pts[i], P2 = Pts[(i + 1) % N]; AStaticMeshActor* Sg = Spawn(Wd, TEXT("Cube"), Gm, false); if (!Sg) continue;
				Sg->SetActorLocationAndRotation((P1 + P2) * 0.5f, (P2 - P1).Rotation()); Sg->SetActorScale3D(FVector(((float)(P2 - P1).Size() + 6.f) / 100.f, 0.2f, 0.1f)); Sg->SetActorHiddenInGame(true); Ed.Ring.Add(Sg);
			}
		}
		// ---- b434 anchor + chain
		UStaticMesh* LinkMesh() { static TWeakObjectPtr<UStaticMesh> M; if (!M.IsValid()) M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Story/EdgeChain/SM_ChainLink.SM_ChainLink"), nullptr, LOAD_NoWarn | LOAD_Quiet); return M.Get(); }
		UMaterialInterface* ChainMat(UWorld* Wd) { static TWeakObjectPtr<UMaterialInterface> M; if (!M.IsValid()) M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Story/EdgeChain/M_ChainGold.M_ChainGold"), nullptr, LOAD_NoWarn | LOAD_Quiet); return M.IsValid() ? M.Get() : (UMaterialInterface*)ZoogiUtil::SurfaceMID(Wd, ZoogiUtil::Hex(TEXT("#D9A933")), 0.3f, FLinearColor::Black, 0.f, 1.f); }
		// a link: the ring's long axis along D, its plane alternating (Alt) - works whatever axis the torus mesh lies on
		FTransform LinkXf(UStaticMesh* M, const FVector& At, const FVector& D, bool bAlt, float LinkLen, float Wid, float Thk)
		{
			const FVector Ext = M ? FVector(M->GetBoundingBox().GetExtent()) * 2.f : FVector(100.f, 100.f, 100.f);
			int32 N = 0; for (int32 i = 1; i < 3; ++i) if (Ext[i] < Ext[N]) N = i; // the thin axis = the ring's normal
			const int32 U = (N + 1) % 3, V = (N + 2) % 3;
			FVector P1 = FVector::CrossProduct(D, FVector::UpVector); if (P1.IsNearlyZero()) P1 = FVector::CrossProduct(D, FVector::ForwardVector); P1.Normalize();
			const FVector P2 = FVector::CrossProduct(D, P1).GetSafeNormal();
			FVector Ax[3]; Ax[U] = D; Ax[N] = bAlt ? P2 : P1; Ax[V] = FVector::CrossProduct(Ax[(V + 1) % 3], Ax[(V + 2) % 3]); // right-handed
			FVector Sc; Sc[U] = LinkLen / FMath::Max(1.f, Ext[U]); Sc[V] = Wid / FMath::Max(1.f, Ext[V]); Sc[N] = Thk / FMath::Max(1.f, Ext[N]);
			const FMatrix Mx(Ax[0], Ax[1], Ax[2], FVector::ZeroVector);
			const FVector C = M ? FVector(M->GetBoundingBox().GetCenter()) : FVector::ZeroVector;
			return FTransform(Mx.ToQuat(), At - Mx.ToQuat().RotateVector(C * Sc), Sc);
		}
		UStaticMeshComponent* Part(AActor* A, UStaticMesh* M, UMaterialInterface* Mt, const FTransform& Rel)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			if (Mt) for (int32 i = 0; i < FMath::Max(1, C->GetNumMaterials()); ++i) C->SetMaterial(i, Mt);
			C->SetupAttachment(A->GetRootComponent()); C->SetRelativeTransform(Rel); C->RegisterComponent(); return C;
		}
		AActor* BuildAnchor(UWorld* Wd)
		{	// ~125 cm iron anchor; local +Z = toward the chain (the eye), the crown + flukes at the origin
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* A = Wd->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(0, 0, -5000.f)), Sp); if (!A) return nullptr;
			USceneComponent* Root = NewObject<USceneComponent>(A); Root->SetMobility(EComponentMobility::Movable); A->SetRootComponent(Root); Root->RegisterComponent();
			A->Tags.Add(TEXT("ScreenSmash"));
			UMaterialInterface* Iron = ZoogiUtil::SurfaceMID(A, ZoogiUtil::Hex(TEXT("#3B4048")), 0.38f, FLinearColor::Black, 0.f, 0.9f);
			UMaterialInterface* Gold = ChainMat(Wd);
			UMaterialInterface* Glow = ZoogiUtil::GlowMID(A, FLinearColor(0.2f, 1.f, 0.4f), 6.f);
			UStaticMesh* Cyl = Shape(TEXT("Cylinder")); UStaticMesh* Cone = Shape(TEXT("Cone")); UStaticMesh* Sph = Shape(TEXT("Sphere"));
			auto Rz = [](const FVector& Dir) { return FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).ToQuat(); };
			Part(A, Cyl, Iron, FTransform(FQuat::Identity, FVector(0, 0, 58.f), FVector(0.11f, 0.11f, 1.08f)));                         // shaft
			Part(A, Cyl, Iron, FTransform(Rz(FVector(1, 0, 0)), FVector(0, 0, 98.f), FVector(0.075f, 0.075f, 0.78f)));                  // stock (cross bar)
			for (int32 s = -1; s <= 1; s += 2) Part(A, Sph, Iron, FTransform(FQuat::Identity, FVector(s * 39.f, 0, 98.f), FVector(0.12f))); // stock end knobs
			if (UStaticMesh* Lk = LinkMesh()) { const FTransform X = LinkXf(Lk, FVector(0, 0, 124.f), FVector(0, 0, 1), true, 34.f, 26.f, 7.f); Part(A, Lk, Gold, X); } // the eye ring
			else Part(A, Sph, Gold, FTransform(FQuat::Identity, FVector(0, 0, 124.f), FVector(0.2f)));
			Part(A, Cyl, Glow, FTransform(FQuat::Identity, FVector(0, 0, 70.f), FVector(0.15f, 0.15f, 0.05f)));                        // the EDGE SAVE glow band
			for (int32 s = -1; s <= 1; s += 2)
			{	// the crown: two curved arms rising to the flukes
				const FVector D1 = FVector(s * 0.94f, 0.f, 0.34f), D2 = FVector(s * 0.55f, 0.f, 0.83f);
				Part(A, Cyl, Iron, FTransform(Rz(D1), D1 * 16.f, FVector(0.09f, 0.09f, 0.34f)));
				Part(A, Cyl, Iron, FTransform(Rz(D2), D1 * 32.f + D2 * 14.f, FVector(0.085f, 0.085f, 0.3f)));
				const FVector Tip = D1 * 32.f + D2 * 28.f;
				Part(A, Cone, Iron, FTransform(Rz(D2), Tip, FVector(0.26f, 0.08f, 0.3f)));                                                  // fluke (flat blade)
				Part(A, Cone, Iron, FTransform(Rz(FVector(s * 0.2f, 0.f, 1.f)), Tip + D2 * 12.f, FVector(0.1f, 0.06f, 0.16f)));            // bill
			}
			Part(A, Cone, Iron, FTransform(Rz(FVector(0, 0, -1)), FVector(0, 0, -6.f), FVector(0.14f, 0.14f, 0.14f)));               // crown point
			A->SetActorHiddenInGame(true);
			return A;
		}
		const float AnK = 1.5f; // b434: the anchor's size (it read too small next to the Zoogi)
		void PlaceChain(UWorld* Wd, const FVector& From, const FVector& To, bool bShow)
		{	// gold links from the anchor's eye to the Zoogi
			UStaticMesh* Lk = LinkMesh(); const float Pitch = 36.f; // link-to-link
			const FVector Dv = To - From; const float Ln = (float)Dv.Size(); const FVector D = Ln > 1.f ? Dv / Ln : FVector::UpVector;
			const int32 Need = bShow ? FMath::Clamp(FMath::CeilToInt(Ln / Pitch), 1, 60) : 0;
			while (Ed.Links.Num() < Need)
			{
				AStaticMeshActor* X = Spawn(Wd, TEXT("Cylinder"), nullptr, false); if (!X) break;
				if (Lk) X->GetStaticMeshComponent()->SetStaticMesh(Lk);
				UMaterialInterface* Gm = ChainMat(Wd); for (int32 i = 0; i < FMath::Max(1, X->GetStaticMeshComponent()->GetNumMaterials()); ++i) X->GetStaticMeshComponent()->SetMaterial(i, Gm);
				Ed.Links.Add(X);
			}
			for (int32 i = 0; i < Ed.Links.Num(); ++i) if (AStaticMeshActor* X = Ed.Links[i].Get())
			{
				if (i >= Need) { X->SetActorHiddenInGame(true); continue; }
				const FVector At = From + D * (Pitch * (i + 0.5f));
				if (Lk) X->SetActorTransform(LinkXf(Lk, At, D, (i & 1) != 0, 50.f, 32.f, 10.f));
				else { X->SetActorLocationAndRotation(At, FRotationMatrix::MakeFromZ(D).Rotator()); X->SetActorScale3D(FVector(0.06f, 0.06f, 0.24f)); }
				X->SetActorHiddenInGame(false);
			}
			static int32 GLg = 0; if (Need > 0 && GLg++ % 40 == 0 && Ed.Links.Num() && Ed.Links[0].IsValid()) { const AActor* X0 = Ed.Links[0].Get(); UE_LOG(LogZoogi, Log, TEXT("EDGE SAVE chain: %d links (%s), first at %s scale %s hidden %d, from %s to %s"), Need, Lk ? TEXT("gold link mesh") : TEXT("fallback"), *X0->GetActorLocation().ToCompactString(), *X0->GetActorScale3D().ToCompactString(), X0->IsHidden() ? 1 : 0, *From.ToCompactString(), *To.ToCompactString()); }
		}
		void EdgeFinish()
		{
			AZoogiGameMode* G = Ed.G.Get();
			for (const FFrozen& F : Ed.Frozen) if (AZoogiBall* Bb = F.B.Get()) if (Bb->Sphere && F.bSim && Bb != Ed.B.Get()) { Bb->Sphere->SetSimulatePhysics(true); Bb->Sphere->SetPhysicsLinearVelocity(F.Lin); Bb->Sphere->SetPhysicsAngularVelocityInRadians(F.Ang); }
			if (AZoogiBall* B = Ed.B.Get()) if (B->Sphere)
			{	// back on the court, rolling in
				if (B->Ring && Ed.bRingVis) B->Ring->SetVisibility(true);
				B->SetActorLocation(Ed.LandAt, false, nullptr, ETeleportType::TeleportPhysics); B->Sphere->SetSimulatePhysics(true); B->Sphere->SetPhysicsLinearVelocity(-Ed.O * 420.f); B->Sphere->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
				if (G) G->PublicPopup(TEXT("EDGE SAVE!"), B->BallLocation() + FVector(0, 0, 190.f), FLinearColor(0.45f, 1.f, 0.55f));
			}
			for (const FWid& Fw : Ed.Wids) if (UUserWidget* Uw = Fw.Wd.Get()) Uw->SetVisibility(Fw.Vis);
			if (G) if (UWorld* Wd = G->GetWorld()) if (APlayerController* Pc = Wd->GetFirstPlayerController()) if (AActor* Ov = Ed.OldView.Get()) Pc->SetViewTargetWithBlend(Ov, 0.3f);
			if (ACameraActor* Cm = Ed.Cam.Get()) Cm->SetLifeSpan(0.6f);
			if (AStaticMeshActor* X = Ed.Vine.Get()) X->Destroy(); if (AStaticMeshActor* X = Ed.Hook.Get()) X->Destroy();
			if (AActor* X = Ed.Anchor.Get()) X->Destroy(); for (const FP& L : Ed.Links) if (AStaticMeshActor* X = L.Get()) X->Destroy(); Ed.Links.Reset();
			Ed.bCine = false; Ed.Frozen.Reset(); Ed.Wids.Reset(); Ed.Flash = 0.7f;
			UE_LOG(LogZoogi, Log, TEXT("EDGE SAVE: cinematic done"));
		}
		bool EdgeStart(AZoogiGameMode* G, AZoogiBall* B, const FVector& Dir)
		{
			static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoEdgeSaveCine"));
			if (bOff || Ed.bCine || S.bCine || !G || !G->Arena || !B || !B->Sphere || ZoogiWallCine::Active()) return false;
			UWorld* Wd = G->GetWorld(); FVector O = Dir.GetSafeNormal2D(); if (O.IsNearlyZero()) O = FVector(1, 0, 0);
			Ed.G = G; Ed.B = B; Ed.O = O; Ed.P0 = B->BallLocation(); Ed.Name = B->Def.Name;
			const float Ds = G->Arena->DistanceToEdge(FVector2D(Ed.P0), FVector2D(O.X, O.Y));
			Ed.A = Ed.P0 + O * Ds; Ed.A.Z = Ed.P0.Z - ZoogiConst::ZoogiRadius;
			Ed.bCine = true; Ed.T = 0.f; Ed.Ev = 0; Ed.Last = FPlatformTime::Seconds(); Ed.Shake = 0.f; Ed.Frozen.Reset(); Ed.Wids.Reset();
			for (AZoogiBall* Bb : G->Balls) if (Bb && Bb->Sphere)
			{ FFrozen F; F.B = Bb; F.bSim = Bb->Sphere->IsSimulatingPhysics(); if (F.bSim) { F.Lin = Bb->Sphere->GetPhysicsLinearVelocity(); F.Ang = Bb->Sphere->GetPhysicsAngularVelocityInRadians(); Bb->Sphere->SetSimulatePhysics(false); } Ed.Frozen.Add(F); }
			UMaterialInstanceDynamic* Gm = ZoogiUtil::GlowMID(Wd, FLinearColor(0.2f, 1.f, 0.35f), 6.f);
			(void)Gm; Ed.Anchor = BuildAnchor(Wd); Ed.Links.Reset(); Ed.AnchorAt = Ed.A - O * 60.f + FVector(0, 0, 6.f); // b434: the iron anchor bites just inside the lip
			Ed.LandAt = Ed.A - O * 320.f + FVector(0, 0, ZoogiConst::ZoogiRadius);
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ACameraActor* Ca = Wd->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Ed.A + O * 700.f), Sp)) { Ca->GetCameraComponent()->SetFieldOfView(58.f); Ca->GetCameraComponent()->bConstrainAspectRatio = false; Ed.Cam = Ca; }
			if (APlayerController* Pc = Wd->GetFirstPlayerController()) { Ed.OldView = Pc->GetViewTarget(); if (Ed.Cam.IsValid()) Pc->SetViewTarget(Ed.Cam.Get()); }
			{ const FVector Eo = Ed.A - G->Arena->GetActorLocation(); ZoogiCosmosBoss::ClearView(FMath::RadiansToDegrees(FMath::Atan2((float)Eo.Y, (float)Eo.X)), 110.f); } // b428: the boss is not in this shot either
			HideWidgets(Wd, Ed.Wids);
			Ed.bRingVis = B->Ring && B->Ring->IsVisible(); if (B->Ring) B->Ring->SetVisibility(false); // its ground ring would swing out with it
			Face(B, TEXT("scared"), EZoogiExpr::Worried, 1.f);
			ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 1.1f);
			ZoogiFilm::Begin(TEXT("edge_save"), EdLen + 2.5f);
			UE_LOG(LogZoogi, Log, TEXT("EDGE SAVE: P%d %s goes over the edge and swings back"), B->PlayerIndex + 1, *Ed.Name);
			return true;
		}
		void EdgeTick(AZoogiGameMode* G, float RealDt)
		{
			if (!G->Arena) return;
			const double Now = FPlatformTime::Seconds(); UWorld* Wd = G->GetWorld();
			{	// test (-ZoogiEdgeSaveTest): arm it for 2.5 s on the first aim, then P1 goes over the edge
				static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("ZoogiEdgeSaveTest")); static double T0 = -1.0; static bool bDone = false;
				if (bTest && !bDone && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 1.f && G->Balls.Num() && G->Balls[0])
				{
					if (T0 < 0.0) { T0 = Now; ZoogiFilm::Begin(TEXT("edge_armed"), 2.4f); G->PublicPopup(TEXT("EDGE SAVE READY"), G->Balls[0]->BallLocation() + FVector(0, 0, 190.f), FLinearColor(0.45f, 1.f, 0.55f)); }
					if (Now - T0 < 2.5) Ed.ArmedAt = Now;
					else { bDone = true; FVector D = G->Balls[0]->BallLocation() - G->Arena->GetActorLocation(); D.Z = 0.f; if (D.Size() < 20.f) D = FVector(1, 0, 0); EdgeStart(G, G->Balls[0], D); }
				}
			}
			Ed.Flash = FMath::Max(0.f, Ed.Flash - RealDt);
			const bool bShow = (Now - Ed.ArmedAt < 0.25) || Ed.bCine || Ed.Flash > 0.f;
			if (bShow)
			{	// the rim pulses green (strobes during the save)
				EdgeRing(G); Ed.bRingOn = true;
				const bool bFast = Ed.bCine || Ed.Flash > 0.f; const float Pu = 0.5f + 0.5f * FMath::Sin((float)FMath::Fmod(Now, 100.0) * (bFast ? 26.f : 7.f));
				for (const FP& R : Ed.Ring) if (AStaticMeshActor* X = R.Get()) { X->SetActorHiddenInGame(false); const FVector Sc = X->GetActorScale3D(); X->SetActorScale3D(FVector(Sc.X, 0.1f + 0.34f * Pu, 0.06f + 0.2f * Pu)); }
			}
			else if (Ed.bRingOn) { Ed.bRingOn = false; for (const FP& R : Ed.Ring) if (AStaticMeshActor* X = R.Get()) X->SetActorHiddenInGame(true); }
			if (!Ed.bCine) return;
			AZoogiBall* B = Ed.B.Get(); if (!B || !B->Sphere) { EdgeFinish(); return; }
			const float Dt = FMath::Clamp((float)(Now - Ed.Last), 0.f, 0.1f); Ed.Last = Now; Ed.T += Dt; const float t = Ed.T;
			Ed.Shake = FMath::Max(0.f, Ed.Shake - Dt * 2.5f);
			if (APlayerController* Pc = Wd->GetFirstPlayerController()) if (Ed.Cam.IsValid() && Pc->GetViewTarget() != Ed.Cam.Get()) Pc->SetViewTarget(Ed.Cam.Get());
			HideWidgets(Wd, Ed.Wids);
			const FVector Up(0, 0, 1), O = Ed.O, Sd = FVector::CrossProduct(Up, O); const float Rb = ZoogiConst::ZoogiRadius, Lv = 430.f; // b434: a longer chain - a wider, wilder swing
			// b434: Phi = the angle from straight up, out over the edge; Th = the sideways swing; Rr = the chain's length (from the rim lip)
			float Phi = 0.f, Th = 0.f, Rr = Rb; FVector Bp; float Spin = -500.f * t;
			const float W = 2.f * PI / 0.65f; // one pendulum swing = 0.65 s
			if (t < eT0) Bp = FMath::Lerp(Ed.P0, Ed.A + Up * Rb, Ease(Seg(t, 0.f, eT0)));
			else if (t < eT3)
			{
				if (t < eT1) { const float k = Seg(t, eT0, eT1); Phi = 150.f * k * k; Rr = FMath::Lerp(Rb, Lv, k * k); }                                   // over and falling, the chain paying out
				else if (t < eT2) { const float u = t - eT1, Amp = FMath::Lerp(14.f, 44.f, Seg(t, eT1, eT2)); Phi = 150.f + Amp * FMath::Sin(W * u); Th = 34.f * FMath::Sin(W * 0.5f * u); Rr = Lv - 10.f * FMath::Abs(FMath::Sin(W * u)); } // two building swings, side to side
				else { const float k = Ease(Seg(t, eT2, eT3)); Phi = FMath::Lerp(150.f, -75.f, k); Rr = FMath::Lerp(Lv, Rb + 90.f, k); Spin = -500.f * t - 720.f * k; } // launches up and over the top
				const float Pr = FMath::DegreesToRadians(Phi), Tr = FMath::DegreesToRadians(Th);
				Bp = Ed.A + (O * FMath::Sin(Pr) + Up * FMath::Cos(Pr)) * Rr * FMath::Cos(Tr) + Sd * FMath::Sin(Tr) * Rr;
			}
			else
			{	// the somersault down onto the court, a slam
				const float Pr = FMath::DegreesToRadians(-75.f); const FVector Top = Ed.A + (O * FMath::Sin(Pr) + Up * FMath::Cos(Pr)) * (Rb + 90.f);
				const float k = Seg(t, eT3, eTL);
				Bp = FMath::Lerp(Top, Ed.LandAt, k * k) + Up * (170.f * FMath::Sin(k * PI) * (1.f - k)); Spin = -500.f * t - 720.f - 540.f * k;
				if (t >= eTL) Bp = Ed.LandAt + Up * (18.f * FMath::Sin(Seg(t, eTL, EdLen) * PI));
			}
			B->SetActorLocation(Bp, false, nullptr, ETeleportType::TeleportPhysics);
			B->SetActorRotation(FRotator(Spin, 0.f, 0.f) + O.Rotation(), ETeleportType::TeleportPhysics);
			// the anchor: thrown from the Zoogi as it goes over, it spins in and bites the rim; it lets go as the Zoogi flips back over
			const bool bChain = t >= eT0 + 0.02f && t < eT3 + 0.12f;
			if (AActor* An = Ed.Anchor.Get())
			{
				FVector Ap = Ed.AnchorAt; FQuat Aq;
				if (t < eTA) { const float k = Ease(Seg(t, eT0, eTA)); Ap = FMath::Lerp(Bp, Ed.AnchorAt, k) + Up * (110.f * FMath::Sin(k * PI)); Aq = FQuat(Sd, -6.f * PI * k) * FRotationMatrix::MakeFromZ(O + Up * 0.3f).ToQuat(); }
				else { const FVector Tz = (Bp - Ed.AnchorAt).GetSafeNormal(); Aq = FRotationMatrix::MakeFromZX(Tz.IsNearlyZero() ? O : Tz, Sd).ToQuat(); }
				if (t > eT3) { const float k = Seg(t, eT3, eT3 + 0.3f); Ap = FMath::Lerp(Ed.AnchorAt, Bp, k * k); An->SetActorScale3D(FVector(AnK * FMath::Max(0.05f, 1.f - k))); }
				else An->SetActorScale3D(FVector(AnK));
				An->SetActorLocationAndRotation(Ap, Aq);
				An->SetActorHiddenInGame(!(t >= eT0 && t < eT3 + 0.3f));
				const FVector Eye = Ap + Aq.RotateVector(FVector(0, 0, 124.f * AnK));
				PlaceChain(Wd, Eye, Bp - (Bp - Eye).GetSafeNormal() * Rb * 0.9f, bChain);
			}
			if (t >= eT0) EdOnce(0, [&]() { ZoogiHaptics::Kick(0.4f, Wd, TEXT("edge_over")); ZoogiUtil::PlaySfx(G, TEXT("Dash"), 0.9f, 1.2f); ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 0.9f, 1.4f); });
			if (t >= eTA) EdOnce(4, [&]() { ZoogiUtil::PlaySfx(G, TEXT("GuardClang"), 1.f, 0.8f); ZoogiUtil::PlaySfx(G, TEXT("RockCrack"), 0.8f, 1.1f); AZoogiFX::Spawn(Wd, Ed.AnchorAt, FLinearColor(1.f, 0.85f, 0.5f), 90.f, 0.25f, false, 12.f); AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), Ed.AnchorAt, FRotator::ZeroRotator, 0.8f); Ed.Shake = 0.6f; ZoogiFilm::Mark(TEXT("edge_anchor_bites")); });
			if (t >= eT1) EdOnce(1, [&]() { ZoogiHaptics::Rumble(0.3f, 0.95f, Wd, TEXT("edge_anchor")); Ed.Shake = 1.3f; ZoogiUtil::PlaySfx(G, TEXT("GuardClang"), 1.f, 1.15f); AZoogiFX::Spawn(Wd, Ed.AnchorAt, FLinearColor(0.45f, 1.f, 0.55f), 220.f, 0.5f, true, 12.f); AZoogiFX::SpawnConfetti(Wd, Ed.AnchorAt, FLinearColor(1.f, 0.85f, 0.4f), 16); Face(B, TEXT("determined"), EZoogiExpr::Determined, 1.6f); ZoogiFilm::Mark(TEXT("edge_anchor")); });
			if (t >= eT1 + 0.33f) EdOnce(5, [&]() { ZoogiUtil::PlaySfx(G, TEXT("Whoosh"), 0.9f, 1.f); });
			if (t >= eT1 + 0.98f) EdOnce(6, [&]() { ZoogiUtil::PlaySfx(G, TEXT("Whoosh"), 1.f, 1.15f); });
			if (t >= eT2) EdOnce(2, [&]() { ZoogiUtil::PlaySfx(G, TEXT("ArcWhoosh"), 1.f, 1.3f); ZoogiHaptics::Kick(0.5f, Wd, TEXT("edge_launch")); Face(B, TEXT("excited"), EZoogiExpr::Happy, 1.5f); });
			if (t >= eT3) EdOnce(3, [&]() { ZoogiUtil::PlaySfx(G, TEXT("GuardClang"), 0.7f, 1.5f); AZoogiFX::Spawn(Wd, Ed.AnchorAt, FLinearColor(1.f, 0.85f, 0.5f), 120.f, 0.3f, true, 10.f); ZoogiFilm::Mark(TEXT("edge_unhook")); });
			if (t >= eTL) EdOnce(7, [&]() { ZoogiHaptics::Kick(0.8f, Wd, TEXT("edge_back")); Ed.Shake = 1.f; Face(B, TEXT("happy"), EZoogiExpr::Happy, 1.5f); AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), Ed.LandAt - Up * Rb, FRotator::ZeroRotator, 1.4f); AZoogiFX::Spawn(Wd, Ed.LandAt - Up * (Rb - 6.f), FLinearColor(0.45f, 1.f, 0.55f), 330.f, 0.6f, true, 10.f); ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 0.7f, 1.4f); ZoogiFilm::Mark(TEXT("edge_back")); });
			if (ACameraActor* Cm = Ed.Cam.Get())
			{	// out past the rim at the drop; down under the lip panning across the swings; rising behind it for the flip and the landing
				FVector E, L; // b434: high out over the lava, looking back down at the rim wall, the anchor and the Zoogi swinging on its chain
				if (t < eT1) { const float k = Ease(Seg(t, 0.f, eT1)); E = Ed.A + O * FMath::Lerp(700.f, 560.f, k) + Sd * FMath::Lerp(420.f, 320.f, k) + Up * FMath::Lerp(160.f, 420.f, k); L = FMath::Lerp(Ed.A, Bp, 0.6f); }
				else if (t < eT2) { const float u = Seg(t, eT1, eT2); E = Ed.A + O * 760.f + Sd * FMath::Lerp(380.f, -380.f, Ease(u)) + Up * 300.f; L = FMath::Lerp(Ed.A, Bp, 0.5f); }
				else { const float u = Ease(Seg(t, eT2, EdLen)); E = Ed.A + O * FMath::Lerp(560.f, 420.f, u) - Sd * FMath::Lerp(320.f, 220.f, u) + Up * FMath::Lerp(420.f, 620.f, u); L = FMath::Lerp(Bp, Ed.LandAt, 0.45f); }
				const FVector Cur = Cm->GetActorLocation();
				const FVector Ep = (t < 0.05f) ? E : FMath::VInterpTo(Cur, E, Dt, 7.f);
				const FVector J = Ed.Shake > 0.f ? FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * 16.f * Ed.Shake : FVector::ZeroVector;
				Cm->SetActorLocationAndRotation(Ep + J, (L - Ep).Rotation());
				Cm->GetCameraComponent()->SetFieldOfView(t >= eT2 && t < eTL ? 70.f : 60.f);
				if (B->Expression) B->Expression->LookOverride(Ep, 0.3f);
			}
			if (t > EdLen) EdgeFinish();
		}
	}

	void EdgeArmed(AZoogiGameMode* G) { if (G) { Ed.ArmedAt = FPlatformTime::Seconds(); } }
	bool EdgeSave(AZoogiGameMode* G, AZoogiBall* B, const FVector& Dir) { return EdgeStart(G, B, Dir); }

	bool Active() { return S.bCine || Ed.bCine; }
	bool Holds(const AZoogiBall* B) { return B && Ed.bCine && Ed.B.Get() == B; } // b434

	void OnKO(AZoogiGameMode* G, AZoogiBall* Attacker, AZoogiBall* Victim, const FVector& KOAt)
	{	// a knockout off the edge on the landmark's side
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoScreenSmash")), bAlways = FParse::Param(FCommandLine::Get(), TEXT("ZoogiScreenSmashAlways"));
		if (bOff || !S.bHas || S.G.Get() != G || !Victim || S.bBroken) return;
		const FVector Off = FVector(KOAt.X - S.Ctr.X, KOAt.Y - S.Ctr.Y, 0.f).GetSafeNormal();
		const float Deg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector::DotProduct(Off, S.Dir), -1.f, 1.f)));
		UE_LOG(LogZoogi, Log, TEXT("LANDMARK: knockout %.0f deg from the %s"), Deg, *S.L.Name);
		if (bAlways || Deg < 50.f) Start(G, Attacker, Victim, KOAt);
	}

	void OnPowerHit(AZoogiGameMode* G, AZoogiBall* Attacker, AZoogiBall* Victim, float ShotSpeed)
	{	// b433: the first hit of a shot on a rival - at 60%+ power, watch where the rival goes
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoScreenSmash")) || FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoLandmarkPower"));
		if (bOff || !G || !Attacker || !Victim || Attacker == Victim || Victim->bOut || !S.bHas || S.G.Get() != G || S.bBroken || S.bCine) return;
		static float Need = [](){ float v = 0.6f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiLandmarkPower="), v); return v; }();
		float Lo = 0.f, Hi = 1.f; // the pull fraction that gives this launch speed
		if (ShotSpeed >= ZoogiConst::LaunchSpeedForPull(1.f)) Lo = 1.f;
		else for (int32 i = 0; i < 24; ++i) { const float Md = 0.5f * (Lo + Hi); if (ZoogiConst::LaunchSpeedForPull(Md) < ShotSpeed) Lo = Md; else Hi = Md; }
		UE_LOG(LogZoogi, Log, TEXT("LANDMARK: P%d hits %s at %.0f%% power%s"), Attacker->PlayerIndex + 1, *Victim->Def.Name, Lo * 100.f, Lo + 0.005f >= Need ? TEXT(" - watching for the landmark side") : TEXT(""));
		if (Lo + 0.005f < Need) return;
		Pw.G = G; Pw.V = Victim; Pw.A = Attacker; Pw.BestEdge = 1.e9f; Pw.BestDeg = 999.f; Pw.MaxSp = 0.f; Pw.Frac = Lo; Pw.Until = G->GetWorld()->GetTimeSeconds() + 3.0; // game time: the faceoff / hit slow-mo stretches it
	}

	void Tick(AZoogiGameMode* G, float RealDt)
	{
		if (!G || !G->GetWorld() || !G->Arena) return;
		EdgeTick(G, RealDt);
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoScreenSmash")); if (bOff) return;
		if (!S.bBuilt || S.G.Get() != G || (!S.bBroken && !S.bCine && S.Key != KeyOf(G))) Build(G);
		if (!S.bHas) return;
		UWorld* Wd = G->GetWorld();
		S.T += RealDt;
		{	// b433 test (-ZoogiLandmarkPowerTest): P2 sits between P1 and the landmark; P1 fires straight at it at 90% power
			static const bool bPT = FParse::Param(FCommandLine::Get(), TEXT("ZoogiLandmarkPowerTest")); static int32 Step = 0; static double T0 = 0.0;
			if (bPT && Step < 2 && G->Phase == EZoogiPhase::Aiming && G->ActivePlayer == 0 && G->PhaseTime > 1.f && G->Balls.Num() > 1 && G->Balls[0] && G->Balls[1])
			{
				const float K = G->Arena->GetKnockoffRadius();
				if (Step == 0)
				{
					Step = 1; T0 = FPlatformTime::Seconds();
					auto Put = [&](AZoogiBall* B, const FVector& P) { const FVector At(P.X, P.Y, B->GetActorLocation().Z); B->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics); if (B->Sphere && B->Sphere->IsSimulatingPhysics()) { B->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector); B->Sphere->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector); } };
					Put(G->Balls[0], S.Ctr + S.Dir * K * 0.42f + S.Sd * K * 0.05f); Put(G->Balls[1], S.Ctr + S.Dir * K * 0.6f + S.Sd * K * 0.05f); // outside the orb rings (they soaked up the shot)
					for (int32 i = 2; i < G->Balls.Num(); ++i) if (G->Balls[i]) Put(G->Balls[i], S.Ctr + S.Sd * K * (i == 2 ? 0.6f : -0.6f) - S.Dir * K * 0.3f);
					UE_LOG(LogZoogi, Log, TEXT("LANDMARK power test: P2 placed between P1 and the %s"), *S.L.Name);
				}
				else if (FPlatformTime::Seconds() - T0 > 0.6)
				{
					Step = 2; const FVector D = (G->Balls[1]->BallLocation() - G->Balls[0]->BallLocation()).GetSafeNormal2D();
					G->SetAim(true, D * (ZoogiConst::FullPull / ZoogiConst::DragScale)); const bool bOk = G->ReleaseAim();
					UE_LOG(LogZoogi, Log, TEXT("LANDMARK power test: P1 fires at full power (%s)"), bOk ? TEXT("launched") : TEXT("refused"));
				}
			}
		}
		if (Pw.V.IsValid() && Pw.G.Get() == G)
		{	// b433: the power-hit rival reaches the rim on the landmark side -> the smash
			AZoogiBall* V = Pw.V.Get(); AZoogiBall* A = Pw.A.Get();
			if (S.bBroken || S.bCine || V->bOut || !A || Wd->GetTimeSeconds() > Pw.Until) { UE_LOG(LogZoogi, Log, TEXT("LANDMARK: power watch on %s ended (%s; closest %.0f deg / %.0f cm to the rim, top speed %.0f)"), *V->Def.Name, V->bOut ? TEXT("out") : TEXT("did not reach the landmark zone"), Pw.BestDeg, Pw.BestEdge, Pw.MaxSp); Pw.V = nullptr; }
			else
			{
				const FVector Lp = V->BallLocation(), Vv = V->GetBallVelocity();
				const FVector2D V2(Vv.X, Vv.Y), Dv = V2.GetSafeNormal();
				const FVector Off = FVector(Lp.X - S.Ctr.X, Lp.Y - S.Ctr.Y, 0.f).GetSafeNormal();
				const float Deg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector::DotProduct(Off, S.Dir), -1.f, 1.f)));
				const float Edge = Dv.IsNearlyZero() ? 1.e9f : G->Arena->DistanceToEdge(FVector2D(Lp), Dv);
				Pw.BestDeg = FMath::Min(Pw.BestDeg, Deg); Pw.MaxSp = FMath::Max(Pw.MaxSp, (float)V2.Size()); if (FVector::DotProduct(FVector(Dv.X, Dv.Y, 0.f), Off) > 0.f) Pw.BestEdge = FMath::Min(Pw.BestEdge, Edge);
				if (V2.Size() > 250.f && Deg < 50.f && FVector::DotProduct(FVector(Dv.X, Dv.Y, 0.f), Off) > 0.25f && Edge < 700.f) // b433: inside the glowing landmark zone (the same 7 m the rim hints light up for)
				{
					UE_LOG(LogZoogi, Log, TEXT("LANDMARK: power hit (%.0f%%) - %s heads into the %s side (%.0f deg, %.0f cm to the rim)"), Pw.Frac * 100.f, *V->Def.Name, *S.L.Name, Deg, Edge);
					Pw.V = nullptr;
					if (Start(G, A, V, Lp)) Pw.bCine = true;
				}
			}
		}
		{	// test: one smash on the first aim, P2 flies, P1 is the attacker
			static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("ZoogiScreenSmashTest")); static bool bDone = false;
			if (bTest && !bDone && G->Phase == EZoogiPhase::Aiming && G->PhaseTime > 1.f && G->Balls.Num() > 1 && G->Balls[1])
			{	// b428: first a 1.8 s look at the hints (the rim arc + the glowing spot) from the court, then the smash
				static double H0 = -1.0; static TWeakObjectPtr<ACameraActor> Hc; static TWeakObjectPtr<AActor> Hv; const double Nw = FPlatformTime::Seconds();
				if (H0 < 0.0)
				{
					H0 = Nw; FActorSpawnParameters Sp; const FVector Ta0 = S.Q.RotateVector(FVector(0, 1, 0)), Lk = W(FVector(0, 500, S.L.MidZ * 0.45f)), E0 = Lk + Ta0 * 2500.f - S.Sd * 700.f + FVector(0, 0, 650.f);
					if (ACameraActor* Ca = Wd->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform((Lk - E0).Rotation(), E0), Sp)) { Ca->GetCameraComponent()->SetFieldOfView(60.f); Ca->GetCameraComponent()->bConstrainAspectRatio = false; Hc = Ca; if (APlayerController* Pc = Wd->GetFirstPlayerController()) { Hv = Pc->GetViewTarget(); Pc->SetViewTarget(Ca); } }
					ZoogiFilm::Begin(TEXT("landmark_hint"), 1.7f);
				}
				else if (Nw - H0 > 1.8)
				{
					bDone = true; if (APlayerController* Pc = Wd->GetFirstPlayerController()) if (AActor* V = Hv.Get()) Pc->SetViewTarget(V);
					if (ACameraActor* Ca = Hc.Get()) Ca->Destroy();
					Start(G, G->Balls[0], G->Balls[1], G->Balls[1]->BallLocation());
				}
			}
		}
		{	// b428: the hints pulse (faster once a rival sits near the rim on that side); off while the shot plays and once the landmark is broken
			const bool bShow = !S.bBroken && !S.bCine && !ZoogiWeakCine::Active(); // b433: not in the weak point shots either
			if (bShow)
			{
				bool bHot = false;
				for (const AZoogiBall* B : G->Balls) if (B && !B->bOut && !B->IsHidden())
				{
					const FVector Of = B->BallLocation() - S.Ctr; const float Dg = FMath::Abs(FMath::FindDeltaAngleDegrees(S.LmkAng, FMath::RadiansToDegrees(FMath::Atan2((float)Of.Y, (float)Of.X))));
					if (Dg < 50.f && G->Arena->DistanceToEdge(FVector2D(B->BallLocation()), FVector2D(S.Dir.X, S.Dir.Y)) < 700.f) { bHot = true; break; }
				}
				const float Pu = 0.5f + 0.5f * FMath::Sin(S.T * (bHot ? 11.f : 3.5f));
				for (int32 i = 0; i < S.Hint.Num(); ++i) if (AStaticMeshActor* X = S.Hint[i].Get())
				{
					const FVector Sc = S.HintSc[i]; const bool bSpot = i >= S.Hint.Num() - 2;
					X->SetActorHiddenInGame(false);
					X->SetActorScale3D(bSpot ? FVector(Sc.X * (0.8f + 0.3f * Pu), Sc.Y * (0.8f + 0.3f * Pu), Sc.Z) : FVector(Sc.X, Sc.Y * (0.45f + 0.9f * Pu), Sc.Z * (0.6f + 1.6f * Pu)));
				}
				S.bHintOn = true;
			}
			else if (S.bHintOn) { S.bHintOn = false; for (const FP& H : S.Hint) if (AStaticMeshActor* X = H.Get()) X->SetActorHiddenInGame(true); }
		}
		// idle life: the windmill turns, the screen's colours cycle; broken: the dead screen flickers
		if (!S.bBroken && S.L.SpinRate > 0.f) { S.SpinAng = FMath::Fmod(S.SpinAng + S.L.SpinRate * RealDt, 360.f); for (FPart& Pt : S.L.Parts) if (Pt.bSpin) Place(Pt); }
		for (FPart& Pt : S.L.Parts) if (Pt.bCycle && !S.bBroken) if (UMaterialInstanceDynamic* M = Pt.M.Get())
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor::LerpUsingHSV(ZoogiUtil::Hex(TEXT("#1A2A7A")), ZoogiUtil::Hex(TEXT("#6A1A6A")), 0.5f + 0.5f * FMath::Sin(S.T * 0.6f)));
		if (S.bBroken) if (UMaterialInstanceDynamic* Dm = S.DeadM.Get()) { const float Fk = FMath::FRand(); Dm->SetScalarParameterValue(TEXT("EmissiveStrength"), FMath::Fmod(S.T, 0.9f) < 0.12f ? 2.5f * Fk : 0.25f * Fk); }
		for (FPart& Pt : S.L.Parts) if (Pt.Kind == KFall && Pt.Fall >= 0.f && Pt.Fall < 1.f)
		{	// b427: topples about its base, gathering speed, and lands with a thud
			Pt.Fall = FMath::Min(1.f, Pt.Fall + FMath::Min(RealDt, 0.05f) / 1.25f); const float k = Pt.Fall * Pt.Fall;
			Pt.Rot = (FQuat::Slerp(FQuat::Identity, Pt.FallTo.Quaternion(), k) * Pt.Rot0.Quaternion()).Rotator(); Place(Pt);
			if (Pt.Fall >= 1.f) { Crumble(G, LmkWood(), 0.75f, 1.6f); /* b435: the topple lands with a real crash */ ZoogiHaptics::Rumble(0.35f, 0.9f, Wd, TEXT("landmark_topple")); S.Shake = FMath::Max(S.Shake, 1.2f); if (AStaticMeshActor* A = Pt.A.Get()) AZoogiFX::Niagara(Wd, TEXT("NS_Dust"), A->GetActorLocation(), FRotator::ZeroRotator, 2.4f); ZoogiUtil::PlaySfx(G, TEXT("RockSmash"), 0.9f, 0.7f); }
		}
		if (S.Bal.Num())
		{	// the thrown kit pieces arc out and fall (slowed with the cinematic's hit-stop)
			const float Bd = (S.bCine && ((S.Tl > tImp && S.Tl < tImp + tHit) || (S.Shot != 8 && S.Tl > tL2 && S.Tl < tL2 + 0.3f))) ? RealDt * 0.25f : FMath::Min(RealDt, 0.05f);
			for (int32 i = S.Bal.Num() - 1; i >= 0; --i)
			{
				FState::FBal& B = S.Bal[i]; AStaticMeshActor* A = B.A.Get();
				B.Life -= Bd;
				if (!A || B.Life <= 0.f) { if (A) A->Destroy(); S.Bal.RemoveAtSwap(i); continue; }
				B.V.Z -= 980.f * Bd;
				A->SetActorLocationAndRotation(A->GetActorLocation() + B.V * Bd, A->GetActorRotation() + B.Spin * Bd);
			}
		}
		if (!S.bCine) return;
		const double Tn = FPlatformTime::Seconds();
		const float Dt = FMath::Clamp((float)(Tn - S.Last), 0.f, 0.1f); S.Last = Tn;
		const bool bStop = (S.Tl > tImp && S.Tl < tImp + tHit) || (S.Shot != 8 && S.Tl > tL2 && S.Tl < tL2 + 0.3f);
		S.Tl += Dt * (bStop ? 0.25f : 1.f);
		const float t = S.Tl;
		S.Shake = FMath::Max(0.f, S.Shake - Dt * 2.2f);
		if (APlayerController* Pc = Wd->GetFirstPlayerController()) if (S.Cam.IsValid() && Pc->GetViewTarget() != S.Cam.Get()) Pc->SetViewTarget(S.Cam.Get());
		HideWidgets(Wd);
		const FVector Ta = S.Q.RotateVector(FVector(0, 1, 0));
		const FVector Up(0, 0, 1); const bool bProp = S.Shot == 8; const float tR = 0.5f, tEnd = Len - tCel;
		const FVector ToT = (S.Imp - S.From).GetSafeNormal2D(), Side = FVector::CrossProduct(Up, ToT).GetSafeNormal();
		const bool bRico = S.Shot == 4 && S.Props.IsValidIndex(S.Rico); const FVector RicoP = bRico ? S.Props[S.Rico].Loc + FVector(0, 0, 150.f) : S.From;
		// the flyer
		FVector Fp;
		if (t < tImp)
		{
			if (bRico) { if (t < tR) { const float k = Seg(t, 0.f, tR); Fp = FMath::Lerp(S.From, RicoP, k) + Up * (200.f * FMath::Sin(k * PI)); } else { const float k = Seg(t, tR, tImp); Fp = FMath::Lerp(RicoP, S.Imp, k) + Up * (320.f * FMath::Sin(k * PI)); } }
			else { const float k = Seg(t, 0.f, tImp); Fp = FMath::Lerp(S.From, S.Imp, k) + FVector(0, 0, FMath::Max(380.f, 0.22f * (float)FVector::Dist2D(S.From, S.Imp)) * FMath::Sin(k * PI)); } // b428: lobbed over the rim dressing, not through it
		}
		else if (!bProp && t < tL2) Fp = S.Imp + FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f)); // wedged in the cracked landmark, straining
		else if (bProp) { const float k = Seg(t, tImp, tImp + 1.3f); Fp = S.Imp + ToT * (700.f * k) + FVector(0, 0, 260.f * k - 1100.f * k * k); }
		else { const float k = Seg(t, tL2, tL2 + 1.3f); Fp = S.Imp + Ta * (60.f + 420.f * k) + FVector(0, 0, 160.f * k - 1060.f * k * k); } // b428: thrown back off the surface, clear of the wreck
		const float tGone = (bProp ? tImp : tL2) + 1.3f;
		const bool bBkNow = t >= tImp && t < tImp + tHit;
		// the camera: trails the flyer, slams on the impact, then a wider hold on the broken landmark; last, the attacker celebrates
		const FVector Mid = bProp ? S.Imp : W(FVector(0, 0, S.L.MidZ));
		const FVector Near = S.Imp - ToT * (S.Shot == 1 ? 700.f : (bProp ? 560.f : 1100.f)) + Side * (bProp ? 260.f : 420.f) + FVector(0, 0, bProp ? 150.f : 60.f);
		const FVector Wide = bProp ? Near : Mid + Ta * 2900.f - S.Sd * 800.f + FVector(0, 0, -100.f);
		FVector E, L; float Fov = S.Shot == 1 ? 52.f : 62.f;
		if (t < tImp)
		{
			const float k = Ease(Seg(t, 0.f, tImp)); E = FMath::Lerp(S.CamFrom, Near, k); L = FMath::Lerp(Fp, S.Imp, 0.25f * k);
			if (bProp) { E = Near; L = FMath::Lerp(S.Imp, Fp, 0.3f * (1.f - k)); } // waits on the prop
			if (S.Shot == 7) { E = Fp + Up * 60.f; L = S.Imp; Fov = 100.f; } // the rider cam: the Zoogi's own eyes
			if (bRico) { const FVector Tr = Fp - ToT * 620.f + Side * 260.f + Up * 200.f; E = FMath::Lerp(Tr, Near, Ease(Seg(t, tImp - 0.3f, tImp))); L = Fp; } // follows the whole bounce
		}
		else
		{
			const float k = Ease(Seg(t, (bProp ? tImp : tL2) + 0.3f, tEnd - 0.5f)); E = FMath::Lerp(Near, Wide, k); L = FMath::Lerp(S.Imp, Mid, k);
			if (bBkNow) { L = S.Imp; Fov = 44.f; } // the impact frame punches in
			if (S.Shot == 3) { const float k3 = Ease(Seg(t, tL3, tL3 + 0.7f)); E = FMath::Lerp(E, W(FVector(-350, 2300, 560)), k3); L = FMath::Lerp(L, W(FVector(0, 620, 220)), k3); } // down to the props under it
			if (S.Shot == 6) { const float k2 = Ease(Seg(t, tL3 + 0.2f, tL3 + 1.5f)); E = FMath::Lerp(E, S.Ctr - S.Dir * 2300.f + Up * 3300.f, k2); L = FMath::Lerp(L, S.Ctr + S.Dir * 500.f, k2); } // rises to show the whole ring of wreckage
		}
		AZoogiBall* AttB = S.Att.Get();
		if (t >= tEnd && AttB)
		{	// the attacker's reaction, face to camera
			const FVector Al = AttB->BallLocation(); FVector Cd = (Al - S.Ctr).GetSafeNormal2D(); if (Cd.IsNearlyZero()) Cd = -S.Dir;
			const FVector Sd2 = FVector::CrossProduct(Up, Cd); const float k = Ease(Seg(t, tEnd, Len));
			E = Al + Cd * (330.f - 60.f * k) + Sd2 * 90.f + Up * 110.f; L = Al + Up * 15.f; Fov = 46.f;
			Once(7, [&]() { Face(AttB, TEXT("laughing"), EZoogiExpr::Happy, 2.f); AZoogiFX::SpawnConfetti(Wd, Al + Up * 120.f, ZoogiUtil::PlayerColor(AttB->PlayerIndex), 30); ZoogiUtil::PlaySfx(G, TEXT("Cheer"), 0.8f, 1.f); });
			if (AttB->Expression) AttB->Expression->LookOverride(E, 0.3f);
		}
		// faces: scared in the air, turned to the camera for the impact frame, dizzy while wedged, crying on the way down
		AZoogiBall* Vic = S.Victim.Get();
		if (Vic && Vic->Expression && t < tImp + tHit) Vic->Expression->LookOverride(Vic->BallLocation() + (Near - S.Imp), 0.3f);
		if (t >= tImp - 0.2f) Once(8, [&]() { Face(Vic, TEXT("surprised"), EZoogiExpr::Dizzy, 1.2f); });
		if (t >= tImp + tHit) Once(9, [&]() { Face(Vic, TEXT("hurt_dizzy"), EZoogiExpr::Dizzy, 1.5f); });
		if (t >= tL2) Once(10, [&]() { Face(Vic, TEXT("crying"), EZoogiExpr::KO, 3.f); Face(S.Victim2.Get(), TEXT("crying"), EZoogiExpr::KO, 3.f); });
		if (AActor* Fl = S.Flyer.Get())
		{
			Fl->SetActorLocation(Fp); const float Rt = t < tImp ? t : (t < tL2 ? tImp : t - (tL2 - tImp));
			Fl->SetActorRotation(FRotator(-720.f * Rt, 200.f * Rt, 0.f)); Fl->SetActorScale3D(FVector(1.6f)); // b428: no size pop on the hit (it pushed the ball into the landmark)
			if (bBkNow) for (const FState::FPair& Pr : S.Pairs) if (Pr.N.IsValid() && Pr.Src.IsValid()) Pr.N->SetWorldRotation(Pr.Src->GetComponentRotation()); // the real Zoogi's face-to-camera pose
			Fl->SetActorHiddenInGame(t > tGone || (S.Shot == 7 && t < tImp));
		}
		if (AActor* F2 = S.Flyer2.Get())
		{	// the second rival arrives on the BREAK
			FVector P2; const FVector I2 = S.Imp + S.Sd * 110.f + Up * 60.f;
			if (t < tL2) { const float k = Seg(t, 0.5f, tL2); P2 = FMath::Lerp(S.From2, I2, k) + Up * (420.f * FMath::Sin(k * PI)); }
			else { const float k = Seg(t, tL2, tL2 + 1.3f); P2 = I2 + Ta * (80.f + 300.f * k) + S.Sd * (200.f * k) + FVector(0, 0, -900.f * k * k); }
			F2->SetActorLocation(P2); F2->SetActorRotation(FRotator(-600.f * t, -260.f * t, 0.f)); F2->SetActorHiddenInGame(t > tL2 + 1.3f);
		}
		if (t < tImp && S.Shot != 7 && FMath::FRand() < 0.5f) AZoogiFX::Spawn(Wd, Fp, FLinearColor(1.f, 0.85f, 0.4f), 70.f, 0.3f, false, 6.f);
		if (bRico && t >= tR) Once(5, [&]() { BreakProp(G, S.Rico); });
		if (t >= tImp) Once(0, [&]() { if (bProp) BreakProp(G, S.Target); else Break(G, 1); for (const FP& Mk : S.Mark) if (AStaticMeshActor* X = Mk.Get()) X->Destroy(); S.Mark.Reset(); });
		{	// Evan Dec 2 16:39: "Remove the black and white flash that's not what I wanted" - the impact frame is off (kept behind -ZoogiImpactFrame)
			static const bool bFrame = FParse::Param(FCommandLine::Get(), TEXT("ZoogiImpactFrame"));
			if (bFrame && bBkNow && !S.bBk) BlackoutOn(G, Fp, Near); else if (!bBkNow && S.bBk) BlackoutOff();
		}
		if (!bProp)
		{
			const float tC = S.Shot == 2 ? tL2 + 0.35f : tL3; // the second rival brings the collapse early
			if (t >= tL2) Once(2, [&]() { Break(G, 2); });
			if (t >= tC) Once(3, [&]() { Break(G, 3); });
			if (t >= tL2 + 0.6f && S.L.Fx == 1) Once(1, [&]() { AZoogiFX::Stylized(Wd, TEXT("ElectricShock"), S.Imp + S.Sd * 300.f + Ta * 30.f, 0.45f); ZoogiUtil::PlaySfx(G, TEXT("Zap"), 0.8f, 1.2f); });
			if (t >= tL3 && S.L.Fx == 2) Once(1, [&]() { AZoogiFX::Stylized(Wd, TEXT("Fire_v2"), W(FVector(0, 200, -100)), 0.5f); });
			if (S.Shot == 3) while (S.Next < S.Props.Num() && t >= tL3 + 0.3f + 0.24f * S.Next) BreakProp(G, S.Next++); // the collapse crushes the props under it
			if (S.Shot == 6) { while (S.Next < S.Props.Num() && t >= tL3 + 0.35f + 0.11f * S.Next) BreakProp(G, S.Next++);
				if (S.Next >= S.Props.Num() && t >= tL3 + 0.5f + 0.11f * S.Props.Num()) Once(11, [&]() { for (int32 i = 0; i < 6; ++i) AZoogiFX::SpawnConfetti(Wd, S.Ctr + FRotator(0.f, 60.f * i, 0.f).RotateVector(S.Dir) * 700.f + Up * 300.f, FLinearColor(1.f, 0.82f, 0.25f), 30); ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 1.f, 0.8f); if (G->Balls.IsValidIndex(S.Attacker)) { FZoogiLedgerEntry Eb; Eb.Player = S.Attacker; Eb.Points = 500; G->Ledger.Add(Eb); } }); }
		}
		if (ACameraActor* Cm = S.Cam.Get())
		{
			const FVector J = S.Shake > 0.f ? FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * 18.f * S.Shake : FVector::ZeroVector;
			Cm->SetActorLocationAndRotation(E + J, (L - E).Rotation()); Cm->GetCameraComponent()->SetFieldOfView(Fov);
		}
		if (t > Len) Finish();
	}

	void DrawHud(UCanvas* Cv, TFunctionRef<void(const FString&, float, float, float, const FLinearColor&)> Text)
	{
		if (Ed.bCine && Cv)
		{	// b427: the edge save's own bars + caption
			const float Wd2 = Cv->ClipX, Ht2 = Cv->ClipY, U2 = FMath::Min(Wd2, Ht2) / 1080.f, te = Ed.T;
			const float Bar2 = Ht2 * 0.1f * Ease(Seg(te, 0.f, 0.2f)) * (1.f - Ease(Seg(te, EdLen - 0.2f, EdLen)));
			FCanvasTileItem T1(FVector2D(0.f, 0.f), FVector2D(Wd2, Bar2), FLinearColor::Black); Cv->DrawItem(T1);
			FCanvasTileItem T2(FVector2D(0.f, Ht2 - Bar2), FVector2D(Wd2, Bar2), FLinearColor::Black); Cv->DrawItem(T2);
			if (te < eT1) Text(FString::Printf(TEXT("%s  GOES OVER THE EDGE"), *Ed.Name.ToUpper()), Wd2 * 0.5f, Ht2 - Bar2 * 0.5f, 34.f * U2, FLinearColor(0.9f, 0.9f, 1.f));
			else { const float Pp = 1.f + 0.6f * (1.f - Ease(Seg(te, eT1, eT1 + 0.2f))); Text(TEXT("EDGE SAVE!"), Wd2 * 0.5f, Ht2 * 0.22f, 100.f * U2 * Pp, FLinearColor(0.45f, 1.f, 0.55f)); Text(FString::Printf(TEXT("%s  HAULS BACK IN"), *Ed.Name.ToUpper()), Wd2 * 0.5f, Ht2 - Bar2 * 0.5f, 34.f * U2, FLinearColor::White); }
			return;
		}
		if (!S.bCine || !Cv) return;
		const float Wd = Cv->ClipX, Ht = Cv->ClipY, U = FMath::Min(Wd, Ht) / 1080.f, t = S.Tl;
		const float Bar = Ht * 0.1f * Ease(Seg(t, 0.f, 0.25f)) * (1.f - Ease(Seg(t, Len - 0.25f, Len)));
		FCanvasTileItem Tb(FVector2D(0.f, 0.f), FVector2D(Wd, Bar), FLinearColor::Black); Cv->DrawItem(Tb);
		FCanvasTileItem Bb(FVector2D(0.f, Ht - Bar), FVector2D(Wd, Bar), FLinearColor::Black); Cv->DrawItem(Bb);
		if (S.bBk) return; // the impact frame stands alone
		const float tEnd = Len - tCel; const FLinearColor Gold(1.f, 0.78f, 0.25f);
		if (S.Shot > 0 && t < tEnd) Text(ShotLabel(), Wd * 0.5f, Bar * 0.5f, 34.f * U, FLinearColor(1.f, 0.9f, 0.5f));
		if (t >= tEnd)
		{	// the attacker's reaction
			const int32 Tot = (S.Shot == 8 ? 0 : BonusPts()) + S.ComboPts + (S.Shot == 6 ? 500 : 0);
			Text(FString::Printf(TEXT("%s   +%d"), *S.AttName.ToUpper(), Tot), Wd * 0.5f, Ht * 0.2f, 84.f * U, Gold); return;
		}
		if (S.Combo > 0 && S.T - S.ComboAt < 1.3f && (S.Shot == 3 || S.Shot == 6))
		{ const float Pp = 1.f + 0.5f * (1.f - Ease(Seg(S.T - S.ComboAt, 0.f, 0.2f))); Text(FString::Printf(TEXT("CHAIN  x%d   +%d"), S.Combo, S.ComboPts), Wd * 0.5f, Ht * 0.62f, 66.f * U * Pp, FLinearColor(1.f, 0.95f, 0.6f)); }
		if (S.Shot == 8)
		{
			if (t < tImp) Text(FString::Printf(TEXT("%s  IS SENT FLYING"), *S.VicName.ToUpper()), Wd * 0.5f, Ht - Bar * 0.5f, 34.f * U, FLinearColor(0.9f, 0.9f, 1.f));
			else { const float Pp = 1.f + 0.6f * (1.f - Ease(Seg(t, tImp, tImp + 0.4f))); Text(TEXT("+15  PROP SMASH"), Wd * 0.5f, Ht * 0.26f, 80.f * U * Pp, Gold); Text(TEXT("SMALL PROPS BREAK ON ANY KNOCKOUT"), Wd * 0.5f, Ht - Bar * 0.5f, 34.f * U, FLinearColor::White); }
			return;
		}
		if (t < tL2) { if (t >= tImp) { Text(S.Shot == 5 ? FString::Printf(TEXT("THE %s FREEZES SOLID"), *S.L.Name) : FString::Printf(TEXT("THE %s CRACKS"), *S.L.Name), Wd * 0.5f, Ht - Bar * 0.5f, 34.f * U, FLinearColor(1.f, 0.9f, 0.6f)); return; } Text(FString::Printf(TEXT("%s  IS SENT FLYING"), *S.VicName.ToUpper()), Wd * 0.5f, Ht - Bar * 0.5f, 34.f * U, FLinearColor(0.9f, 0.9f, 1.f)); return; }
		const float a = Seg(t, tL2, tL2 + 0.18f), Sc = 1.f + 0.6f * (1.f - Ease(a)), Yb = Ht * 0.24f;
		FCanvasTileItem Band(FVector2D(0.f, Yb - 62.f * U), FVector2D(Wd, 124.f * U), FLinearColor(0.f, 0.f, 0.f, 0.55f * a)); Band.BlendMode = SE_BLEND_Translucent; Cv->DrawItem(Band);
		FCanvasTileItem Edge(FVector2D(0.f, Yb + 58.f * U), FVector2D(Wd, 6.f * U), FLinearColor(1.f, 0.75f, 0.15f)); Cv->DrawItem(Edge);
		const bool bDemo = S.Shot == 6 && S.Props.Num() && S.Next >= S.Props.Num();
		const FString Ttl = bDemo ? FString(TEXT("DEMOLITION!  +500")) : S.L.Title;
		Text(Ttl, Wd * 0.5f, Yb, (Ttl.Len() > 16 ? 80.f : 96.f) * U * Sc, Gold);
		if (t > tL2 + 0.35f && S.Attacker >= 0) Text(FString::Printf(TEXT("+%d  %s  -  %s"), BonusPts(), ShotLabel(), *S.AttName.ToUpper()), Wd * 0.5f, Yb + 100.f * U, 40.f * U, FLinearColor(1.f, 0.92f, 0.5f));
		if (!S.L.Flash.IsEmpty() && t > tL2 + 0.7f && FMath::Fmod(t, 0.5f) < 0.32f) Text(S.L.Flash, Wd * 0.5f, Ht * 0.62f, 44.f * U, FLinearColor(0.8f, 0.9f, 1.f));
		Text(FString::Printf(TEXT("%s  %s"), *S.VicName.ToUpper(), *S.L.Verb), Wd * 0.5f, Ht - Bar * 0.5f, 34.f * U, FLinearColor::White);
	}
}
