#include "ZoogiGameMode.h"
#include "ZoogiDrill.h" // b373
#include "ZoogiSignature.h" // b327
#include "ZoogiSkills.h" // b272 HEX
#include "ZoogiAwardBanner.h" // b238
#include "ZoogiWallCine.h" // b238
#include "ZoogiScreenSmash.h" // b423
#include "ZoogiStormCombo.h" // b435
#include "ZoogiReactChain.h" // b436
#include "ZoogiShooter.h" // b237
#include "ZoogiMusicSubsystem.h"
#include "ZoogiDragonBoss.h" // b178h
#include "ZoogiCPUSmart.h"
#include "ZoogiGrenadeItem.h"
#include "ZoogiStageShift.h"
#include "ZoogiHoloSpire.h"
#include "ZoogiStory.h"
#include "ZoogiLaunchPad.h"
#include "ZoogiHaptics.h"
#include "ZoogiFeel.h"
#include "ZoogiScoringUI.h"
#include "ZoogiSpawnElevator.h"
#include "ZoogiGloveCrane.h"
#include "ZoogiIceWall.h"
#include "ZoogiEpisodeDirector.h"
#include "ZoogiBattleStateMachine.h"
#include "ZoogiEpisodeSubsystem.h"
#include "ZoogiKFXPreview.h"
#include "ZoogiFilm.h"
#include "ZoogiRoll.h"
#include "ZoogiExpressionComponent.h"
#include "ZoogiBall.h"
#include "ZoogiOrb.h"
#include "ZoogiSkillLab.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "ZoogiArena.h"
#include "ZoogiFront.h"
#include "ZoogiRock.h"
#include "ZoogiClone.h"
#include "ZoogiScreenFx.h"
#include "ZoogiFX.h"
#include "ZoogiFrozenLayout.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "ZoogiPhysics.h"
#include "ZoogiPlayerController.h"
#include "ZoogiHUD.h"
#include "ZoogiArtifactComponent.h"
#include "ZoogiAnimeSubsystem.h"
#include "ZoogiActionFun.h"
#include "ZoogiCombo.h"
#include "ZoogiStageForming.h"
#include "ZoogiArenaPiece.h"
#include "EngineUtils.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ZoogiCardSubsystem.h"
#include "ZoogiCardHandWidget.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SphereComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "Components/AudioComponent.h"
#include "TimerManager.h"
#include "Sound/SoundBase.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ZoogiCPUBrain.h"
#include "ZoogiPortals.h"
#include "ZoogiObstacle.h"
#include "ZoogiOrientation.h"
#include "ZoogiEdgeHang.h"
#include "ZoogiArenaReact.h"
#include "Containers/Ticker.h"
#include "ZoogiShowtime.h"
#include "ZoogiBossAttack.h"
#include "ZoogiGattling.h" // b195
#include "ZoogiRoyaleMix.h"
#include "ZoogiRaid.h"
#include "ZoogiLoadScreen.h" // b207
#include "Misc/App.h"
#include "ZoogiTrickShot.h"
#include "ZoogiArcCam.h"
#include "ZoogiItems.h" // b220
#include "ZoogiCPUSim.h" // b288
#include "ZoogiUnlocks.h" // b288
#include "ZoogiBrawlClassic.h" // b300
#include "ZoogiFlourish.h" // b408

AZoogiGameMode::AZoogiGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AZoogiPlayerController::StaticClass();
	HUDClass = AZoogiHUD::StaticClass();

	MenuPlayers.SetNum(4);
	for (int32 i = 0; i < 4; ++i)
	{
		MenuPlayers[i].ZoogiIndex = i % FMath::Max(1, ZoogiUtil::Roster().Num());
		MenuPlayers[i].bCPU = i > 0; // P1 human, others CPU by default
	}
	MenuPlayers[1].ZoogiIndex = 1;
}

void AZoogiGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Chaos materials. Restitution combines by average, so Zoogi-Zoogi ~0.75 and Zoogi-orb ~0.68 like the web profiles.
	BallPM = ZoogiPhysics::MakeMaterial(this, 0.25f, 0.75f, false);
	OrbPM = ZoogiPhysics::MakeMaterial(this, 0.25f, 0.8f, false); // b57 (Evan: "more playful scatter"): bouncier orbs (was 0.6)

	const TCHAR* Cmd = FCommandLine::Get();
	bAuto = FParse::Param(Cmd, TEXT("ZoogiAuto"));
	bPowerTest = FParse::Param(Cmd, TEXT("ZoogiPowerTest"));
	bMenuShot = FParse::Param(Cmd, TEXT("ZoogiMenuShot"));
	AZoogiGloveCrane::Bind(this); // glove crane carries knocked-off Zoogis to the pad (OnZoogiNeedsCarryToPad); skipped in auto/test/parity
	if (FParse::Param(Cmd, TEXT("ZoogiGloveTest"))) // test trigger: knock each Zoogi out in turn and send it to its pad
	{
		FTimerHandle GT; TSharedRef<int32> Next = MakeShared<int32>(0);
		GetWorldTimerManager().SetTimer(GT, FTimerDelegate::CreateWeakLambda(this, [this, Next]()
		{
			if (Balls.Num() == 0 || !bLaunchFlow) return;
			AZoogiBall* B = Balls[(*Next)++ % Balls.Num()];
			if (!B || B->bOut || B == GetActiveBall()) return;
			B->SetOut();
			SendToPad(B);
		}), 2.2f, true, 9.f);
	}
	bArtifactMode = !FParse::Param(Cmd, TEXT("ZoogiClassicPowers"));
	bCinematicCam = bCinemaEnabled && FParse::Param(Cmd, TEXT("ZoogiCinematic"));
	bRockTest = FParse::Param(Cmd, TEXT("ZoogiRockTest"));
	bClimaxTest = FParse::Param(Cmd, TEXT("ZoogiClimaxTest"));
	bNoForming = FParse::Param(Cmd, TEXT("ZoogiNoForm"));
	bFormShots = FParse::Param(Cmd, TEXT("ZoogiFormShots"));
	bDamageShots = FParse::Param(Cmd, TEXT("ZoogiDamageShots"));
	FParse::Value(Cmd, TEXT("ZoogiFormSlow="), FormTimeScale);
	if (bFormShots && FormTimeScale <= 1.f) FormTimeScale = 4.f;
	{
		int32 Vol = 100;
		if (FParse::Value(Cmd, TEXT("ZoogiSfxVol="), Vol)) ZoogiUtil::SetSfxVolume(Vol / 100.f);
	}
	FParse::Value(Cmd, TEXT("ZoogiShots="), ShotDir);
	if (FParse::Param(Cmd, TEXT("ZoogiKFXPreview"))) GetWorld()->SpawnActor<AZoogiKFXPreview>(); // review captures of the KriptoFX ports
	if (ZoogiFilm::On()) ZoogiFilm::Start(GetWorld()); // b101: the MASTERCLASS film recorder
	FParse::Value(Cmd, TEXT("ZoogiQuit="), QuitAfter);
	{
		// Gameplay random stream (host only: the GameMode exists on the server).
		const TCHAR* Src = TEXT("fresh");
		if (FParse::Value(Cmd, TEXT("ZoogiMatchSeed="), GameSeed)) Src = TEXT("ZoogiMatchSeed");
		else if (FParse::Value(Cmd, TEXT("ZoogiEpisodeSeed="), GameSeed)) Src = TEXT("ZoogiEpisodeSeed");
		else GameSeed = (int32)(FPlatformTime::Cycles() ^ (uint32)FMath::Rand());
		GameRng.Initialize(GameSeed);
		UE_LOG(LogZoogi, Log, TEXT("GAME rng seed=%d source=%s"), GameSeed, Src);
	}
	int32 NumPlayers = 0;
	if (FParse::Value(Cmd, TEXT("ZoogiPlayers="), NumPlayers)) MenuNumPlayers = FMath::Clamp(NumPlayers, 2, 4);
	int32 ArenaIdx = 0;
	if (FParse::Value(Cmd, TEXT("ZoogiArena="), ArenaIdx)) MenuArena = (EZoogiArena)FMath::Clamp(ArenaIdx, 0, (int32)EZoogiArena::MAX - 1);
	int32 Rounds = 0;
	if (FParse::Value(Cmd, TEXT("ZoogiRounds="), Rounds)) MenuRounds = FMath::Clamp(Rounds, 1, 30);
	if (!ShotDir.IsEmpty()) IFileManager::Get().MakeDirectory(*ShotDir, true);
	// -ZoogiPicks=4,5,6,0 : roster index per player slot (automated tests of specific Zoogis).
	FString Picks;
	if (FParse::Value(Cmd, TEXT("ZoogiPicks="), Picks, false))
	{
		TArray<FString> Parts;
		Picks.ParseIntoArray(Parts, TEXT(","));
		for (int32 i = 0; i < Parts.Num() && i < MenuPlayers.Num(); ++i) MenuPlayers[i].ZoogiIndex = FMath::Clamp(FCString::Atoi(*Parts[i]), 0, ZoogiUtil::Roster().Num() - 1);
	}
	else
	{	// b430: the default line-up is the painted-marble Zoogis (Blue, Bolt, Pinpoint, Nightshade), not the old roster order (Blue, Tavi, Vex, Moss)
		const TArray<FZoogiDef>& Ro = ZoogiUtil::Roster();
		static const TCHAR* Want[4] = { TEXT("blue"), TEXT("bolt"), TEXT("pinpoint"), TEXT("nightshade") };
		for (int32 i = 0; i < 4 && i < MenuPlayers.Num(); ++i)
			for (int32 r = 0; r < Ro.Num(); ++r) if (Ro[r].Id.ToString().ToLower() == Want[i]) { MenuPlayers[i].ZoogiIndex = r; break; }
	}

	Arena = GetWorld()->SpawnActor<AZoogiArena>(AZoogiArena::StaticClass(), FTransform::Identity);
	// Nov 1 b52: the new front end shows the live Zoogi Roll arena behind the menus (Ancient Collision Meadows, the Royale map);
	// MenuArena itself is unchanged, so a classic / 2v2 start still rebuilds its own arena
	const bool bFrontArena = ZoogiFront::On() && !FParse::Param(Cmd, TEXT("ZoogiAuto")) && !FParse::Param(Cmd, TEXT("ZoogiP5MenuTest")) && !FParse::Value(Cmd, TEXT("ZoogiArena="), ArenaIdx);
	Arena->Build(bFrontArena ? EZoogiArena::Ancient : MenuArena);
	SpawnOrbs();
	Phase = EZoogiPhase::Menu;
	PlayMusic(TEXT("MenuMusic"));
	UZoogiCardHandWidget::Spawn(this); // cardui: opt-in -ZoogiCardHandUI drag-to-assign hand (no-op without the flag; shows only with cards on)

	// 2v2 Competitive Combo: -ZoogiCombo (mode), -ZoogiComboDemo=1|2|3 (scripted verification runs, implies -ZoogiCombo).
	FParse::Value(Cmd, TEXT("ZoogiComboDemo="), ComboDemo);
	if (FParse::Param(Cmd, TEXT("ZoogiCombo")) || ComboDemo > 0) ComboSetMode(true);
	if (FParse::Param(Cmd, TEXT("ZoogiRoyale"))) RoyaleSetMode(true); // Battle Royale (ZoogiRoyale.cpp)
	if (FParse::Param(Cmd, TEXT("ZoogiSoloTrain"))) bWantSoloTraining = true; // b63: solo classic training captures
	if (FParse::Param(Cmd, TEXT("ZoogiTraining"))) { RoyaleSetMode(true); bRoyaleTraining = true; bRoyaleMarble = FParse::Param(Cmd, TEXT("ZoogiTrainingMarble")); FParse::Value(Cmd, TEXT("ZoogiTrainBots="), RoyaleTrainBots); MenuArena = EZoogiArena::Teaser; } // TRAINING sandbox captures
	if (bAuto)
	{
		for (FZoogiPlayerSetup& P : MenuPlayers) P.bCPU = true;
		if (FParse::Param(Cmd, TEXT("ZoogiHumanTest")) || FParse::Param(Cmd, TEXT("ZoogiUiTest")) || FParse::Param(Cmd, TEXT("ZoogiUIPolish")) || FParse::Param(Cmd, TEXT("ZoogiArrowTest")) || FParse::Param(Cmd, TEXT("ZoogiArenaHUDTest"))) MenuPlayers[0].bCPU = false; // ui-polish capture: hold Awaken without UITEST scripts
		if (ComboDemo > 0) for (FZoogiPlayerSetup& P : MenuPlayers) P.bCPU = false; // the demo director plays every Zoogi through the human controls
		if (!bMenuShot)
		{
			StartMatch();
		}
	}
}

AZoogiBall* AZoogiGameMode::GetActiveBall() const
{
	return Balls.IsValidIndex(ActivePlayer) ? Balls[ActivePlayer].Get() : nullptr;
}

int32 AZoogiGameMode::OrbsLeft() const
{
	int32 N = 0;
	for (const AZoogiOrb* O : Orbs) if (O && !O->bOut) ++N;
	return N;
}

bool AZoogiGameMode::IsHumanAiming() const
{
	const AZoogiBall* B = GetActiveBall();
	return Phase == EZoogiPhase::Aiming && B && !B->bCPU;
}

// ------------------------------------------------------------------ menu

void AZoogiGameMode::MenuAction(FName Action, int32 Index)
{
	// v3 P6: one physical input can arrive twice in the same frame (touch + its emulated mouse click, a key repeat plus a
	// button). Gameplay decisions (cards, follow-up, episode skip) are accepted once per (action, index, frame).
	{
		const FString A = Action.ToString();
		if (A.StartsWith(TEXT("Card")) || A.StartsWith(TEXT("Follow")) || A.StartsWith(TEXT("Episode")))
		{
			if (Action == LastGameplayAction && Index == LastGameplayIndex && GFrameCounter == LastGameplayFrame)
			{
				++DuplicateInputsIgnored;
				UE_LOG(LogZoogi, Log, TEXT("INPUT duplicate %s %d in frame %llu ignored"), *A, Index, (uint64)GFrameCounter);
				return;
			}
			LastGameplayAction = Action; LastGameplayIndex = Index; LastGameplayFrame = GFrameCounter;
		}
	}
	const int32 RosterNum = ZoogiUtil::Roster().Num();
	if (Action == "Players") MenuNumPlayers = bComboMode ? 4 : FMath::Clamp(Index, 2, 4);
	else if (Action == "Mode") { bClassicTeams = false; if (Index == 2) RoyaleSetMode(true); else { if (bRoyaleMode) RoyaleSetMode(false); ComboSetMode(Index == 1); } } // 0 classic, 1 2v2 combo, 2 battle royale
	else if (Action == "ComboSelect") ComboSelect(Index);
	else if (Action == "ComboForce") { if (IsAimStep()) ComboSetForce((EZoogiForce)FMath::Clamp(Index, 0, 2)); }
	else if (Action == "FollowUp") ComboAcceptFollowUp();
	else if (Action == "FollowSkip") ComboDeclineFollowUp();
	else if (Action == "ZoogiNext" && MenuPlayers.IsValidIndex(Index)) MenuPlayers[Index].ZoogiIndex = (MenuPlayers[Index].ZoogiIndex + 1) % RosterNum;
	else if (Action == "ZoogiPrev" && MenuPlayers.IsValidIndex(Index)) MenuPlayers[Index].ZoogiIndex = (MenuPlayers[Index].ZoogiIndex + RosterNum - 1) % RosterNum;
	else if (Action == "ToggleCPU" && MenuPlayers.IsValidIndex(Index)) MenuPlayers[Index].bCPU = !MenuPlayers[Index].bCPU;
	else if (Action == "Arena")
	{
		MenuArena = (EZoogiArena)FMath::Clamp(Index, 0, (int32)EZoogiArena::MAX - 1);
		ClearMatch();
		Arena->Build(MenuArena);
		SpawnOrbs();
	}
	else if (Action == "Rounds") MenuRounds = FMath::Clamp(Index, 1, 30);
	else if (Action == "SfxVol") ZoogiUtil::SetSfxVolume(FMath::Clamp(Index, 0, 100) / 100.f);
	else if (Action == "MusicVol")
	{
		// clash-menu Settings "Music" slider: the menu loop follows right away; match stems read it every frame
		ZoogiUtil::SetMusicVolume(FMath::Clamp(Index, 0, 100) / 100.f);
		if (MusicComp) MusicComp->SetVolumeMultiplier(0.35f * ZoogiUtil::GetMusicVolume());
	}
	else if (Action.ToString().StartsWith(TEXT("Train")) && Action != "TrainBots") RoyaleTrainAction(Action, Index); // TRAINING sandbox menu (ZoogiRoyale.cpp); b142i: not the classic CPU OPPONENTS
	else if (Action == "Start") StartMatch();
	else if (Action == "Power") { if (!bArtifactMode) TryPower(); }
	// Milestone "Awaken": Awaken actions and clickable aiming (Canvas HUD buttons -> here).
	else if (Action == "AwakenPick") AwakenPick = FMath::Max(0, Index);
	else if (Action == "Infuse") AwakenInfuse(Index >= 0 ? Index : AwakenPick);
	else if (Action == "Guard") AwakenGuard(Index >= 0 ? Index : AwakenPick);
	else if (Action == "Save") AwakenSave();
	else if (Action == "CardToggle") CardsToggle(Index);
	else if (Action == "CardClear") CardsClear();
	else if (Action == "CardCommit") CardsCommit();
	else if (Action == "CardPlay") CardsTapPlay(Index);
	else if (Action == "CardAwaken") CardsToggleAwaken();
	else if (Action == "CardAwakenView") CardsAwakenView(Index);
	else if (Action == "CardAwakenPick") CardsAwakenPick(Index);
	else if (Action == "CardAwakenSkip") CardsAwakenSkip();
	else if (Action == "AwakenUse") { if (IsHumanAiming()) CardsUseAwaken(TEXT("human")); }
	// Mobile phone-orb overlay (ZoogiPhoneControls HitTest / OnAbilityIndex / OnAwakenPressed).
	else if (Action == "PhoneAwaken") { if (IsHumanAiming()) CardsUseAwaken(TEXT("phone")); }
	else if (Action == "PhoneAbility")
	{
		if (CardsOn()) CardsTapPlay(Index);
		else if (!bArtifactMode) TryPower(); // classic charges: any bubble arms/fires the Zoogi power
	}
	else if (Action == "ClassicPower") ClassicSuperpower();       // classic SUPERPOWER button (Phase 3)
	else if (Action == "ClassicReaction") ClassicReaction();    // classic REACTION button (Phase 3)
	else if (Action == "RoyaleTransform") { if (bRoyaleMode) RoyaleTransform(Royale.HumanIndex, TEXT("human")); } // Battle Royale TRANSFORM button / F
	else if (Action == "RoyaleJump") { if (bRoyaleMode) RoyaleJump(Royale.HumanIndex, TEXT("human")); } // Battle Royale JUMP button / Space
	else if (Action == "RoyaleAttack") // Oct 31 b41: Apple controller B / pad - fire now (bolt, or the held relic) in mech form
	{
		const int32 Hi = Royale.HumanIndex;
		if (bRoyaleMode && Royale.Step == EZoogiRoyaleStep::Fight && Royale.P.IsValidIndex(Hi) && Balls.IsValidIndex(Hi) && Balls[Hi])
		{
			FZoogiRoyalePlayer& R = Royale.P[Hi];
			if (R.bRobot && R.IsIn() && R.RespawnIn < 0.f && R.FireCD <= 0.f && R.StunLeft <= 0.f)
			{
				const bool bSh = ZoogiShooter::On(this);
				if (R.Lock < 0 && !bSh) R.AimPoint = Balls[Hi]->BallLocation() + FRotator(0.f, R.FacingYaw, 0.f).Vector() * 2500.f + FVector(0, 0, 60.f);
				if (!bSh || ZoogiShooter::TryShot(this)) RoyaleFire(Hi); // b237: the magazine
			}
		}
	}
	else if (Action == "RoyaleAwaken") { if (bRoyaleMode) RoyaleAwaken(Royale.HumanIndex, TEXT("human")); } // Battle Royale AWAKEN button / Space
	else if (Action == "PhoneAim" || Action == "PhonePower" || Action == "PhoneCancel") { /* sticks unwired; swallow */ }
	else if (Action == "EpisodeSkip") { if (UZoogiEpisodeDirector* D = UZoogiEpisodeDirector::Get(this)) D->SkipCurrent(); }
	else if (Action == "AimNudge") NudgeAim(Index);
	else if (Action == "AimPower") AimPowerStep = FMath::Clamp(Index, 0, 3);
	else if (Action == "AimArc") { bArcShot = !bArcShot; ZoogiUtil::PlaySfx(this, bArcShot ? TEXT("UiConfirm") : TEXT("UiCancel"), 0.7f); UE_LOG(LogZoogi, Log, TEXT("ARC shot %s (max %.0f cm)"), bArcShot ? TEXT("ON") : TEXT("off"), ArcRange()); }
	else if (Action == "AimPreset") AimPreset(Index); // Oct 28: classic bar AUTO / CONTROL / DRIVE / LAUNCH: strength + shoot at the tapped target
	else if (Action == "AimConfirm") CommitLock();
	else if (Action == "AimCancel") ClearLock();
	else if (Action == "AimNext") CycleLock(false);
	else if (Action == "AnimeSkip") { if (UZoogiAnimeSubsystem* Anime = GetWorld()->GetSubsystem<UZoogiAnimeSubsystem>()) Anime->Skip(); }
	else if (Action == "FormSkip") SkipStageForming();
	else if (Action == "Drop") ConfirmDrop();
	else if (Action == "DropSkip") SkipDropIntro();
	else if (Action == "DropPick" && Index >= 0) { /* reserved */ }
	else if (Action == "CamStyle" && bCinemaEnabled)
	{
		// Oct 27 evening: Cinematic -> Normal -> Tac (bird's-eye) -> Cinematic
		if (bCinematicCam) { bCinematicCam = false; bBirdEyeCam = false; }
		else if (!bBirdEyeCam) bBirdEyeCam = true;
		else { bBirdEyeCam = false; bCinematicCam = true; }
		UE_LOG(LogZoogi, Log, TEXT("CAM style -> %s"), bCinematicCam ? TEXT("CINEMATIC") : (bBirdEyeCam ? TEXT("TAC birdseye") : TEXT("NORMAL")));
	}
	else if (Action == "CamStyle") { if (bCinemaEnabled) bCinematicCam = !bCinematicCam; else { bCinematicCam = false; bBirdEyeCam = !bBirdEyeCam; UE_LOG(LogZoogi, Log, TEXT("CAM style -> %s"), bBirdEyeCam ? TEXT("TAC birdseye") : TEXT("NORMAL")); } }
	else if (Action == "Menu") ReturnToMenu();
	else if (Action == "RoyalePause") ZoogiFront::OpenRoyalePause(GetWorld()); // Nov 1 b52: Royale cog -> P5 pause / settings panel
	else if (Action == "Rematch") { if (bSoloTraining) bWantSoloTraining = true; StartMatch(); } // b133: a training restart stays in training
	else if (Action == "TrainBots")
	{	// b133 (Evan): TRAINING pause menu - CPU opponents (0..3) for classic practice / anime scene tests; restarts the training match
		ZoogiControls::Set(TEXT("TrainBots"), (float)FMath::Clamp(Index, 0, 3));
		bWantSoloTraining = true;
		UE_LOG(LogZoogi, Log, TEXT("TRAINING pause menu: %d CPU opponent(s)"), FMath::Clamp(Index, 0, 3));
		StartMatch();
	}
	else if (Action == "ChangeZoogi") { bPendingZoogiSelect = true; ReturnToMenu(); } // queue #20: post-match change Zoogi
	else if (Action == "Quit") UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
	// UI sounds (team brief: short, soft, rounded, never harsh when repeated): confirm / cancel / click.
	if (Action == "Start" || Action == "Rematch" || Action == "Drop" || Action == "ChangeZoogi" || Action == "Infuse" || Action == "Guard" || Action == "Save" || Action == "CardCommit" || Action == "AimConfirm" || Action == "FollowUp")
		ZoogiUtil::PlaySfx(this, TEXT("UiConfirm"), 0.4f);
	else if (Action == "AimCancel" || Action == "Menu" || Action == "Quit")
		ZoogiUtil::PlaySfx(this, TEXT("UiCancel"), 0.4f);
	else if (Action != "Power" && Action != "RoyaleAwaken" && Action != "RoyaleAttack" && Action != "RoyaleTransform" && Action != "RoyaleJump" && Action != "AimNudge" && Action != "AnimeSkip" && Action != "FormSkip" && Action != "PhoneAim" && Action != "PhonePower" && Action != "PhoneCancel")
		ZoogiUtil::PlaySfx(this, TEXT("UiClick"), 0.55f);
	MenuRevision++;
}

void AZoogiGameMode::ClearMatch()
{
	ZoogiFlourish::Clear(); // b408: the swarm goes with the match
	EndPowers();
	TargetLock.Reset();
	bSoftLock = false;
	for (AZoogiBall* B : Balls) if (B) B->Destroy();
	for (AZoogiOrb* O : Orbs) if (O) O->Destroy();
	Balls.Reset();
	Orbs.Reset();
	Popups.Reset();
	BigAge = 99.f;
	Flyers.Reset();
	Feed.Reset();
	bAimActive = false;
	AimPull = FVector::ZeroVector;
	Ledger.Reset();
	PullLeft = 0.f;
	bFreeAim = false;
	AimCutDeg = 0.f;
	bClimaxUsed = false;
	bClimaxHitPending = false;
	ClimaxLeft = 0.f;
	ClimaxFlashAt = -100.f;
	if (ComboArena) { ComboArena->Destroy(); ComboArena = nullptr; }
	Callouts.Reset();
	PendingKicks.Reset();
	bFollowUpOffered = false;
	if (UZoogiAnimeSubsystem* Anime = GetWorld()->GetSubsystem<UZoogiAnimeSubsystem>()) Anime->ResetMatch();
	AZoogiIceWall::DestroyAll(GetWorld(), TEXT("match reset")); // Oct 14: Crystal Collapse walls last the match only
	DropIntro.Reset();
	Royale.Reset(0, 1);
}

bool AZoogiGameMode::OrbSpot(FVector& L) const
{
	if (!Arena) return true;
	// Nudge orbs off solid court pieces (Night Circuit pads and posts).
	const FVector2D P(L.X, L.Y);
	const FVector2D Dir = P.IsNearlyZero() ? FVector2D(1.f, 0.f) : P.GetSafeNormal();
	for (float Off : { 0.f, 70.f, -70.f, 140.f, -140.f, 210.f, -210.f })
	{
		const FVector2D Q = P + Dir * Off;
		if (Arena->IsSpotClear(Q, ZoogiConst::OrbRadius) && !Arena->IsOffCourt(Q + Dir * 100.f)) { L.X = Q.X; L.Y = Q.Y; return true; }
	}
	return false;
}

void AZoogiGameMode::SpawnOrbs()
{
	if (ZoogiBrawl::On()) return; // b300 BRAWL: no orbs - points only for knocking Zoogis off
	if (const int32 Nd = ZoogiDrill::OrbCount())
	{	// b373 story drill: a few orbs, spread out on the ring
		const float Dd = Arena ? Arena->GetRollingDecel() : ZoogiConst::RollingDecel;
		const float Rr = (Arena && Arena->OrbRingRadiusOverride > 0.f) ? Arena->OrbRingRadiusOverride : ZoogiConst::OrbRingRadius;
		for (int32 i = 0; i < Nd; ++i)
		{
			const float A = (i + 0.5f) / Nd * 2.f * PI;
			FVector L(FMath::Cos(A) * Rr, FMath::Sin(A) * Rr, ZoogiConst::OrbRadius + 1.f);
			if (!OrbSpot(L)) continue;
			if (AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L))) { O->InitOrb(OrbPM, Dd); Orbs.Add(O); }
		}
		return;
	}
	const float Decel = Arena ? Arena->GetRollingDecel() : ZoogiConst::RollingDecel;
	// createOrbs: OrbCount on a ring (Oct 23 Evan: x2 -> 30) plus centre cluster; OrbCountOverride skips the centre.
	const int32 NRing = (Arena && Arena->OrbCountOverride > 0) ? Arena->OrbCountOverride : ZoogiConst::OrbCount; // r19: Meadow uses MeadowOrbs (now 12)
	for (int32 i = 0; i < NRing; ++i)
	{
		// Per-map ring (Meadow r9: wider ring clear of the full-size spiral); other maps keep the default ring.
		const float RingR = (Arena && Arena->OrbRingRadiusOverride > 0.f) ? Arena->OrbRingRadiusOverride : ZoogiConst::OrbRingRadius;
		const float A = (float)i / NRing * 2.f * PI + (Arena ? FMath::DegreesToRadians(Arena->OrbRingYawOffset) : 0.f);
		FVector L(FMath::Cos(A) * RingR, FMath::Sin(A) * RingR, ZoogiConst::OrbRadius + 1.f);
		if (!OrbSpot(L)) continue;
		AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L));
		if (O)
		{
			O->InitOrb(OrbPM, Decel);
			if (i % 5 == 0) O->MakeStar(); // gold star orbs: double points + a power charge (~every 5th)
			Orbs.Add(O);
		}
	}
	// Oct 23 Evan: centre cluster x2 (was 3 -> 6) when using default ring count.
	for (int32 i = 0; i < ((Arena && Arena->OrbCountOverride > 0) ? 0 : 6); ++i)
	{
		const float A = i * 2.f * PI / 6.f + PI / 6.f;
		FVector L(FMath::Cos(A) * 90.f, FMath::Sin(A) * 90.f, ZoogiConst::OrbRadius + 1.f);
		if (Arena && Arena->IsNeonRect()) L = FVector(-200.f + (i % 3) * 200.f, (i < 3 ? -80.f : 80.f), L.Z); // centre channels, two rows
		if (!OrbSpot(L)) continue;
		AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L));
		if (O)
		{
			O->InitOrb(OrbPM, Decel);
			Orbs.Add(O);
		}
	}
	// Arena-provided orb spots off the main disc (Frozen: one on each bleacher islet's apron, reached over the bridges).
	// Oct 23 Evan: field orbs x2 - spawn a pair per extra spot (small planar offset).
	if (Arena)
		for (const FVector& L0 : Arena->ExtraOrbSpots)
		{
			const FVector2D Rad(L0.X, L0.Y);
			const FVector2D N = Rad.GetSafeNormal();
			const FVector2D Tang(-N.Y * 70.f, N.X * 70.f); // 90 deg planar
			for (int32 k = 0; k < 2; ++k)
			{
				const FVector L = L0 + FVector(Tang.X * (k == 0 ? -0.5f : 0.5f), Tang.Y * (k == 0 ? -0.5f : 0.5f), 0.f);
				if (AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L)))
				{
					O->InitOrb(OrbPM, Decel);
					Orbs.Add(O);
				}
			}
		}
	// Oct 24 (Evan 7:45 AM, "all maps should have this number of orbs"): every map gets the Frozen count -
	// 30 ring + 6 centre + 6 islet pairs = 48. Maps with fewer (Court A / Meadow / Incoming 12, Teaser 6) top up with
	// extra concentric rings (inner, outer, mid) through OrbSpot, so pieces / pads / off-court spots are still skipped.
	if (Arena && Orbs.Num() < ZoogiConst::FrozenOrbTotal)
	{
		const float BaseR = Arena->OrbRingRadiusOverride > 0.f ? Arena->OrbRingRadiusOverride : ZoogiConst::OrbRingRadius;
		auto Crowded = [this](const FVector& L) { for (const AZoogiOrb* E : Orbs) if (E && FVector::Dist2D(E->GetActorLocation(), L) < ZoogiConst::OrbRadius * 3.f) return true; return false; };
		int32 Added = 0;
		for (float Mul : { 0.55f, 1.2f, 0.8f, 0.32f, 1.4f, 0.68f, 1.0f })
		{
			const int32 Need = ZoogiConst::FrozenOrbTotal - Orbs.Num();
			if (Need <= 0) break;
			const int32 N = FMath::Clamp(Need, 8, 18);
			const float R = BaseR * Mul;
			for (int32 i = 0; i < N && Orbs.Num() < ZoogiConst::FrozenOrbTotal; ++i)
			{
				const float A = ((float)i + 0.5f) / N * 2.f * PI + FMath::DegreesToRadians(Arena->OrbRingYawOffset + 7.f * Mul);
				FVector L(FMath::Cos(A) * R, FMath::Sin(A) * R, ZoogiConst::OrbRadius + 1.f);
				if (!OrbSpot(L) || Crowded(L)) continue;
				if (AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L)))
				{
					O->InitOrb(OrbPM, Decel);
					if (Added++ % 5 == 0) O->MakeStar();
					Orbs.Add(O);
				}
			}
		}
	}
	// Oct 29 (Evan, build 20): the arena's coloured power orbs (Frozen: the old pillar orbs, now on the court)
	TArray<AZoogiOrb*> PowerOrbs;
	if (Arena)
		for (int32 p = 0; p < Arena->PowerOrbSpots.Num(); ++p)
		{
			FVector L = Arena->PowerOrbSpots[p];
			if (!OrbSpot(L)) continue;
			if (AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L)))
			{
				O->InitOrb(OrbPM, Decel);
				O->bStar = true;
				Orbs.Add(O);
				PowerOrbs.Add(O);
				O->PowerColor = Arena->PowerOrbColors.IsValidIndex(p) ? Arena->PowerOrbColors[p] : FLinearColor::White;
			}
		}
	UE_LOG(LogZoogi, Log, TEXT("SpawnOrbs: %d orbs (target %d, %d power orbs)"), Orbs.Num(), ZoogiConst::FrozenOrbTotal, PowerOrbs.Num());
	for (AZoogiOrb* O : Orbs) ZoogiUtil::ApplyOrbStyle(O); // Oct 8: [ZoogiRoll.Characters] OrbStyle
	for (AZoogiOrb* O : PowerOrbs) O->MakePower(O->PowerColor);
	SpawnedOrbCount = Orbs.Num(); // b86
}

