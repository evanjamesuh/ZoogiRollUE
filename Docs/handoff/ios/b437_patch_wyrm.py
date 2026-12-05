import io, os
os.chdir(os.path.expanduser('~/mnt/dev/ZoogiRollUnreal-p5style/Source/ZoogiRoll'))
def patch(P, reps):
    s = io.open(P, encoding='utf-8', newline='').read(); nl = '\r\n' if '\r\n' in s else '\n'; s = s.replace('\r\n', '\n')
    for a, b in reps:
        assert s.count(a) == 1, (P, a[:90], s.count(a)); s = s.replace(a, b, 1)
    io.open(P, 'w', encoding='utf-8', newline='').write(s.replace('\n', nl)); print('ok', P)
patch('Private/ZoogiWyrmCine.cpp', [
 ('#include "ZoogiWyrmCine.h"\n', '#include "ZoogiWyrmCine.h"\n#include "ZoogiSnakeRig.h" // b437\n'),
 # finisher: the snake
 ('			TArray<FPartPtr> Extra, AllyBeams; TArray<TWeakObjectPtr<AZoogiBall>> Allies; FPartPtr Wave, Ramp, Pillar;\n		};',
  '			TArray<FPartPtr> Extra, AllyBeams; TArray<TWeakObjectPtr<AZoogiBall>> Allies; FPartPtr Wave, Ramp, Pillar;\n			TWeakObjectPtr<AActor> Snake; // b437: Evan\'s golden snake, bent along the spine\n		};'),
 ('			if (ACameraActor* Cm = C.Cam.Get()) Cm->SetLifeSpan(0.6f);\n			UE_LOG(LogZoogi, Log, TEXT("WYRM CINE done (option %d)"), C.Opt);',
  '			if (ACameraActor* Cm = C.Cam.Get()) Cm->SetLifeSpan(0.6f);\n			if (AActor* Sn = C.Snake.Get()) Sn->Destroy();\n			UE_LOG(LogZoogi, Log, TEXT("WYRM CINE done (option %d)"), C.Opt);'),
 ('			for (int32 i = 0; i < 6; ++i) C.Fangs.Add(Part(W, TEXT("Cone"), FangM));\n		}\n		{	// the skill\'s own pieces',
  '''			for (int32 i = 0; i < 6; ++i) C.Fangs.Add(Part(W, TEXT("Cone"), FangM));
			if (AActor* Sn = ZoogiSnakeRig::Spawn(W, TEXT("WyrmCine")))
			{	// b437 (Evan: "Ensure the golden snake is animated"): the Tripo golden snake takes the shape wyrm's place, bent along its spine
				C.Snake = Sn;
				for (const TArray<FPartPtr>* L : { &C.Body, &C.Bands, &C.Hump, &C.HumpBands, &C.Fangs }) for (const FPartPtr& P : *L) if (AStaticMeshActor* A = P.Get()) A->SetActorHiddenInGame(true);
				for (const FPartPtr* P : { &C.Head, &C.JawU, &C.JawL, &C.Mouth, &C.EyeL, &C.EyeR }) if (AStaticMeshActor* A = P->Get()) A->SetActorHiddenInGame(true);
				UE_LOG(LogZoogi, Log, TEXT("WYRM CINE: the golden snake (rigged) replaces the shape wyrm"));
			}
		}
		{	// the skill's own pieces'''),
 ('			C.CorePos = C.HeadPos + Fwd * 250.f - Up * 25.f;\n			const float Pulse = 1.f + 0.12f * FMath::Sin(t * 14.f) + (t >= tHit && t < tHit + 0.5f ? 0.6f * (1.f - Seg(t, tHit, tHit + 0.5f)) : 0.f);\n			Blob(C.Core.Get(), C.CorePos, Fwd, FVector(150.f * Pulse));',
  '''			C.CorePos = C.HeadPos + Fwd * 250.f - Up * 25.f;
			const float Pulse = 1.f + 0.12f * FMath::Sin(t * 14.f) + (t >= tHit && t < tHit + 0.5f ? 0.6f * (1.f - Seg(t, tHit, tHit + 0.5f)) : 0.f);
			if (AActor* Sn = C.Snake.Get())
			{	// b437: the snake along the spine (out of the sand to the neck, then the head), slithering harder as it rears, the mouth = the core
				TArray<FVector> Path; for (int32 i = 0; i <= 24; ++i) Path.Add(Spine((float)i / 24.f, t));
				Path.Add(C.HeadPos);
				FVector Mo;
				const float Wig = 0.5f + 0.5f * Rear(t) - 0.4f * C.Recoil;
				if (ZoogiSnakeRig::Pose(Sn, Path, Fwd, 16.f, Wig, t, &Mo)) C.CorePos = Mo + Fwd * 30.f;
				Blob(C.Core.Get(), C.CorePos, Fwd, FVector(95.f * Pulse));
			}
			else
			Blob(C.Core.Get(), C.CorePos, Fwd, FVector(150.f * Pulse));'''),
 # boss
 ('			FVector HeadP = FVector::ZeroVector; double HeadT = -100.0;\n		};',
  '			FVector HeadP = FVector::ZeroVector; double HeadT = -100.0;\n			TWeakObjectPtr<AActor> Snake; // b437\n		};'),
 ('			for (const FPartPtr* P : { &WB.Head, &WB.JawU, &WB.JawL, &WB.Mouth, &WB.Core, &WB.EyeL, &WB.EyeR }) H(*P);\n		}',
  '''			for (const FPartPtr* P : { &WB.Head, &WB.JawU, &WB.JawL, &WB.Mouth, &WB.Core, &WB.EyeL, &WB.EyeR }) H(*P);
			if (AActor* Sn = WB.Snake.Get())
			{	// b437: the golden snake instead of the shape body (only the glowing core stays)
				for (const TArray<FPartPtr>* L : { &WB.Body, &WB.Bands, &WB.Coil, &WB.CoilBands, &WB.Fangs }) for (const FPartPtr& P : *L) if (AStaticMeshActor* A = P.Get()) A->SetActorHiddenInGame(true);
				for (const FPartPtr* P : { &WB.Head, &WB.JawU, &WB.JawL, &WB.Mouth, &WB.EyeL, &WB.EyeR }) if (AStaticMeshActor* A = P->Get()) A->SetActorHiddenInGame(true);
				Sn->SetActorHiddenInGame(!bShow);
			}
		}'''),
 ('			WB.CoilAng = ZoogiCosmosBoss::Angle() + 60.f;\n',
  '			WB.CoilAng = ZoogiCosmosBoss::Angle() + 60.f;\n			if (AActor* Sn = ZoogiSnakeRig::Spawn(W, TEXT("WyrmBoss"))) { WB.Snake = Sn; WB.bHid = true; UE_LOG(LogZoogi, Log, TEXT("WYRM BOSS: the golden snake (rigged) is the body")); }\n'),
 ('		WB.HeadP = Core; WB.HeadT = FPlatformTime::Seconds();\n	}',
  '''		if (AActor* Sn = WB.Snake.Get())
		{	// b437: the snake from its tail on the court, along the coil, under the rim, up the arch to the head over the rim
			TArray<FVector> Path;
			for (int32 i = 16; i >= 0; --i) Path.Add(CoilAt((float)i / 16.f));
			for (int32 i = 0; i <= 22; ++i) Path.Add(Bez((float)i / 22.f));
			Path.Add(HeadPos);
			float PL = 0.f; for (int32 i = 1; i < Path.Num(); ++i) PL += (float)FVector::Dist(Path[i - 1], Path[i]);
			const float Sc = FMath::Clamp(PL / FMath::Max(1.f, ZoogiSnakeRig::RestLength()), 14.f, 24.f);
			FVector Mo;
			if (ZoogiSnakeRig::Pose(Sn, Path, Fwd, Sc, 0.8f, t, &Mo)) { Blob(WB.Core.Get(), Mo + Fwd * 30.f, Fwd, FVector(95.f * (1.f + 0.1f * FMath::Sin(t * 6.f)))); WB.HeadP = Mo + Fwd * 30.f; WB.HeadT = FPlatformTime::Seconds(); return; }
		}
		WB.HeadP = Core; WB.HeadT = FPlatformTime::Seconds();
	}'''),
])
