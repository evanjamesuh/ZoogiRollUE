import io
P = 'Private/ZoogiStoryMode.inl'
s = io.open(P, encoding='utf-8', newline='').read(); nl = '\r\n' if '\r\n' in s else '\n'; s = s.replace('\r\n', '\n')
def rep(a, b):
    global s
    assert s.count(a) == 1, (a[:80], s.count(a)); s = s.replace(a, b, 1)

STORM = r'''	// ---- b435 (Evan Dec 4: "During this part of the story darken the light and show dark tornadoes ... for the background, not in the game
	// but like you're selecting"): the Chapter 7 (THE MEADOW STORM) map screen - the arena behind it goes dark and stormy (dim purple-grey
	// sun, low sky light, thick fog), three dark tornadoes twist on the horizon and a storm wind blows. Back to normal off the map.
	// -ZoogiNoStormMap = off.
	struct FStormMood
	{
		bool bOn = false; TWeakObjectPtr<AActor> Arena; float SunI = 0.f, SkyI = 0.f, FogD = 0.f; FLinearColor SunC = FLinearColor::White, FogC = FLinearColor::White;
		TArray<TWeakObjectPtr<AActor>> Twisters; TArray<float> Spin, Phase, Orbit; float T = 0.f; TWeakObjectPtr<UAudioComponent> Wind; float Bolt = -1.f;
	};
	static FStormMood GStorm;
	static bool StormChapter() { return GDB.Chapters.IsValidIndex(GS.Chapter) && GDB.Chapters[GS.Chapter].Id == TEXT("ch7"); }
	static void StormMood(bool bWant, float Dt)
	{
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoStormMap"));
		AZoogiGameMode* G = GM(); AZoogiArena* Ar = G ? G->Arena.Get() : nullptr;
		if (bOff) bWant = false;
		if (GStorm.bOn && (!bWant || GStorm.Arena.Get() != Ar))
		{	// back to the normal light
			if (AZoogiArena* Old = Cast<AZoogiArena>(GStorm.Arena.Get()))
			{
				if (Old->Sun) { Old->Sun->SetIntensity(GStorm.SunI); Old->Sun->SetLightColor(GStorm.SunC); }
				if (Old->SkyLight) Old->SkyLight->SetIntensity(GStorm.SkyI);
				if (Old->Fog) { Old->Fog->SetFogDensity(GStorm.FogD); Old->Fog->SetFogInscatteringColor(GStorm.FogC); }
			}
			for (const TWeakObjectPtr<AActor>& Tw : GStorm.Twisters) if (AActor* X = Tw.Get()) X->Destroy();
			if (UAudioComponent* Wc = GStorm.Wind.Get()) Wc->FadeOut(0.8f, 0.f);
			GStorm = FStormMood();
			UE_LOG(LogZoogi, Log, TEXT("STORY storm map: off"));
		}
		if (!bWant || !Ar || !Ar->GetWorld()) return;
		UWorld* W = Ar->GetWorld();
		if (!GStorm.bOn)
		{
			GStorm.bOn = true; GStorm.Arena = Ar; GStorm.T = 0.f;
			if (Ar->Sun) { GStorm.SunI = Ar->Sun->Intensity; GStorm.SunC = Ar->Sun->GetLightColor(); Ar->Sun->SetIntensity(GStorm.SunI * 0.22f); Ar->Sun->SetLightColor(FLinearColor(0.55f, 0.5f, 0.75f)); }
			if (Ar->SkyLight) { GStorm.SkyI = Ar->SkyLight->Intensity; Ar->SkyLight->SetIntensity(GStorm.SkyI * 0.3f); }
			if (Ar->Fog) { GStorm.FogD = Ar->Fog->FogDensity; GStorm.FogC = Ar->Fog->FogInscatteringLuminance; Ar->Fog->SetFogDensity(FMath::Max(GStorm.FogD * 3.f, 0.02f)); Ar->Fog->SetFogInscatteringColor(FLinearColor(0.08f, 0.07f, 0.12f)); }
			UStaticMesh* Tm = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/VFX/KriptoFX/Effect11/Meshes/SM_Tornado.SM_Tornado"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			UMaterialInterface* Tmat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/KriptoFX/Effect11/Materials/MI_KFX_Effect11_StaticblendTornadomat.MI_KFX_Effect11_StaticblendTornadomat"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			const FVector C = Ar->GetActorLocation(); const float R = Ar->GetKnockoffRadius();
			const float Yaw0 = [&]() { if (APlayerController* Pc = W->GetFirstPlayerController()) if (Pc->PlayerCameraManager) return (float)Pc->PlayerCameraManager->GetCameraRotation().Yaw; return 0.f; }();
			for (int32 i = 0; i < 3 && Tm; ++i)
			{	// on the horizon past the stands, in front of the map camera: dark, tall, slowly crossing
				FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(C), Sp); if (!A) continue;
				USceneComponent* Root = NewObject<USceneComponent>(A); Root->SetMobility(EComponentMobility::Movable); A->SetRootComponent(Root); Root->RegisterComponent();
				const FBox Bx = Tm->GetBoundingBox(); const float Hm = FMath::Max(1.f, (float)Bx.GetSize().Z);
				const float H = (5200.f + 1400.f * i) / Hm; // 52-80 m tall
				for (int32 L = 0; L < 2; ++L)
				{	// a dark core and a paler outer funnel, spinning against each other
					UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(A); M->SetStaticMesh(Tm); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
					M->SetupAttachment(Root); M->RegisterComponent();
					M->SetRelativeScale3D(FVector(H * (L ? 1.25f : 0.9f), H * (L ? 1.25f : 0.9f), H)); M->SetRelativeLocation(FVector(0.f, 0.f, -(float)Bx.Min.Z * H));
					if (Tmat) { UMaterialInstanceDynamic* Md = UMaterialInstanceDynamic::Create(Tmat, M); Md->SetVectorParameterValue(TEXT("Tint"), L ? FLinearColor(0.16f, 0.14f, 0.2f, 0.55f) : FLinearColor(0.04f, 0.03f, 0.06f, 0.95f)); M->SetMaterial(0, Md); }
				}
				GStorm.Twisters.Add(A); GStorm.Spin.Add(140.f + 60.f * i); GStorm.Phase.Add(FMath::FRandRange(0.f, 6.f));
				GStorm.Orbit.Add(Yaw0 + (i - 1) * 32.f); // spread across the view
				A->Tags.Add(TEXT("StormTwister"));
			}
			if (USoundBase* Ws = LoadObject<USoundBase>(nullptr, TEXT("/Game/VFX/KriptoFX/Effect11/Audio/S_Tornado.S_Tornado"), nullptr, LOAD_NoWarn | LOAD_Quiet))
				if (UAudioComponent* Ac = UGameplayStatics::CreateSound2D(W, Ws, 0.45f * ZoogiUtil::GetSfxVolume(), 0.7f, 0.f, nullptr, true)) { Ac->bIsUISound = true; Ac->Play(); Ac->FadeIn(1.2f, 0.45f * ZoogiUtil::GetSfxVolume()); GStorm.Wind = Ac; }
			UE_LOG(LogZoogi, Log, TEXT("STORY storm map: on (%d dark tornadoes, sun %.1f -> %.1f)"), GStorm.Twisters.Num(), GStorm.SunI, GStorm.SunI * 0.22f);
		}
		GStorm.T += Dt;
		const FVector C = Ar->GetActorLocation(); const float R = Ar->GetKnockoffRadius();
		for (int32 i = 0; i < GStorm.Twisters.Num(); ++i) if (AActor* A = GStorm.Twisters[i].Get())
		{	// they wander along the horizon, sway, and spin
			const float Ang = GStorm.Orbit[i] + 6.f * FMath::Sin(GStorm.T * 0.12f + GStorm.Phase[i]);
			const FVector P = C + FRotator(0.f, Ang, 0.f).Vector() * (R * 4.2f + 900.f * i) + FVector(0.f, 0.f, -400.f);
			A->SetActorLocationAndRotation(P, FRotator(4.f * FMath::Sin(GStorm.T * 0.7f + GStorm.Phase[i]), GStorm.T * GStorm.Spin[i], 3.f * FMath::Cos(GStorm.T * 0.5f + i)));
		}
		// now and then the sky flickers (lightning inside the storm)
		if (AZoogiArena* Ar2 = Cast<AZoogiArena>(GStorm.Arena.Get())) if (Ar2->SkyLight)
		{
			if (GStorm.Bolt < 0.f && FMath::FRand() < Dt * 0.25f) { GStorm.Bolt = 0.f; ZoogiUtil::PlaySfx(W, TEXT("Rumble"), 0.5f, 0.8f); }
			if (GStorm.Bolt >= 0.f) { GStorm.Bolt += Dt; const float F = GStorm.Bolt < 0.08f || (GStorm.Bolt > 0.16f && GStorm.Bolt < 0.22f) ? 2.2f : 0.3f; Ar2->SkyLight->SetIntensity(GStorm.SkyI * F); if (GStorm.Bolt > 0.3f) { GStorm.Bolt = -1.f; Ar2->SkyLight->SetIntensity(GStorm.SkyI * 0.3f); } }
		}
	}
'''
rep('	static void Go(EScr S);\n	static void SetEnv(EZoogiArena A, bool bUnder = false)\n', '	static void Go(EScr S);\n' + STORM + '	static void SetEnv(EZoogiArena A, bool bUnder = false)\n')
rep('		if (GFilm.bOn && GFilm.bFull) { if (TickFilm(Step)) StopFilm(); return; }\n		switch (GS.Scr)\n',
    '		if (GFilm.bOn && GFilm.bFull) { if (TickFilm(Step)) StopFilm(); return; }\n		StormMood((GS.Scr == EScr::Map || GS.Scr == EScr::Card) && StormChapter(), Step); // b435\n		switch (GS.Scr)\n')
io.open(P, 'w', encoding='utf-8', newline='').write(s.replace('\n', nl))
print('ok')