void AZoogiGameMode::SpireRefillOrbs(int32 MaxNew, bool bRoundStart)
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoSpireOrbs"));
	if (bOff || bRoyaleMode || bComboMode || !Arena || (bRoundStart && RoundNumber <= 1) || ZoogiBrawl::On()) return; // b300: no orbs in a BRAWL
	if (ZoogiDrill::On()) return; // b373: a skill drill keeps its few orbs
	if (bRoundStart) ZoogiGrenade::OnRound(this); // b130 (Evan): the orb generator spits a PRISM GRENADE after round one
	const int32 Want = FMath::Clamp(FMath::Max(SpawnedOrbCount, 6) - OrbsLeft(), 0, MaxNew);
	if (!bRoundStart && Want <= 0) return; // b193: the per-turn top-up only fires when orbs are missing
	if (Want <= 0 || !bRoundStart) ZoogiSpireOrbs::Pulse(); // b87: the purple SP orbs below still come; b193: the generator pulses on every top-up
	const float Decel = Arena->GetRollingDecel();
	const float RingR = Arena->OrbRingRadiusOverride > 0.f ? Arena->OrbRingRadiusOverride : ZoogiConst::OrbRingRadius;
	int32 Made = 0;
	for (int32 Try = 0; Try < 120 && Made < Want; ++Try)
	{
		const float A = FMath::FRandRange(0.f, 2.f * PI), D = FMath::Sqrt(FMath::FRandRange(260.f * 260.f, RingR * RingR));
		FVector L(FMath::Cos(A) * D, FMath::Sin(A) * D, ZoogiConst::OrbRadius + 1.f);
		if (!OrbSpot(L)) continue;
		bool bBad = false;
		for (const AZoogiOrb* E : Orbs) if (E && !E->bOut && FVector::Dist2D(E->GetActorLocation(), L) < ZoogiConst::OrbRadius * 3.f) bBad = true;
		for (const AZoogiBall* B : Balls) if (B && !B->bOut && FVector::Dist2D(B->BallLocation(), L) < 180.f) bBad = true;
		if (bBad) continue;
		AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L));
		if (!O) continue;
		O->InitOrb(OrbPM, Decel);
		if (Made % 3 == 2) O->MakeStar();
		ZoogiUtil::ApplyOrbStyle(O);
		Orbs.Add(O);
		ZoogiSpireOrbs::Emit(O, 0.3f + 0.2f * Made);
		++Made;
	}
	if (!bRoundStart)
	{	// b193 (Evan: "the orb generator should replenish the orbs more often"): the per-turn top-up - no grenade / SP orbs / feed
		if (Made) UE_LOG(LogZoogi, Log, TEXT("SPIRE ORBS turn top-up (round %d): %d new"), RoundNumber, Made);
		return;
	}
	// b87 (Evan: "new purple orbs appear to increase SP by 2, randomly provided by the spire - orb generators"): 0-2 purple SP orbs
	static const bool bNoSP = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoSPOrbs"));
	const float Roll = FMath::FRand();
	const int32 WantSP = bNoSP ? 0 : (FParse::Param(FCommandLine::Get(), TEXT("ZoogiSPOrbTest")) ? 2 : (Roll < 0.35f ? 0 : (Roll < 0.8f ? 1 : 2)));
	int32 MadeSP = 0;
	for (int32 Try = 0; Try < 120 && MadeSP < WantSP; ++Try)
	{
		const float A = FMath::FRandRange(0.f, 2.f * PI), D = FMath::Sqrt(FMath::FRandRange(260.f * 260.f, RingR * RingR));
		FVector L(FMath::Cos(A) * D, FMath::Sin(A) * D, ZoogiConst::OrbRadius + 1.f);
		if (!OrbSpot(L)) continue;
		bool bBad = false;
		for (const AZoogiOrb* E : Orbs) if (E && !E->bOut && FVector::Dist2D(E->GetActorLocation(), L) < ZoogiConst::OrbRadius * 3.f) bBad = true;
		for (const AZoogiBall* B : Balls) if (B && !B->bOut && FVector::Dist2D(B->BallLocation(), L) < 180.f) bBad = true;
		if (bBad) continue;
		AZoogiOrb* O = GetWorld()->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L));
		if (!O) continue;
		O->InitOrb(OrbPM, Decel);
		ZoogiUtil::ApplyOrbStyle(O);
		O->MakePower(FLinearColor(0.7f, 0.3f, 1.f));
		Orbs.Add(O);
		ZoogiSpireOrbs::MarkSP(O);
		ZoogiSpireOrbs::Emit(O, 0.3f + 0.2f * (Made + MadeSP));
		++MadeSP;
	}
	if (MadeSP) { PublicFeed(FString::Printf(TEXT("THE ORB GENERATOR DROPS %d PURPLE ORB%s  -  TOUCH ONE FOR +2 SP"), MadeSP, MadeSP > 1 ? TEXT("S") : TEXT("")), FLinearColor(0.75f, 0.4f, 1.f)); TakeShotDelayed(TEXT("sp_orbs"), 2.4f); }
	UE_LOG(LogZoogi, Log, TEXT("SPIRE SP orbs round %d: %d purple"), RoundNumber, MadeSP);
	if (Made) PublicFeed(FString::Printf(TEXT("ROUND %d  -  THE SPIRE SENDS %d NEW ORBS"), RoundNumber, Made), FLinearColor(0.5f, 0.9f, 1.f));
	UE_LOG(LogZoogi, Log, TEXT("SPIRE ORBS round %d: %d new (wanted %d, live before %d)"), RoundNumber, Made, Want, OrbsLeft() - Made);
}

void AZoogiGameMode::LabFreshOrbs()
{
	for (AZoogiOrb* O : Orbs) if (O) O->Destroy();
	Orbs.Reset();
	SpawnOrbs();
}

void AZoogiGameMode::ClassicStartTraining()
{
	if (bRoyaleMode) RoyaleSetMode(false);
	if (bComboMode) ComboSetMode(false);
	bRoyaleTraining = false;
	bWantSoloTraining = true;
	UE_LOG(LogZoogi, Log, TEXT("TRAINING: solo classic on %s (no bots)"), *ZoogiUtil::ArenaName(MenuArena));
	StartMatch();
}

static bool GZoogiLoadHold = false; // b207: the match waits on the loading screen
void AZoogiGameMode::StartMatch()
{
	for (int32 i = 0; i < 4; ++i) // b288 (Evan: "earn power during a match"): everyone starts with 1 crystal and earns +1 every turn (b269 full crystals = -ZoogiFullCrystals)
		AwakenCharge[i] = (FParse::Param(FCommandLine::Get(), TEXT("ZoogiFullCrystals")) && MenuPlayers.IsValidIndex(i) && !MenuPlayers[i].bCPU) ? AwakenChargeMax : 1;
	if (Arena && (bRoyaleMode || bComboMode)) Arena->SetFrozenRoam(false); // Oct 27: the Frozen roam setup is classic only
	if (bRoyaleMode && !bRoyaleTraining && ZoogiRoyaleMix::Enabled() && !ZoogiRoyaleMix::Active()) { ZoogiRoyaleMix::Begin(this); return; } // b149 (Evan): BATTLE ROYALE = classic / action rounds
	if (bRoyaleMode) { RoyaleStartMatch(); return; } // Battle Royale (ZoogiRoyale.cpp)
	if (bComboMode) { ComboStartMatch(); return; }
	bSoloTraining = bWantSoloTraining; bWantSoloTraining = false; // b63: one-shot from the TRAINING map card
	if (bSoloTraining)
	{	// b96c (Evan): Settings > TRAINING BOTS - you + 0..3 CPU Zoogis to practice duels and everything (still never ends)
		const int32 Bots = ZoogiSkillLab::Pending() ? 0 : FMath::Clamp(ZoogiControls::TrainBots(), 0, FMath::Max(0, MenuPlayers.Num() - 1)); // b108: the lab has no bots
		MenuNumPlayers = 1 + Bots; MenuRounds = 30;
		for (int32 i = 0; i < MenuPlayers.Num(); ++i) MenuPlayers[i].bCPU = i > 0;
		UE_LOG(LogZoogi, Log, TEXT("TRAINING: you + %d bot(s)"), Bots);
		static bool bTrainBotsTest = false;
		if (!bTrainBotsTest && FParse::Param(FCommandLine::Get(), TEXT("ZoogiTrainBotsTest")))
		{	// b142 (Evan 11:39 "Opponent button doesn't work in training"): press it from code 6 s in, then count the Zoogis
			bTrainBotsTest = true;
			TWeakObjectPtr<AZoogiGameMode> WTb = this; const double Tb0 = FPlatformTime::Seconds(); int32 TbStep = 0;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WTb, Tb0, TbStep](float) mutable -> bool
			{
				AZoogiGameMode* Gt = WTb.Get(); if (!Gt) return false;
				const double Tt = FPlatformTime::Seconds() - Tb0;
				if (TbStep == 0 && Tt > 6.0) { TbStep = 1; UE_LOG(LogZoogi, Log, TEXT("TRAINBOTS TEST: CPU OPPONENTS -> 2 (balls now %d, players %d)"), Gt->Balls.Num(), Gt->MenuNumPlayers); Gt->MenuAction(TEXT("TrainBots"), 2); }
				if (TbStep == 1 && Tt > 14.0) { int32 Cpu = 0; for (AZoogiBall* Bq : Gt->Balls) if (Bq && Bq->bCPU) ++Cpu; UE_LOG(LogZoogi, Log, TEXT("TRAINBOTS TEST: after the restart %d Zoogis, %d CPU, training %d"), Gt->Balls.Num(), Cpu, Gt->bSoloTraining ? 1 : 0); Gt->TakeShotDelayed(TEXT("trainbots_after"), 0.f); return false; }
				return true;
			}));
		}
	}
	{	// b93 (Evan): Settings > WATCH CPU PLAY - every Zoogi is a CPU; switched off, P1 is the player's again
		static bool bWatchApplied = false;
		if (ZoogiControls::WatchCPU() && !bSoloTraining) { for (FZoogiPlayerSetup& Pw : MenuPlayers) Pw.bCPU = true; bWatchApplied = true; UE_LOG(LogZoogi, Log, TEXT("WATCH CPU PLAY: every Zoogi is a CPU this match")); }
		else if (bWatchApplied) { if (MenuPlayers.Num() > 0) MenuPlayers[0].bCPU = false; bWatchApplied = false; }
	}
	{	// b142o: -ZoogiShowtimeTest - SHOWTIME on the human's 2nd aim (the arm watcher fires it mid-roll)
		static bool bStTest = false;
		if (!bStTest && FParse::Param(FCommandLine::Get(), TEXT("ZoogiShowtimeTest")))
		{
			bStTest = true;
			TWeakObjectPtr<AZoogiGameMode> WSt = this; int32 Seen = 0, LastTurn = -1;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WSt, Seen, LastTurn](float) mutable -> bool
			{
				AZoogiGameMode* Gs = WSt.Get(); if (!Gs) return false;
				AZoogiBall* Bs = Gs->GetActiveBall();
				if (!Bs || Bs->bCPU || Gs->Phase != EZoogiPhase::Aiming || Gs->TurnCounter == LastTurn || Gs->PhaseTime < 1.0f) return true;
				LastTurn = Gs->TurnCounter;
				if (++Seen < 1) return true; // b143a: the first human aim
				if (UZoogiFunSys* Ft = UZoogiFunSys::Get(Gs)) Ft->FillMeterForTest(Gs, Bs->PlayerIndex);
				UE_LOG(LogZoogi, Log, TEXT("SHOWTIME TEST: P%d presses SHOWTIME (turn %d)"), Bs->PlayerIndex + 1, Gs->TurnCounter);
				Gs->MenuAction(TEXT("AwakenUse"), 0); ZoogiShowtime::Begin(Gs, Bs);
				Gs->TakeShotDelayed(TEXT("showtime_armed"), 1.5f);
				return false;
			}));
		}
	}
	ZoogiUtil::SetComboColors(false);
	ClearMatch();
	ZoogiScoringUI::ResetMatch();
	// Oct 31 b41 (Evan): "remove any and all classic gameplay happening on the new big Ancient map, that is solely for battle royale".
	// The Royale card leaves MenuArena = Ancient, so a classic / episode / aerial match started afterwards would land there - send it to the Meadow.
	// Dev-only escapes: -ZoogiAncientClassic, and the traversal / showcase harnesses (-ZoogiAncientTest, -ZoogiArenaShots).
	if (MenuArena == EZoogiArena::Ancient)
	{
		const TCHAR* Cl = FCommandLine::Get();
		if (!ZoogiRoyaleMix::Active() && !ZoogiTrickShot::Active() && !FParse::Param(Cl, TEXT("ZoogiAncientClassic")) && !FParse::Param(Cl, TEXT("ZoogiAncientTest")) && !FParse::Param(Cl, TEXT("ZoogiArenaShots"))) // b156: Battle Royale's opening round is on Ancient
		{
			UE_LOG(LogZoogi, Log, TEXT("ANCIENT is Battle Royale only - classic match moved to the Meadow"));
			MenuArena = EZoogiArena::Meadow;
		}
	}
	if (Arena->GetTheme() != MenuArena) Arena->Build(MenuArena);
	Arena->ResetRocks(); // destructible rocks come back every match
	ZoogiStageShift::OnMatchStart(this); // Oct 31 b46: undo last match's stage shift
	SpawnOrbs();
	{
		// Oct 27 evening (Evan): classic plays in the Cinematic camera by default (-ZoogiTactical / -ZoogiNoCinematic: Normal)
		const TCHAR* C = FCommandLine::Get();
		bCinematicCam = bCinemaEnabled && !FParse::Param(C, TEXT("ZoogiTactical")) && !FParse::Param(C, TEXT("ZoogiNoCinematic"));
		bBirdEyeCam = false;
	}
	Arena->SetFrozenRoam(ZoogiFrozenRoam::ConfigOn() && MenuArena == EZoogiArena::Frozen); // Oct 27: no ship, ground spawns, bridge launches
	const TArray<FZoogiDef>& Roster = ZoogiUtil::Roster();
	for (int32 i = 0; i < MenuNumPlayers; ++i)
	{
		const FZoogiPlayerSetup& S = MenuPlayers[i];
		const FVector L = Arena->GetSpawnPoint(i);
		const float Yaw = Arena->GetSpawnYaw(i);
		FActorSpawnParameters SpawnP; // Oct 31: never drop a player because a prop overlaps the spawn (see ZoogiCombo.cpp)
		SpawnP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AZoogiBall* B = GetWorld()->SpawnActor<AZoogiBall>(AZoogiBall::StaticClass(), FTransform(FRotator(0, Yaw, 0), L), SpawnP);
		if (!B) { UE_LOG(LogZoogi, Error, TEXT("MATCH: could not spawn P%d"), i + 1); continue; }
		B->InitZoogi(Roster[S.ZoogiIndex % Roster.Num()], i, S.bCPU, BallPM, Arena->GetRollingDecel());
		B->SpawnLocation = B->GetActorLocation();
		B->SpawnYaw = Yaw;
		B->AimYaw = Yaw;
		ApplyWolfPackOnly(B); // Oct 28: Wolf Pack is everyone's only power in classic
		if (bPowerTest) B->Charges = 3;
		Balls.Add(B);
	}
	FrozenStartMatch(); // Oct 27: Frozen Ring roam bookkeeping + the robot-ball model for everyone
	RoundNumber = 1;
	WinnerIndex = -1;
	ShotsFired = 0;
	TurnCounter = 0;
	UE_LOG(LogZoogi, Log, TEXT("Match started: %d players on %s"), Balls.Num(), *ZoogiUtil::ArenaName(MenuArena));
	NotifyMatchEvent(EZoogiMatchEvent::MatchStart, 0); // arena music (falls back to MatchMusic) + announcer
	if (ZoogiLoadScreen::Begin(this)) { GZoogiLoadHold = true; Phase = EZoogiPhase::Forming; PhaseTime = 0.f; return; } // b207: the loading screen first - TAP TO START
	if (!BeginStageForming(false)) { if (!FrozenRoamOn()) AZoogiSpawnElevator::PlayAll(this); BeginDropIntro(); } // t782u: elevators at spawn spots first; DropIntro off -> opening/turn
}

bool AZoogiGameMode::BeginStageForming(bool bCombo)
{
	if (Arena && Arena->Forming && !bNoForming) Arena->AddLateForming(); // build 28: every newer map addition joins the opening animation
	if (!Arena || !Arena->Forming || bNoForming)
	{
		if (Arena) Arena->ResetPieces();
		return false;
	}
	if (Arena->Forming->Num() == 0) { Arena->ResetPieces(); return false; }
	bFormingCombo = bCombo;
	FormPass = 0;
	FormCamMode = 0;
	Arena->BeginForming(FormTimeScale);
	bElevatorsPlayed = false;
	Phase = EZoogiPhase::Forming;
	PhaseTime = 0.f;
	FormShotIdx = 0;
	ZoogiUtil::PlaySfx(this, TEXT("RockCrack"), 0.5f, 0.6f);
	UE_LOG(LogZoogi, Log, TEXT("STAGE FORMING: %d pieces, %.1f s (x%.1f slow)%s"), Arena->Forming->Num(), Arena->Forming->GetLength() * FormTimeScale, FormTimeScale, bCombo ? TEXT(" [2v2 COMBO]") : TEXT(""));
	return true;
}

void AZoogiGameMode::SkipStageForming()
{
	if (ZoogiLoadScreen::Holding()) return; // b207: the loading screen takes its own tap
	if (Phase == EZoogiPhase::Forming && PhaseTime >= 0.25f && ZoogiDragon::SkipIntro()) return; // b178h: a tap skips Dracoria's intro
	if (Phase != EZoogiPhase::Forming || !Arena || !Arena->Forming) return;
	if (PhaseTime < 0.25f) return;
	Arena->Forming->Skip();
	UE_LOG(LogZoogi, Log, TEXT("STAGE FORMING skipped at %.2f s"), PhaseTime);
}

void AZoogiGameMode::ReturnToMenu()
{
	ZoogiRoyaleMix::OnMenu(this); // b149
	ZoogiRaid::OnMenu(this); // b151
	ZoogiTrickShot::OnMenu(this); // b156
	ClearMatch();
	SpawnOrbs();
	Phase = EZoogiPhase::Menu;
	PhaseTime = 0.f;
	NotifyMatchEvent(EZoogiMatchEvent::ReturnToMenu);
	PlayMusic(TEXT("MenuMusic"));
	if (AZoogiPlayerController* PC = Cast<AZoogiPlayerController>(GetWorld()->GetFirstPlayerController())) PC->OnMenu();
}

// ------------------------------------------------------------------ turns

void AZoogiGameMode::BeginTurn(int32 PlayerIdx)
{
	PlayerIdx = ZoogiTrickShot::FixTurn(this, PlayerIdx); // b156: DAILY TRICK SHOT - the human always shoots, the layout is placed
	ActivePlayer = PlayerIdx;
	Phase = EZoogiPhase::Aiming;
	PhaseTime = 0.f;
	SettleTimer = 0.f;
	bAimActive = false;
	AimPull = FVector::ZeroVector;
	bCPUPlanned = false;
	RoamState = EZoogiRoamState::None; bRoamCpuPlanned = false; RoamMoveInput = FVector2D::ZeroVector;
	EndPowers();
	++TurnCounter;
	Ledger.Reset();
	TurnGuardBlocks = 0;
	ResolveNotes.Reset();
	bFreeAim = false;
	AimCutDeg = 0.f;
	AimPowerStep = 0;
	HumanDragFrac = -1.f;
	HumanFlickSide = 0.f;
	bInfusedContact = false;
	bLastHitCrit = false;
	ContactImpactSpeed = 0.f;
	PullLeft = 0.f;
	Preview = FZoogiAimPreview();
	ZoogiScoringUI::OnAimBegin(this);

	for (AZoogiBall* B : Balls) { B->LastHitPlayer = -1; B->SetActiveTurn(false); }
	for (AZoogiOrb* O : Orbs) if (O) O->LastHitBy = -1;

	AZoogiBall* Ball = GetActiveBall();
	if (!Ball) return;
	// Only the active launcher on the pad: park anyone else still on the deck / waiting to open (no stacking, clear pad camera view).
	if (bLaunchFlow)
	{
		for (int32 i = 0; i < Balls.Num(); ++i)
		{
			if (i == PlayerIdx || !Balls.IsValidIndex(i) || !Balls[i] || Balls[i]->bOut) continue;
			const bool bWaitingOpen = LaunchFlow.bOpening && LaunchFlow.Launched.IsValidIndex(i) && !LaunchFlow.Launched[i];
			if (bWaitingOpen || Balls[i]->bParked || (OnPad.IsValidIndex(i) && OnPad[i])) ParkUnderPad(Balls[i]);
		}
	}
	{	// b172d: never start a turn under the court / inside the scenery - put the Zoogi back on a free spot first
		const FVector Lb = Ball->BallLocation(); const float Fz = Arena ? Arena->GetActorLocation().Z : 0.f;
		if (!Ball->bOut && !Ball->bParked && Lb.Z < Fz - 120.f && !(Arena && Arena->GetTheme() == EZoogiArena::Ancient)) // Ancient: real stairs below the plaza
		{
			UE_LOG(LogZoogi, Warning, TEXT("RESCUE P%d started its turn under the court at (%.0f, %.0f, %.0f) - back on the court"), Ball->PlayerIndex + 1, Lb.X, Lb.Y, Lb.Z);
			RespawnBall(Ball);
		}
	}
	if (Ball->bOut) { if (bLaunchFlow) { LaunchFlow.CompleteCarry(Ball->PlayerIndex); PlaceOnPad(Ball, true); } else RespawnBall(Ball); } // never wait on the crane at turn start
	else if (bLaunchFlow && (Ball->bParked || (LaunchFlow.bOpening && LaunchFlow.Launched.IsValidIndex(PlayerIdx) && !LaunchFlow.Launched[PlayerIdx]))) PlaceOnPad(Ball, false); // step onto the pad from under-park / opening
	Ball->SetActiveTurn(true);
	if (IsOnLaunchPad(Ball)) SetPadPhase(PlayerIdx, true);

	// Default heading: toward the arena centre (camera spec A5).
	const FVector L = Ball->BallLocation();
	if (FVector2D(L.X, L.Y).Size() > 200.f)
	{
		Ball->AimYaw = FRotator(FVector(-L.X, -L.Y, 0.f).Rotation()).Yaw;
	}
	// Oct 30 (Evan): Frozen outer ring - JUMP IN armed for humans (CPUs jump on their own); still out at a third turn -> auto launch
	bAutoJumpPending = false;
	bForceJumpIn = false;
	if (OuterTurns.Num() != Balls.Num()) OuterTurns.Init(0, Balls.Num());
	{
		// -ZoogiOuterTest (captures): P1 and P2 start their first turn on the outer ring, P3 is set there with two turns behind it
		static const bool bOuterTest = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOuterTest"));
		static TSet<int32> OuterTestDone;
		if (bOuterTest && PlayerIdx <= 2 && !OuterTestDone.Contains(PlayerIdx) && Arena && Arena->GetTheme() == EZoogiArena::Frozen)
		{
			OuterTestDone.Add(PlayerIdx);
			const float TY = 125.f + 70.f * PlayerIdx;
			Ball->PlaceAt(FVector(FMath::Cos(FMath::DegreesToRadians(TY)) * 1900.f, FMath::Sin(FMath::DegreesToRadians(TY)) * 1900.f, ZoogiFrozenRoam::FloorZ + ZoogiConst::ZoogiRadius + 20.f), TY + 180.f);
			if (PlayerIdx == 2) OuterTurns[PlayerIdx] = 2;
			if (PlayerIdx == 1 && Balls.IsValidIndex(3) && Balls[3] && Balls[3]->Sphere)
			{	// P4 rolls along the outer ring into the yaw-90 halo pad
				AZoogiBall* Roller = Balls[3];
				const float HY = FMath::DegreesToRadians(78.f);
				Roller->PlaceAt(FVector(FMath::Cos(HY) * 1990.f, FMath::Sin(HY) * 1990.f, ZoogiFrozenRoam::FloorZ + ZoogiConst::ZoogiRadius + 5.f), 90.f);
				Roller->Sphere->SetPhysicsLinearVelocity(FVector(-FMath::Sin(HY), FMath::Cos(HY), 0.f) * 480.f);
			}
			TakeShotDelayed(FString::Printf(TEXT("outer_p%d_start"), PlayerIdx + 1), 0.9f);
			UE_LOG(LogZoogi, Log, TEXT("Outer test: P%d set on the outer ring (yaw %.0f)"), PlayerIdx + 1, TY);
		}
	}
	if (InOuterRing(Ball))
	{
		const int32 OutN = ++OuterTurns[PlayerIdx];
		if (OutN >= 3) bAutoJumpPending = true;
		else if (!Ball->bCPU) bArcShot = true;
		Ball->AimYaw = FRotator(FVector(-Ball->BallLocation().X, -Ball->BallLocation().Y, 0.f).Rotation()).Yaw;
		UE_LOG(LogZoogi, Log, TEXT("OUTER RING P%d: turn %d out there (r%.0f) -> %s"), PlayerIdx + 1, OutN, FVector2D(Ball->BallLocation()).Size(), OutN >= 3 ? TEXT("auto launch") : (Ball->bCPU ? TEXT("CPU jumps in") : TEXT("JUMP IN armed")));
	}
	else if (OuterTurns.IsValidIndex(PlayerIdx)) OuterTurns[PlayerIdx] = 0;
	bReplayDoneThisEnd = false;
	bCPUPlanDeferred = false;
	if (Ball->bCPU)
	{
		// Oct 29 (build 23 #1): after an early turn end bodies can still be drifting - the CPU plans once they settle (1.2 s at most)
		if (AllAtRest() || FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoEarlySettle"))) PlanCPUShot(); else bCPUPlanDeferred = true;
	}
	ClearLock();
	SetStage(EZoogiStage::Draw);
	if (UZoogiFunSys* Fun = UZoogiFunSys::Get(this)) Fun->OnTurnBegin(this, PlayerIdx);

	Banner = FString::Printf(TEXT("P%d  %s%s"), PlayerIdx + 1, *Ball->Def.Name, Ball->bCPU ? TEXT("  (CPU)") : TEXT(""));
	if (bComboMode)
	{
		ComboResetShot();
		Banner = FString::Printf(TEXT("%s  P%d  %s%s"), *TeamName(ComboTeam), PlayerIdx + 1, *Ball->Def.Name, Ball->bCPU ? TEXT("  (CPU)") : TEXT(""));
	}
	ZoogiUtil::PlaySfx(this, TEXT("Turn"), 0.45f);
	BannerTime = 0.f;
	if (AZoogiPlayerController* PC = Cast<AZoogiPlayerController>(GetWorld()->GetFirstPlayerController())) PC->OnTurnStarted(Ball);
}

// Oct 15 CPU shot check (log only): what the planned target really did vs what the plan assumed
namespace ZoogiCPUCheck
{
	static TWeakObjectPtr<AActor> Target;
	static FVector2D Start = FVector2D::ZeroVector, Line = FVector2D::ZeroVector;
	static float Need = -1.f, Exit = -1.f; static int32 Kind = -1; static bool bArmed = false;
	static const TCHAR* What = TEXT("-");
	// Oct 15 departure capture: the target's first ~0.1 s of motion after the hit (direction / peak speed), the plan's
	// aim direction and cut, the shooter's speed just before contact
	static FVector2D AimDir = FVector2D::ZeroVector, DepDir = FVector2D::ZeroVector;
	static float CutDeg = 0.f, DepSpeed = 0.f, DepT0 = -1.f, HitSpeed = 0.f, PrevShooterSpeed = 0.f;
}

void AZoogiGameMode::EndTurn()
{
	if (ZoogiTrickShot::OnEndTurn(this)) return; // b156: DAILY TRICK SHOT scores the try (next try / the end)
	if (PadPhasePlayer >= 0) SetPadPhase(PadPhasePlayer, false);
	if (bComboMode) { ComboEndTurn(); return; }
	// Oct 29 (build 23 #10): at a round end the best moment of the round replays first - EndTurn waits while it plays
	if (UZoogiFunSys* Fun = UZoogiFunSys::Get(this))
	{
		if (Fun->IsReplaying()) return;
		if (!bReplayDoneThisEnd && !(bLaunchFlow && LaunchFlow.bOpening))
		{
			bReplayDoneThisEnd = true;
			const bool bRoundEnd = (ActivePlayer + 1) % FMath::Max(1, Balls.Num()) == RoundStartPlayer || (OrbsLeft() == 0 && !ZoogiBrawl::On());
			if ((bRoundEnd || Fun->WantsFinisher()) && Fun->StartReplay(this, bRoundEnd)) return; // build 25: + ULTIMATE FINISH replay
		}
	}
	if (AZoogiBall* Shooter = GetActiveBall())
	{
		int32 Moved = 0;
		for (AZoogiOrb* O : Orbs) if (O && !O->bOut && O->GetVelocity().Size() >= 0.f) ++Moved;
		UE_LOG(LogZoogi, Log, TEXT("Turn end: P%d travelled %.0f cm (shot %.0f cm/s), %s, orbs left %d, %.1fs"), ActivePlayer + 1,
			FVector::Dist2D(Shooter->bOut ? Shooter->OutLocation : Shooter->BallLocation(), ShotStart), ShotSpeed, Shooter->bOut ? TEXT("OUT") : TEXT("on court"), OrbsLeft(), PhaseTime); // Oct 15: OUT = distance to where it was ruled out (was a -1 placeholder)
	}
	if (ZoogiCPUCheck::bArmed)
	{
		ZoogiCPUCheck::bArmed = false;
		AActor* T = ZoogiCPUCheck::Target.Get();
		AZoogiOrb* TO = Cast<AZoogiOrb>(T);
		if (TO)
		{
			const FVector2D Now2 = FVector2D(TO->GetActorLocation());
			const FVector2D Mv = Now2 - ZoogiCPUCheck::Start;
			const float D = Mv.Size();
			const float Dec = Arena ? Arena->GetRollingDecel() : ZoogiConst::RollingDecel;
			const float Ang = (D > 20.f && !ZoogiCPUCheck::Line.IsNearlyZero()) ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(Mv / D, ZoogiCPUCheck::Line.GetSafeNormal()), -1.f, 1.f))) : -1.f;
			UE_LOG(LogZoogi, Log, TEXT("CPU check P%d (%s, exit kind %d at %.0f cm): target %s moved %.0f cm (net, >= %.0f cm/s off the hit), %.0f deg off the planned line; plan assumed %.0f cm/s -> %s"),
				ActivePlayer + 1, ZoogiCPUCheck::What, ZoogiCPUCheck::Kind, ZoogiCPUCheck::Exit, *TargetName(T), D, FMath::Sqrt(2.f * Dec * D), Ang, ZoogiCPUCheck::Need, TO->bOut ? TEXT("SCORED") : (D < 20.f ? TEXT("not hit") : TEXT("on court")));
			if (ZoogiCPUCheck::DepT0 >= 0.f && !ZoogiCPUCheck::Line.IsNearlyZero())
			{
				// signed departure error: + = turned toward the shooter's aim direction (collision-induced throw), - = away
				const FVector2D L = ZoogiCPUCheck::Line.GetSafeNormal(), V = ZoogiCPUCheck::DepDir;
				float Err = FMath::RadiansToDegrees(FMath::Atan2(L.X * V.Y - L.Y * V.X, FVector2D::DotProduct(L, V)));
				const float SideAim = L.X * ZoogiCPUCheck::AimDir.Y - L.Y * ZoogiCPUCheck::AimDir.X;
				if (SideAim < 0.f) Err = -Err;
				UE_LOG(LogZoogi, Log, TEXT("CPU depart P%d: cut %.1f deg, shooter hit %.0f cm/s, target left at %.0f cm/s (plan %.0f), %+.1f deg vs planned line (+ = toward aim); ratio %.2f"),
					ActivePlayer + 1, ZoogiCPUCheck::CutDeg, ZoogiCPUCheck::HitSpeed, ZoogiCPUCheck::DepSpeed, ZoogiCPUCheck::Need, Err, ZoogiCPUCheck::HitSpeed > 1.f ? ZoogiCPUCheck::DepSpeed / ZoogiCPUCheck::HitSpeed : 0.f);
			}
		}
	}
	EndPowers();
	for (AZoogiBall* B : Balls) if (B->bOut) RespawnBall(B);
	if ((OrbsLeft() == 0 && !ZoogiBrawl::On()))
	{
		if (bSoloTraining)
		{
			// b63: training never ends - a fresh set of orbs
			for (AZoogiOrb* O : Orbs) if (O) O->Destroy();
			Orbs.Reset();
			SpawnOrbs();
			PublicFeed(TEXT("TRAINING: NEW ORBS!"), FLinearColor(0.6f, 1.f, 0.7f));
		}
		else
		{
			FinishGame();
			return;
		}
	}
	if (bLaunchFlow && LaunchFlow.bOpening) { BeginTurn(OpeningNextTurn()); return; } // opening launches: random first, then order; no rounds / stuns yet
	int32 Next = ActivePlayer;
	for (int32 Guard = 0; Guard <= Balls.Num(); ++Guard)
	{
		Next = (Next + 1) % FMath::Max(1, Balls.Num());
		if (Next == RoundStartPlayer) // launch flow: rounds start with the first launcher (0 without the flow)
		{
			++RoundNumber;
			if (RoundNumber > MenuRounds && !bSoloTraining) // b63: training never ends
			{
				FinishGame();
				return;
			}
			ZoogiAwardBanner::OnRoundEnd(this); // b238: the hanging award banner for the round that just ended
			ZoogiStageShift::OnRoundStart(this); // Oct 31 b46: halfway -> the arena takes its second form
			SpireRefillOrbs(); // b86 (Evan): the spire generates new orbs every round
			if (FParse::Param(FCommandLine::Get(), TEXT("ZoogiDumpTall"))) // b200 diag: the tall thin "poles" Evan saw on Frozen
			{
				int32 Nn = 0;
				for (TActorIterator<AActor> It(GetWorld()); It; ++It)
				{
					TInlineComponentArray<UPrimitiveComponent*> Pc(*It);
					for (UPrimitiveComponent* Cp : Pc)
					{
						if (!Cp || !Cp->IsVisible() || Cp->bHiddenInGame) continue;
						const FBoxSphereBounds Bd = Cp->Bounds;
						const float Xy = FMath::Min(Bd.BoxExtent.X, Bd.BoxExtent.Y);
						if (Bd.Origin.Z + Bd.BoxExtent.Z > 1200.f && Bd.BoxExtent.Z > 700.f && Bd.BoxExtent.Z > Xy * 2.5f && ++Nn < 200)
						{
							const UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(Cp);
							if (const UNiagaraComponent* Nc = Cast<UNiagaraComponent>(Cp)) UE_LOG(LogZoogi, Log, TEXT("DUMPTALL niagara %s"), Nc->GetAsset() ? *Nc->GetAsset()->GetName() : TEXT("-"));
							UE_LOG(LogZoogi, Log, TEXT("DUMPTALL R%d %s / %s (%s) mesh %s at %s ext %s"), RoundNumber, *It->GetName(), *Cp->GetName(), *Cp->GetClass()->GetName(),
								Sm && Sm->GetStaticMesh() ? *Sm->GetStaticMesh()->GetName() : TEXT("-"), *Bd.Origin.ToCompactString(), *Bd.BoxExtent.ToCompactString());
						}
					}
				}
				UE_LOG(LogZoogi, Log, TEXT("DUMPTALL R%d: %d tall thin components"), RoundNumber, Nn);
			}
		}
		else if (!FParse::Param(FCommandLine::Get(), TEXT("ZoogiSpireRoundOnly"))) SpireRefillOrbs(2, false); // b193: up to 2 fresh orbs at every turn change (the round start does the full refill)
		AZoogiBall* NB = Balls[Next];
		if (NB && ZoogiDrill::IsPost(NB) && Guard < Balls.Num() - 1) continue; // b373: training posts never take a turn
		if (NB && NB->StunTurns > 0 && Guard < Balls.Num() - 1)
		{
			NB->StunTurns--;
			UE_LOG(LogZoogi, Log, TEXT("P%d is stunned and skips this turn"), Next + 1);
			if (Balls.IsValidIndex(Next)) AddFeed(FString::Printf(TEXT("P%d %s  is stunned and skips a turn"), Next + 1, *Balls[Next]->Def.Name), FLinearColor(0.8f, 0.65f, 1.f));
			AddPopup(FString::Printf(TEXT("P%d STUNNED - SKIPS TURN"), Next + 1), NB->BallLocation() + FVector(0, 0, 120.f), FLinearColor(0.7f, 0.4f, 1.f));
			continue;
		}
		break;
	}
	BeginTurn(Next);
}

void AZoogiGameMode::FinishGame()
{
	if (ZoogiRoyaleMix::OnClassicFinished(this)) return; // b149: a royale-mix classic round - the next round follows
	ZoogiUnlocks::OnMatchEnd(this); // b288: powers unlock over the first matches
	ZoogiRaid::PreFinish(this); // b151: rank by raid damage
	Phase = EZoogiPhase::GameOver;
	PhaseTime = 0.f;
	bAimActive = false;
	WinnerIndex = 0;
	bool bTie = false;
	for (int32 i = 1; i < Balls.Num(); ++i)
	{
		if (Balls[i]->Score > Balls[WinnerIndex]->Score) { WinnerIndex = i; bTie = false; }
		else if (Balls[i]->Score == Balls[WinnerIndex]->Score) bTie = true;
	}
	if (bClassicTeams && !bComboMode && Balls.Num() >= 4)
	{	// b166: story teams - the team with more points wins; its best scorer takes the banner
		int32 Ts[2] = { 0, 0 };
		for (int32 i = 0; i < Balls.Num(); ++i) if (Balls[i]) Ts[FMath::Min(TeamOfIndex(i), 1)] += Balls[i]->Score;
		bTie = Ts[0] == Ts[1];
		if (!bTie)
		{
			const int32 Wt = Ts[0] > Ts[1] ? 0 : 1;
			WinnerIndex = Wt * 2;
			for (int32 i = Wt * 2 + 1; i < FMath::Min(Balls.Num(), Wt * 2 + 2); ++i) if (Balls[i] && Balls[i]->Score > Balls[WinnerIndex]->Score) WinnerIndex = i;
		}
		UE_LOG(LogZoogi, Log, TEXT("TEAMS final %d - %d, winner P%d"), Ts[0], Ts[1], bTie ? 0 : WinnerIndex + 1);
	}
	for (AZoogiBall* B : Balls) B->SetActiveTurn(false);
	if (bTie)
	{
		Banner = TEXT("IT'S A DRAW!");
		WinnerIndex = -1;
	}
	else if (Balls.IsValidIndex(WinnerIndex))
	{
		Banner = FString::Printf(TEXT("P%d %s WINS!"), WinnerIndex + 1, *Balls[WinnerIndex]->Def.Name);
		Balls[WinnerIndex]->SetActiveTurn(true);
	}
	ZoogiRaid::OnFinished(this); // b151: RAID CLEARED / FAILED banner
	ZoogiTrickShot::OnFinished(this); // b156: TRICK SHOT stars + rewards banner
	BannerTime = 0.f;
	UE_LOG(LogZoogi, Log, TEXT("Game over: %s"), *Banner);
	{
		FString Final;
		for (AZoogiBall* B : Balls) if (B) Final += FString::Printf(TEXT("%s=%d "), *B->Def.Name, B->Score);
		UE_LOG(LogZoogi, Log, TEXT("FinalScores: %s"), *Final);
	}
	ZoogiUtil::PlaySfx(this, TEXT("Win"), 0.8f);
	NotifyMatchEvent(EZoogiMatchEvent::MatchOver, WinnerIndex);
	PlayVictoryCrowd();
	if (AZoogiPlayerController* PC = Cast<AZoogiPlayerController>(GetWorld()->GetFirstPlayerController())) PC->OnGameOver(GetActiveBall());
}

void AZoogiGameMode::PlayVictoryCrowd()
{
	// Wave 1 right after the win sting, wave 2 (denser, the main cheer) ~3 s later. Both sit under the music (the brief:
	// the crowd always sits underneath) and build by density, not loudness. A draw gets only the first, polite wave.
	ZoogiUtil::PlaySfx(this, TEXT("CrowdWave1"), 0.45f);
	if (WinnerIndex < 0) return;
	// Oct 22 queue #16: victory pose + confetti over the winner
	if (Balls.IsValidIndex(WinnerIndex) && Balls[WinnerIndex])
	{
		AZoogiBall* W = Balls[WinnerIndex];
		if (W->Expression) W->Expression->Trigger(EZoogiExpr::Flourish, 3.5f, TEXT("victory"));
		W->Squash(0.1f, FVector::UpVector); // happy hop / stretch up
		AZoogiFX::SpawnConfetti(GetWorld(), W->BallLocation() + FVector(0, 0, 80.f), ZoogiUtil::PlayerColor(WinnerIndex), 32);
		AZoogiFX::Spawn(GetWorld(), W->BallLocation(), ZoogiUtil::PlayerColor(WinnerIndex), 220.f, 0.7f, true, 5.f);
	}
	FTimerHandle H;
	TWeakObjectPtr<AZoogiGameMode> Self(this);
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Self]()
	{
		if (Self.IsValid() && Self->Phase == EZoogiPhase::GameOver)
		{
			ZoogiUtil::PlaySfx(Self.Get(), TEXT("CrowdWave2"), 0.5f);
			// second confetti wave with the denser cheer
			if (Self->Balls.IsValidIndex(Self->WinnerIndex) && Self->Balls[Self->WinnerIndex])
				AZoogiFX::SpawnConfetti(Self->GetWorld(), Self->Balls[Self->WinnerIndex]->BallLocation() + FVector(0, 0, 100.f), ZoogiUtil::PlayerColor(Self->WinnerIndex), 24);
		}
	}), 3.0f, false);
	UE_LOG(LogZoogi, Log, TEXT("Victory crowd: wave 1 now + confetti, wave 2 in 3.0 s"));
}

bool AZoogiGameMode::IsClimaxMoment(const AZoogiBall* Shooter, int32 KOs) const
{
	if (bClimaxUsed || !Shooter || KOs <= 0 || !Balls.IsValidIndex(ActivePlayer)) return false;
	if (bClimaxTest) return true;
	if (bComboMode) return bComboMatchOver && ComboWinner == Shooter->TeamIndex; // the match-winning knock-out
	if (RoundNumber < MenuRounds) return false;
	// Shooter must be the sole leader after this turn's ledger.
	for (const AZoogiBall* B : Balls) if (B && B != Shooter && B->Score >= Shooter->Score) return false;
	// Final turn of the match: no orbs left, or nobody after the shooter still gets a turn this (last) round.
	int32 TurnsLeft = 0;
	for (int32 j = ActivePlayer + 1; j < Balls.Num(); ++j) if (Balls[j] && Balls[j]->StunTurns <= 0) ++TurnsLeft;
	if ((OrbsLeft() == 0 && !ZoogiBrawl::On()) || TurnsLeft == 0) return true; // the match-winning KO
	// Next-to-last turn of the match: only if this KO took the sole lead (the shooter was not leading alone before it).
	if (TurnsLeft > 1) return false;
	const int32 Before = Shooter->Score - (ResolveDeltas.IsValidIndex(ActivePlayer) ? ResolveDeltas[ActivePlayer] : 0);
	for (int32 i = 0; i < Balls.Num(); ++i)
	{
		const AZoogiBall* B = Balls[i];
		if (!B || B == Shooter) continue;
		const int32 OtherBefore = B->Score - (ResolveDeltas.IsValidIndex(i) ? ResolveDeltas[i] : 0);
		if (OtherBefore >= Before) return true; // someone was level or ahead before this KO
	}
	return false;
}

void AZoogiGameMode::BeginClimax(AZoogiBall* Shooter, EZoogiArtifact A, int32 KOs, int32 ShooterScores)
{
	bClimaxUsed = true;
	ClimaxShooter = Shooter;
	ClimaxArtifact = A;
	ClimaxKOs = KOs;
	ClimaxScores = ShooterScores;
	ClimaxLeft = 2.55f; // ClimaxRumble length: 2.25 s rumble + 0.3 s silence
	NotifyMatchEvent(EZoogiMatchEvent::ClimaxBegin); // the one full music drop-out of the match
	ZoogiUtil::PlaySfx(this, TEXT("ClimaxRumble"), 1.f);
	UE_LOG(LogZoogi, Log, TEXT("CLIMAX: P%d %s match-deciding KO x%d: music out, rumble, hit in %.2f s"), Shooter ? Shooter->PlayerIndex + 1 : 0, Shooter ? *Shooter->Def.Name : TEXT("?"), KOs, ClimaxLeft);
	TakeShotDelayed(TEXT("climax_rumble"), 1.2f);
}

void AZoogiGameMode::LandClimax()
{
	AZoogiBall* Shooter = ClimaxShooter.Get();
	ClimaxFlashAt = Clock;  // impact flash on this frame...
	bClimaxHitPending = true; // ...and PlayEventSfx plays the big hit on this same frame
	if (Shooter)
	{
		if (ClimaxScores >= 2) EmitAnime(TEXT("Combo"), Shooter, ClimaxArtifact, Shooter, Shooter->BallLocation(), ClimaxScores, false);
		else EmitAnime(TEXT("KO"), Shooter, ClimaxArtifact, Shooter, Shooter->BallLocation(), ClimaxKOs, false);
	}
	if (bClimaxHitPending) { bClimaxHitPending = false; ZoogiUtil::PlaySfx(this, TEXT("CritBoom"), 1.f, 0.9f); }
	// Music swells back in big.
	NotifyMatchEvent(EZoogiMatchEvent::ClimaxLand);
	if (AZoogiPlayerController* PC = Cast<AZoogiPlayerController>(GetWorld()->GetFirstPlayerController())) PC->OnImpact(0.6f);
	UE_LOG(LogZoogi, Log, TEXT("CLIMAX hit: flash + boom, music swells back"));
	TakeShotDelayed(TEXT("climax_hit"), 0.03f);
}

FVector AZoogiGameMode::FindFreeSpot(const FVector& Desired) const
{
	auto IsFree = [this](const FVector& P)
	{
		for (const AZoogiBall* B : Balls)
		{
			if (B && !B->bOut && FVector::Dist2D(B->BallLocation(), P) < ZoogiConst::ZoogiRadius * 2.f + 20.f) return false;
		}
		for (const AZoogiOrb* O : Orbs)
		{
			if (O && !O->bOut && FVector::Dist2D(O->OrbLocation(), P) < ZoogiConst::ZoogiRadius + ZoogiConst::OrbRadius + 20.f) return false;
		}
		return true;
	};
	if (IsFree(Desired)) return Desired;
	const float R = FVector2D(Desired.X, Desired.Y).Size();
	const float A0 = FMath::Atan2(Desired.Y, Desired.X);
	for (int32 Ring = 0; Ring < 6; ++Ring)
	{
		const float RR = FMath::Max(150.f, R - Ring * 130.f);
		for (int32 k = 1; k < 12; ++k)
		{
			const float A = A0 + ((k % 2) ? 1.f : -1.f) * ((k + 1) / 2) * FMath::DegreesToRadians(9.f);
			const FVector P(FMath::Cos(A) * RR, FMath::Sin(A) * RR, Desired.Z);
			if (IsFree(P)) return P;
		}
	}
	return Desired + FVector(0, 0, 120.f);
}

void AZoogiGameMode::RespawnBall(AZoogiBall* Ball)
{
	if (FrozenRoamOn()) { FrozenRespawn(Ball); return; } // Oct 27: Frozen Ring - back on the outer ring, re-enters through a bridge
	if (bLaunchFlow) { SendToPad(Ball); return; } // launch flow: back to its launch pad (crane hook or direct)
	const FVector P = FindFreeSpot(Ball->SpawnLocation);
	Ball->PlaceAt(P, Ball->SpawnYaw);
	AZoogiFX::KFX(GetWorld(), TEXT("Effect5"), P - FVector(0, 0, ZoogiConst::ZoogiRadius - 3.f), 0.45f, 2.5f); // KriptoFX portal on respawn
	Ball->LastHitPlayer = -1;
}

void AZoogiGameMode::AddFeed(const FString& Text, const FLinearColor& Color)
{
	FZoogiFeedItem F;
	F.Text = Text;
	F.Color = Color;
	Feed.Insert(F, 0);
	if (Feed.Num() > 5) Feed.SetNum(5);
	static int32 FeedShots = 0;
	if (FeedShots < 3) TakeShotDelayed(FString::Printf(TEXT("feed_%d"), ++FeedShots), 1.2f);
}

void AZoogiGameMode::AddPopup(const FString& Text, const FVector& World, const FLinearColor& Color)
{
	// b66 (playtest: "the player can't tell which one matters"): no duplicates, at most 3 floating words at once - points (+N) are
	// kept first, the oldest flavour word makes room
	Popups.RemoveAll([&Text](const FZoogiPopup& O) { return O.Text == Text; });
	while (Popups.Num() >= 3)
	{
		int32 Drop = Popups.IndexOfByPredicate([](const FZoogiPopup& O) { return !O.Text.StartsWith(TEXT("+")); });
		Popups.RemoveAt(Drop == INDEX_NONE ? 0 : Drop);
	}
	FZoogiPopup P;
	P.Text = Text;
	P.World = World;
	P.Color = Color;
	Popups.Add(P);
}

bool AZoogiGameMode::AllAtRest() const
{
	if (PullLeft > 0.f) return false;
	if (ZoogiEdgeHang::Active()) return false; // b58: a Zoogi is hanging off the edge
	for (const AZoogiBall* B : Balls) if (B && !B->IsAtRest()) return false;
	for (const AZoogiOrb* O : Orbs) if (O && !O->IsAtRest()) return false;
	for (const AZoogiClone* C : Clones) if (IsValid(C)) return false;
	if (RicochetTimer >= 0.f) return false;
	return true;
}

static FVector EdgePoint(const FVector& L, const AZoogiArena* Arena)
{
	FVector2D P(L.X, L.Y);
	if (Arena && Arena->IsNeonRect())
	{
		// Rectangular court: clamp onto the rails' inner box.
		return FVector(FMath::Clamp(P.X, -1140.f, 1140.f), FMath::Clamp(P.Y, -740.f, 740.f), 120.f);
	}
	if (P.Size() < 1.f) P = FVector2D(1, 0);
	P = P.GetSafeNormal() * ((Arena ? Arena->GetKnockoffRadius() : ZoogiConst::KnockoffRadius) - 60.f);
	return FVector(P.X, P.Y, 120.f);
}

// b285 (Evan: "fix the continuous free fall", options 1 + 3 + 4): a Zoogi that falls more than 3 m below the court or keeps falling with
// no floor under it for 1.5 s is a ring-out while rolling; in any other phase (a turn starting, aiming, waiting) it is put back on safe
// ground at once. The P5 menu waits while the turn player's Zoogi is in the air. Off: -ZoogiNoFallGuard
namespace ZoogiFallGuardData
{
	static TMap<const AZoogiBall*, float> GFallT;   // seconds falling with no floor under it
	static TMap<const AZoogiBall*, double> GLastSave;
	static bool Off() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoFallGuard")); return b; }
}
bool ZoogiFallGuardAirborne(const AZoogiBall* B)
{
	const float* T = B ? ZoogiFallGuardData::GFallT.Find(B) : nullptr;
	return T && *T > 0.15f;
}
static bool ZoogiFallGuardLongFall(const AZoogiBall* B, const FVector& L, float CourtZ)
{
	if (ZoogiFallGuardData::Off() || !B) return false;
	const float* T = ZoogiFallGuardData::GFallT.Find(B);
	return L.Z < CourtZ - 300.f || (T && *T > 1.5f);
}

void AZoogiGameMode::CheckKnockoffs()
{
	if (bComboMode) { ComboCheckKnockoffs(); return; }
	{	// b221 preview only (-ZoogiItemKOTest): on P1's 2nd roll P2 is thrown off the edge as if P1 hit it, to show the item-KO crystals
		static const bool bKOTest = FParse::Param(FCommandLine::Get(), TEXT("ZoogiItemKOTest"));
		static bool bKOTestDone = false;
		if (bKOTest && !bKOTestDone && Phase == EZoogiPhase::Rolling && ActivePlayer == 0 && TurnCounter >= 3 && PhaseTime > 0.8f && Balls.IsValidIndex(1) && Balls[1] && !Balls[1]->bOut && Balls[1]->Sphere)
		{
			bKOTestDone = true;
			AZoogiBall* Kb = Balls[1];
			const FVector Lk = Kb->BallLocation(); const FVector Out = FVector(Lk.X, Lk.Y, 0.f).GetSafeNormal();
			Kb->LastHitPlayer = 0;
			Kb->Sphere->SetWorldLocation(FVector(0.f, 0.f, Lk.Z) + (Out.IsNearlyZero() ? FVector(1.f, 0.f, 0.f) : Out) * 4200.f - FVector(0.f, 0.f, 1500.f), false, nullptr, ETeleportType::TeleportPhysics);
			Kb->Sphere->SetPhysicsLinearVelocity(FVector(0.f, 0.f, -600.f));
			UE_LOG(LogZoogi, Log, TEXT("ITEM KO TEST: P2 thrown off as if hit by P1"));
		}
	}
	for (AZoogiOrb* O : Orbs)
	{
		if (!O || O->bOut) continue;
		const FVector L = O->OrbLocation();
		const bool bPortal = AZoogiArena::IsPortalGoal(L); // Oct 31: Ancient Collision Meadows - an orb rolled through a portal arch scores like a knock-off
		const bool bOnStands = AZoogiArena::StandBlockR > 0.f && FVector2D(L.X, L.Y).Size() > AZoogiArena::StandBlockR; // Nov 1 b53 (Evan: yes for orbs): an orb on the solid stands is knocked off
		if (AZoogiArena::IsRingOut(L) || bPortal || bOnStands) // Frozen Ring 2: also out past r2300
		{
			const int32 Scorer = Balls.IsValidIndex(O->LastHitBy) ? O->LastHitBy : ActivePlayer;
			if (bPortal) { AZoogiFX::Spawn(GetWorld(), L, FLinearColor(1.f, 0.85f, 0.3f), 260.f, 0.8f, true, 9.f); AZoogiFX::Niagara(GetWorld(), TEXT("NS_Burst_Gold"), L); UE_LOG(LogZoogi, Log, TEXT("PORTAL: orb through a portal at (%.0f,%.0f,%.0f)"), L.X, L.Y, L.Z); }
			O->SetOut();
			// b142 (Evan): the orb's knock-out burst where the orb is (not the court edge), Skill Lab "ORB KNOCKOUT" picks the blast
			static const bool bOldOrbSpot = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldKOSpot"));
			const FVector OrbAt = bOldOrbSpot ? EdgePoint(L, Arena) : FVector(L.X, L.Y, FMath::Clamp(L.Z, -60.f, 600.f) + 30.f);
			ZoogiArenaReact::OrbOutBlast(GetWorld(), OrbAt, O->bStar);
			if (Balls.IsValidIndex(Scorer))
			{
				int32 Pts = O->bStar ? 2 * ZoogiConst::ScoreOrb : ZoogiConst::ScoreOrb;
				if (UZoogiFunSys* Fun = UZoogiFunSys::Get(this)) Pts *= Fun->OrbPointMul(this, Scorer); // build 23: final rounds x2 / DOUBLE boost
				const int32 ComboBonus = ZoogiScoringUI::OnOrbScored(this, Scorer, Pts, EdgePoint(L, Arena), O->bStar);
				Pts += ComboBonus;
				// Recorded now, committed in Resolve (authoritative results).
				FZoogiLedgerEntry E;
				E.Player = Scorer; E.Points = Pts; E.bStar = O->bStar;
				Ledger.Add(E);
				UE_LOG(LogZoogi, Log, TEXT("%s off the edge -> P%d +%d (pending Resolve)"), O->bStar ? TEXT("Star orb") : TEXT("Orb"), Scorer + 1, Pts);
				ZoogiUtil::PlaySfx(this, TEXT("Score"), O->bStar ? 1.f : 0.85f, O->bStar ? 1.25f : 1.f);
				AddFeed(O->bStar ? FString::Printf(TEXT("P%d %s  knocked off a GOLD STAR  +%d  (%s)"), Scorer + 1, *Balls[Scorer]->Def.Name, Pts, bArtifactMode ? TEXT("+1 artifact draw") : TEXT("+1 power"))
					: FString::Printf(TEXT("P%d %s  knocked off an orb  +%d"), Scorer + 1, *Balls[Scorer]->Def.Name, Pts), O->bStar ? FLinearColor(1.f, 0.8f, 0.3f) : ZoogiUtil::PlayerColor(Scorer));
				{
					FZoogiFlyer Fl;
					Fl.World = EdgePoint(L, Arena);
					Fl.Player = Scorer;
					Fl.Points = Pts;
					Fl.Color = O->bStar ? FLinearColor(1.f, 0.8f, 0.25f) : FLinearColor(0.45f, 0.8f, 1.f);
					Flyers.Add(Fl);
				}
				AddPopup(O->bStar ? FString::Printf(TEXT("+%d STAR  %s  P%d"), Pts, bArtifactMode ? TEXT("+1 DRAW") : TEXT("+1 POWER"), Scorer + 1) : FString::Printf(TEXT("+%d ORB  P%d"), Pts, Scorer + 1),
					EdgePoint(L, Arena), O->bStar ? FLinearColor(1.f, 0.8f, 0.3f) : ZoogiUtil::PlayerColor(Scorer));
			}
		}
	}
	for (AZoogiBall* B : Balls)
	{
		if (!B || B->bOut || IsOnLaunchPad(B) || IsParked(B) || IsPadAirborne(B)) continue; // on pad / parked under pad / pad flight: not a ring-out
		if (ZoogiStormCombo::Holds(B)) continue; // b435: a combo shot is carrying him
		if (ZoogiScreenSmash::Holds(B)) continue; // b434 (Evan Dec 4: "Edge save still resulted in a knockout"): the EDGE SAVE swing takes it over the edge on purpose
		const FVector L = B->BallLocation();
		// b142 (Evan: "players that hit those stands shouldn't be counted as out"): heading into / thrown back from the stands
		if (ZoogiArenaReact::StandsCheck(this, B, L)) continue;
		// b142 (Evan: "on Cosmos there's no gravity, they shouldn't be going down"): over the edge = out now, it floats away
		const bool bZeroG = !ZoogiEdgeHang::Forced(B) && ZoogiArenaReact::CosmicEdgeOut(this, B, L); // b147a: a braced Zoogi grabs the rim first
		if (!bZeroG && ZoogiEdgeHang::Track(this, B, L)) continue; // b58 (Evan): dropped off the edge -> its Aurex hangs on the lip (tap to pull up)
		const bool bCapOut = !bZeroG && ZoogiArenaReact::FlightCapOut(this, B, L); // b149b (Evan): flew too far outside the arena = out, mid-air too
		// Nov 1 b53 (Evan: "when a Zoogi hits them they bounce back toward the centre naturally"): a Zoogi that reaches the solid
		// stands is sent back toward the middle (it keeps most of its speed, with a little hop) instead of resting up there
		// (b142: only with -ZoogiNoStandsSave - the stands crash + crowd token above replaces it)
		static const bool bNoStandsSave = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoStandsSave"));
		if (bNoStandsSave && AZoogiArena::StandBlockR > 0.f && B->Sphere && L.Z > -120.f && FVector2D(L.X, L.Y).Size() > AZoogiArena::StandBlockR)
		{
			static TMap<TWeakObjectPtr<AZoogiBall>, double> GStandBounce;
			const double Now = GetWorld()->GetTimeSeconds();
			double& Last = GStandBounce.FindOrAdd(B);
			if (Now - Last > 0.35)
			{
				Last = Now;
				const FVector In = FVector(-L.X, -L.Y, 0.f).GetSafeNormal();
				const float Sp = FMath::Clamp((float)B->GetBallVelocity().Size2D() * 0.8f, 700.f, 2200.f);
				B->Sphere->SetPhysicsLinearVelocity(In * Sp + FVector(0, 0, 260.f));
				UE_LOG(LogZoogi, Log, TEXT("STANDS P%d bounced back toward the centre (%.0f cm/s)"), B->PlayerIndex + 1, Sp);
			}
		}
		const bool bLongFall = !bZeroG && (!Arena || Arena->GetTheme() != EZoogiArena::Ancient) && ZoogiFallGuardLongFall(B, L, Arena ? Arena->GetActorLocation().Z : 0.f); // b285
		if (bLongFall) UE_LOG(LogZoogi, Log, TEXT("FALLGUARD P%d fell off (%.0f, %.0f, %.0f) - ring-out"), B->PlayerIndex + 1, L.X, L.Y, L.Z);
		if (bZeroG || bCapOut || bLongFall || AZoogiArena::IsRingOut(L) || ZoogiArenaReact::FallOut(this, L)) // Frozen Ring 2: also out past r2300; b171 -ZoogiFallOut=
		{
			// b140 (Evan: "The blast that happens when a player is knocked out should happen at that players knockout location"):
			// the Zoogi's own spot (a fall keeps its x / y, lifted to near the floor so the blast reads); -ZoogiOldKOSpot = court edge point
			// b171 (Evan: "revert back to how we had the knockout explosion before"): the blast is back on the court edge point; -ZoogiKOAtZoogi = the b140 spot
			static const bool bKOAtZoogi = FParse::Param(FCommandLine::Get(), TEXT("ZoogiKOAtZoogi"));
			const FVector KOAt = !bKOAtZoogi ? EdgePoint(L, Arena) : FVector(L.X, L.Y, FMath::Clamp(L.Z, -60.f, 600.f) + 40.f);
			UE_LOG(LogZoogi, Log, TEXT("KO blast P%d at (%.0f, %.0f, %.0f) r%.0f (edge point r%.0f)"), B->PlayerIndex + 1, KOAt.X, KOAt.Y, KOAt.Z, FVector2D(L.X, L.Y).Size(), FVector2D(EdgePoint(L, Arena)).Size());
			// Oct 23 / b83 / b142: burst + vertical shockwave (attacker tint when known) + the KO blast (Skill Lab "PLAYER KNOCKOUT");
			// on Cosmos the blast waits until the Zoogi has floated out (zero-g)
			const FLinearColor KOTint = (Balls.IsValidIndex(B->LastHitPlayer) && B->LastHitPlayer != B->PlayerIndex)
				? ZoogiUtil::PlayerColor(B->LastHitPlayer) : FLinearColor(1.f, 0.35f, 0.3f);
			const FVector KOVel = B->GetBallVelocity();
			if (!bZeroG) { if (Balls.IsValidIndex(B->LastHitPlayer) && B->LastHitPlayer != B->PlayerIndex) ZoogiArenaReact::PlayerKOBlast(GetWorld(), KOAt, KOTint); else ZoogiArenaReact::FallBlast(GetWorld(), KOAt); } // b431: rolled off alone = the small blast
			B->SetOut();
			if (bZeroG) ZoogiArenaReact::StartFlyOut(this, B, KOVel, KOTint);
			ZoogiUtil::PlaySfx(this, TEXT("Fall"), 0.7f);
			{
				FZoogiLedgerEntry E;
				E.Player = B->PlayerIndex; E.Points = -ZoogiConst::PenaltyFall; E.bFall = true; E.Victim = B->PlayerIndex;
				Ledger.Add(E);
			}
			UE_LOG(LogZoogi, Log, TEXT("P%d fell off (last hit by %s)"), B->PlayerIndex + 1, B->LastHitPlayer >= 0 ? *FString::Printf(TEXT("P%d"), B->LastHitPlayer + 1) : TEXT("nobody"));
			ZoogiScoringUI::OnFall(this);
			AddPopup(FString::Printf(TEXT("-%d FELL OFF  P%d"), ZoogiConst::PenaltyFall, B->PlayerIndex + 1), KOAt, FLinearColor(1.f, 0.3f, 0.25f));
			if (!Balls.IsValidIndex(B->LastHitPlayer) || B->LastHitPlayer == B->PlayerIndex)
				AddFeed(FString::Printf(TEXT("P%d %s  rolled off the edge  -%d"), B->PlayerIndex + 1, *B->Def.Name, ZoogiConst::PenaltyFall), FLinearColor(1.f, 0.4f, 0.35f));
			if (Balls.IsValidIndex(B->LastHitPlayer) && B->LastHitPlayer != B->PlayerIndex)
			{
				AZoogiBall* A = Balls[B->LastHitPlayer];
				int32 KOPts = ZoogiConst::ScorePlayer;
				if (UZoogiFunSys* Fun = UZoogiFunSys::Get(this)) KOPts *= Fun->KOPointMul(this, A->PlayerIndex); // build 23: DOUBLE boost
				{
					FZoogiLedgerEntry E;
					E.Player = A->PlayerIndex; E.Points = KOPts; E.bKO = true; E.Victim = B->PlayerIndex;
					Ledger.Add(E);
				}
				AddFeed(FString::Printf(TEXT("P%d %s  KNOCKED OUT  P%d %s   +%d / -%d"), A->PlayerIndex + 1, *A->Def.Name, B->PlayerIndex + 1, *B->Def.Name, ZoogiConst::ScorePlayer, ZoogiConst::PenaltyFall), ZoogiUtil::PlayerColor(A->PlayerIndex));
				ZoogiScoringUI::OnKnockout(this, A->PlayerIndex, KOAt);
				AddPopup(FString::Printf(TEXT("+%d KNOCKOUT  P%d"), KOPts, A->PlayerIndex + 1), KOAt + FVector(0, 0, 90.f), ZoogiUtil::PlayerColor(A->PlayerIndex));
				// b220 (Evan Nov 10: "knocking an opponent off using the staff or any item should award crystals"): a knockout on a turn the
				// attacker used an item (staff, sword, Gatling, grenade, disc ...) earns +2 crystals (the pips under the avatar, max 4).
				static int32 ItemKOCrystals = -1; if (ItemKOCrystals < 0) { ItemKOCrystals = 2; FParse::Value(FCommandLine::Get(), TEXT("ZoogiItemKOCrystals="), ItemKOCrystals); }
				if (ItemKOCrystals > 0 && AwakenChargeOn() && A->PlayerIndex >= 0 && A->PlayerIndex < 4 && (ZoogiItems::UsedThisTurn(this, A->PlayerIndex) || FParse::Param(FCommandLine::Get(), TEXT("ZoogiItemKOTest")))) // -ZoogiItemKOTest: preview, every KO counts
				{
					const int32 Was = AwakenCharge[A->PlayerIndex];
					AwakenCharge[A->PlayerIndex] = FMath::Min(AwakenChargeMax, Was + ItemKOCrystals);
					const int32 Got = AwakenCharge[A->PlayerIndex] - Was;
					AddPopup(Got > 0 ? FString::Printf(TEXT("ITEM KNOCKOUT  +%d CRYSTAL%s"), Got, Got == 1 ? TEXT("") : TEXT("S")) : FString(TEXT("ITEM KNOCKOUT  CRYSTALS FULL")), KOAt + FVector(0, 0, 170.f), FLinearColor(0.75f, 0.45f, 1.f));
					AddFeed(FString::Printf(TEXT("P%d %s  item knockout  +%d crystal%s"), A->PlayerIndex + 1, *A->Def.Name, Got, Got == 1 ? TEXT("") : TEXT("s")), FLinearColor(0.75f, 0.45f, 1.f));
					ZoogiUtil::PlaySfx(this, TEXT("Score"), 0.9f, 1.4f);
					UE_LOG(LogZoogi, Log, TEXT("ITEM KO: P%d knocked out P%d on an item turn -> crystals %d -> %d"), A->PlayerIndex + 1, B->PlayerIndex + 1, Was, AwakenCharge[A->PlayerIndex]);
				}
				ZoogiWallCine::OfferKO(this, A, B); // b238: wall-smash moments 1 (match point) / 2 (awaken) / 4 (first KO)
				ZoogiScreenSmash::OnKO(this, A, B, KOAt); // b423: Night Circuit - the knocked-out Zoogi smashes the big screen
				BigText = FString::Printf(TEXT("KNOCKOUT!\n%s  >  %s"), *A->Def.Name.ToUpper(), *B->Def.Name.ToUpper());
				BigColor = ZoogiUtil::PlayerColor(A->PlayerIndex);
				BigAge = 0.f;
				AZoogiFX::Spawn(GetWorld(), KOAt - FVector(0, 0, 20.f), BigColor, 420.f, 0.8f, true, 12.f);
				if (AZoogiPlayerController* PCtl = Cast<AZoogiPlayerController>(GetWorld()->GetFirstPlayerController())) PCtl->OnImpact(1.f);
				TakeShotDelayed(TEXT("knockout"), 0.25f);
			}
		}
	}
}

// ------------------------------------------------------------------ aiming

FVector2D AZoogiGameMode::PullToVelocity(const FVector& Pull, float& OutFraction)
{
	const FVector2D P(Pull.X, Pull.Y);
	const float Raw = P.Size() * ZoogiConst::DragScale;
	OutFraction = FMath::Min(Raw, ZoogiConst::FullPull) / ZoogiConst::FullPull;
	if (Raw < 100.f) // launchPlanarVelocity ignores drags of 1 unit or less
	{
		OutFraction = 0.f;
		return FVector2D::ZeroVector;
	}
	const float Speed = ZoogiConst::LaunchSpeedForPull(OutFraction);
	return P.GetSafeNormal() * Speed;
}

float AZoogiGameMode::AimFraction() const
{
	float F = 0.f;
	PullToVelocity(AimPull, F);
	return bAimActive ? F : 0.f;
}

void AZoogiGameMode::SetAim(bool bActive, const FVector& Pull)
{
	bAimActive = bActive;
	AimPull = FVector(Pull.X, Pull.Y, 0.f);
}

void AZoogiGameMode::RotateAim(float DeltaYaw)
{
	if (AZoogiBall* B = GetActiveBall()) B->AimYaw = FRotator::NormalizeAxis(B->AimYaw + DeltaYaw);
}

bool AZoogiGameMode::ReleaseAim()
{
	if (Phase != EZoogiPhase::Aiming)
	{
		bAimActive = false;
		return false;
	}
	float Frac = 0.f;
	FVector2D V = PullToVelocity(GetEffectivePull(), Frac);
	bAimActive = false;
	if (V.IsNearlyZero()) return false;
	AZoogiBall* Ball = GetActiveBall();
	if (Ball && Ball->BoundShots > 0)
	{
		// Bandage Bind: this shot comes out weaker.
		Ball->BoundShots--;
		V *= 0.65f;
		AddPopup(TEXT("BOUND - WEAK SHOT"), Ball->BallLocation() + FVector(0, 0, 120.f), FLinearColor(0.9f, 0.78f, 0.55f));
	}
	if (Ball) ApplyStatusOnShot(Ball, V);
	if (bComboMode && Ball) ComboModifyShot(Ball, V);
	CardsCommitAtLaunch(); // cards optional before aiming: an unactivated selection goes with this shot
	UZoogiCardSubsystem* CardFx = CardsOn() ? UZoogiCardSubsystem::Get(this) : nullptr; // v3 Phase 3: card shot modifiers (cards on only)
	if (CardFx && Ball) CardFx->FxModifyShot(this, Ball, V);
	if (CardFx && Ball && Ball->bCPU) CPUSafetyClamp(Ball, V); // Oct 14 playtest fix: no CPU self ring-out (cards mode)
	FireShot(V);
	if (CardFx && Ball) CardFx->FxAfterShot(this, Ball, V);
	if (Ball && Ball->Sphere && JumpBody.Get() == Ball && JumpT0 == GetWorld()->GetTimeSeconds()) Ball->Sphere->SetPhysicsLinearVelocity(JumpV3); // Oct 30: card speed-ups don't stretch a JUMP IN lob
	SetBattleStep(EZoogiBattleStep::Rolling);
	return true;
}

// Final CPU guard, after every card / power modifier: if the shot's free roll (no Zoogi / piece contact on its line)
// would carry the Zoogi past the ring edge, cap the speed so it stops 180 cm inside. Contacts = live Zoogis
// and breakable pieces on the line before the edge (a contact shot is the CPU's intent; the physics decides the rest).
void AZoogiGameMode::CPUSafetyClamp(AZoogiBall* Ball, FVector2D& V)
{
	if (!Ball || !Arena || V.SizeSquared() < 1.f) return;
	const FVector2D P(Ball->BallLocation());
	const FVector2D D = V.GetSafeNormal();
	const float Speed = V.Size(), Decel = Arena->GetRollingDecel();
	const float Roll = Speed * Speed / (2.f * Decel);
	const float Edge = Arena->DistanceToEdge(P, D);
	const float Margin = 180.f;
	if (Roll <= Edge - Margin) return;
	const float Reach = FMath::Min(Roll, Edge);
	auto Hits = [&](const FVector2D& C, float R) { const FVector2D Rel = C - P; const float T = FVector2D::DotProduct(Rel, D); return T > 0.f && T < Reach && FMath::Abs(FVector2D::CrossProduct(D, Rel)) < R; };
	FString Hit;
	for (AZoogiBall* O : Balls) if (O && O != Ball && !O->bOut && !O->bKnockedOut && Hits(FVector2D(O->BallLocation()), ZoogiConst::ZoogiRadius * 2.f)) { Hit = O->Def.Name; break; }
	// orbs are light: the Zoogi rolls on through them (Volcanic smoke: 3 self-falls after "orb contact"), so they do not count as a stop
	if (Hit.IsEmpty()) for (TActorIterator<AZoogiArenaPiece> It(GetWorld()); It; ++It)
	{
		if (!UZoogiCardSubsystem::IsCollapseEligible(*It)) continue;
		FVector Org, Ext; It->GetActorBounds(true, Org, Ext);
		const float R = FMath::Min(FMath::Max(Ext.X, Ext.Y), 400.f) + ZoogiConst::ZoogiRadius;
		if (Hits(FVector2D(Org), R)) { Hit = It->GetName(); break; }
	}
	if (!Hit.IsEmpty()) { UE_LOG(LogZoogi, Log, TEXT("CPU P%d safety: roll %.0f > edge %.0f but contact predicted (%s), shot kept"), Ball->PlayerIndex + 1, Roll, Edge, *Hit); return; }
	const float Safe = FMath::Sqrt(2.f * Decel * FMath::Max(0.f, Edge - Margin));
	UE_LOG(LogZoogi, Log, TEXT("CPU P%d safety clamp: %.0f -> %.0f cm/s (free roll %.0f cm, edge %.0f cm, no contact on the line)"), Ball->PlayerIndex + 1, Speed, Safe, Roll, Edge);
	V = D * Safe;
}

// Oct 30: does a jump-in lob from Start with velocity V reach the court without touching the arena (arches, halos, walls)?
static bool ZJumpPathClear(UWorld* W, const AActor* Ignore, const FVector& Start, const FVector& V, float K, FString& OutHit)
{
	const float G = FMath::Max(FMath::Abs(W->GetGravityZ()), 100.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZoogiJumpIn), false, Ignore);
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	FVector Prev = Start;
	for (float T = 0.05f; T < 5.f; T += 0.05f)
	{
		const FVector P = Start + FVector(V.X * T, V.Y * T, V.Z * T - 0.5f * G * T * T);
		if (V.Z - G * T < 0.f && FVector2D(P).Size() < K * 0.95f && P.Z < 170.f) return true; // over the court and coming down: the landing
		FHitResult H;
		if (W->SweepSingleByObjectType(H, Prev, P, FQuat::Identity, Obj, FCollisionShape::MakeSphere(42.f), Q))
		{
			OutHit = H.GetComponent() ? H.GetComponent()->GetName() : TEXT("?");
			if (H.GetActor()) OutHit = H.GetActor()->GetName() + TEXT(".") + OutHit;
			return false;
		}
		Prev = P;
		if (P.Z < -500.f) return false;
	}
	return false;
}

bool AZoogiGameMode::InOuterRing(const AZoogiBall* B) const
{
	if (!B || B->bOut || !Arena || bRoyaleMode || (FrozenRoamOn() && ZoogiFrozenRoam::BridgeEntryOn()) || Arena->GetTheme() != EZoogiArena::Frozen || AZoogiArena::OuterOutR <= 0.f) return false;
	return FVector2D(B->BallLocation()).Size() > Arena->GetKnockoffRadius() + 40.f;
}

bool AZoogiGameMode::ActiveInOuterRing() const
{
	return InOuterRing(GetActiveBall());
}

FVector2D AZoogiGameMode::JumpInLanding(const FVector2D& From, const FVector2D& Want) const
{
	const float K = Arena ? Arena->GetKnockoffRadius() : ZoogiConst::KnockoffRadius;
	if (Want.Size() <= K * 0.8f && FVector2D::Distance(Want, From) <= 2000.f) return Want; // the aim point is on the court: land there
	const FVector2D In = (-From).GetSafeNormal();
	FVector2D Dir = (Want - From).GetSafeNormal();
	if (FVector2D::DotProduct(Dir, In) < 0.35f) Dir = In; // aiming along the ring / away from the court: straight in
	const float R = K * 0.6f;
	const float Bq = FVector2D::DotProduct(From, Dir), Cq = From.SizeSquared() - R * R, Disc = Bq * Bq - Cq;
	if (Disc <= 0.f) return -In * R;
	return From + Dir * (-Bq - FMath::Sqrt(Disc)); // where that line first reaches 60 % of the court radius
}

void AZoogiGameMode::AutoJumpIn()
{
	AZoogiBall* Ball = GetActiveBall();
	if (!Ball || !InOuterRing(Ball) || Phase != EZoogiPhase::Aiming) return;
	const FVector2D Pos(Ball->BallLocation());
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Pos.Y, Pos.X));
	float BestD = 1e9f, BYaw = 0.f;
	for (const float Y : ZoogiFrozen::ArchYaw) { const float Dd = FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Y)); if (Dd < BestD) { BestD = Dd; BYaw = Y; } }
	const FVector2D Spot = FVector2D(FMath::Cos(FMath::DegreesToRadians(BYaw)), FMath::Sin(FMath::DegreesToRadians(BYaw))) * ZoogiFrozenRoam::LaunchR;
	const FLinearColor Ice(0.4f, 0.9f, 1.f);
	// (the first version set the Zoogi on the bridge launch spot first - under the bridge arch the lob clipped the arch and only
	//  rose 1.4 m; it now catapults from where it stands, like JUMP IN, toward that bridge's side of the court)
	AZoogiFX::Spawn(GetWorld(), Ball->BallLocation(), Ice, 170.f, 0.6f, true);
	AddPopup(TEXT("AUTO LAUNCH!"), Ball->BallLocation() + FVector(0, 0, 150.f), Ice);
	AddFeed(FString::Printf(TEXT("P%d %s  is catapulted back onto the court"), ActivePlayer + 1, *Ball->Def.Name), Ice);
	UE_LOG(LogZoogi, Log, TEXT("OUTER RING P%d: auto launch toward the yaw %.0f bridge side (from r%.0f yaw %.0f)"), ActivePlayer + 1, BYaw, Pos.Size(), Yaw);
	ClearLock();
	bFreeAim = false;
	bForceJumpIn = true;
	const FVector2D In = (-Spot).GetSafeNormal();
	SetAim(true, FVector(In.X, In.Y, 0.f) * (0.6f * ZoogiConst::FullPull / ZoogiConst::DragScale));
	if (!ReleaseAim()) { bForceJumpIn = false; UE_LOG(LogZoogi, Warning, TEXT("OUTER RING P%d: auto launch did not fire"), ActivePlayer + 1); }
}

void AZoogiGameMode::TickHaloPads()
{
	if (!Arena || bRoyaleMode || Arena->GetTheme() != EZoogiArena::Frozen || AZoogiArena::OuterOutR <= 0.f || !ZoogiFrozen::Ring2On()) return;
	if (Phase == EZoogiPhase::Menu || Phase == EZoogiPhase::Forming || Phase == EZoogiPhase::DropIntro || Phase == EZoogiPhase::GameOver) return;
	const FLinearColor Ice(0.4f, 0.9f, 1.f);
	if (!bHaloPadsBuilt)
	{
		bHaloPadsBuilt = true;
		for (const float Y : ZoogiFrozen::R2HaloYaw)
		{
			const FVector At(FMath::Cos(FMath::DegreesToRadians(Y)) * 2000.f, FMath::Sin(FMath::DegreesToRadians(Y)) * 2000.f, ZoogiFrozen::R2Z + 2.f);
			if (AStaticMeshActor* M = GetWorld()->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator))
			{
				M->SetMobility(EComponentMobility::Movable);
				UStaticMeshComponent* C = M->GetStaticMeshComponent();
				C->SetStaticMesh(ZoogiUtil::BasicShape(TEXT("Cylinder")));
				C->SetMaterial(0, ZoogiUtil::GlowMID(M, Ice, 1.6f));
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetCastShadow(false);
				C->ComponentTags.Add(TEXT("NoCamBlock"));
				M->SetActorScale3D(FVector(1.7f, 1.7f, 0.02f));
				HaloPadMarks.Add(M);
			}
		}
		UE_LOG(LogZoogi, Log, TEXT("HALO PADS: %d launch pads under the outer-ring halos"), HaloPadMarks.Num());
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float K = Arena->GetKnockoffRadius();
	// stick the landing: a jump-in / halo launch keeps 40 % of its slide when it touches down on the court (the ice would carry it across)
	if (AZoogiBall* JB = JumpBody.Get())
	{
		const FVector JL = JB->BallLocation();
		if (JB->bOut || !JB->Sphere || Now - JumpT0 > 6.0) JumpBody = nullptr;
		else if (Now - JumpT0 > 0.5 && JL.Z < ZoogiConst::ZoogiRadius + 40.f && FVector2D(JL).Size() < K)
		{
			const FVector V = JB->Sphere->GetPhysicsLinearVelocity();
			JB->Sphere->SetPhysicsLinearVelocity(FVector(V.X * 0.4f, V.Y * 0.4f, V.Z));
			JB->Squash(0.25f, FVector::UpVector);
			UE_LOG(LogZoogi, Log, TEXT("JUMP IN landing P%d at r%.0f: slide %.0f -> %.0f cm/s"), JB->PlayerIndex + 1, FVector2D(JL).Size(), FVector2D(V).Size(), FVector2D(V).Size() * 0.4f);
			JumpBody = nullptr;
		}
	}
	for (AZoogiBall* B : Balls)
	{
		if (!B || B->bOut || !B->Sphere || !InOuterRing(B)) continue;
		if (const double* Used = HaloPadUsed.Find(B->PlayerIndex)) if (Now - *Used < 2.0) continue;
		const FVector L = B->BallLocation();
		for (const float Y : ZoogiFrozen::R2HaloYaw)
		{
			// the pad sits just outside the halo (r2000): the launch threads the hanging ring on its way in
			const FVector2D Pad(FMath::Cos(FMath::DegreesToRadians(Y)) * 2000.f, FMath::Sin(FMath::DegreesToRadians(Y)) * 2000.f);
			if (FVector2D::Distance(FVector2D(L), Pad) > 85.f || L.Z > ZoogiFrozen::R2Z + 160.f) continue;
			HaloPadUsed.Add(B->PlayerIndex, Now);
			B->PlaceAt(FVector(Pad.X, Pad.Y, ZoogiFrozen::R2Z + ZoogiConst::ZoogiRadius + 2.f), Y + 180.f);
			const FVector2D Land = Pad.GetSafeNormal() * (K * 0.5f);
			const float Dist = FVector2D::Distance(Land, Pad);
			const FVector2D Dir = (Land - Pad).GetSafeNormal();
			const float Gz = FMath::Max(FMath::Abs(GetWorld()->GetGravityZ()), 100.f);
			const float Th = FMath::DegreesToRadians(66.f);
			const float V0 = FMath::Sqrt(Dist * Gz / FMath::Sin(2.f * Th));
			JumpBody = B; JumpT0 = Now;
			B->Sphere->WakeRigidBody();
			B->Sphere->SetPhysicsLinearVelocity(FVector(Dir.X * V0 * FMath::Cos(Th), Dir.Y * V0 * FMath::Cos(Th), V0 * FMath::Sin(Th)));
			B->Squash(0.3f, FVector(Dir, 1.6f).GetSafeNormal());
			AZoogiFX::Spawn(GetWorld(), L, Ice, 160.f, 0.5f, true);
			ZoogiUtil::PlaySfx(this, TEXT("Dash"), 0.9f, 1.25f);
			AddPopup(TEXT("HALO LAUNCH!"), L + FVector(0, 0, 150.f), Ice);
			UE_LOG(LogZoogi, Log, TEXT("HALO PAD yaw %.0f: P%d launched back in (%.0f cm, v0 %.0f)"), Y, B->PlayerIndex + 1, Dist, V0);
			if (OuterTurns.IsValidIndex(B->PlayerIndex)) OuterTurns[B->PlayerIndex] = 0;
			if (FParse::Param(FCommandLine::Get(), TEXT("ZoogiOuterTest"))) { TakeShotDelayed(FString::Printf(TEXT("halo_p%d_a"), B->PlayerIndex + 1), 0.3f); TakeShotDelayed(FString::Printf(TEXT("halo_p%d_b"), B->PlayerIndex + 1), 1.0f); }
			break;
		}
	}
}

float AZoogiGameMode::ArcRange() const
{
	// limited radius: about a third of the way across the court (scales with the arena)
	return Arena ? FMath::Clamp(Arena->GetKnockoffRadius() * 0.55f, 900.f, 1600.f) : 1200.f;
}

void AZoogiGameMode::FireShot(const FVector2D& InVelocity)
{
	AZoogiBall* Ball = GetActiveBall();
	if (!Ball) return;
	FVector2D Velocity = InVelocity;
	{	// b368 test: -ZoogiTetherAway - the human launches straight away from its banded rivals
		static const bool bAway = FParse::Param(FCommandLine::Get(), TEXT("ZoogiTetherAway"));
		AZoogiBall* Bt = GetActiveBall();
		FVector Away;
		if (bAway && Bt && !Bt->bCPU && ZoogiSkills::TetherAwayDir(this, Bt->PlayerIndex, Away)) { Velocity = FVector2D(Away.X, Away.Y) * FMath::Max(Velocity.Size(), 2600.f); UE_LOG(LogZoogi, Log, TEXT("TETHER TEST: launch away from the band")); }
	}
	if (ZoogiSkills::Hexed(this, Ball->PlayerIndex)) { const float Cap = ZoogiConst::LaunchSpeedForPull(0.7f); if (Velocity.Size() > Cap) { Velocity = Velocity.GetSafeNormal() * Cap; UE_LOG(LogZoogi, Log, TEXT("HEX: P%d shot capped at 70%% power"), Ball->PlayerIndex + 1); } } // b272
	const bool bPadShot = bLaunchFlow && IsOnLaunchPad(Ball);
	Ball->bOnLaunchPad = false; // launch flow: leaves the pad
	Ball->Launch(Velocity);
	const bool bJumpIn = !bPadShot && Ball->Sphere && (bForceJumpIn || ((bArcShot || Ball->bCPU) && InOuterRing(Ball)));
	const bool bAutoJump = bForceJumpIn;
	bForceJumpIn = false;
	if (bJumpIn)
	{
		// Oct 30 (Evan): JUMP IN from Frozen's outer ring - a steep lob (64 deg, so it doesn't skate off the far side on the ice) over
		// the Ring 1 wall, landing inside the court; it is this turn's shot
		const FVector2D From(Ball->BallLocation());
		FVector2D Dir = Velocity.GetSafeNormal();
		if (Dir.IsNearlyZero()) Dir = (-From).GetSafeNormal();
		const float Roll = Velocity.SizeSquared() / (2.f * FMath::Max(Arena ? Arena->GetRollingDecel() : ZoogiConst::RollingDecel, 1.f));
		FVector2D Want = From + Dir * Roll;
		if (Ball->bCPU && CPULock.IsValid()) Want = FVector2D(CPULock->GetActorLocation());
		else if (!Ball->bCPU && TargetLock.IsValid() && !bSoftLock) Want = FVector2D(TargetLock->GetActorLocation());
		else if (!Ball->bCPU && bFreeAim) Want = FVector2D(FreeAimPoint);
		if (bAutoJump) Want = From.GetSafeNormal() * ((Arena ? Arena->GetKnockoffRadius() : ZoogiConst::KnockoffRadius) * 0.5f); // same side, half way in (the centre overshot on the ice)
		FVector2D Land = JumpInLanding(From, Want);
		const float Gz = FMath::Max(FMath::Abs(GetWorld()->GetGravityZ()), 100.f);
		const float Th = FMath::DegreesToRadians(72.f);
		auto LobFor = [&](const FVector2D& To)
		{
			const FVector2D D2 = To - From;
			const float Dd = FMath::Clamp(D2.Size(), 250.f, 2000.f);
			const FVector2D N = D2.GetSafeNormal();
			const float S0 = FMath::Sqrt(Dd * Gz / FMath::Sin(2.f * Th));
			return FVector(N.X * S0 * FMath::Cos(Th), N.Y * S0 * FMath::Cos(Th), S0 * FMath::Sin(Th));
		};
		{	// the arc must not clip an arch / halo / wall: try the wanted spot, then straight in, then fanned around straight in
			const float Kc = Arena ? Arena->GetKnockoffRadius() : ZoogiConst::KnockoffRadius;
			const FVector2D Out1 = From.GetSafeNormal();
			TArray<FVector2D> Tries = { Land, Out1 * (Kc * 0.6f) };
			for (const float A : { 20.f, -20.f, 40.f, -40.f, 60.f, -60.f }) Tries.Add(Out1.GetRotated(A) * (Kc * 0.55f));
			FString HitName;
			int32 Pick = -1;
			for (int32 k = 0; k < Tries.Num() && Pick < 0; ++k)
			{
				FString H1;
				if (ZJumpPathClear(GetWorld(), Ball, Ball->BallLocation(), LobFor(Tries[k]), Kc, H1)) Pick = k;
				else if (k == 0) HitName = H1;
			}
			if (Pick != 0) UE_LOG(LogZoogi, Log, TEXT("JUMP IN P%d: wanted arc blocked by %s -> %s"), ActivePlayer + 1, *HitName, Pick > 0 ? *FString::Printf(TEXT("try %d (r%.0f)"), Pick, Tries[Pick].Size()) : TEXT("no clear arc, straight in"));
			Land = Tries[Pick >= 0 ? Pick : 1];
		}
		const float Dist = FMath::Clamp(FVector2D::Distance(Land, From), 250.f, 2000.f);
		Dir = (Land - From).GetSafeNormal();
		const float V0 = FMath::Sqrt(Dist * Gz / FMath::Sin(2.f * Th));
		JumpBody = Ball; JumpT0 = GetWorld()->GetTimeSeconds();
		JumpV3 = FVector(Dir.X * V0 * FMath::Cos(Th), Dir.Y * V0 * FMath::Cos(Th), V0 * FMath::Sin(Th));
		Ball->Sphere->WakeRigidBody();
		Ball->Sphere->SetPhysicsLinearVelocity(JumpV3);
		Ball->Squash(0.3f, FVector(Dir, 1.6f).GetSafeNormal());
		AddPopup(bAutoJump ? TEXT("BACK IN!") : TEXT("JUMP IN!"), Ball->BallLocation() + FVector(0, 0, 140.f), FLinearColor(0.4f, 0.9f, 1.f));
		UE_LOG(LogZoogi, Log, TEXT("JUMP IN P%d%s: from r%.0f, lands r%.0f (%.0f cm), v0 %.0f cm/s at 72 deg"), ActivePlayer + 1, bAutoJump ? TEXT(" (auto)") : (Ball->bCPU ? TEXT(" (CPU)") : TEXT("")), From.Size(), Land.Size(), Dist, V0);
		if (FParse::Param(FCommandLine::Get(), TEXT("ZoogiOuterTest")))
		{
			TakeShotDelayed(FString::Printf(TEXT("jump_p%d_air"), ActivePlayer + 1), 0.45f);
			TakeShotDelayed(FString::Printf(TEXT("jump_p%d_land"), ActivePlayer + 1), 1.4f);
		}
		bArcShot = false;
		if (OuterTurns.IsValidIndex(ActivePlayer)) OuterTurns[ActivePlayer] = 0;
	}
	else if (bArcShot && !bPadShot && !Ball->bCPU && Ball->Sphere)
	{
		// Oct 30 (Evan): ARC / skip - up and over to the aim point, capped at ArcRange(); it keeps rolling from where it lands
		const FVector2D Dir = Velocity.GetSafeNormal();
		const FVector2D From(Ball->BallLocation());
		float D = Velocity.SizeSquared() / (2.f * FMath::Max(Arena ? Arena->GetRollingDecel() : ZoogiConst::RollingDecel, 1.f));
		if (TargetLock.IsValid() && !bSoftLock) D = FVector2D::Distance(FVector2D(TargetLock->GetActorLocation()), From);
		else if (bFreeAim) D = FVector2D::Distance(FVector2D(FreeAimPoint), From);
		D = FMath::Clamp(D, 250.f, ArcRange());
		const float Gz = FMath::Max(FMath::Abs(GetWorld()->GetGravityZ()), 100.f);
		const float Th = FMath::DegreesToRadians(52.f);
		const float V0 = FMath::Sqrt(D * Gz / FMath::Sin(2.f * Th));
		const FVector V3(Dir.X * V0 * FMath::Cos(Th), Dir.Y * V0 * FMath::Cos(Th), V0 * FMath::Sin(Th));
		Ball->Sphere->WakeRigidBody();
		Ball->Sphere->SetPhysicsLinearVelocity(V3);
		Ball->Squash(0.25f, FVector(Dir, 1.2f).GetSafeNormal());
		UE_LOG(LogZoogi, Log, TEXT("ARC shot P%d: %.0f cm (max %.0f), v0 %.0f cm/s at 52 deg, g %.0f"), ActivePlayer + 1, D, ArcRange(), V0, Gz);
		ZoogiArcCam::Start(this, Ball, Dir, 2.f * V0 * FMath::Sin(Th) / Gz); // b59 (Evan): 160 deg back-to-front flight camera
		bArcShot = false;
	}
	if (bPadShot) Ball->Squash(0.3f, (FVector(Velocity.X, Velocity.Y, 0.f).GetSafeNormal() + FVector::UpVector * 0.6f).GetSafeNormal()); // Oct 24: toon stretch off the ship (visual only)
	// Item 21: lateral flick from human slingshot (CPU / pure back-pull -> 0). Cleared after arming.
	Ball->ApplyFlickSide(HumanFlickSide);
	HumanFlickSide = 0.f;
	{
		float PullFrac = HumanDragFrac >= 0.f ? HumanDragFrac : FMath::Clamp(Velocity.Size() / FMath::Max(ZoogiConst::LaunchSpeedForPull(1.f), 1.f), 0.f, 1.f);
		ZoogiScoringUI::OnShotLaunch(this, PullFrac);
	}
	if (bPadShot) FirePadLaunch(Ball, Velocity); // launch flow: the pad's 30 deg ballistic launch instead of the flat roll
	// Oct 22: launch release pulse on the device (human shots only), scaled by launch speed vs a full pull
	if (!Ball->bCPU) ZoogiHaptics::Release(Velocity.Size() / FMath::Max(ZoogiConst::LaunchSpeedForPull(1.f), 1.f), GetWorld());
	// Oct 4 SFX: anime dash whoosh (pitch / level follow the launch speed), the old launch thump underneath.
	ZoogiUtil::PlaySfx(this, TEXT("Dash"), FMath::Clamp(Velocity.Size() / 2200.f, 0.35f, 1.f), FMath::Lerp(0.9f, 1.15f, FMath::Clamp(Velocity.Size() / 3600.f, 0.f, 1.f)));
	ZoogiUtil::PlaySfx(this, TEXT("Launch"), FMath::Clamp(Velocity.Size() / 2500.f, 0.3f, 1.f) * 0.45f, FMath::Lerp(0.85f, 1.2f, FMath::Clamp(Velocity.Size() / 3600.f, 0.f, 1.f)));
	OnArmedShot(Ball);
	Phase = EZoogiPhase::Rolling;
	bShotImpacted = false;
	PhaseTime = 0.f;
	SettleTimer = 0.f;
	ShotsFired++;
	ShotClock = 0.f;
	ShotStart = Ball->BallLocation();
	ShotSpeed = Velocity.Size();
	ZoogiCPUCheck::bArmed = Ball->bCPU && ZoogiCPUCheck::Target.IsValid() && ZoogiCPUCheck::Target.Get() == CPULock.Get();
	if (ZoogiCPUCheck::bArmed) { ZoogiCPUCheck::Start = FVector2D(ZoogiCPUCheck::Target->GetActorLocation()); ZoogiCPUCheck::DepT0 = -1.f; ZoogiCPUCheck::DepSpeed = 0.f; ZoogiCPUCheck::HitSpeed = 0.f; ZoogiCPUCheck::PrevShooterSpeed = Velocity.Size(); }
	UE_LOG(LogZoogi, Log, TEXT("P%d %s shot at %.0f cm/s from (%.0f, %.0f) dir %.0f deg, expected roll %.0f cm"), ActivePlayer + 1, *Ball->Def.Name, Velocity.Size(),
		ShotStart.X, ShotStart.Y, FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y, Velocity.X)), Velocity.SizeSquared() / (2.f * Arena->GetRollingDecel()));
	if (AZoogiPlayerController* PC = Cast<AZoogiPlayerController>(GetWorld()->GetFirstPlayerController())) PC->OnShotFired(Ball);
	if (UZoogiEpisodeSubsystem* Ep = GetWorld()->GetSubsystem<UZoogiEpisodeSubsystem>()) Ep->OnShotFired(Ball); // Episode Engine: truth capture (read-only)
}

// Oct 15 EXIT MAP (Evan: CPUs should aim orbs where they really go out). Built once per arena at the first CPU plan:
// for every 2 deg a ray from the court centre is walked outward (40 cm steps, from 0.5 x the knock-off radius to 6000 cm)
// along the real floor - a down trace from 150 cm above the last floor height to below FallOutZ at each step, a sphere
// sweep at rolling height between steps for walls (tall = still blocking 130 cm up = the line ricochets back, stop;
// low = an orb has to hop it). The first step with NO floor down to FallOutZ is a real fall-off exit. Consecutive
// open angles form an exit (angle range, points, width), low-wall exits count half. Generic: every arena.
namespace ZoogiExitMap
{
	struct FExit { float A0 = 0.f, A1 = 0.f; TArray<FVector2D> Pts; float WidthCm = 0.f; bool bLowWall = false; float Rel = 0.f; float WallH = 0.f, WallR = 0.f; FString WallName; bool bProp = false; };
	static TArray<FExit> Exits;
	static TWeakObjectPtr<const AActor> BuiltFor;
	static int32 NOpen = 0, NTall = 0, NLow = 0, NCaught = 0, NRays = 0; static float WallRest = -1.f;
	static bool Solid(const FHitResult& H)
	{
		const AActor* A = H.GetActor();
		if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) return false;
		const UPrimitiveComponent* Cm = H.GetComponent();
		return Cm && Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) == ECR_Block;
	}
	static void Build(UWorld* W, const AZoogiArena* Arena, float CourtZ)
	{
		Exits.Reset(); NOpen = NTall = NLow = NCaught = NRays = 0; WallRest = -1.f;
		BuiltFor = Arena;
		if (!W || !Arena) return;
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiExitMap), false); QP.bReturnPhysicalMaterial = true;
		const float R0 = Arena->GetKnockoffRadius() * 0.5f;
		const float Rad = ZoogiConst::OrbRadius * 0.8f;
		static const float HopWallH = []
		{
			float V = 35.f;
			if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("ExitMapHopWallH"), V, GGameIni);
			FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUExitHopH="), V);
			return FMath::Clamp(V, 0.f, 130.f);
		}();
		TMap<FString, FVector2D> WallKinds; // name -> (height, count) of the first wall each ray meets
		float RestSum = 0.f; int32 RestN = 0;
		struct FRay { int32 Type = 3; FVector2D P; bool bLow = false; float WallH = 0.f, WallR = 0.f; FString WallName; float Z = 0.f; bool bProp = false; TWeakObjectPtr<const AActor> PropActor; }; // 0 exit, 1 exit over low wall, 2 tall wall, 3 caught (floor to the end)
		auto Probe = [&](float Ang, float RStart, float ZStart) -> FRay
		{
			const FVector2D D = FVector2D(1.f, 0.f).GetRotated(Ang);
			float LastZ = ZStart; bool bLow = false; FRay Ry;
			FVector2D Prev = D * RStart;
			for (float R = RStart; R <= 6000.f; R += 40.f)
			{
				const FVector2D Q = D * R;
				// Frozen Ring 2: past the outer ring-out circle is out even with floor below (span B / islets)
				if (AZoogiArena::OuterOutR > 0.f && R > AZoogiArena::OuterOutR) { Ry.Type = bLow ? 1 : 0; Ry.P = Q; Ry.bLow = bLow; break; }
				TArray<FHitResult> Dn;
				W->LineTraceMultiByObjectType(Dn, FVector(Q.X, Q.Y, LastZ + 150.f), FVector(Q.X, Q.Y, ZoogiConst::FallOutZ - 50.f), OQ, QP);
				float FZ = TNumericLimits<float>::Lowest();
				for (const FHitResult& H : Dn) if (Solid(H) && H.ImpactNormal.Z > 0.5f) { FZ = H.ImpactPoint.Z; break; }
				// wall between the last step and this one at rolling height
				if (R > RStart)
				{
					TArray<FHitResult> Hs;
					const FVector S(Prev.X, Prev.Y, LastZ + Rad + 25.f), E(Q.X, Q.Y, LastZ + Rad + 25.f);
					W->SweepMultiByObjectType(Hs, S, E, FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
					bool bWall = false;
					for (const FHitResult& H : Hs) if (!H.bStartPenetrating && Solid(H) && FMath::Abs(H.ImpactNormal.Z) <= 0.6f)
					{
						bWall = true;
						if (H.PhysMaterial.IsValid()) { RestSum += H.PhysMaterial->Restitution; ++RestN; }
						break;
					}
					if (bWall)
					{
						TArray<FHitResult> Ht;
						const FVector S2(Prev.X, Prev.Y, LastZ + 130.f), E2(Q.X, Q.Y, LastZ + 130.f);
						W->SweepMultiByObjectType(Ht, S2, E2, FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
						bool bTall = false;
						for (const FHitResult& H : Ht) if (!H.bStartPenetrating && Solid(H) && FMath::Abs(H.ImpactNormal.Z) <= 0.6f) { bTall = true; break; }
						// Oct 15 (d45): measure the wall's top above the floor the body rolls on. 9ded57d called every wall under the
						// 130 cm sweep "low" - Frozen's 95 cm ice ricochet walls (restitution ~0.9) included - so 145/180 rays read
						// as exits. A rolling orb (r 40) only hops a curb / lip / rail up to [ZoogiRoll.CPU] ExitMapHopWallH
						// (35 cm: Frozen islet lips and bridge rails are 30, "hard hits hop it"), -ZoogiCPUExitHopH=
						float WallH = 0.f, WallRr = 0.f; FString WallName; const AActor* WallActor = nullptr;
						for (const FHitResult& H : Hs) if (!H.bStartPenetrating && Solid(H) && FMath::Abs(H.ImpactNormal.Z) <= 0.6f)
						{
							const FVector2D Ip(H.ImpactPoint.X, H.ImpactPoint.Y);
							const FVector2D In = Ip + D * 6.f;
							TArray<FHitResult> Tp;
							float TopZ = LastZ + 300.f;
							W->LineTraceMultiByObjectType(Tp, FVector(In.X, In.Y, LastZ + 300.f), FVector(In.X, In.Y, LastZ - 50.f), OQ, QP);
							for (const FHitResult& T : Tp) if (Solid(T) && T.ImpactNormal.Z > 0.5f) { TopZ = T.ImpactPoint.Z; break; }
							WallH = TopZ - LastZ; WallRr = Ip.Size();
							WallName = H.GetActor() ? H.GetActor()->GetName() : TEXT("?");
							if (H.GetComponent()) WallName += TEXT("/") + H.GetComponent()->GetName();
							WallActor = H.GetActor();
							break;
						}
						if (bTall || WallH > HopWallH) { Ry.Type = 2; Ry.P = Q; Ry.WallH = WallH; Ry.WallR = WallRr; Ry.WallName = WallName; Ry.Z = LastZ; Ry.PropActor = WallActor; break; }
						if (!bLow) { Ry.WallH = WallH; Ry.WallR = WallRr; Ry.WallName = WallName; }
						bLow = true;
					}
				}
				if (FZ == TNumericLimits<float>::Lowest()) { Ry.Type = bLow ? 1 : 0; Ry.P = Q; Ry.bLow = bLow; break; }
				LastZ = FZ; Prev = Q;
			}
			return Ry;
		};
		TArray<FRay> Rays;
		for (int32 a = 0; a < 180; ++a) { ++NRays; Rays.Add(Probe(a * 2.f, R0, CourtZ)); }
		// Oct 15 (d47): rays probe from the court centre, so a small prop inside the court (Frozen's ice boulders, the hex
		// platform) hid the rim gap behind it although orbs roll round it. A run of tall-wall rays blocked well inside the
		// rim (< 0.9 x knock-off radius, similar radius, arc <= [ZoogiRoll.CPU] ExitMapPropMaxW 520 cm) is a prop: those
		// rays are probed again from just inside it; exits found behind props count 0.7x reliability.
		{
			static const float PropMaxW = []
			{
				float V = 520.f;
				if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("ExitMapPropMaxW"), V, GGameIni);
				FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUExitPropW="), V);
				return FMath::Clamp(V, 0.f, 3000.f);
			}();
			const float InnerR = Arena->GetKnockoffRadius() * 0.9f;
			auto Inner = [&](int32 i) { return Rays[i].Type == 2 && Rays[i].WallR > 1.f && Rays[i].WallR < InnerR; };
			int32 NProp = 0;
			for (int32 i = 0; i < 180; )
			{
				if (!Inner(i)) { ++i; continue; }
				int32 j = i; float Wd = 0.f;
				while (j < 180 && Inner(j) && (j == i || FMath::Abs(Rays[j].WallR - Rays[j - 1].WallR) < 150.f)) { Wd += Rays[j].WallR * FMath::DegreesToRadians(2.f); ++j; }
				if (Wd <= PropMaxW)
					for (int32 k = i; k < j; ++k)
					{
						// walk through the prop (only that actor may overlap the probe sphere); a prop pressed against a rim wall
						// (Frozen's boulders touch the ice ring) overlaps that wall too -> the ray stays blocked
						const FVector2D Dk = FVector2D(1.f, 0.f).GetRotated(k * 2.f);
						float Rs = Rays[k].WallR + 10.f; bool bFree = false, bOther = false;
						for (; Rs < Rays[k].WallR + PropMaxW + 100.f; Rs += 10.f) // depth cap: Frozen's hex platform is ~470 cm across
						{
							TArray<FOverlapResult> Ov;
							const FVector2D Q = Dk * Rs;
							W->OverlapMultiByObjectType(Ov, FVector(Q.X, Q.Y, Rays[k].Z + Rad + 25.f), FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
							bool bAny = false;
							for (const FOverlapResult& O : Ov)
							{
								const UPrimitiveComponent* Oc = O.GetComponent();
								if (!Oc || Oc->GetCollisionResponseToChannel(ECC_PhysicsBody) != ECR_Block) continue;
								const AActor* Oa = O.GetActor();
								if (Cast<AZoogiBall>(Oa) || Cast<AZoogiOrb>(Oa) || Cast<AZoogiClone>(Oa)) continue;
								if (Oa && Oa == Rays[k].PropActor.Get()) { bAny = true; continue; }
								bOther = true;
							}
							if (bOther) break;
							if (!bAny) { bFree = true; break; }
						}
						if (!bFree) continue;
						FRay R2 = Probe(k * 2.f, Rs, Rays[k].Z);
						if (R2.Type <= 1) { R2.bProp = true; Rays[k] = R2; ++NProp; }
					}
				i = j;
			}
			if (NProp) UE_LOG(LogZoogi, Log, TEXT("EXITMAP %d ray(s) re-probed past small props inside the court"), NProp);
		}
		for (FRay& Ry : Rays)
		{
			if (Ry.Type == 0) ++NOpen; else if (Ry.Type == 1) ++NLow; else if (Ry.Type == 2) ++NTall; else ++NCaught;
			if (!Ry.WallName.IsEmpty())
			{
				FString Key = Ry.WallName; int32 Sl; if (Key.FindChar(TEXT('/'), Sl)) Key = Key.Mid(Sl + 1);
				FVector2D& K = WallKinds.FindOrAdd(Key); K.X += Ry.WallH; K.Y += 1.f;
			}
		}
		WallRest = RestN ? RestSum / RestN : -1.f;
		{
			FString WS;
			for (const TPair<FString, FVector2D>& K : WallKinds) WS += FString::Printf(TEXT("%s%s ~%.0f cm x%.0f"), WS.IsEmpty() ? TEXT("") : TEXT("; "), *K.Key, K.Value.X / K.Value.Y, K.Value.Y);
			UE_LOG(LogZoogi, Log, TEXT("EXITMAP walls (first wall per ray, height above the floor; hop limit %.0f cm): %s"), HopWallH, WS.IsEmpty() ? TEXT("none") : *WS);
		}
		// cluster consecutive exit rays (wrapping at 360)
		int32 Start = 0;
		while (Start < 180 && Rays[Start].Type <= 1) ++Start; // begin after a non-exit so wrapped runs stay whole
		if (Start == 180) Start = 0;
		FExit Cur; bool bIn = false;
		for (int32 k = 0; k <= 180; ++k)
		{
			const int32 i = (Start + k) % 180;
			const bool bExit = k < 180 && Rays[i].Type <= 1;
			if (bExit)
			{
				if (!bIn) { Cur = FExit(); Cur.A0 = i * 2.f; bIn = true; }
				Cur.A1 = i * 2.f; Cur.Pts.Add(Rays[i].P); Cur.bLowWall |= Rays[i].bLow; Cur.bProp |= Rays[i].bProp;
				if (Rays[i].bLow && Cur.WallName.IsEmpty()) { Cur.WallH = Rays[i].WallH; Cur.WallR = Rays[i].WallR; Cur.WallName = Rays[i].WallName; }
			}
			else if (bIn)
			{
				bIn = false;
				float Wd = 0.f;
				for (const FVector2D& P : Cur.Pts) Wd += P.Size() * FMath::DegreesToRadians(2.f);
				Cur.WidthCm = Wd;
				Cur.Rel = FMath::Clamp(Wd / 600.f, 0.15f, 1.f) * (Cur.bLowWall ? 0.5f : 1.f) * (Cur.bProp ? 0.7f : 1.f);
				Exits.Add(Cur);
			}
		}
		UE_LOG(LogZoogi, Log, TEXT("EXITMAP %s: %d rays from r=%.0f, open %d, over low wall %d, tall wall %d, caught by floor %d; wall restitution ~%.2f; %d exit(s)"),
			*Arena->GetName(), NRays, R0, NOpen, NLow, NTall, NCaught, WallRest, Exits.Num());
		for (const FExit& X : Exits)
		{
			const FVector2D M = X.Pts[X.Pts.Num() / 2];
			UE_LOG(LogZoogi, Log, TEXT("EXITMAP exit %.0f..%.0f deg, %d ray(s), ~%.0f cm wide, at r~%.0f (%.0f, %.0f)%s%s, reliability %.2f%s"),
				X.A0, X.A1, X.Pts.Num(), X.WidthCm, M.Size(), M.X, M.Y, X.bLowWall ? TEXT(", over a low wall") : TEXT(""), X.bProp ? TEXT(", partly behind a prop") : TEXT(""), X.Rel,
				X.bLowWall ? *FString::Printf(TEXT(" [wall %s at r~%.0f, ~%.0f cm above the floor]"), *X.WallName, X.WallR, X.WallH) : TEXT(""));
		}
		// compact per-ray dump for plotting (type digit per 2 deg)
		FString S; for (const FRay& Ry : Rays) S.AppendChar(TCHAR('0' + Ry.Type));
		UE_LOG(LogZoogi, Log, TEXT("EXITMAP rays %s"), *S);
	}
}

static float InvertLaunch(float Speed)
{
	float Lo = 0.f, Hi = 1.f;
	for (int32 i = 0; i < 30; ++i)
	{
		const float Mid = 0.5f * (Lo + Hi);
		if (ZoogiConst::LaunchSpeedForPull(Mid) < Speed) Lo = Mid; else Hi = Mid;
	}
	return 0.5f * (Lo + Hi);
}

void AZoogiGameMode::ReplanCPUShot()
{
	AZoogiBall* Me = GetActiveBall();
	if (!Me || !Me->bCPU || Phase != EZoogiPhase::Aiming || Stage == EZoogiStage::Battle || bComboMode) return;
	ClearLock();
	PlanCPUShot();
}

void AZoogiGameMode::PlanCPUShot()
{
	AZoogiBall* Me = GetActiveBall();
	if (!Me) return;
	const FVector2D B(Me->BallLocation());
	const float Decel = Arena->GetRollingDecel();

	struct FCand { FVector2D P; float Value; float TargetMass; float Radius; AActor* Actor; };
	TArray<FCand> Cands;
	for (AZoogiOrb* O : Orbs) if (O && !O->bOut) Cands.Add({ FVector2D(O->OrbLocation()), 50.f, ZoogiConst::OrbMassRatio, ZoogiConst::OrbRadius, O });
	if (AActor* RH = ZoogiRaid::HandActor()) Cands.Add({ FVector2D(RH->GetActorLocation()), 400.f, 50.f, 150.f, RH }); // b151 RAID: the titan's hand is the best target
	// Decide on the power first: rival-hunting powers make rivals more attractive targets.
	// More charges banked = more willing to spend one.
	bCPUUsePower = !ZoogiSignature::On() && ZoogiStory::MissionStage() < 0 && // b327: CPU superpowers go through ZoogiSignature (SP)
		 (!bArtifactMode || WolfPackOnly()) && Me->Charges > 0 && // b292: no CPU superpowers in the anime story chapters
		 (Me->Def.PowerKind != EZoogiPower::WolfPack || FParse::Param(FCommandLine::Get(), TEXT("ZoogiWolfSuperpower"))) && // b66: Wolf Pack = skill only
		 (bPowerTest || GameRng.FRand() < (Me->Charges >= 2 ? 0.8f : 0.5f));
	const EZoogiPower MyPower = Me->Def.PowerKind;
	const bool bHuntRivals = bCPUUsePower && (MyPower == EZoogiPower::ShadowStun || MyPower == EZoogiPower::StaticShock || MyPower == EZoogiPower::BandageBind || MyPower == EZoogiPower::RuneSeal);
	for (AZoogiBall* Other : Balls) if (Other && Other != Me && !Other->bOut && !IsAlly(Me, Other)) Cands.Add({ FVector2D(Other->BallLocation()), bHuntRivals ? 100.f : 40.f, Other->Def.MassRatio(), ZoogiConst::ZoogiRadius, Other });
	// Oct 15 fix ("travelled -1 cm, OUT" on Frozen Ring): targets beyond the ring-out edge (the Frozen islet orbs on the
	// bleacher aprons, a rival standing on an islet) gave a negative DistanceToEdge -> the cheapest plan and a NaN power
	// -> a full-power shot straight over the bridge, and the shooter flew off the islet (contacts=0). The edge model
	// can't plan those, so the CPU skips them (humans can still play them). Only changes plans on arenas that have
	// off-court targets (Frozen islets); the GameRng draw sequence is unchanged.
	{
		int32 NSkip = 0;
		for (int32 i = Cands.Num() - 1; i >= 0; --i) if (Arena && Arena->IsOffCourt(Cands[i].P)) { Cands.RemoveAt(i); ++NSkip; }
		if (NSkip) UE_LOG(LogZoogi, Log, TEXT("CPU P%d skips %d off-court target(s) (beyond the ring-out edge %.0f cm: islet orbs / rivals)"), ActivePlayer + 1, NSkip, Arena->GetKnockoffRadius());
	}

	auto Blocked = [&](const FVector2D& From, const FVector2D& To, const FVector2D& Ignore)
	{
		const FVector2D D = To - From;
		const float Len = D.Size();
		if (Len < 1.f) return false;
		const FVector2D N = D / Len;
		auto Test = [&](const FVector2D& Q, float Rad)
		{
			if (Q.Equals(Ignore, 1.f)) return false;
			const float T = FVector2D::DotProduct(Q - From, N);
			if (T < 0.f || T > Len - 10.f) return false;
			return FVector2D::Distance(From + N * T, Q) < ZoogiConst::ZoogiRadius + Rad - 5.f;
		};
		for (AZoogiOrb* O : Orbs) if (O && !O->bOut && Test(FVector2D(O->OrbLocation()), ZoogiConst::OrbRadius)) return true;
		for (AZoogiBall* Ob : Balls) if (Ob && Ob != Me && !Ob->bOut && Test(FVector2D(Ob->BallLocation()), ZoogiConst::ZoogiRadius)) return true;
		return false;
	};

	// Oct 15 (Evan: more action, no stalls) - the edge model now sees the real arena collision:
	// Walled(): a sphere sweep against the arena's static geometry (rim walls, arches, lips, stands) along a line;
	// a wall before the ring-out edge means a straight push won't carry the target out there (Frozen Ring's rim) and
	// that the shooter's own follow-through on that line is stopped (no self ring-out). Arenas without walls on the
	// line are unaffected. No GameRng draws here (decision-making only).
	UWorld* PW = GetWorld();
	int32 NSweeps = 0, NWalled = 0;
	auto Walled = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Len, float Rad) -> bool
	{
		if (!PW || Len <= 1.f) return false;
		++NSweeps;
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUExit), false); QP.AddIgnoredActor(Me);
		// a real wall blocks the line at rolling height AND 50 cm higher (low curbs / lips / ramps a fast roller rides over
		// don't count - Arabian Nights: shooters "stopped" by curbs in the model rolled off in the game)
		auto Hit = [&](float Up)
		{
			TArray<FHitResult> Hits;
			const FVector S(From.X, From.Y, Z + Up), E = S + FVector(Dir.X, Dir.Y, 0.f) * Len;
			PW->SweepMultiByObjectType(Hits, S, E, FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
			for (const FHitResult& H : Hits)
			{
				if (H.bStartPenetrating) continue;
				const AActor* A = H.GetActor();
				if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
				const UPrimitiveComponent* Cm = H.GetComponent();
				if (!Cm || Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) != ECR_Block) continue;
				if (FMath::Abs(H.ImpactNormal.Z) > 0.6f) continue; // floor / ramps / bridge decks
				return true;
			}
			return false;
		};
		if (Hit(6.f) && Hit(50.f)) { ++NWalled; return true; }
		return false;
	};
	// ExitRun(): follows the target's departure line over the real floor (down traces every 50 cm, the floor height
	// followed up / down bridge decks and aprons) until the floor ends (= the drop where it rings out) or a wall stops it.
	// Returns the run to the drop (>= the geometric edge distance), or -1 when a wall comes first (no exit on this line).
	int32 NRuns = 0, NRunWalled = 0, NLaunch = 0;
	auto ExitRun = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Edge, float Rad, bool& bLaunch) -> float
	{
		bLaunch = false;
		if (!PW) return Edge;
		++NRuns;
		// cheap first: a wall at court level before the edge (one sweep) = no exit on this line
		if (Walled(From, Z, Dir, FMath::Max(Edge, 0.f) + 150.f, Rad)) { ++NRunWalled; return -1.f; }
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUExitRun), false); QP.AddIgnoredActor(Me);
		auto Solid = [](const FHitResult& H)
		{
			const AActor* A = H.GetActor();
			if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) return false;
			const UPrimitiveComponent* Cm = H.GetComponent();
			return Cm && Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) == ECR_Block;
		};
		const float FloorOff = Z - Rad / 0.8f; // centre height above the floor
		const float S0 = FMath::Max(50.f, Edge - 100.f);
		FVector Prev(From.X + Dir.X * (S0 - 100.f), From.Y + Dir.Y * (S0 - 100.f), Z);
		const float MaxRun = FMath::Max(Edge, 0.f) + 2500.f;
		for (float S = S0; S <= MaxRun; S += 100.f)
		{
			const FVector2D Q2 = From + Dir * S;
			TArray<FHitResult> Dn;
			PW->LineTraceMultiByObjectType(Dn, FVector(Q2.X, Q2.Y, Prev.Z + 120.f), FVector(Q2.X, Q2.Y, Prev.Z - 260.f), OQ, QP);
			float FloorZ = TNumericLimits<float>::Lowest();
			for (const FHitResult& H : Dn) if (Solid(H) && H.ImpactNormal.Z > 0.5f) { FloorZ = H.ImpactPoint.Z; break; }
			if (FloorZ == TNumericLimits<float>::Lowest()) return S; // the floor ends: it drops out here
			const FVector Cur(Q2.X, Q2.Y, FloorZ + (FloorOff > 0.f ? FloorOff : Rad) + 0.f);
			TArray<FHitResult> Hs;
			PW->SweepMultiByObjectType(Hs, Prev + FVector(0, 0, 6.f), Cur + FVector(0, 0, 6.f), FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
			for (const FHitResult& H : Hs) if (!H.bStartPenetrating && Solid(H) && FMath::Abs(H.ImpactNormal.Z) <= 0.6f)
			{
				// a wall far out on floor that runs on past the edge (Frozen: bridge deck -> islet stands): a roller that
				// gets there fast flies off the deck / over it (measured: ~3000 cm/s Zoogis left Frozen this way) -> a
				// launch exit that needs FarExitSpeed at the edge; a wall at the edge itself = no exit
				if (S > FMath::Max(Edge, 0.f) + 300.f) { bLaunch = true; ++NLaunch; return FMath::Max(Edge, 0.f); }
				++NRunWalled; return -1.f;
			}
			Prev = Cur;
		}
		return FMath::Max(Edge, 0.f); // no drop found within reach (catch floors etc.): keep the geometric edge
	};
	// ShooterRun(): how far the shooter can roll along a line before it rings out - the first hole / drop in the floor
	// (Meadow's crater, gaps), or the geometric edge; 1e6 when a real wall stops it first. Down traces every 75 cm.
	auto RealWallDist = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Len, float Rad) -> float
	{
		if (!PW || Len <= 1.f) return Len;
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUWallDist), false); QP.AddIgnoredActor(Me);
		float D[2] = { Len, Len };
		for (int32 h = 0; h < 2; ++h)
		{
			TArray<FHitResult> Hits;
			const FVector S(From.X, From.Y, Z + (h ? 50.f : 6.f)), E = S + FVector(Dir.X, Dir.Y, 0.f) * Len;
			PW->SweepMultiByObjectType(Hits, S, E, FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
			for (const FHitResult& H : Hits)
			{
				if (H.bStartPenetrating) continue;
				const AActor* A = H.GetActor();
				if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
				const UPrimitiveComponent* Cm = H.GetComponent();
				if (!Cm || Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) != ECR_Block || FMath::Abs(H.ImpactNormal.Z) > 0.6f) continue;
				// Oct 15: only a face-on wall stops the shooter; a glancing one (round toppings, curb ends, angled walls) deflects
				// it along the wall - often toward the edge (Arabian) - so it doesn't count as a stop
				if (FVector2D::DotProduct(FVector2D(H.ImpactNormal.X, H.ImpactNormal.Y).GetSafeNormal(), Dir) > -0.7f) continue;
				D[h] = H.Distance; break;
			}
		}
		return FMath::Max(D[0], D[1]);
	};
	auto DropDist = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Len) -> float
	{
		if (!PW) return 1e6f;
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUDrop), false); QP.AddIgnoredActor(Me);
		for (float S = 75.f; S <= Len; S += 75.f)
		{
			const FVector2D Q = From + Dir * S;
			TArray<FHitResult> Dn;
			PW->LineTraceMultiByObjectType(Dn, FVector(Q.X, Q.Y, Z + 100.f), FVector(Q.X, Q.Y, Z - 220.f), OQ, QP);
			bool bFloor = false;
			for (const FHitResult& H : Dn)
			{
				const AActor* A = H.GetActor();
				if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
				const UPrimitiveComponent* Cm = H.GetComponent();
				if (Cm && Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) == ECR_Block && H.ImpactNormal.Z > 0.5f) { bFloor = true; break; }
			}
			if (!bFloor) return S;
		}
		return 1e6f;
	};
	int32 NHoles = 0;
	auto ShooterRun = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Edge, float& WallAt) -> float
	{
		const float E = FMath::Max(Edge, 0.f);
		const float W = RealWallDist(From, Z, Dir, E + 300.f, ZoogiConst::ZoogiRadius * 0.8f);
		const float Lim = FMath::Min(W, E);
		const float Dr = DropDist(From, Z, Dir, Lim);
		WallAt = W;
		if (Dr < Lim) { ++NHoles; return Dr; } // a hole / drop in the floor before any wall or the edge
		return W < E + 300.f ? 1e6f : E;      // a real wall stops it, else the edge
	};
	// Oct 15: boost portals (Arabian / Frozen arches) add BoostAdd to whatever rolls through them: a follow-through that would
	// stop safely can cross one and come out fast enough to leave the court. PortalRun(): the safe run along a line once the
	// first portal crossing is taken into account (exact for one portal: it may be reached only slow enough that the
	// boosted speed still stops within the run, else the shooter has to stop short of it).
	const UZoogiPortalSubsystem* PortalSys = (PW && UZoogiPortalSubsystem::Enabled()) ? PW->GetSubsystem<UZoogiPortalSubsystem>() : nullptr;
	int32 NPortalClamp = 0;
	auto PortalRun = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Run) -> float
	{
		if (!PortalSys || Run <= 0.f || Run >= 1e5f) return Run;
		float PBest = Run;
		for (const UZoogiPortalSubsystem::FPortal& Pt : PortalSys->Portals)
		{
			if (!Pt.Owner.IsValid()) continue;
			const FVector L0 = Pt.X.InverseTransformPositionNoScale(FVector(From.X, From.Y, Z));
			const FVector LD = Pt.X.InverseTransformVectorNoScale(FVector(Dir.X, Dir.Y, 0.f));
			if (FMath::Abs(LD.X) < 1e-3f) continue;
			const float S = -L0.X / LD.X;
			if (S <= 0.f || S >= PBest) continue;
			if (FMath::Abs(L0.Y + S * LD.Y) > Pt.HalfW + ZoogiConst::ZoogiRadius) continue;
			PBest = S;
		}
		if (PBest >= Run) return Run;
		++NPortalClamp;
		const float VOutMax = FMath::Sqrt(2.f * Decel * FMath::Max(0.f, Run - PBest)) - PortalSys->BoostAdd;
		return VOutMax <= 0.f ? FMath::Max(0.f, PBest - 60.f) : PBest + VOutMax * VOutMax / (2.f * Decel);
	};
	// Oct 15: speed-adding obstacles (bumpers with BounceGain > 1, boost / launch / heading-snap / min-speed / multiplier
	// pads, low-friction zones - Arabian's toppings) send a shooter far past any decel estimate (5-6 m rolls on 14 m/s
	// shots in the cards-off runs). A follow-through / miss line that reaches one is only safe up to it.
	struct FHaz { FVector2D C; float R; };
	TArray<FHaz> Hazards;
	for (const TObjectPtr<AZoogiObstacle>& Ob : Arena->GetObstacles())
	{
		if (!Ob || Ob->IsHidden()) continue;
		bool bHaz = Ob->BounceGain > 1.001f;
		for (const FZoogiObsTrigger& T : Ob->Triggers)
			if (T.Kind == 1 || T.Kind == 2 || T.Kind == 5 || T.Kind == 6 || T.Kind == 7 || (T.Kind == 4 && ((T.P[0] > 0.f && T.P[0] < Decel * 0.9f) || (T.P[0] <= 0.f && T.P[1] > 0.f && T.P[1] < 0.9f)))) bHaz = true;
		if (!bHaz) continue;
		FVector O, E; Ob->GetActorBounds(false, O, E);
		Hazards.Add({ FVector2D(O), (float)FMath::Max(E.X, E.Y) });
	}
	int32 NHazClamp = 0;
	auto HazardRun = [&](const FVector2D& From, const FVector2D& Dir, float Run) -> float
	{
		if (Hazards.Num() == 0 || Run <= 0.f) return Run;
		float Best = Run;
		for (const FHaz& H : Hazards)
		{
			const FVector2D Rel = H.C - From;
			const float Along = FVector2D::DotProduct(Rel, Dir);
			const float R = H.R + ZoogiConst::ZoogiRadius;
			const float Perp2 = Rel.SizeSquared() - Along * Along;
			if (Perp2 > R * R || Along + R < 0.f) continue;
			const float S = Along - FMath::Sqrt(FMath::Max(0.f, R * R - Perp2));
			if (S < Best) Best = FMath::Max(S, 0.f);
		}
		if (Best >= Run) return Run;
		++NHazClamp;
		return FMath::Max(0.f, Best - 60.f);
	};
	const float MeZ = Me->BallLocation().Z;
	if (!ZoogiExitMap::BuiltFor.IsValid() || ZoogiExitMap::BuiltFor.Get() != Arena) ZoogiExitMap::Build(GetWorld(), Arena, MeZ - ZoogiConst::ZoogiRadius);
	int32 NMapOpts = 0;
	static const float ExitMapBonus = []
	{
		float V = 400.f; // [ZoogiRoll.CPU] ExitMapBonus: cost bonus for a line at a full-reliability mapped exit
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("ExitMapBonus"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUExitBonus="), V);
		return FMath::Max(0.f, V);
	}();
	// Oct 15 CPU check evidence (Frozen): ~30% of planned orb shots never touched the target - the shooter's own path was
	// stopped / launched by arena props (posts, arches, rails, ramps) the orb/rival-only Blocked() test can't see.
	// One sphere sweep at rolling height from the shooter to its contact point; any blocking non-floor hit = blocked.
	int32 NPathProp = 0;
	auto ShotPathBlocked = [&](const FVector2D& From, const FVector2D& To) -> bool
	{
		if (!PW) return false;
		const FVector2D D = To - From;
		const float Len = D.Size() - 10.f;
		if (Len <= 1.f) return false;
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUShotPath), false); QP.AddIgnoredActor(Me);
		TArray<FHitResult> Hits;
		const FVector S(From.X, From.Y, MeZ + 6.f), E = S + FVector(D.X / D.Size(), D.Y / D.Size(), 0.f) * Len;
		PW->SweepMultiByObjectType(Hits, S, E, FQuat::Identity, OQ, FCollisionShape::MakeSphere(ZoogiConst::ZoogiRadius * 0.85f), QP);
		for (const FHitResult& H : Hits)
		{
			if (H.bStartPenetrating) continue;
			const AActor* A = H.GetActor();
			if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
			const UPrimitiveComponent* Cm = H.GetComponent();
			if (!Cm || Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) != ECR_Block) continue;
			if (H.ImpactNormal.Z > 0.85f) continue; // level floor
			++NPathProp;
			return true;
		}
		return false;
	};
	static const float CutFullBias = []
	{
		float V = 500.f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("CutFullnessBias"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUCutBias="), V);
		return FMath::Max(0.f, V);
	}();
	static const float CutThrowDeg = []
	{
		float V = 1.5f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("CutThrowDeg"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUThrow="), V);
		return FMath::Clamp(V, -10.f, 10.f);
	}();
	// measured (CPU check): orbs leave a hit slower than the ideal 1D e=0.7 transfer ([ZoogiRoll.CPU] TransferScale 0.8, -ZoogiCPUTransfer=)
	static const float TransferScale = []
	{
		float V = 0.8f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("TransferScale"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUTransfer="), V);
		return FMath::Clamp(V, 0.3f, 1.5f);
	}();
	static const float WallFrac = []
	{
		float F = 0.5f; // Oct 15: 0.7 -> 0.5 (walled lines now plan the orb's real hop speed; this is only a floor)
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("WalledLinePower"), F, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUWallPower="), F);
		return FMath::Clamp(F, 0.3f, 1.f);
	}();
	static const float FarExitV = []
	{
		float V = 2400.f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("LaunchExitSpeed"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPULaunchExit="), V);
		return FMath::Clamp(V, 300.f, 3600.f);
	}();
	// Oct 15: a shooter that reaches a low rim wall / seat wall / curb too fast hops it (Meadow "AIRBORNE" self ring-outs):
	// walls only stop a shooter arriving slower than this ([ZoogiRoll.CPU] WallHopSpeed, -ZoogiCPUWallHop=)
	static const float WallHopV = []
	{
		float V = 500.f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("WallHopSpeed"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUWallHop="), V);
		return FMath::Clamp(V, 0.f, 3000.f);
	}();
	int32 NHopClamp = 0, NRimBank = 0;
	// Oct 15: an orb reaching a face-on wall at this speed hops / breaks it ([ZoogiRoll.CPU] OrbWallHopSpeed, -ZoogiCPUOrbHop=);
	// bank restitution: measured from the wall's physical material (combined with the orb's ~0.7), BankRestitution overrides
	static const float OrbHopV = []
	{
		float V = 1200.f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("OrbWallHopSpeed"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUOrbHop="), V);
		return FMath::Clamp(V, 0.f, 3600.f);
	}();
	constexpr float BankRest = 0.6f;
	static const float BankRestOverride = []
	{
		float R = -1.f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("BankRestitution"), R, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUBankRest="), R);
		return R;
	}();
	static const float ThinKeep = []
	{
		float K = 0.4f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("FollowThroughKeep"), K, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUFollowKeep="), K);
		return FMath::Clamp(K, 0.f, 1.f);
	}();
	constexpr float ExitV = 300.f;    // the target should still be moving this fast at the edge (clears lips / gutters)
	constexpr float FollowE = 0.55f;  // follow-through restitution (conservative: the shooter keeps more speed than e=0.7)
	const float ErrMaxDeg = FMath::Max(0.f, (100.f - Me->Def.Control) / 12.f);
	// Oct 15 calibration (CPU depart logs, 424 Frozen/other cuts): the Control aim error is an ANGLE, so a 12-15 m cut
	// lands 50-90 cm off the ghost-ball point (90 cm = the whole contact width) -> 20-70 deg departure misses / no contact.
	// Long shots now aim with a lateral error that stops growing past AimLongRef (700 cm): angle x clamp(Ref/Dist, Floor, 1).
	// Floors per tier keep the lower tiers less precise ([ZoogiRoll.CPU] AimLongFloorEasy/Normal/Hard/Expert 1.0/0.5/0.4/0.35,
	// -ZoogiCPUAimLongRef=, 0 = off). Same single GameRng draw, only its scale.
	static const TArray<float> AimLongCfg = []
	{
		TArray<float> V = { 700.f, 1.f, 0.5f, 0.4f, 0.35f };
		const TCHAR* K[4] = { TEXT("Easy"), TEXT("Normal"), TEXT("Hard"), TEXT("Expert") };
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("AimLongRef"), V[0], GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUAimLongRef="), V[0]);
		for (int32 i = 0; i < 4; ++i)
		{
			if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), *FString::Printf(TEXT("AimLongFloor%s"), K[i]), V[1 + i], GGameIni);
			V[1 + i] = FMath::Clamp(V[1 + i], 0.1f, 1.f);
		}
		UE_LOG(LogZoogi, Log, TEXT("CPU long-shot aim: ref %.0f cm, floors Easy %.2f Normal %.2f Hard %.2f Expert %.2f"), V[0], V[1], V[2], V[3], V[4]);
		return V;
	}();
	const float AimFloor = AimLongCfg[1 + FMath::Clamp((int32)ZoogiCPU::ActiveTier(), 0, 3)];
	auto AimScale = [&](float Dist) -> float { return AimLongCfg[0] > 1.f ? FMath::Clamp(AimLongCfg[0] / FMath::Max(Dist, 1.f), AimFloor, 1.f) : 1.f; };
	// measured throw grows with the cut (median +0.4 / +4.1 / +3.9 / +11.6 deg past the 1.5 at 10-20 / 20-30 / 30-45 / 45-60 deg cuts):
	// [ZoogiRoll.CPU] CutThrowSlope 0.2 deg per cut degree past 12 (-ZoogiCPUThrowSlope=)
	static const float CutThrowSlope = []
	{
		float V = 0.2f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("CutThrowSlope"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUThrowSlope="), V);
		return FMath::Clamp(V, 0.f, 0.5f);
	}();
	// Oct 15 LineExit(): what it really takes to score along a departure line (Frozen evidence: orbs hit at 15-22 m/s
	// ricochet off the 115 cm ice walls - restitution 0.9 - and never leave; they score where the floor ends first):
	//  Kind 0 - the floor ends (drop) before any face-on wall: just get it there (ExitV), whatever stands beyond the drop;
	//  Kind 1 - no wall, floor continues (bridge decks / aprons): ExitRun's push / launch model;
	//  Kind 2 - a low wall (clear at 130 cm): hop it at OrbWallHopSpeed;
	//  Kind 3 - a tall wall (blocks at 130 cm too): no score along this line, only ping-pong.
	struct FLineExit { float Need; int32 Kind; float Dist; };
	// still this fast at the drop: a dribble stalls on lips / snow drifts (Frozen: 30% drop-line shots scored 0) - [ZoogiRoll.CPU] DropExitSpeed
	static const float DropExitV = []
	{
		float V = 1000.f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("DropExitSpeed"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUDropExit="), V);
		return FMath::Clamp(V, 0.f, 3600.f);
	}();
	auto WallAt = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Len, float Rad, float H) -> float
	{
		if (!PW || Len <= 1.f) return Len;
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUWallAt), false); QP.AddIgnoredActor(Me);
		TArray<FHitResult> Hits;
		const FVector S(From.X, From.Y, Z + H), E = S + FVector(Dir.X, Dir.Y, 0.f) * Len;
		PW->SweepMultiByObjectType(Hits, S, E, FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
		for (const FHitResult& Ht : Hits)
		{
			if (Ht.bStartPenetrating) continue;
			const AActor* A = Ht.GetActor();
			if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
			const UPrimitiveComponent* Cm = Ht.GetComponent();
			if (!Cm || Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) != ECR_Block || FMath::Abs(Ht.ImpactNormal.Z) > 0.6f) continue;
			return Ht.Distance;
		}
		return Len;
	};
	int32 NLineDrop = 0, NLineTall = 0;
	// Oct 15: a tall wall (still blocking 130 cm up - Frozen's 115 cm ice ricochet walls) takes a much faster shooter to hop
	// than a low seat wall / curb: [ZoogiRoll.CPU] TallWallHopSpeed (1000 cm/s), -ZoogiCPUTallHop=
	static const float TallHopV = []
	{
		float V = 1000.f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("TallWallHopSpeed"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUTallHop="), V);
		return FMath::Clamp(V, 0.f, 3600.f);
	}();
	auto HopRun = [&](const FVector2D& From, const FVector2D& Dir, float WallD) -> float
	{
		const bool bTall = WallAt(From, MeZ, Dir, WallD + 60.f, ZoogiConst::ZoogiRadius * 0.8f, 130.f) < WallD + 60.f;
		const float V = bTall ? FMath::Max(TallHopV, WallHopV) : WallHopV;
		return WallD + V * V / (2.f * Decel);
	};
	// Oct 15 (Evan: Frozen self-OUTs ~2/match): with Frozen's rim gaps a shooter stopped by an ice wall (restitution 0.9)
	// rebounds across the court - often into a gap. SafeRunAlong(): the shooter's safe roll along a line, now following
	// one wall rebound (reflected line, tangential speed kept, normal x restitution) to the next drop / edge. Used for
	// follow-through AND miss lines. [ZoogiRoll.CPU] ShooterExitCheck (True; -ZoogiCPUShooterExit=Off = the old model:
	// a wall = stop at the hop speed, no miss-power cap). Decision-only, no GameRng draws.
	static const bool bShooterExit = []
	{
		bool b = true;
		if (GConfig) GConfig->GetBool(TEXT("ZoogiRoll.CPU"), TEXT("ShooterExitCheck"), b, GGameIni);
		FString S;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUShooterExit="), S)) b = !(S == TEXT("Off") || S == TEXT("0") || S == TEXT("False") || S == TEXT("off"));
		UE_LOG(LogZoogi, Log, TEXT("CPU shooter exit check (wall rebounds + miss-power cap): %s"), b ? TEXT("ON") : TEXT("OFF"));
		return b;
	}();
	int32 NRebound = 0, NRebClamp = 0, NMissCap = 0;
	auto SafeRunAlong = [&](const FVector2D& From, const FVector2D& Dir, float Edge, float Off, float WalledOff) -> float
	{
		float W = 1e6f;
		const float R = ShooterRun(From, MeZ, Dir, Edge, W);
		if (R < 1e5f) return HazardRun(From, Dir, PortalRun(From, MeZ, Dir, R + Off));
		float S = HopRun(From, Dir, W) + WalledOff;
		if (bShooterExit && PW && W < 1e5f)
		{
			FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
			FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPURebound), false); QP.AddIgnoredActor(Me); QP.bReturnPhysicalMaterial = true;
			TArray<FHitResult> Hits;
			const FVector S0(From.X, From.Y, MeZ + 6.f), E0 = S0 + FVector(Dir.X, Dir.Y, 0.f) * (W + 80.f);
			PW->SweepMultiByObjectType(Hits, S0, E0, FQuat::Identity, OQ, FCollisionShape::MakeSphere(ZoogiConst::ZoogiRadius * 0.8f), QP);
			for (const FHitResult& H : Hits)
			{
				if (H.bStartPenetrating) continue;
				const AActor* A = H.GetActor();
				if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
				const UPrimitiveComponent* Cm = H.GetComponent();
				if (!Cm || Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) != ECR_Block || FMath::Abs(H.ImpactNormal.Z) > 0.6f) continue;
				const FVector2D Nw = FVector2D(H.ImpactNormal.X, H.ImpactNormal.Y).GetSafeNormal();
				const float CosI = -FVector2D::DotProduct(Dir, Nw);
				if (CosI <= 0.05f) break;
				const float E = H.PhysMaterial.IsValid() ? FMath::Clamp(0.5f * (H.PhysMaterial->Restitution + 0.7f), 0.2f, 0.95f) : 0.6f;
				const FVector2D Out = (Dir + Nw * CosI) + Nw * (E * CosI); // tangential kept + normal x restitution
				const float K = Out.Size();
				if (K < 0.05f) break;
				const FVector2D OD = Out / K;
				const FVector2D Hp = From + Dir * FMath::Max(0.f, H.Distance - 5.f);
				++NRebound;
				float W2 = 1e6f;
				const float R2 = ShooterRun(Hp, MeZ, OD, Arena->DistanceToEdge(Hp, OD), W2);
				if (R2 >= 1e5f) break; // walled again: the second bounce bleeds it out
				const float S2 = HazardRun(Hp, OD, PortalRun(Hp, MeZ, OD, R2 - 120.f));
				const float VaMax = FMath::Sqrt(2.f * Decel * FMath::Max(0.f, S2)) / K;
				const float SEq = H.Distance + VaMax * VaMax / (2.f * Decel);
				if (SEq < S) { S = SEq; ++NRebClamp; }
				break;
			}
		}
		return HazardRun(From, Dir, PortalRun(From, MeZ, Dir, S));
	};
	// Oct 15 CPU depart evidence (Frozen): orbs left along the planned line at or above the planned speed and still
	// stayed in - Frozen Ring 2 rules a body out only past OuterOutR (2300 cm) or below FallOutZ, not at the 1550 cm
	// knock-off ring, and most "drops" land on a lower deck. So with an outer ring-out radius the line must reach that
	// circle, and a drop only scores when nothing below catches the body (deep trace to FallOutZ).
	int32 NDeckCatch = 0;
	auto DeepFloor = [&](const FVector2D& Q, float Z) -> bool
	{
		if (!PW) return false;
		FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUDeep), false); QP.AddIgnoredActor(Me);
		TArray<FHitResult> Dn;
		PW->LineTraceMultiByObjectType(Dn, FVector(Q.X, Q.Y, Z + 60.f), FVector(Q.X, Q.Y, ZoogiConst::FallOutZ - 50.f), OQ, QP);
		for (const FHitResult& H : Dn)
		{
			const AActor* A = H.GetActor();
			if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
			const UPrimitiveComponent* Cm = H.GetComponent();
			if (Cm && Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) == ECR_Block && H.ImpactNormal.Z > 0.5f) return true;
		}
		return false;
	};
	auto OuterDist = [](const FVector2D& P, const FVector2D& N) -> float
	{
		const float R = AZoogiArena::OuterOutR;
		const float PD = FVector2D::DotProduct(P, N);
		return -PD + FMath::Sqrt(FMath::Max(0.f, PD * PD - (P.SizeSquared() - R * R)));
	};
	auto LineExit = [&](const FVector2D& P, float Z, const FVector2D& N, float Rad, float Edge) -> FLineExit
	{
		const bool bOuter = AZoogiArena::OuterOutR > 0.f;
		if (bOuter) Edge = FMath::Max(Edge, OuterDist(P, N));
		const float Reach = FMath::Max(Edge, 0.f) + 600.f;
		const float Wd = RealWallDist(P, Z, N, Reach, Rad * 0.8f);
		const float Dr = DropDist(P, Z, N, FMath::Min(Wd, Reach));
		if (Dr < FMath::Min(Wd, Reach))
		{
			// Frozen Ring 2: the crevasse is 200 cm wide - a probe 250 cm on lands on Ring 2 and called every crevasse drop
			// "caught"; there a drop is caught only when floor is under both +80 and +160 (a lower deck, not the crevasse)
			const bool bCaught = bOuter ? (DeepFloor(P + N * (Dr + 80.f), Z) && DeepFloor(P + N * (Dr + 160.f), Z))
			                            : (DeepFloor(P + N * (Dr + 80.f), Z) || DeepFloor(P + N * (Dr + 250.f), Z));
			if (bCaught) // every arena: bodies are out by falling (or past OuterOutR)
			{
				++NDeckCatch; // a lower deck catches it: no score this way (ping-pong-grade line)
				return { 2600.f, 3, Dr };
			}
			++NLineDrop; return { FMath::Sqrt(DropExitV * DropExitV + 2.f * Decel * (Dr + 150.f)), 0, Dr };
		}
		if (Wd >= Reach)
		{
			bool bL = false;
			const float Rn = ExitRun(P, Z, N, Edge, Rad * 0.8f, bL);
			const float Run = FMath::Max(Edge, Rn);
			// Oct 15 exit map rule: bodies are out only by falling - floor all the way (no drop found) or a drop onto a lower
			// deck is no exit (ping-pong grade)
			if (!bL && (Rn == FMath::Max(Edge, 0.f) || DeepFloor(P + N * (Rn + 80.f), Z) || DeepFloor(P + N * (Rn + 250.f), Z))) { ++NDeckCatch; return { 2600.f, 3, Run }; }
			return { FMath::Sqrt(FMath::Square(bL ? FarExitV : ExitV) + 2.f * Decel * (Run + 250.f)), 1, Run };
		}
		if (WallAt(P, Z, N, Wd + 60.f, Rad * 0.8f, 130.f) < Wd + 60.f) { ++NLineTall; return { FMath::Sqrt(OrbHopV * OrbHopV + 2.f * Decel * Wd), 3, Wd }; }
		return { FMath::Sqrt(OrbHopV * OrbHopV + 2.f * Decel * Wd), 2, Wd };
	};

	CPUPlannedCut = 0.f;
	float CPUPickDist = 0.f;
	const EZoogiCPUTier CPUTier = ZoogiCPU::ActiveTier();
	// Oct 15 (Evan: ping-pong action) CPU risk tolerance: the self-ring-out probability a tier accepts on a cut shot when the
	// conservative clamp would leave it too soft to score. Decision-only. [ZoogiRoll.CPU] RiskToleranceEasy/Normal/Hard/Expert
	// (0.05 / 0.12 / 0.2 / 0.25), cmdline -ZoogiCPURiskEasy= ... or -ZoogiCPURisk= (all tiers)
	static const TArray<float> RiskTolTable = []
	{
		TArray<float> R = { 0.05f, 0.12f, 0.2f, 0.25f };
		const TCHAR* K[4] = { TEXT("Easy"), TEXT("Normal"), TEXT("Hard"), TEXT("Expert") };
		float All = -1.f;
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPURisk="), All);
		for (int32 i = 0; i < 4; ++i)
		{
			if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), *FString::Printf(TEXT("RiskTolerance%s"), K[i]), R[i], GGameIni);
			FParse::Value(FCommandLine::Get(), *FString::Printf(TEXT("ZoogiCPURisk%s="), K[i]), R[i]);
			if (All >= 0.f) R[i] = All;
			R[i] = FMath::Clamp(R[i], 0.f, 0.5f);
		}
		UE_LOG(LogZoogi, Log, TEXT("CPU risk tolerance: Easy %.2f Normal %.2f Hard %.2f Expert %.2f"), R[0], R[1], R[2], R[3]);
		return R;
	}();
	const float RiskTol = RiskTolTable[FMath::Clamp((int32)CPUTier, 0, 3)];
	static const float RiskSpread = []
	{
		float V = 1.6f;
		if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("RiskSpread"), V, GGameIni);
		FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPURiskSpread="), V);
		return FMath::Clamp(V, 0.f, 3.f);
	}();
	struct FPlan { float Cost; FVector2D Dir; float Frac; AActor* Actor; bool bStraight; float Dist; float Radius; float Risk = 0.f; float Exposure = 0.f; bool bBank = false; float MaxSafeFrac = 1.f; float DbgCoast = -1.f; float DbgSafe = -1.f; float DbgMiss = -1.f; float DbgNeed = -1.f; bool bRimBank = false; int32 DbgKind = -1; float DbgExit = -1.f; float DbgRiskP = 0.f; FVector2D DbgLine = FVector2D::ZeroVector; }; // Risk/Exposure: tier lookahead inputs only (Oct 14); MaxSafeFrac: Oct 15 edge clamp
	TArray<FPlan> Plans;
	FVector2D BestDir(-B.GetSafeNormal());
	float BestFrac = 0.45f;
	float PickSafeFrac = 1.f;
	const float M1 = Me->Def.MassRatio();
	const float VMax = ZoogiConst::LaunchSpeedForPull(1.f);
	for (const FCand& C : Cands)
	{
		const FVector2D D = C.P - B;
		const float Dist = D.Size();
		if (Dist < 1.f) continue;
		const FVector2D Dir = D / Dist;
		const float Edge = Arena->DistanceToEdge(C.P, Dir);
		const float CZ = C.Actor ? C.Actor->GetActorLocation().Z : MeZ;
		bool bLaunchExit = false;
		const float Run = ExitRun(C.P, CZ, Dir, Edge, C.Radius * 0.8f, bLaunchExit);
		bool bExitWalled = Run < 0.f;
		// Oct 15: the floor may end before the wall (stands / scenery beyond a drop): that line scores like an open one
		const FLineExit LX = LineExit(C.P, CZ, Dir, C.Radius, Edge);
		if (LX.Kind == 0) { bExitWalled = false; bLaunchExit = false; }
		const bool bOuterRule = AZoogiArena::OuterOutR > 0.f; // Oct 15: Frozen - the line model (outer ring-out / deep drops) decides
		if (bOuterRule) { bExitWalled = LX.Kind >= 2; bLaunchExit = false; }
		const float LineExitV = bLaunchExit ? FarExitV : ExitV;
		const float PushRun = LX.Kind == 0 ? FMath::Max(0.f, LX.Dist - 170.f) : (bExitWalled ? Edge : FMath::Max(Edge, Run)); // floor that continues past the edge (bridge decks / aprons) must be crossed too
		float Cost = Dist * 0.5f + (LX.Kind == 0 || bOuterRule ? LX.Dist : Edge) - C.Value * 6.f;
		if (bExitWalled) Cost += LX.Kind == 3 ? 1100.f : (bOuterRule ? 900.f : 400.f); // a wall before the edge: tall = ping-pong only, low = hop it (Frozen: rarely clears, CPU depart log)
		if (Blocked(B, C.P, C.P)) Cost += 1500.f;
		else if (ShotPathBlocked(B, C.P - Dir * (ZoogiConst::ZoogiRadius + C.Radius))) Cost += 1500.f;
		// Night Circuit pads / posts: in the way of the shot, or between the target and its edge.
		if (Arena->IsPathBlocked(B, C.P - Dir * (ZoogiConst::ZoogiRadius + C.Radius), ZoogiConst::ZoogiRadius - 5.f)) Cost += 1500.f;
		else if (Arena->IsPathBlocked(C.P + Dir * (C.Radius + 10.f), C.P + Dir * FMath::Min(Edge, 2500.f), C.Radius - 5.f)) Cost += 700.f;
		// Power needed to push the target ~2.5 m past the edge (1D collision, restitution ~0.7), still moving ExitV there.
		float Need = FMath::Sqrt(LineExitV * LineExitV + 2.f * Decel * (PushRun + 250.f));
		if (bOuterRule && LX.Kind <= 1) Need = LX.Need;
		if (bExitWalled && LX.Kind >= 2) Need = LX.Need; // Oct 15: a low wall - reach it at the hop speed (tall: a firm ping-pong hit)
		float Transfer = (1.f + 0.7f) * M1 / (M1 + C.TargetMass) * TransferScale;
		if (bCPUUsePower && MyPower == EZoogiPower::BandageBind && Cast<AZoogiBall>(C.Actor)) Transfer *= 1.25f; // bind yank
		const float VIn = Need / FMath::Max(Transfer, 0.3f);
		const float Gap = FMath::Max(0.f, Dist - ZoogiConst::ZoogiRadius - C.Radius);
		const float V0 = FMath::Sqrt(VIn * VIn + 2.f * Decel * Gap);
		if (V0 > VMax) Cost += 300.f + (V0 - VMax) * 0.5f; // can't knock it off from here: less attractive
		float Frac = FMath::Clamp(InvertLaunch(FMath::Min(V0, VMax)), 0.3f, 0.97f);
		if (bExitWalled) Frac = FMath::Max(Frac, WallFrac); // walled line: a confident ping-pong hit ([ZoogiRoll.CPU] WalledLinePower), not a dribble into the wall
		// Self knock-off risk: the shooter keeps rolling after the hit (heavier shooter / lighter target = more).
		const float VLaunch = ZoogiConst::LaunchSpeedForPull(Frac);
		const float VHit = FMath::Sqrt(FMath::Max(0.f, VLaunch * VLaunch - 2.f * Decel * Gap));
		// Oct 15: an imperfect (thin / cut-variety / aim-error) contact leaves the shooter with more than the head-on share:
		// predict the stop with at least ThinKeep of the hit speed (Frozen 7.7 m follow-throughs after "safe" 97% hits)
		const float KAfter = FMath::Max(ThinKeep, (M1 - FollowE * C.TargetMass) / (M1 + C.TargetMass));
		const float VAfter = VHit * KAfter;
		const float Coast = VAfter * VAfter / (2.f * Decel);
		const FVector2D Contact = C.P - Dir * (ZoogiConst::ZoogiRadius + C.Radius);
		const float MyEdge = Arena->DistanceToEdge(Contact, Dir);
		float MyWall = 1e6f;
		const float MyRun = ShooterRun(Contact, MeZ, Dir, MyEdge, MyWall);
		const bool bMyWalled = MyRun >= 1e5f;
		// walled: the shooter may reach the wall at up to WallHopV, no faster (else it hops the wall)
		const float SafeRun = bShooterExit ? SafeRunAlong(Contact, Dir, MyEdge, -120.f, -60.f) : HazardRun(Contact, Dir, PortalRun(Contact, MeZ, Dir, bMyWalled ? HopRun(Contact, Dir, MyWall) - 60.f : MyRun - 120.f));
		float MaxSafeFrac = 1.f;
		if (KAfter > 0.01f)
		{
			// Oct 15 edge clamp: the hardest shot whose follow-through stops 1.2 m inside the edge
			const float VHitMax = FMath::Sqrt(2.f * Decel * FMath::Max(0.f, SafeRun)) / KAfter;
			MaxSafeFrac = InvertLaunch(FMath::Min(FMath::Sqrt(VHitMax * VHitMax + 2.f * Decel * Gap), VMax * 1.01f));
		}
		if (Coast > SafeRun)
		{
			// still a knock-out if the target only needs to just clear the edge (no ExitV, 60 cm past)? then play that, softer
			const float VMinOut = FMath::Sqrt(FMath::Square(FMath::Sqrt((bLaunchExit ? FarExitV * FarExitV * 0.8f : 0.f) + 2.f * Decel * (FMath::Max(0.f, PushRun) + 60.f)) / FMath::Max(Transfer, 0.3f)) + 2.f * Decel * Gap);
			if (!bExitWalled && MaxSafeFrac >= 0.3f && ZoogiConst::LaunchSpeedForPull(MaxSafeFrac) >= VMinOut) Frac = MaxSafeFrac;
			else if (bExitWalled && bMyWalled && MaxSafeFrac >= 0.5f) { Frac = MaxSafeFrac; ++NHopClamp; } // walled ping-pong: still a firm hit, just no wall hop
			else Cost += 900.f; // would follow the target off the edge (-75 and a wasted turn)
		}
		// a thin hit / miss (aim error) rolls the whole line: off the edge from here?
		float DbgMissRun = -1.f;
		// Oct 15: also when cut variety may thin the contact (artifact mode, 6-20 deg cuts): clamp only, no extra cost
		const bool bAimMiss = Dist * FMath::Sin(FMath::DegreesToRadians(ErrMaxDeg * AimScale(Dist))) > 0.5f * (ZoogiConst::ZoogiRadius + C.Radius);
		if (bAimMiss || (bArtifactMode && Dist > 250.f))
		{
			const float FullRoll = FMath::Square(ZoogiConst::LaunchSpeedForPull(Frac)) / (2.f * Decel);
			float BWall = 1e6f;
			float EdgeB;
			if (bShooterExit) EdgeB = SafeRunAlong(B, Dir, Arena->DistanceToEdge(B, Dir), 0.f, 70.f);
			else
			{
				const float BRun0 = ShooterRun(B, MeZ, Dir, Arena->DistanceToEdge(B, Dir), BWall);
				const float BRun = BRun0 < 1e5f ? BRun0 : HopRun(B, Dir, BWall) + 70.f; // walled: hop distance
				EdgeB = HazardRun(B, Dir, PortalRun(B, MeZ, Dir, BRun));
			}
			DbgMissRun = EdgeB;
			if (bShooterExit && FullRoll > EdgeB - 80.f)
			{
				// Oct 15: a full miss must stop short of every exit - cap the power; a cap below what scores costs the lost score
				const float MissSafe = InvertLaunch(FMath::Sqrt(2.f * Decel * FMath::Max(0.f, EdgeB - 150.f)));
				const float Cap = FMath::Max(MissSafe, 0.3f);
				if (MissSafe < 0.3f) Cost += 900.f;
				else if (Cap < Frac * 0.9f) Cost += (Frac - Cap) * 1500.f;
				Frac = FMath::Min(Frac, Cap); MaxSafeFrac = FMath::Min(MaxSafeFrac, Cap); ++NMissCap;
			}
			else if (FullRoll > EdgeB - 80.f)
			{
				// Oct 15: a miss would roll the shooter off. Keep the full roll on court when that still knocks the target
				// out; otherwise make this a less attractive plan (other targets usually exist - not timid, just safer)
				const float MissSafe = InvertLaunch(FMath::Sqrt(2.f * Decel * FMath::Max(0.f, EdgeB - 150.f)));
				const float VMinOut2 = FMath::Sqrt(FMath::Square(FMath::Sqrt(2.f * Decel * (FMath::Max(0.f, PushRun) + 60.f)) / FMath::Max(Transfer, 0.3f)) + 2.f * Decel * Gap);
				if (!bExitWalled && MissSafe >= 0.3f && ZoogiConst::LaunchSpeedForPull(MissSafe) >= VMinOut2) { Frac = FMath::Min(Frac, MissSafe); MaxSafeFrac = FMath::Min(MaxSafeFrac, MissSafe); }
				else if (bExitWalled && MissSafe >= 0.5f) { Frac = FMath::Min(Frac, MissSafe); MaxSafeFrac = FMath::Min(MaxSafeFrac, MissSafe); ++NHopClamp; } // walled: firm, but no full-roll hop
				else if (bAimMiss) Cost += 650.f;
			}
		}
		const float CoastF = FMath::Square(VHit * KAfter) / (2.f * Decel);
		FPlan Sp{ Cost, Dir, Frac, C.Actor, true, Dist, C.Radius, bMyWalled ? 0.f : FMath::Clamp(FMath::Min(Coast, CoastF) / FMath::Max(MyEdge, 1.f), 0.f, 1.f), bMyWalled ? 0.f : 1.f - FMath::Clamp(MyEdge / 1500.f, 0.f, 1.f) };
		Sp.MaxSafeFrac = MaxSafeFrac; Sp.DbgKind = LX.Kind; Sp.DbgExit = LX.Dist; Sp.DbgNeed = Need; Sp.DbgCoast = FMath::Square(ZoogiConst::LaunchSpeedForPull(Frac) * KAfter) / (2.f * Decel); Sp.DbgSafe = SafeRun; Sp.DbgMiss = DbgMissRun;
		Sp.DbgLine = Dir;
		Plans.Add(Sp);
	}
	// Angled (cut) shots: aim the ghost-ball contact so the target departs along a chosen line.
	// Oct 15 rim / bridge-aware planner: every departure line is scored by what it really takes to score along it -
	//  - open line / bridge gap: push it past the edge (bridge decks: the whole deck, LaunchExitSpeed at the end);
	//  - face-on wall: the orb has to reach it at [ZoogiRoll.CPU] OrbWallHopSpeed to hop / break it (Frozen rim ice, arches);
	//  - one bank off a wall (simple reflection, restitution measured from the wall's physical material) into such a line.
	// Each candidate line is then checked with the full shooter-safety model, and the line that scores while the shooter's
	// follow-through stays on court wins. Tiers stay decision-only: Easy plans no banks, Normal banks at +350, Hard/Expert +150.
	if (bArtifactMode)
	{
		int32 LastKind = -1; float LastDist = -1.f;
		bool bRiskLine = false; // Oct 15: risk tolerance only on lines that truly score (verified drop / exit-map line)
		auto ExitNeed = [&](const FVector2D& P, float Z, const FVector2D& N, float Rad, float& Extra) -> float
		{
			const FLineExit X = LineExit(P, Z, N, Rad, Arena->DistanceToEdge(P, N));
			LastKind = X.Kind; LastDist = X.Dist;
			Extra = X.Kind == 0 ? X.Dist : X.Kind == 1 ? X.Dist + 150.f : X.Kind == 2 ? X.Dist + (AZoogiArena::OuterOutR > 0.f ? 900.f : 400.f) : 2500.f;
			return X.Need;
		};
		// shoot so the target leaves along N needing NeedT; full shooter-safety model; false = not a usable cut
		auto EvalContact = [&](const FCand& C, const FVector2D& N, float NeedT, float Extra, float Dist, FPlan& Out) -> bool
		{
			// Oct 15 calibration (CPU depart log, Frozen, 40 hits): targets leave ~+1.7 deg toward the shooter's aim
			// (collision throw); aim the contact normal that much the other way ([ZoogiRoll.CPU] CutThrowDeg 1.5)
			FVector2D NAim = N;
			{
				const FVector2D G0 = C.P - N * (ZoogiConst::ZoogiRadius + C.Radius);
				const FVector2D D0 = (G0 - B).GetSafeNormal();
				const float Side = N.X * D0.Y - N.Y * D0.X;
				const float Cut0 = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FMath::Abs(Side), 0.f, 1.f)));
				const float Throw = CutThrowDeg + CutThrowSlope * FMath::Max(0.f, Cut0 - 12.f);
				if (FMath::Abs(Side) > 0.08f) NAim = N.GetRotated(Side > 0.f ? -Throw : Throw);
			}
			const FVector2D Ghost = C.P - NAim * (ZoogiConst::ZoogiRadius + C.Radius);
			const FVector2D ToGhost = Ghost - B;
			const float GDist = ToGhost.Size();
			if (GDist < 1.f) return false;
			const FVector2D Dir = ToGhost / GDist;
			const float CosCut = FVector2D::DotProduct(Dir, NAim);
			if (CosCut < FMath::Cos(FMath::DegreesToRadians(55.f)) || CosCut > FMath::Cos(FMath::DegreesToRadians(4.f))) return false; // not a real cut, or too thin
			float Cost = GDist * 0.5f + Extra - C.Value * 6.f + 20.f + NeedT * 0.35f; // small bias: straight shots are more reliable (Oct 4: 60 -> 20 for variety)
			Cost += (1.f - CosCut) * CutFullBias; // Oct 15: prefer fuller hits ([ZoogiRoll.CPU] CutFullnessBias 500: +~150 at 45 deg)
			if (Blocked(B, Ghost, C.P)) Cost += 1500.f;
			else if (ShotPathBlocked(B, Ghost)) Cost += 1500.f;
			if (Arena->IsPathBlocked(B, Ghost, ZoogiConst::ZoogiRadius - 5.f)) Cost += 1500.f;
			const float Transfer = (1.f + 0.7f) * M1 / (M1 + C.TargetMass) * CosCut * TransferScale;
			const float VIn = NeedT / FMath::Max(Transfer, 0.3f);
			const float V0 = FMath::Sqrt(VIn * VIn + 2.f * Decel * GDist);
			if (V0 > VMax) Cost += 300.f + (V0 - VMax) * 0.5f;
			float Frac = FMath::Clamp(InvertLaunch(FMath::Min(V0, VMax)), 0.3f, 0.97f);
			const float FracNeed = Frac;
			const float VHit = FMath::Sqrt(FMath::Max(0.f, FMath::Square(ZoogiConst::LaunchSpeedForPull(Frac)) - 2.f * Decel * GDist));
			// mass-aware shooter deflection + the same stop model as straight shots
			const FVector2D VAv = Dir - NAim * ((1.f + FollowE) * C.TargetMass / (M1 + C.TargetMass) * CosCut);
			const FVector2D Tang = VAv.GetSafeNormal();
			const float KCut = FMath::Max(ThinKeep, VAv.Size());
			const float VAfter = VHit * KCut;
			const float TEdge = Tang.IsNearlyZero() ? 1e6f : Arena->DistanceToEdge(Ghost, Tang);
			float CutMaxSafe = 1.f, CSafe = -1.f, CMiss = -1.f;
			float RiskP = 0.f; // accepted self-ring-out probability (risk tolerance)
			// expected follow-through from the cut-angle energy split (KCut keeps the ThinKeep worst case); a tier leans toward
			// the expected value as its risk tolerance grows (0.25 -> fully expected)
			const float KExp = FMath::Max(0.05f, VAv.Size());
			// plus the contact-variability spread: accepting probability r of an over-long follow-through = planning with a
			// (1 - RiskSpread * r) smaller keep ([ZoogiRoll.CPU] RiskSpread 1.6, -ZoogiCPURiskSpread=)
			const float RiskHere = bRiskLine ? RiskTol : 0.f;
			const float KRisk = FMath::Lerp(KCut, FMath::Min(KCut, KExp), FMath::Clamp(RiskHere * 4.f, 0.f, 1.f)) * FMath::Max(0.2f, 1.f - RiskSpread * RiskHere);
			if (!Tang.IsNearlyZero())
			{
				float TWall = 1e6f;
				if (bShooterExit) CSafe = SafeRunAlong(Ghost, Tang, TEdge, -120.f, -60.f);
				else
				{
					const float TRun = ShooterRun(Ghost, MeZ, Tang, TEdge, TWall);
					CSafe = HazardRun(Ghost, Tang, PortalRun(Ghost, MeZ, Tang, TRun >= 1e5f ? HopRun(Ghost, Tang, TWall) - 60.f : TRun - 120.f));
				}
				const float VHitMax = FMath::Sqrt(2.f * Decel * FMath::Max(0.f, CSafe)) / FMath::Max(KCut, 0.01f);
				CutMaxSafe = InvertLaunch(FMath::Min(FMath::Sqrt(VHitMax * VHitMax + 2.f * Decel * GDist), VMax * 1.01f));
				if (CutMaxSafe < 0.9f * FracNeed && KRisk < KCut - 0.01f)
				{
					// too soft to score when clamped: accept the tier's risk (only up to what the shot needs)
					const float VHitMaxR = FMath::Sqrt(2.f * Decel * FMath::Max(0.f, CSafe)) / FMath::Max(KRisk, 0.01f);
					const float CutMaxSafeR = InvertLaunch(FMath::Min(FMath::Sqrt(VHitMaxR * VHitMaxR + 2.f * Decel * GDist), VMax * 1.01f));
					const float Cap = FMath::Max(CutMaxSafe, FMath::Min(FracNeed, CutMaxSafeR));
					if (Cap > CutMaxSafe + 0.005f)
					{
						RiskP += RiskHere * FMath::Clamp((Cap - CutMaxSafe) / FMath::Max(CutMaxSafeR - CutMaxSafe, 0.01f), 0.f, 1.f);
						CutMaxSafe = Cap;
					}
				}
				if (VAfter * VAfter / (2.f * Decel) > CSafe && Frac > CutMaxSafe)
				{
					if (CutMaxSafe >= 0.3f && CutMaxSafe >= 0.8f * Frac) Frac = CutMaxSafe; // a slightly softer cut still does it
					else Cost += 900.f;
				}
			}
			{
				// a miss / thin contact rolls on along the aim line
				const float FullRoll = FMath::Square(ZoogiConst::LaunchSpeedForPull(Frac)) / (2.f * Decel);
				float BWall = 1e6f;
				if (bShooterExit) CMiss = SafeRunAlong(B, Dir, Arena->DistanceToEdge(B, Dir), 0.f, 70.f);
				else
				{
					const float BRun0 = ShooterRun(B, MeZ, Dir, Arena->DistanceToEdge(B, Dir), BWall);
					CMiss = HazardRun(B, Dir, PortalRun(B, MeZ, Dir, BRun0 < 1e5f ? BRun0 : HopRun(B, Dir, BWall) + 70.f));
				}
				const float MissSafe0 = InvertLaunch(FMath::Sqrt(2.f * Decel * FMath::Max(0.f, CMiss - 150.f)));
				// chance the aim error misses a cut this thin entirely (uniform error +-E at the target, contact half-width R1+R2)
				const float ErrE = Dist * FMath::Sin(FMath::DegreesToRadians(ErrMaxDeg * AimScale(Dist)));
				const float SinCut = FMath::Sqrt(FMath::Max(0.f, 1.f - CosCut * CosCut));
				const float PMiss = ErrE > 1.f ? FMath::Clamp((ErrE - (ZoogiConst::ZoogiRadius + C.Radius) * (1.f - SinCut)) / (2.f * ErrE), 0.f, 1.f) : 0.f;
				if (bShooterExit && FullRoll > CMiss - 80.f)
				{
					// Oct 15: a thin cut whose miss line leads into a gap / exit: cap the power so a full miss stops short of it
					// (the lost score is priced below), and price the miss chance itself ([ZoogiRoll.CPU] MissExitCost 600)
					static const float MissExitCost = []
					{
						float V = 600.f;
						if (GConfig) GConfig->GetFloat(TEXT("ZoogiRoll.CPU"), TEXT("MissExitCost"), V, GGameIni);
						FParse::Value(FCommandLine::Get(), TEXT("ZoogiCPUMissExitCost="), V);
						return FMath::Max(0.f, V);
					}();
					const float Cap = FMath::Max(MissSafe0, 0.3f);
					if (MissSafe0 < 0.3f) Cost += 900.f;
					Cost += MissExitCost * FMath::Clamp(PMiss + 0.5f * SinCut * FMath::Clamp(GDist / 1500.f, 0.f, 1.f), 0.f, 1.f);
					Frac = FMath::Min(Frac, Cap); CutMaxSafe = FMath::Min(CutMaxSafe, Cap); ++NMissCap;
				}
				else if (FullRoll > CMiss - 80.f && MissSafe0 < 0.9f * FracNeed && PMiss + RiskP <= RiskHere)
				{
					RiskP += PMiss; // a miss is unlikely enough: keep the scoring power
				}
				else if (FullRoll > CMiss - 80.f)
				{
					const float MissSafe = MissSafe0;
					if (MissSafe >= 0.3f && MissSafe >= 0.8f * Frac) { Frac = FMath::Min(Frac, MissSafe); CutMaxSafe = FMath::Min(CutMaxSafe, MissSafe); }
					else if (Dist * FMath::Sin(FMath::DegreesToRadians(ErrMaxDeg)) > 0.5f * (ZoogiConst::ZoogiRadius + C.Radius)) Cost += 650.f;
				}
			}
			if (Frac < FracNeed * 0.9f) Cost += (FracNeed - Frac) * 1500.f; // clamped below what it takes: likely no score
			Cost += RiskP * 900.f; // expected price of the accepted risk (-75 and a wasted turn)
			Out = FPlan{ Cost, Dir, Frac, C.Actor, false, GDist, C.Radius, Tang.IsNearlyZero() ? 0.f : FMath::Clamp((VAfter * VAfter / (2.f * Decel)) / FMath::Max(TEdge, 1.f), 0.f, 1.f), 1.f - FMath::Clamp(Arena->DistanceToEdge(Ghost, Dir) / 1500.f, 0.f, 1.f) };
			Out.DbgRiskP = RiskP; Out.DbgLine = N;
			Out.MaxSafeFrac = CutMaxSafe; Out.DbgCoast = VAfter * VAfter / (2.f * Decel); Out.DbgSafe = CSafe; Out.DbgMiss = CMiss; Out.DbgNeed = NeedT;
			return true;
		};
		// a face-on-or-glancing wall hit along a line: distance (ball centre travel), 2D normal, restitution of the wall
		auto WallHit = [&](const FVector2D& From, float Z, const FVector2D& Dir, float Len, float Rad, FVector2D& Nrm, float& Rest) -> float
		{
			if (!PW) return -1.f;
			FCollisionObjectQueryParams OQ; OQ.AddObjectTypesToQuery(ECC_WorldStatic); OQ.AddObjectTypesToQuery(ECC_WorldDynamic);
			FCollisionQueryParams QP(SCENE_QUERY_STAT(ZoogiCPUBank), false); QP.AddIgnoredActor(Me); QP.bReturnPhysicalMaterial = true;
			TArray<FHitResult> Hits;
			const FVector S(From.X, From.Y, Z + 20.f), E = S + FVector(Dir.X, Dir.Y, 0.f) * Len;
			PW->SweepMultiByObjectType(Hits, S, E, FQuat::Identity, OQ, FCollisionShape::MakeSphere(Rad), QP);
			for (const FHitResult& H : Hits)
			{
				if (H.bStartPenetrating) continue;
				const AActor* A = H.GetActor();
				if (Cast<AZoogiBall>(A) || Cast<AZoogiOrb>(A) || Cast<AZoogiClone>(A)) continue;
				const UPrimitiveComponent* Cm = H.GetComponent();
				if (!Cm || Cm->GetCollisionResponseToChannel(ECC_PhysicsBody) != ECR_Block || FMath::Abs(H.ImpactNormal.Z) > 0.6f) continue;
				Nrm = FVector2D(H.ImpactNormal.X, H.ImpactNormal.Y).GetSafeNormal();
				Rest = H.PhysMaterial.IsValid() ? FMath::Clamp(0.5f * (H.PhysMaterial->Restitution + 0.7f), 0.2f, 0.95f) : BankRest; // combined with the orb's ~0.7
				if (BankRestOverride > 0.f) Rest = BankRestOverride;
				return H.Distance;
			}
			return -1.f;
		};
		const bool bBanks = CPUTier != EZoogiCPUTier::Easy;
		const float BankCost = CPUTier == EZoogiCPUTier::Normal ? 350.f : 150.f;
		for (const FCand& C : Cands)
		{
			const FVector2D D = C.P - B;
			const float Dist = D.Size();
			if (Dist < 150.f) continue;
			const FVector2D Straight = D / Dist;
			const float CZ = C.Actor ? C.Actor->GetActorLocation().Z : MeZ;
			// 1) direct departure lines, +-56 deg in 4 deg steps; rank by need, evaluate the best few with the safety model
			struct FOpt { FVector2D N; float Need; float Extra; float Rank; bool bBank; int32 Kind; float XDist; bool bMapped = false; };
			TArray<FOpt> Opts;
			for (int32 k = -14; k <= 14; ++k)
			{
				if (k == 0) continue; // the straight plan covers it
				const FVector2D N = Straight.GetRotated(k * 4.f);
				float Ex = 0.f;
				const float Nd = ExitNeed(C.P, CZ, N, C.Radius, Ex);
				Opts.Add({ N, Nd, Ex, Nd * (1.f / FMath::Max(0.3f, FMath::Cos(FMath::DegreesToRadians(k * 4.f)))) + Ex, false, LastKind, LastDist });
			}
			// 1b) Oct 15 exit map: aim orbs at the real fall-off exits (first / middle / last ray of each), bonus by reliability
			if (Cast<AZoogiOrb>(C.Actor))
				for (const ZoogiExitMap::FExit& X : ZoogiExitMap::Exits)
				{
					const int32 NP = X.Pts.Num();
					const int32 Idx[3] = { NP / 4, NP / 2, (3 * NP) / 4 };
					for (int32 q = 0; q < 3; ++q)
					{
						if (q > 0 && Idx[q] == Idx[q - 1]) continue;
						const FVector2D To = X.Pts[Idx[q]] - C.P;
						if (To.Size() < 50.f) continue;
						const FVector2D N = To.GetSafeNormal();
						const float CosS = FVector2D::DotProduct(N, Straight);
						if (CosS < FMath::Cos(FMath::DegreesToRadians(56.f))) continue;
						float Ex = 0.f;
						const float Nd = ExitNeed(C.P, CZ, N, C.Radius, Ex);
						if (LastKind > 1) continue; // the line from here doesn't make it (wall / deck in between)
						const float Bonus = ExitMapBonus * X.Rel;
						++NMapOpts;
						Opts.Add({ N, Nd, Ex - Bonus, Nd / FMath::Max(0.3f, CosS) + Ex - Bonus, false, LastKind, LastDist, true });
					}
				}
			// 2) one bank off a wall into a scoring line (orbs only; tier-gated)
			if (bBanks && Cast<AZoogiOrb>(C.Actor) && PW)
			{
				for (int32 k = 0; k < 60; ++k)
				{
					const FVector2D N = FVector2D(1.f, 0.f).GetRotated(k * 6.f);
					if (FVector2D::DotProduct(N, Straight) < 0.5f) continue; // the cue ball must be able to send it this way (<60 deg cut)
					FVector2D Nw; float Rest = BankRest;
					const float Wd = WallHit(C.P, CZ, N, 2200.f, C.Radius * 0.8f, Nw, Rest);
					if (Wd < 60.f) continue;
					const float CosI = -FVector2D::DotProduct(N, Nw);
					if (CosI < 0.15f) continue; // grazing, not a bank
					const FVector2D N2 = (N + Nw * 2.f * CosI).GetSafeNormal();
					const FVector2D Hp = C.P + N * Wd;
					float Ex2 = 0.f;
					const float Need2 = ExitNeed(Hp + N2 * 5.f, CZ, N2, C.Radius, Ex2);
					if (Ex2 >= 2500.f) continue; // a bank into a tall wall is just ping-pong
					const float KB = FMath::Sqrt(Rest * Rest * CosI * CosI + (1.f - CosI * CosI));
					const float V1 = Need2 / FMath::Max(KB, 0.2f);
					const float NeedOrb = FMath::Sqrt(V1 * V1 + 2.f * Decel * Wd);
					Opts.Add({ N, NeedOrb, Ex2 + BankCost + Wd * 0.2f, NeedOrb + Ex2 + BankCost + Wd * 0.2f, true, LastKind, LastDist });
				}
			}
			Opts.Sort([](const FOpt& X, const FOpt& Y) { return X.Rank < Y.Rank; });
			FPlan Best; bool bHave = false;
			int32 NEval = 0;
			for (const FOpt& O : Opts)
			{
				if (NEval >= 6) break;
				FPlan Pl;
				bRiskLine = O.Kind == 0 || O.bMapped;
				if (!EvalContact(C, O.N, O.Need, O.Extra, Dist, Pl)) continue;
				++NEval;
				Pl.bRimBank = O.bBank; Pl.DbgKind = O.Kind; Pl.DbgExit = O.XDist;
				if (!bHave || Pl.Cost < Best.Cost) { Best = Pl; bHave = true; }
			}
			if (bHave) { if (Best.bRimBank) ++NRimBank; Plans.Add(Best); }
		}
	}
	// Oct 14: Crystal Collapse ice walls are bank surfaces too (cards on only: no walls = no extra plans, no RNG draws).
	// Mirror the target across the wall's bounce line (wall face + Zoogi radius), aim at the mirror; the bounce point must
	// land on a live segment, both legs clear, and the hit soft enough not to shatter the segment instead of banking.
	{
		TArray<AZoogiIceWall::FSeg2D> Ice;
		AZoogiIceWall::LiveSegments(GetWorld(), Ice);
		int32 NBank = 0;
		const float Shatter = AZoogiIceWall::Tune().ShatterSpeed;
		for (const AZoogiIceWall::FSeg2D& W : Ice)
		{
			const FVector2D Nw = W.N;
			const FVector2D Ax = W.B - W.A;
			const float SegL = Ax.Size();
			if (SegL < 1.f) continue;
			const FVector2D AxN = Ax / SegL;
			for (const FCand& C : Cands)
			{
				const float SB = FVector2D::DotProduct(B - W.A, Nw), SC = FVector2D::DotProduct(C.P - W.A, Nw);
				if (SB * SC <= 0.f || FMath::Abs(SB) < W.Half + ZoogiConst::ZoogiRadius + 20.f) continue; // same side, room to roll
				const FVector2D Pl = W.A + Nw * (SB > 0.f ? 1.f : -1.f) * (W.Half + ZoogiConst::ZoogiRadius);
				const FVector2D Mir = C.P - Nw * 2.f * FVector2D::DotProduct(C.P - Pl, Nw);
				const FVector2D L = Mir - B;
				const float Den = FVector2D::DotProduct(L, Nw);
				if (FMath::Abs(Den) < 1.f) continue;
				const float T = -FVector2D::DotProduct(B - Pl, Nw) / Den;
				if (T <= 0.f || T >= 1.f) continue;
				const FVector2D X = B + L * T; // ball centre at the bounce
				const float U = FVector2D::DotProduct(X - W.A, AxN);
				if (U < 12.f || U > SegL - 12.f) continue;
				const float Leg1 = FVector2D::Distance(B, X), Leg2 = FVector2D::Distance(X, C.P);
				if (Leg1 < 60.f || Leg2 < 120.f) continue;
				const FVector2D Dir = (X - B) / Leg1, Dir2 = (C.P - X) / Leg2;
				const float Edge = Arena->DistanceToEdge(C.P, Dir2);
				float Cost = (Leg1 + Leg2) * 0.5f + Edge - C.Value * 6.f + 250.f; // banks are harder than a straight line
				if (Blocked(B, X, C.P) || Arena->IsPathBlocked(B, X, ZoogiConst::ZoogiRadius - 5.f)) Cost += 1500.f;
				if (Blocked(X, C.P, C.P) || Arena->IsPathBlocked(X + Dir2 * 5.f, C.P - Dir2 * (ZoogiConst::ZoogiRadius + C.Radius), ZoogiConst::ZoogiRadius - 5.f)) Cost += 1500.f;
				const float Need = FMath::Sqrt(2.f * Decel * (Edge + 250.f));
				const float VIn = Need / FMath::Max((1.f + 0.7f) * M1 / (M1 + C.TargetMass), 0.3f);
				const float VOut = FMath::Sqrt(VIn * VIn + 2.f * Decel * FMath::Max(0.f, Leg2 - ZoogiConst::ZoogiRadius - C.Radius));
				const float V0 = FMath::Sqrt(FMath::Square(VOut / 0.75f) + 2.f * Decel * Leg1); // ~75% kept off the ice
				if (V0 > VMax) Cost += 300.f + (V0 - VMax) * 0.5f;
				const float Frac = FMath::Clamp(InvertLaunch(FMath::Min(V0, VMax)), 0.3f, 0.97f);
				const float VWall = FMath::Sqrt(FMath::Max(0.f, FMath::Square(ZoogiConst::LaunchSpeedForPull(Frac)) - 2.f * Decel * Leg1)) * FMath::Abs(FVector2D::DotProduct(Dir, Nw));
				if (VWall > Shatter * 0.9f) Cost += 800.f; // it would smash through, not bank
				FPlan Bp{ Cost, Dir, Frac, C.Actor, false, Leg1 + Leg2, C.Radius, 0.25f, 1.f - FMath::Clamp(Arena->DistanceToEdge(X, Dir2) / 1500.f, 0.f, 1.f) };
				Bp.bBank = true;
				Plans.Add(Bp);
				++NBank;
			}
		}
		if (Ice.Num()) UE_LOG(LogZoogi, Log, TEXT("CPU icewall: %d live segment(s) as obstacles, %d bank plan(s) for P%d"), Ice.Num(), NBank, ActivePlayer + 1);
	}
	// b124 (Evan: "CPUs should play like a person would and be smarter"): a person goes after the score leader
	if (ZoogiCPUSmart::On())
	{
		int32 Top = -1; for (const AZoogiBall* O : Balls) if (O && O != Me && !O->bOut && !IsAlly(Me, O)) Top = FMath::Max(Top, O->Score);
		for (FPlan& Pl : Plans) if (const AZoogiBall* Tb = Cast<AZoogiBall>(Pl.Actor)) if (Tb->Score >= Top && Tb->Score > Me->Score) Pl.Cost -= 150.f;
	}
	// Pick one of the three cheapest shots so CPU players vary their targets.
	Plans.Sort([](const FPlan& A, const FPlan& Bp) { return A.Cost < Bp.Cost; });
	if (Plans.Num() > 0)
	{
		// Vary among the three cheapest, but never pick a clearly worse (blocked / risky) shot for variety's sake.
		// Oct 14 CPU tiers (ZoogiCPUBrain, decision-making only): Normal = this legacy pick, unchanged (same GameRng draws).
		int32 PickIdx = 0;
		if (CPUTier == EZoogiCPUTier::Normal && !ZoogiCPUSmart::On())
		{
			int32 NPick = 1;
			while (NPick < FMath::Min(3, Plans.Num()) && Plans[NPick].Cost < Plans[0].Cost + 350.f) ++NPick;
			PickIdx = GameRng.RandRange(0, NPick - 1);
		}
		else
		{
			TArray<FZoogiCPUShotOption> Opts;
			for (const FPlan& Pl : Plans) Opts.Add({ Pl.Cost, Pl.Risk, Pl.Exposure });
			// b124: the default (Normal) CPU also looks one move ahead - where its Zoogi ends up and how open it is to the reply
			FZoogiTierRow Row = ZoogiCPU::TierRow(CPUTier);
			if (CPUTier == EZoogiCPUTier::Normal) { Row.Lookahead = 1; Row.Candidates = 3; Row.PickSpread = 220.f; }
			PickIdx = ZoogiCPU::PickShot(Opts, Row, GameRng);
			UE_LOG(LogZoogi, Log, TEXT("CPU tier=%s P%d picked plan %d/%d cost=%.0f risk=%.2f"), ZoogiProgress::TierName(CPUTier), ActivePlayer + 1, PickIdx, Plans.Num(), Plans[PickIdx].Cost, Plans[PickIdx].Risk);
		}
		const FPlan& Pick = Plans[PickIdx];
		if (Pick.bRimBank) UE_LOG(LogZoogi, Log, TEXT("CPU P%d plays a RIM BANK at %s (orb needs %.0f cm/s, cost %.0f)"), ActivePlayer + 1, *GetNameSafe(Pick.Actor), Pick.DbgNeed, Pick.Cost);
		if (Pick.bBank) UE_LOG(LogZoogi, Log, TEXT("CPU icewall: P%d plays a BANK off the ice wall at %s (cost %.0f)"), ActivePlayer + 1, *GetNameSafe(Pick.Actor), Pick.Cost);
		BestDir = Pick.Dir;
		BestFrac = Pick.Frac;
		CPULock = Pick.Actor;
		PickSafeFrac = Pick.MaxSafeFrac;
		CPUPickDist = Pick.Dist;
		ZoogiCPUCheck::Target = Pick.Actor; ZoogiCPUCheck::Line = Pick.DbgLine; ZoogiCPUCheck::Need = Pick.DbgNeed; ZoogiCPUCheck::Exit = Pick.DbgExit; ZoogiCPUCheck::Kind = Pick.DbgKind;
		ZoogiCPUCheck::What = Pick.bStraight ? TEXT("straight") : Pick.bRimBank ? TEXT("rim bank") : Pick.bBank ? TEXT("bank") : TEXT("cut");
		ZoogiCPUCheck::bArmed = false;
		ZoogiCPUCheck::AimDir = Pick.Dir;
		ZoogiCPUCheck::CutDeg = Pick.DbgLine.IsNearlyZero() ? 0.f : FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(Pick.Dir.GetSafeNormal(), Pick.DbgLine.GetSafeNormal()), -1.f, 1.f)));
		if (Pick.DbgSafe >= 0.f) UE_LOG(LogZoogi, Log, TEXT("CPU P%d safety: follow-through ~%.0f cm vs safe run %.0f cm, miss run %.0f cm, max safe %.0f%%; exit kind %d at %.0f cm, target needs %.0f cm/s (%s), accepted risk %.2f of %.2f"), ActivePlayer + 1, Pick.DbgCoast, FMath::Min(Pick.DbgSafe, 99999.f), Pick.DbgMiss, Pick.MaxSafeFrac * 100.f, Pick.DbgKind, Pick.DbgExit, Pick.DbgNeed, Pick.bStraight ? TEXT("straight") : Pick.bRimBank ? TEXT("rim bank") : TEXT("cut"), Pick.DbgRiskP, RiskTol);
		// Rival-only powers: don't waste a charge if the best shot ended up being an orb.
		if (bHuntRivals && !bPowerTest && !Cast<AZoogiBall>(Pick.Actor)) bCPUUsePower = false;
		// Cut variety (Oct 4): about half of the straight shots are played slightly off-centre (6-20 deg contact cut),
		// so CPUs aren't always head-on (and don't crit every powered hit). Aim offset a: Dist * sin(a) = (R1 + R2) * sin(cut).
		if (bArtifactMode && Pick.bStraight && Pick.Dist > 250.f && GameRng.FRand() < 0.5f)
		{
			const float CutDeg = GameRng.FRandRange(6.f, 20.f) * (GameRng.RandRange(0, 1) == 1 ? 1.f : -1.f);
			const float SinA = FMath::Clamp((ZoogiConst::ZoogiRadius + Pick.Radius) * FMath::Sin(FMath::DegreesToRadians(CutDeg)) / Pick.Dist, -0.5f, 0.5f);
			BestDir = BestDir.GetRotated(FMath::RadiansToDegrees(FMath::Asin(SinA)));
			BestFrac = FMath::Min(0.97f, BestFrac / FMath::Sqrt(FMath::Max(0.5f, FMath::Cos(FMath::DegreesToRadians(CutDeg)))));
			CPUPlannedCut = CutDeg;
		}
	}
	// Bolt phases through Zoogis while powered, so the shot won't stop on a rival: keep it short of the edge.
	if (bCPUUsePower && MyPower == EZoogiPower::StaticShock)
	{
		const float Run = Arena->DistanceToEdge(B, BestDir);
		const float Safe = FMath::Sqrt(2.f * Decel * FMath::Max(0.f, Run - 180.f));
		BestFrac = FMath::Min(BestFrac, FMath::Max(0.2f, InvertLaunch(Safe)));
	}
	// Imperfect aim: less control = more error (ZoogiStats.control).
	const float ErrRaw = GameRng.FRandRange(-1.f, 1.f) * (100.f - Me->Def.Control) / 12.f * (CPUTier == EZoogiCPUTier::Normal ? 1.f : ZoogiCPU::AimNoise(ZoogiCPU::TierRow(CPUTier)));
	const float ErrDeg = ErrRaw * AimScale(CPUPickDist); // the picked plan's distance (0 = no plan: unscaled)
	UE_LOG(LogZoogi, Log, TEXT("CPU aim P%d: dist %.0f cm, aim error %+.2f deg (raw %+.2f, long-shot x%.2f) = %.0f cm lateral at the target; miss caps %d, wall rebounds %d (clamped %d)"),
		ActivePlayer + 1, CPUPickDist, ErrDeg, ErrRaw, AimScale(CPUPickDist), CPUPickDist * FMath::Sin(FMath::DegreesToRadians(FMath::Abs(ErrDeg))), NMissCap, NRebound, NRebClamp);
	// Oct 14: Precision (x0.7) / Heavy Roll (x1.2) scale the aim error in card mode (after the GameRng draw: cards-off parity unchanged)
	if (CardsOn()) if (UZoogiCardSubsystem* CardAim = UZoogiCardSubsystem::Get(this)) BestDir = BestDir.GetRotated(ErrDeg * (CardAim->AimErrorMul(ActivePlayer) - 1.f));
	BestDir = BestDir.GetRotated(ErrDeg);
	BestFrac = FMath::Clamp(BestFrac * GameRng.FRandRange(0.96f, 1.04f), 0.25f, 1.f);
	// Oct 15 edge clamp (after the GameRng draws): the cut-variety boost / power jitter never push the follow-through off
	if (BestFrac > PickSafeFrac && PickSafeFrac >= 0.3f)
	{
		UE_LOG(LogZoogi, Log, TEXT("CPU P%d edge clamp: %.0f%% -> %.0f%% (follow-through stays on court)"), ActivePlayer + 1, BestFrac * 100.f, PickSafeFrac * 100.f);
		BestFrac = PickSafeFrac;
	}
	if (NWalled || NRunWalled || NHoles) UE_LOG(LogZoogi, Log, TEXT("CPU P%d wall check: exit lines walled %d/%d (launch exits %d), follow-through lines walled %d/%d, floor holes on shooter lines %d, wall-hop clamps %d, portal lines %d, hazard lines %d/%d, rim-bank plans %d, line exits drop/tall/deck-caught %d/%d/%d, shot paths blocked by props %d, exit-map lines %d; pick %.0f%%"), ActivePlayer + 1, NRunWalled, NRuns, NLaunch, NWalled, NSweeps, NHoles, NHopClamp, NPortalClamp, NHazClamp, Hazards.Num(), NRimBank, NLineDrop, NLineTall, NDeckCatch, NPathProp, NMapOpts, BestFrac * 100.f);
	// Oct 8: Frozen aerial layer: with the battle map props up, a CPU sometimes plays a prop route (rail / halo / bumper) instead.
	// No-op (and no GameRng draw) without the map layout, so every existing mode and test plans exactly as before.
	if (UZoogiBattleStateMachine* BSM = GetWorld()->GetSubsystem<UZoogiBattleStateMachine>())
		if (BSM->PlanCPUProp(ActivePlayer, BestDir, BestFrac, CPULock)) { bCPUUsePower = false; CPUPlannedCut = 0.f; ZoogiCPUCheck::Target = nullptr; } // a clean prop route, no power
	// -ZoogiRockTest: hard straight shot at the nearest standing rock (screenshots of cracking / shattering).
	if (bRockTest && Arena)
	{
		if (AZoogiRock* R = Arena->NearestStandingRock(B))
		{
			BestDir = (FVector2D(R->GetActorLocation()) - B).GetSafeNormal();
			BestFrac = R->GetState() == EZoogiRockState::Intact ? 0.6f : 0.97f; // medium shot cracks, the hard one shatters
			UE_LOG(LogZoogi, Log, TEXT("RockTest: P%d aims at %s at %.0f%%"), ActivePlayer + 1, *R->GetName(), BestFrac * 100.f);
		}
	}
	// Oct 14 playtest fix (cards mode only): Crystal Collapse armed -> aim at the nearest breakable piece in range,
	// and plan the speed the shot will really have after Storm / Heavy Roll (FxModifyShot multiplies it later).
	if (CardsOn()) if (UZoogiCardSubsystem* CardPlan = UZoogiCardSubsystem::Get(this))
	{
		if (AZoogiArenaPiece* Pc = CardPlan->CPUCollapseTarget(Me))
		{
			const FVector2D To = FVector2D(Pc->GetActorLocation()) - B;
			BestDir = To.GetSafeNormal(); CPULock = Pc;
			BestFrac = FMath::Clamp(InvertLaunch(FMath::Sqrt(2.f * Decel * (To.Size() + 350.f))), 0.35f, 0.9f);
			UE_LOG(LogZoogi, Log, TEXT("CPU P%d aims Crystal Collapse at %s (%.0f cm)"), ActivePlayer + 1, *Pc->GetName(), To.Size());
		}
		else if (const int32 Intent = CardPlan->CPUCardIntent(ActivePlayer))
		{
			// fantasy cards want a rival on the line (Storm chain, Frost beam, Precision homing, Steal tether, Heavy boulder,
			// Ember fireballs, Double clone) or a stop on a rival (Titan meteor lands where the shot stops)
			AZoogiBall* Best = nullptr; float BD = 2600.f;
			for (AZoogiBall* O : Balls)
			{
				if (!O || O == Me || O->bOut || O->bKnockedOut || (bComboMode && O->TeamIndex == Me->TeamIndex) || IsAlly(O, Me)) continue; // b166: + story teams
				const float D = FVector::Dist2D(O->BallLocation(), Me->BallLocation());
				if (D < BD) { BD = D; Best = O; }
			}
			if (Best)
			{
				BestDir = (FVector2D(Best->BallLocation()) - B).GetSafeNormal(); CPULock = Best;
				// a miss rolls on past the rival: keep that free roll 400 cm inside the edge (terrain hops on Volcanic)
				const float Run = FMath::Min(BD + (Intent == 2 ? -60.f : 300.f), Arena->DistanceToEdge(B, BestDir) - 400.f);
				BestFrac = FMath::Clamp(InvertLaunch(FMath::Sqrt(2.f * Decel * FMath::Max(0.f, Run))), 0.3f, 0.95f);
				UE_LOG(LogZoogi, Log, TEXT("CPU P%d card plan: %s P%d (%.0f cm)"), ActivePlayer + 1, Intent == 2 ? TEXT("meteor stop on") : TEXT("rival line to"), Best->PlayerIndex + 1, BD);
			}
		}
		const float Mul = CardPlan->ShotMul(ActivePlayer);
		if (Mul > 1.001f)
		{
			const float Was = BestFrac;
			BestFrac = FMath::Clamp(InvertLaunch(ZoogiConst::LaunchSpeedForPull(BestFrac) / Mul), 0.2f, 1.f);
			UE_LOG(LogZoogi, Log, TEXT("CPU P%d card shot x%.2f: plan %.0f%% -> %.0f%%"), ActivePlayer + 1, Mul, Was * 100.f, BestFrac * 100.f);
		}
	}
	if (AActor* RH = ZoogiRaid::HandActor(); RH && ZoogiRaid::Active() && !FParse::Param(FCommandLine::Get(), TEXT("ZoogiRaidOldAI")))
	{	// b154b (Evan: "raid ai teammates should focus on the boss not knocking me out")
		const FVector2D H(RH->GetActorLocation());
		const float HD = FVector2D::Distance(B, H);
		auto AllyInLine = [&](const FVector2D& Dir, float Len) -> const AZoogiBall*
		{
			for (const AZoogiBall* A : Balls)
			{
				if (!A || A == Me || A->bOut || !IsAlly(Me, A)) continue;
				const FVector2D Q = FVector2D(A->BallLocation()) - B;
				const float T = FVector2D::DotProduct(Q, Dir);
				if (T < -20.f || T > Len + 150.f) continue;
				if ((Q - Dir * T).Size() < 2.f * ZoogiConst::ZoogiRadius + 30.f) return A;
			}
			return nullptr;
		};
		const FVector2D D0 = HD > 1.f ? (H - B) / HD : FVector2D(1.f, 0.f);
		const float MaxCut = HD > 1.f ? FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(140.f / HD, 0.f, 1.f))) : 0.f; // still on the 150 cm weak point
		float UseCut = 1e9f;
		for (float Cut : { 0.f, 5.f, -5.f, 10.f, -10.f, 16.f, -16.f, 24.f, -24.f, 32.f, -32.f, 40.f, -40.f })
		{
			if (FMath::Abs(Cut) > FMath::Max(MaxCut, 4.f) && Cut != 0.f) break;
			if (!AllyInLine(D0.GetRotated(Cut), HD)) { UseCut = Cut; break; }
		}
		if (UseCut < 1e8f && HD > 1700.f) UE_LOG(LogZoogi, Log, TEXT("RAID CPU P%d: titan %.0f cm away - too far, goes for orbs (they fly into the titan)"), ActivePlayer + 1, HD); // b269
		if (UseCut < 1e8f && HD <= 1700.f) // b269 (raid playtest: CPUs fired at the weak point from 20-30 m and never reached it)
		{
			BestDir = D0.GetRotated(UseCut); CPULock = RH;
			const float VHit = 1300.f; // b156: ~17 damage (min(20, 6 + v/120)) without carrying on off the rim after the hit
			BestFrac = FMath::Clamp(InvertLaunch(FMath::Sqrt(VHit * VHit + 2.f * Decel * FMath::Max(0.f, HD - 150.f))), 0.35f, 0.85f);
			UE_LOG(LogZoogi, Log, TEXT("RAID CPU P%d -> titan weak point (%.0f cm, cut %+.0f deg, %.0f%%)"), ActivePlayer + 1, HD, UseCut, BestFrac * 100.f);
		}
		else
		{	// every line to the hand runs through a teammate: a soft reposition to the clearest open side
			float BestClear = -1.f; FVector2D BestD = D0;
			for (int32 k = 0; k < 12; ++k)
			{
				const FVector2D Dk = D0.GetRotated(30.f * k);
				if (AllyInLine(Dk, 450.f)) continue;
				const float Clear = Arena ? Arena->DistanceToEdge(B, Dk) : 0.f;
				if (Clear > BestClear) { BestClear = Clear; BestD = Dk; }
			}
			BestDir = BestD; CPULock = nullptr;
			BestFrac = FMath::Clamp(InvertLaunch(FMath::Sqrt(2.f * Decel * FMath::Clamp(BestClear - 500.f, 150.f, 400.f))), 0.2f, 0.45f);
			UE_LOG(LogZoogi, Log, TEXT("RAID CPU P%d: teammates block the titan - repositions (%.0f%%)"), ActivePlayer + 1, BestFrac * 100.f);
		}
		bCPUUsePower = false; CPUPlannedCut = 0.f; // no area powers next to teammates; the aim above is final
	}
	if (ZoogiCPUSim::On() && !bComboMode && !bRockTest && !IsOnLaunchPad(Me) && !Cast<AZoogiArenaPiece>(CPULock.Get()))
	{	// b288 (Evan: "make them properly smart"): test the plan against many simulated shots, scored for this mode's goal
		AActor* Lk = CPULock.Get();
		if (ZoogiCPUSim::Improve(this, Me, BestDir, BestFrac, Lk)) { CPULock = Lk; bCPUUsePower = false; CPUPlannedCut = 0.f; }
	}
	{	// b147a (Evan: "CPU players dodge with the same rules"): out of the boss's red zone
		FVector2D DodgeDir; float DodgeRun = 0.f;
		if (!IsOnLaunchPad(Me) && ZoogiBossAttack::CpuDodge(this, Me, DodgeDir, DodgeRun))
		{
			BestDir = DodgeDir; CPULock = nullptr;
			BestFrac = FMath::Clamp(InvertLaunch(FMath::Sqrt(2.f * Decel * FMath::Max(0.f, DodgeRun))), 0.25f, 0.9f);
		}
	}
	if (IsOnLaunchPad(Me)) { const AZoogiLaunchPad* LP = Arena ? Arena->GetLaunchPad() : nullptr; const FVector T = GetPadLandingPoint(Me->PlayerIndex); const FVector2D To = FVector2D(T) - B; if (!To.IsNearlyZero()) BestDir = To.GetSafeNormal(); } // launch flow: pad launch toward the court
	if (ZoogiDrill::OverrideCPU(this, Me, BestDir, BestFrac)) { CPULock = nullptr; bCPUUsePower = false; CPUPlannedCut = 0.f; } // b373 story drill
	if (bComboMode) ComboPlanCPUForce(BestFrac);
	const float PullLen = BestFrac * ZoogiConst::FullPull / ZoogiConst::DragScale;
	CPUTargetPull = FVector(BestDir.X, BestDir.Y, 0.f) * PullLen;
	Me->AimYaw = FVector(BestDir.X, BestDir.Y, 0.f).Rotation().Yaw;
	UE_LOG(LogZoogi, Log, TEXT("CPU P%d plans %s at %.0f%% (power %s, cut %+.0f deg)"), ActivePlayer + 1, CPULock.IsValid() ? *TargetName(CPULock.Get()) : TEXT("-"), BestFrac * 100.f, bCPUUsePower ? TEXT("yes") : TEXT("no"), CPUPlannedCut);
	bCPUPlanned = true;
}

// ------------------------------------------------------------------ tick

void AZoogiGameMode::TakeShot(const FString& Name)
{
	if (ShotDir.IsEmpty() || ShotsTaken.Contains(Name)) return;
	if (ComboDemo > 0 && !Name.StartsWith(TEXT("cd"))) return; // combo demo runs keep only their own captures
	ShotsTaken.Add(Name);
	const FString Path = FPaths::Combine(ShotDir, FString::Printf(TEXT("%02d_%s.png"), ShotSeq++, *Name));
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	UE_LOG(LogZoogi, Log, TEXT("Screenshot requested: %s"), *Path);
}

void AZoogiGameMode::PlayMusic(const TCHAR* Name)
{
	if (ZoogiUtil::GetMusicVolume() <= 0.001f) { if (MusicComp) { MusicComp->Stop(); MusicComp = nullptr; } CurrentMusic = Name; return; } // Oct 27: music off (SFX only)
	static const bool bOldMusic = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldMusic"));
	if (!bOldMusic)
	{	// b184: only the match themes play now (no old menu / match loops); b185: the menu plays a theme from launch
		if (MusicComp) { MusicComp->Stop(); MusicComp = nullptr; }
		CurrentMusic = Name;
		if (FCString::Strcmp(Name, TEXT("MenuMusic")) == 0) if (UZoogiMusicSubsystem* Mu = UZoogiMusicSubsystem::Get(this)) Mu->PlayMenuTheme();
		return;
	}
	if (CurrentMusic == Name) return;
	CurrentMusic = Name;
	if (MusicComp) { MusicComp->FadeOut(1.0f, 0.f); MusicComp = nullptr; }
	USoundBase* S = ZoogiUtil::LoadSound(Name);
	UE_LOG(LogZoogi, Log, TEXT("Music: %s (%s)"), Name, S ? TEXT("loaded") : TEXT("missing"));
	if (S)
	{
		MusicComp = UGameplayStatics::CreateSound2D(this, S, 0.35f * ZoogiUtil::GetMusicVolume(), 1.f, 0.f, nullptr, false, false);
		if (MusicComp) MusicComp->FadeIn(1.5f, 0.35f);
	}
}

void AZoogiGameMode::TakeShotDelayed(const FString& Name, float Delay)
{
	if (ShotDir.IsEmpty() || ShotsTaken.Contains(Name)) return;
	DelayedShots.Add(Name, Delay);
}

void AZoogiGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ZoogiBrawlC::Tick(this, DeltaSeconds); // b300 BRAWL: GUARD timers + CPU guard / impulse
	ZoogiArenaReact::KOShowTick(this); // b171: -ZoogiKOLine / -ZoogiKOShow test switches
	{	// b172d: a Zoogi wedged under the court (above the fall-out depth, barely moving) for 1.5 s is put back on the court
		static float GStuck[8] = { 0.f };
		const float Fz = Arena ? Arena->GetActorLocation().Z : 0.f;
		for (int32 i = 0; i < Balls.Num() && i < 8; ++i)
		{
			AZoogiBall* Bs = Balls[i];
			if (!Bs || Bs->bOut || Bs->bParked || Phase == EZoogiPhase::Menu || Phase == EZoogiPhase::GameOver || (Arena && Arena->GetTheme() == EZoogiArena::Ancient)) { GStuck[i] = 0.f; continue; }
			const FVector Ls = Bs->BallLocation();
			const bool bUnder = Ls.Z < Fz - 150.f && Ls.Z > ZoogiConst::FallOutZ + 50.f && Bs->GetBallVelocity().Size() < 80.f;
			GStuck[i] = bUnder ? GStuck[i] + DeltaSeconds : 0.f;
			if (GStuck[i] > 1.5f)
			{
				GStuck[i] = 0.f;
				UE_LOG(LogZoogi, Warning, TEXT("RESCUE P%d stuck under the court at (%.0f, %.0f, %.0f) - back on the court"), i + 1, Ls.X, Ls.Y, Ls.Z);
				if (Bs->Sphere) Bs->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector);
				RespawnBall(Bs);
			}
		}
	}
	if (!ZoogiFallGuardData::Off() && !bRoyaleMode && !bComboMode && Arena && Arena->GetTheme() != EZoogiArena::Ancient && Phase != EZoogiPhase::Menu && Phase != EZoogiPhase::GameOver)
	{	// b285: the fall guard (see ZoogiFallGuardData)
		const float Fz = Arena->GetActorLocation().Z;
		static bool bFallTestDone = false; // preview: drop the turn player's Zoogi off the court while it aims (-ZoogiFallTest)
		if (!bFallTestDone && Phase == EZoogiPhase::Aiming && PhaseTime > 1.5f && FParse::Param(FCommandLine::Get(), TEXT("ZoogiFallTest")))
			if (AZoogiBall* Ft = GetActiveBall()) { bFallTestDone = true; Ft->PlaceAt(Arena->GetActorLocation() + FVector(5200.f, 0.f, 300.f), Ft->SpawnYaw); UE_LOG(LogZoogi, Log, TEXT("FALLGUARD test: P%d dropped off the court"), Ft->PlayerIndex + 1); }
		for (AZoogiBall* Bf : Balls)
		{
			if (!Bf || Bf->bOut || Bf->bParked || IsPadAirborne(Bf) || ZoogiEdgeHang::Forced(Bf)) { ZoogiFallGuardData::GFallT.Remove(Bf); continue; }
			const FVector Lf = Bf->BallLocation(), Vf = Bf->GetBallVelocity();
			FHitResult Hf; FCollisionQueryParams Qf(SCENE_QUERY_STAT(ZoogiFallGuard), false, Bf);
			const bool bFloor = GetWorld()->LineTraceSingleByObjectType(Hf, Lf, Lf - FVector(0.f, 0.f, ZoogiConst::ZoogiRadius + 260.f), FCollisionObjectQueryParams(ECC_WorldStatic), Qf);
			float& Tf = ZoogiFallGuardData::GFallT.FindOrAdd(Bf);
			Tf = (Vf.Z < -200.f && !bFloor) ? Tf + DeltaSeconds : 0.f;
			const bool bDeep = Lf.Z < Fz - 300.f;
			if (Phase == EZoogiPhase::Rolling) continue; // rolling: CheckKnockoffs makes it a ring-out
			if (!bDeep && Tf < 0.4f) continue;
			// not rolling (a turn starting, aiming, waiting): back on safe ground now (3: safe-ground check)
			double& Last = ZoogiFallGuardData::GLastSave.FindOrAdd(Bf);
			const double Nw = FPlatformTime::Seconds();
			const bool bAgain = Nw - Last < 6.0; Last = Nw;
			UE_LOG(LogZoogi, Warning, TEXT("FALLGUARD P%d falling in phase %d at (%.0f, %.0f, %.0f), vz %.0f - back on safe ground%s"), Bf->PlayerIndex + 1, (int32)Phase, Lf.X, Lf.Y, Lf.Z, Vf.Z, bAgain ? TEXT(" (court centre - its spot keeps dropping it)") : TEXT(""));
			if (Bf->Sphere) Bf->Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Tf = 0.f;
			if (!bAgain) RespawnBall(Bf);
			else { const FVector P = FindFreeSpot(Arena->GetActorLocation() + FVector(0.f, 0.f, ZoogiConst::ZoogiRadius + 20.f)); Bf->PlaceAt(P, Bf->SpawnYaw); }
			if (UZoogiFunSys* Ff = UZoogiFunSys::Get(this)) Ff->PublicCallout(TEXT("RESCUED!"), TEXT("BACK ON SAFE GROUND"), FLinearColor(0.35f, 0.85f, 1.f), 1.f, 0.8f);
		}
	}
	// Oct 28 (Evan): menus and classic turn to portrait with the phone; Battle Royale / 2v2 stay landscape
	ZoogiOrientation::Allow(Phase == EZoogiPhase::Menu || (!bRoyaleMode && !bComboMode), Phase == EZoogiPhase::Menu ? TEXT("menu") : (bRoyaleMode ? TEXT("battle royale") : (bComboMode ? TEXT("2v2") : TEXT("classic"))));
	for (auto It = DelayedShots.CreateIterator(); It; ++It)
	{
		It.Value() -= DeltaSeconds;
		if (It.Value() <= 0.f) { TakeShot(It.Key()); It.RemoveCurrent(); }
	}
	// -ZoogiStarCloseup (capture runs only): close-up of a live gold star orb driven from the screenshot sequence itself
	// (orbs are respawned per stage, so per-orb timers die). Holds a camera for ~1.4 s and queues two named shots.
	if (!ShotDir.IsEmpty() && FParse::Param(FCommandLine::Get(), TEXT("ZoogiStarCloseup")))
	{
		static int32 StarShots = 0; static float StarHold = 0.f; static float StarNext = 9.f;
		static TWeakObjectPtr<ACameraActor> StarCam; static TWeakObjectPtr<AActor> StarPrev;
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		if (StarHold > 0.f)
		{
			StarHold -= DeltaSeconds;
			if (PC && StarCam.IsValid() && StarHold > 0.f) PC->SetViewTarget(StarCam.Get());
			if (StarHold <= 0.f) { if (PC && StarPrev.IsValid()) PC->SetViewTarget(StarPrev.Get()); if (StarCam.IsValid()) StarCam->Destroy(); }
		}
		else if (StarShots < 2 && Clock > StarNext && PC)
		{
			AZoogiOrb* Star = nullptr;
			for (AZoogiOrb* O : Orbs) if (IsValid(O) && O->bStar && !O->bOut) { Star = O; break; }
			if (Star)
			{
				const FVector L = Star->OrbLocation();
				const FVector Eye = L + FVector(-3.2f, -1.6f, 2.0f) * ZoogiConst::OrbRadius;
				StarCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (L - Eye).Rotation());
				if (StarCam.IsValid())
				{
					StarPrev = PC->GetViewTarget(); PC->SetViewTarget(StarCam.Get()); StarHold = 1.4f;
					TakeShotDelayed(FString::Printf(TEXT("orb_star_close_%d_a"), StarShots), 0.5f);
					TakeShotDelayed(FString::Printf(TEXT("orb_star_close_%d_b"), StarShots), 0.9f);
					UE_LOG(LogZoogi, Log, TEXT("ZOOGI_STAR_CLOSEUP shot %d on %s at clock %.1f"), StarShots, *Star->GetName(), Clock);
					++StarShots; StarNext = Clock + 20.f;
				}
			}
			else { StarNext = Clock + 2.f; UE_LOG(LogZoogi, Log, TEXT("ZOOGI_STAR_CLOSEUP no live star orb at clock %.1f (orbs=%d)"), Clock, Orbs.Num()); }
		}
	}	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	Clock += DeltaSeconds;
	if (ClimaxLeft > 0.f)
	{
		ClimaxLeft -= DeltaSeconds;
		if (ClimaxLeft <= 0.f) { ClimaxLeft = 0.f; LandClimax(); }
	}
	PhaseTime += Dt;
	BannerTime += Dt;
	for (FZoogiPopup& P : Popups) P.Age += Dt;
	BigAge += Dt;
	for (FZoogiFlyer& F : Flyers) F.Age += Dt;
	Flyers.RemoveAll([](const FZoogiFlyer& F) { return F.Age > 1.2f; });
	for (FZoogiFeedItem& F : Feed) F.Age += Dt;
	Feed.RemoveAll([](const FZoogiFeedItem& F) { return F.Age > 6.f; });
	Popups.RemoveAll([](const FZoogiPopup& P) { return P.Age > 2.6f; });
	ZoogiScoringUI::Tick(Dt);

	if (bAuto && bMenuShot && Phase == EZoogiPhase::Menu)
	{
		if (Clock > 4.f) TakeShot(TEXT("menu"));
		if (Clock > 5.5f) StartMatch();
	}
	if (QuitAfter > 0.f && Clock > QuitAfter)
	{
		QuitAfter = 0.f;
		UE_LOG(LogZoogi, Log, TEXT("ZoogiQuit reached (%.0f s), quitting"), Clock);
		UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
		HardQuitAt = FPlatformTime::Seconds() + 5.0;
	}
	// Automation safety net: if the polite quit didn't take, force the exit.
	if (HardQuitAt > 0.0 && FPlatformTime::Seconds() > HardQuitAt)
	{
		HardQuitAt = 0.0;
		UE_LOG(LogZoogi, Warning, TEXT("Quit did not complete, forcing exit"));
		FPlatformMisc::RequestExit(false);
	}

	// Battle Royale: real time, no turns - its own tick replaces the turn / settle / resolve flow below while the fight is on
	if (bRoyaleMode && Royale.Step != EZoogiRoyaleStep::Off && (Phase == EZoogiPhase::Rolling || Phase == EZoogiPhase::GameOver)) { RoyaleTick(Dt); if (Phase == EZoogiPhase::Rolling) return; }
	if (bComboMode && (Phase == EZoogiPhase::Aiming || Phase == EZoogiPhase::Rolling || Phase == EZoogiPhase::Resolving)) ComboTick(Dt);
	if (bDamageShots) TickDamageShots(Dt);
	if (bLaunchFlow && !bRoyaleMode && Phase != EZoogiPhase::Menu) TickLaunchFlow(Dt);
	if (Phase != EZoogiPhase::Menu && FrozenRoamOn()) TickFrozenRoam(Dt); // Oct 27: outer-ring roll / bridge launch
	if (Phase == EZoogiPhase::DropIntro) TickDropIntro(Dt);
	// Oct 30 -ZoogiP5ResultsTest (P5 brief step 3 proofs): end the match ~20 s in with a spread of test scores -> the results screen
	// (-ZoogiP5ResultsLose: P3 takes it, so the local player sees DEFEAT)
	if (Phase == EZoogiPhase::Aiming && Clock > 20.f && Balls.Num() > 0)
	{
		static const bool bP5Res = FParse::Param(FCommandLine::Get(), TEXT("ZoogiP5ResultsTest"));
		static bool bP5ResDone = false;
		if (bP5Res && !bP5ResDone)
		{
			bP5ResDone = true;
			const int32 Top = FParse::Param(FCommandLine::Get(), TEXT("ZoogiP5ResultsLose")) ? FMath::Min(2, Balls.Num() - 1) : 0;
			static const int32 Pts[] = { 1840, 1260, 930, 520 };
			int32 Next = 1;
			for (int32 i = 0; i < Balls.Num(); ++i) if (Balls[i]) Balls[i]->Score += (i == Top) ? Pts[0] : Pts[FMath::Min(Next++, 3)];
			if (bComboMode) { ComboWinner = TeamOfIndex(Top); bComboMatchOver = true; ComboOverReason = TEXT("Test finish"); }
			UE_LOG(LogZoogi, Log, TEXT("P5 results test: finishing the match now (P%d on top)"), Top + 1);
			FinishGame();
			return;
		}
	}
	// Oct 30 -ZoogiStoryTest: the scripted story battle ends ~14 s in (P1 on top; -ZoogiStoryLose: P2)
	if (Phase == EZoogiPhase::Aiming && Balls.Num() > 1 && ZoogiStory::TestWantsFinish())
	{
		const int32 Top = FParse::Param(FCommandLine::Get(), TEXT("ZoogiStoryLose")) ? (bComboMode ? 2 : 1) : 0;
		if (Balls.IsValidIndex(Top) && Balls[Top]) Balls[Top]->Score += 1500;
		if (bComboMode) { ComboWinner = TeamOfIndex(Top); bComboMatchOver = true; ComboOverReason = TEXT("Story test finish"); }
		FinishGame();
		return;
	}
	if (bAutoJumpPending && Phase == EZoogiPhase::Aiming && PhaseTime > 1.1f) { bAutoJumpPending = false; AutoJumpIn(); } // Oct 30: outer ring safety net
	TickHaloPads();
	if (UZoogiFunSys* FunR = UZoogiFunSys::Get(this)) if (FunR->IsReplaying()) return; // build 23 #10: the highlight replay owns the bodies
	switch (Phase)
	{
	case EZoogiPhase::Forming:
		if (GZoogiLoadHold)
		{	// b207: the loading screen holds the match; the tap starts the stage forming (and Dracoria's fly-in after it)
			ZoogiLoadScreen::Tick(this, FApp::GetDeltaTime());
			if (ZoogiLoadScreen::Holding()) { PhaseTime = 0.f; break; }
			GZoogiLoadHold = false;
			if (!BeginStageForming(false)) { if (!FrozenRoamOn()) AZoogiSpawnElevator::PlayAll(this); BeginDropIntro(); }
			break;
		}
		if (bFormShots) TickFormShots();
		// spawn elevators rise over the last ~1.25 s of the stage intro (wide forming camera), landing as the first turn starts
		if (!bElevatorsPlayed && FormPass == 0 && Arena && Arena->Forming && PhaseTime >= Arena->Forming->GetLength() * FormTimeScale - 1.25f) { bElevatorsPlayed = true; AZoogiSpawnElevator::PlayAll(this); } // t782u: elevators even when launch flow on
		if ((!Arena || !Arena->IsForming()) && ZoogiDragon::IntroHold()) break; // b178h: Dracoria's fly-in plays before the first turn
		if (!Arena || !Arena->IsForming())
		{
			UE_LOG(LogZoogi, Log, TEXT("STAGE FORMED after %.2f s: colliders live, first turn"), PhaseTime);
			if (bFormShots && FormPass == 0)
			{
				TakeShot(TEXT("form_99_settled"));
				// Second pass: replay the forming with the camera on the hub pillars rising through the floor.
				FormPass = 1;
				FormCamMode = 1;
				FormShotIdx = 0;
				Arena->BeginForming(FormTimeScale);
				break;
			}
			if (bFormShots) TakeShot(TEXT("pillar_99_settled"));
			FormCamMode = 0;
			if (bFormingCombo) ComboBeginTeamTurn(0); else BeginDropIntro(); // t782u: DropIntro off by default -> elevator handoff / opening
			if (!bElevatorsPlayed) { bElevatorsPlayed = true; AZoogiSpawnElevator::PlayAll(this); } // t782u: elevators even when launch flow on (forming skipped early)
		}
		break;
	case EZoogiPhase::Aiming:
	{
		if (AZoogiObstacle::bOrbTestHold) break; // -ZoogiR2OrbTest: turn flow held while the scripted pocket-orb runs play
		{	// b90e (Evan: "orbs shot off the arena by Water Cannon count as a score for that turn player"): a skill cast while aiming
			// can knock orbs off before the launch - score them now (credited to the caster) instead of waiting for the roll
			bool bSkillOut = false;
			for (AZoogiOrb* O : Orbs) if (O && !O->bOut && Balls.IsValidIndex(O->LastHitBy) && AZoogiArena::IsRingOut(O->OrbLocation())) bSkillOut = true;
			for (AZoogiBall* Bk : Balls) if (Bk && !Bk->bOut && Bk != GetActiveBall() && Balls.IsValidIndex(Bk->LastHitPlayer) && (AZoogiArena::IsRingOut(Bk->BallLocation()) || ZoogiArenaReact::FallOut(this, Bk->BallLocation()))) bSkillOut = true; // b179: a rival a skill / item threw off scores now as a KNOCKOUT
			if (bSkillOut) { CheckKnockoffs(); if (Ledger.Num() > 0) { int32 Sk = 0, Kk = 0; CommitLedger(Sk, Kk); } }
		}
		AZoogiBall* Ball = GetActiveBall();
		if (bCPUPlanDeferred && Ball && Ball->bCPU && (AllAtRest() || PhaseTime > 1.2f))
		{
			bCPUPlanDeferred = false;
			PlanCPUShot();
			if (Stage == EZoogiStage::Battle) StepTime = 0.f;
			UE_LOG(LogZoogi, Log, TEXT("CPU plan after the drift settled (%.2f s into the turn)"), PhaseTime);
		}
		if (Ball && Ball->bCPU && bCPUPlanned && !bArtifactMode) CPUPowerTick();
		TickStages(Dt);
		TickArtifacts(Dt);
		break;
	}
	case EZoogiPhase::Resolving:
	{
		TickArtifacts(Dt);
		CheckKnockoffs(); // something still falling after a timeout: commit it too
		if (Ledger.Num() > 0) { int32 S = 0, K = 0; CommitLedger(S, K); }
		TickStages(Dt);
		break;
	}
	case EZoogiPhase::Rolling:
	{
		StageTime += Dt;
		StepTime += Dt;
		TickPowers(Dt);
		TickArtifacts(Dt);
		if (!bArtifactMode) CPUPowerTick();
		CheckKnockoffs();
		if (ShotClock >= 0.f)
		{
			ShotClock += Dt;
			if (ShotsFired <= 4 && StepTime > 2.8f) TakeShot(FString::Printf(TEXT("s%d_5_rolling"), ShotsFired));
			if (ShotsFired <= 6 && ShotClock > 0.9f) TakeShot(FString::Printf(TEXT("follow_shot%d"), ShotsFired));
			if (ShotsFired <= 3 && ShotClock > 3.2f) TakeShot(FString::Printf(TEXT("follow_late_shot%d"), ShotsFired));
		}
		// Oct 15 CPU departure capture (log only)
		if (ZoogiCPUCheck::bArmed)
			if (AZoogiOrb* TO = Cast<AZoogiOrb>(ZoogiCPUCheck::Target.Get()))
				if (TO->Sphere && !TO->bOut)
				{
					const FVector V3 = TO->Sphere->GetPhysicsLinearVelocity();
					const FVector2D V2(V3.X, V3.Y);
					if (ZoogiCPUCheck::DepT0 < 0.f)
					{
						if (V2.Size() > 40.f) { ZoogiCPUCheck::DepT0 = PhaseTime; ZoogiCPUCheck::HitSpeed = ZoogiCPUCheck::PrevShooterSpeed; }
						else if (AZoogiBall* Sh = GetActiveBall()) { const FVector SV = Sh->GetBallVelocity(); ZoogiCPUCheck::PrevShooterSpeed = FVector2D(SV.X, SV.Y).Size(); }
					}
					if (ZoogiCPUCheck::DepT0 >= 0.f && PhaseTime - ZoogiCPUCheck::DepT0 <= 0.12f && V2.Size() > ZoogiCPUCheck::DepSpeed)
					{
						ZoogiCPUCheck::DepSpeed = V2.Size(); ZoogiCPUCheck::DepDir = V2.GetSafeNormal();
					}
				}
		// Oct 15 (Evan: no stalls) soft settle, [ZoogiRoll.Resolve]: after SoftBrakeStart (6 s) every rolling body gets an
		// extra planar brake ramping to SoftBrakeDecel (700 cm/s^2) over SoftBrakeRamp (3 s) - long ice ricochets die out
		// instead of hitting the 12 s timeout; and when every body is below SlowSettleSpeed (60 cm/s) for SlowSettleTime
		// (0.5 s) after SlowSettleAfter (3 s) the turn resolves (crawling orbs no longer hold it). Cmdline -ZoogiSoftBrake=<start>, 0 = off
		{
			static float SBStart = 6.f, SBDecel = 700.f, SBRamp = 3.f, SSSpeed = 60.f, SSTime = 0.5f, SSAfter = 3.f;
			static bool bSBInit = false;
			if (!bSBInit)
			{
				bSBInit = true;
				if (GConfig)
				{
					const TCHAR* Sec = TEXT("ZoogiRoll.Resolve");
					GConfig->GetFloat(Sec, TEXT("SoftBrakeStart"), SBStart, GGameIni); GConfig->GetFloat(Sec, TEXT("SoftBrakeDecel"), SBDecel, GGameIni);
					GConfig->GetFloat(Sec, TEXT("SoftBrakeRamp"), SBRamp, GGameIni); GConfig->GetFloat(Sec, TEXT("SlowSettleSpeed"), SSSpeed, GGameIni);
					GConfig->GetFloat(Sec, TEXT("SlowSettleTime"), SSTime, GGameIni); GConfig->GetFloat(Sec, TEXT("SlowSettleAfter"), SSAfter, GGameIni);
				}
				FParse::Value(FCommandLine::Get(), TEXT("ZoogiSoftBrake="), SBStart);
				UE_LOG(LogZoogi, Log, TEXT("SETTLE tune: soft brake from %.1f s to %.0f cm/s^2 over %.1f s; slow settle below %.0f cm/s for %.1f s after %.1f s"), SBStart, SBDecel, SBRamp, SSSpeed, SSTime, SSAfter);
			}
			static float SlowFor = 0.f; static bool bSBLogged = false; static float LastPT = 0.f; static float SlowSettledAt = -1.f;
			if (PhaseTime < LastPT || PhaseTime <= Dt * 1.5f) { SlowFor = 0.f; bSBLogged = false; SlowSettledAt = -1.f; }
			LastPT = PhaseTime;
			const bool bPowersBusy = PullLeft > 0.f || RicochetTimer >= 0.f;
			if (false && SBStart > 0.f && PhaseTime > SBStart && !bPowersBusy) // Oct 24 (Evan): soft brake removed - bodies decelerate by physics only
			{
				const float Extra = SBDecel * FMath::Clamp((PhaseTime - SBStart) / FMath::Max(SBRamp, 0.1f), 0.f, 1.f) * Dt;
				if (!bSBLogged) { bSBLogged = true; UE_LOG(LogZoogi, Log, TEXT("SETTLE soft brake on at %.1f s"), PhaseTime); }
				auto Brake = [Extra](UPrimitiveComponent* S)
				{
					if (!S || !S->IsSimulatingPhysics()) return;
					const FVector V = S->GetPhysicsLinearVelocity();
					const FVector2D P(V.X, V.Y);
					const float Sp = P.Size();
					if (Sp < 1.f) return;
					const FVector2D N = P * (FMath::Max(0.f, Sp - Extra) / Sp);
					S->SetPhysicsLinearVelocity(FVector(N.X, N.Y, V.Z));
				};
				for (AZoogiBall* Bb : Balls) if (Bb && !Bb->bOut) Brake(Bb->Sphere);
				for (AZoogiOrb* Oo : Orbs) if (Oo && !Oo->bOut) Brake(Oo->Sphere);
			}
			if (SSAfter > 0.f && PhaseTime > SSAfter && !bPowersBusy && Phase == EZoogiPhase::Rolling && SlowFor > -1.f)
			{
				float MaxSp = 0.f;
				for (AZoogiBall* Bb : Balls) if (Bb && !Bb->bOut) MaxSp = FMath::Max(MaxSp, Bb->GetBallVelocity().Size());
				for (AZoogiOrb* Oo : Orbs) if (Oo && !Oo->bOut && Oo->Sphere) MaxSp = FMath::Max(MaxSp, Oo->Sphere->GetPhysicsLinearVelocity().Size());
				for (const AZoogiClone* Cc : Clones) if (IsValid(Cc)) MaxSp = 1e6f;
				SlowFor = MaxSp < SSSpeed ? SlowFor + Dt : 0.f;
				if (SlowFor >= SSTime && !AllAtRest())
				{
					UE_LOG(LogZoogi, Log, TEXT("SETTLE slow settle at %.1f s (all bodies below %.0f cm/s for %.1f s)"), PhaseTime, SSSpeed, SSTime);
					// Oct 24 (Evan): no velocity zeroing on slow settle - bodies keep rolling
					SlowFor = -2.f; // once per turn; the normal at-rest path resolves next frames
					SlowSettledAt = PhaseTime;
				}
			}
			// still not "at rest" 1 s after the slow settle (e.g. a body parked in a power state): resolve like the timeout
			if (SlowSettledAt >= 0.f && PhaseTime - SlowSettledAt > 1.f && Phase == EZoogiPhase::Rolling)
			{
				UZoogiAnimeSubsystem* AnimeS = GetWorld()->GetSubsystem<UZoogiAnimeSubsystem>();
				if (!(AnimeS && AnimeS->IsBusy()) && !ZoogiEdgeHang::Active() && !AllAtRest())
				{
					UE_LOG(LogZoogi, Log, TEXT("SETTLE forced resolve at %.1f s (slow-settled at %.1f s, bodies not at rest)"), PhaseTime, SlowSettledAt);
					SlowSettledAt = -1.f;
					// Oct 24 (Evan): no velocity zeroing on forced resolve - bodies keep rolling
					EndPowers();
					PullLeft = 0.f;
					CheckKnockoffs();
					SetStage(EZoogiStage::Resolve);
				}
			}
		}
		// Oct 29 night (Evan, build 23 #1): call the turn as soon as nothing is fast and nothing is heading over an edge -
		// slow bodies finish rolling while the next player aims (each body's stopping point from its speed and the floor's
		// rolling decel must stay on the court). -ZoogiNoEarlySettle = old wait-for-rest.
		{
			static const bool bEarlyOn = !FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoEarlySettle"));
			static float EarlyFor = 0.f;
			if (PhaseTime <= Dt * 1.5f) EarlyFor = 0.f;
			UZoogiAnimeSubsystem* AnE = GetWorld()->GetSubsystem<UZoogiAnimeSubsystem>();
			const bool bBusyE = PullLeft > 0.f || RicochetTimer >= 0.f || Clones.Num() > 0 || (AnE && AnE->IsBusy()) || ClimaxLeft > 0.f || ZoogiEdgeHang::Active() || ZoogiBossAttack::Hold(this) || ZoogiGattling::Active() || ZoogiReactChain::ShowOn(); // b436 // b146: the boss attack lands first; b195: a mid-roll SHOWTIME finishes first
			if (bEarlyOn && !bComboMode && Phase == EZoogiPhase::Rolling && PhaseTime > 1.4f && !bBusyE && RoamState == EZoogiRoamState::None && !AllAtRest())
			{
				const float Dec = FMath::Max(Arena ? Arena->GetRollingDecel() : ZoogiConst::RollingDecel, 40.f);
				bool bSafe = true;
				float MaxSp = 0.f;
				auto Check = [&](const FVector& L, const FVector& V, float R)
				{
					const FVector2D V2(V.X, V.Y);
					const float Sp = V2.Size();
					MaxSp = FMath::Max(MaxSp, Sp);
					if (Sp > 130.f || FMath::Abs(V.Z) > 120.f) { bSafe = false; return; }
					if (Sp < 5.f) return;
					const FVector2D E = FVector2D(L.X, L.Y) + V2 / Sp * (Sp * Sp / (2.f * Dec) + R);
					if ((Arena && Arena->IsOffCourt(E)) || AZoogiArena::IsRingOut(FVector(E.X, E.Y, L.Z))) bSafe = false;
				};
				for (AZoogiBall* Bb : Balls) if (Bb && !Bb->bOut && !Bb->bParked && !IsOnLaunchPad(Bb) && bSafe) Check(Bb->BallLocation(), Bb->GetBallVelocity(), ZoogiConst::ZoogiRadius);
				for (AZoogiOrb* Oo : Orbs) if (Oo && !Oo->bOut && Oo->Sphere && bSafe) Check(Oo->OrbLocation(), Oo->Sphere->GetPhysicsLinearVelocity(), ZoogiConst::OrbRadius);
				EarlyFor = bSafe ? EarlyFor + Dt : 0.f;
				if (EarlyFor >= 0.3f)
				{
					UE_LOG(LogZoogi, Log, TEXT("SETTLE early turn end at %.1f s (fastest body %.0f cm/s, every stopping point on the court)"), PhaseTime, MaxSp);
					EarlyFor = 0.f;
					CheckKnockoffs();
					SetStage(EZoogiStage::Resolve);
				}
			}
			else EarlyFor = 0.f;
		}
		if (Phase == EZoogiPhase::Rolling)
		{
			UZoogiAnimeSubsystem* Anime = GetWorld()->GetSubsystem<UZoogiAnimeSubsystem>();
			const bool bBusy = (Anime && Anime->IsBusy()) || ZoogiEdgeHang::Active() || ZoogiBossAttack::Hold(this) || ZoogiGattling::Active() || ZoogiReactChain::ShowOn(); // b436 // b195: + a mid-roll SHOWTIME; b58: never resolve mid edge hang; b146: nor before / during the boss attack
			if (PhaseTime > 0.25f && AllAtRest() && !bBusy)
			{
				SettleTimer += Dt;
				if (SettleTimer >= ZoogiStageTune::SettleTime) SetStage(EZoogiStage::Resolve);
			}
			else
			{
				SettleTimer = 0.f;
			}
			if (Phase == EZoogiPhase::Rolling && PhaseTime > ZoogiStageTune::ResolveTimeout && !bBusy)
			{
				// Timeout: stop everything where it is, then Resolve (final positions are what you see).
				UE_LOG(LogZoogi, Log, TEXT("Resolve timeout after %.1f s: stopping all bodies"), PhaseTime);
				// Oct 24 (Evan): no velocity zeroing on timeout - bodies keep rolling
				EndPowers();
				PullLeft = 0.f;
				CheckKnockoffs();
				SetStage(EZoogiStage::Resolve);
			}
		}
		break;
	}
	case EZoogiPhase::GameOver:
		if (PhaseTime > 1.5f) TakeShot(TEXT("gameover"));
		if (bAuto && PhaseTime > (FParse::Param(FCommandLine::Get(), TEXT("ZoogiP5ResultsTest")) ? 9.f : 4.f) && HardQuitAt <= 0.0)
		{
			UE_LOG(LogZoogi, Log, TEXT("Auto match over, quitting"));
			UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
			HardQuitAt = FPlatformTime::Seconds() + 5.0;
		}
		break;
	default:
		break;
	}
}

void AZoogiGameMode::OnRockEvent(AZoogiRock* Rock, bool bShattered, AZoogiBall* By, const FVector& PopupAt)
{
	AddPopup(bShattered ? TEXT("SHATTERED!") : TEXT("CRACK!"), PopupAt, bShattered ? FLinearColor(1.f, 0.8f, 0.5f) : FLinearColor(0.85f, 0.7f, 0.5f));
	// b57 (Evan): no screen shatter for rocks - the shatter is only the transition into an anime cut-in
	if (By) AddFeed(FString::Printf(TEXT("P%d %s  %s a rock"), By->PlayerIndex + 1, *By->Def.Name, bShattered ? TEXT("shattered") : TEXT("cracked")), FLinearColor(0.75f, 0.6f, 0.42f));
	if (bShattered) { TakeShotDelayed(TEXT("rock_shatter"), 0.12f); TakeShotDelayed(TEXT("rock_shatter_after"), 1.1f); TakeShotDelayed(TEXT("rock_rubble"), 3.4f); }
	else { TakeShotDelayed(TEXT("rock_crack"), 0.1f); TakeShotDelayed(TEXT("rock_crack_after"), 0.9f); }
}

void AZoogiGameMode::DuckMusic(float Seconds)
{
	if (NotifyMatchEvent(EZoogiMatchEvent::Duck, -1, Seconds) || !MusicComp) return;
	MusicComp->AdjustVolume(0.05f, 0.6f); // ~-4.4 dB duck under big hits (team brief: duck 3-6 dB, never mute; full silence is saved for one climax)
	FTimerHandle H;
	TWeakObjectPtr<UAudioComponent> M = MusicComp;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([M]() { if (M.IsValid()) M->AdjustVolume(0.6f, 1.f); }), Seconds, false);
}




// b273 PARTY: one more orb (ORB STORM rain, TRICK COURSE reset)
AZoogiOrb* AZoogiGameMode::PublicSpawnOrb(const FVector& L, bool bStar)
{
	UWorld* W = GetWorld(); if (!W) return nullptr;
	const float Decel = Arena ? Arena->GetRollingDecel() : ZoogiConst::RollingDecel;
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZoogiOrb* O = W->SpawnActor<AZoogiOrb>(AZoogiOrb::StaticClass(), FTransform(L), SP);
	if (O) { O->InitOrb(OrbPM, Decel); if (bStar) O->MakeStar(); Orbs.Add(O); }
	return O;
}
