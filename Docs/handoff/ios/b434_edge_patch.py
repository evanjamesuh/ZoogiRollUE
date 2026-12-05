import io
P = 'Private/ZoogiScreenSmash.cpp'
s = io.open(P, encoding='utf-8', newline='').read(); nl = '\r\n' if '\r\n' in s else '\n'
s = s.replace('\r\n', '\n')
def rep(a, b):
    global s
    assert s.count(a) == 1, (a[:80], s.count(a)); s = s.replace(a, b, 1)

# state: the anchor actor + chain links instead of the vine + hook
rep('bool bRingVis = false; FP Vine, Hook;', 'bool bRingVis = false; FP Vine, Hook; TWeakObjectPtr<AActor> Anchor; TArray<FP> Links; FVector AnchorAt = FVector::ZeroVector; FVector LandAt = FVector::ZeroVector;')
rep('const float EdLen = 2.2f, eT0 = 0.3f, eT1 = 0.8f, eT2 = 1.15f, eT3 = 1.75f;',
    '''// b434 (Evan Dec 4: "more action swing and I want a better looking anchor and chain"): a longer, bigger swing - over the edge, the
		// anchor is thrown and bites the rim, the chain snaps taut, two building pendulum swings out under the rim (side to side too), then it
		// launches up over the top in a somersault and slams down on the court. A real iron anchor (shaft, stock, ring, crown, flukes) and
		// a gold link chain (/Game/Story/EdgeChain/SM_ChainLink) replace the green vine.
		const float EdLen = 3.3f, eT0 = 0.3f, eT1 = 0.75f, eT2 = 2.05f, eT3 = 2.65f, eTA = 0.55f, eTL = 3.1f;''')

HELP = r'''		// ---- b434 anchor + chain
		UStaticMesh* LinkMesh() { static TWeakObjectPtr<UStaticMesh> M; if (!M.IsValid()) M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Story/EdgeChain/SM_ChainLink.SM_ChainLink"), nullptr, LOAD_NoWarn | LOAD_Quiet); return M.Get(); }
		UMaterialInterface* ChainMat(UWorld* Wd) { static TWeakObjectPtr<UMaterialInterface> M; if (!M.IsValid()) M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Story/EdgeChain/M_ChainGold.M_ChainGold"), nullptr, LOAD_NoWarn | LOAD_Quiet); return M.IsValid() ? M.Get() : (UMaterialInterface*)ZoogiUtil::SurfaceMID(Wd, ZoogiUtil::Hex(TEXT("#D9A933")), 0.3f, FLinearColor::Black, 0.f, 1.f); }
		// a link: the ring's long axis along D, its plane alternating (Alt) - works whatever axis the torus mesh lies on
		FTransform LinkXf(UStaticMesh* M, const FVector& At, const FVector& D, bool bAlt, float Len, float Wid, float Thk)
		{
			const FVector Ext = M ? FVector(M->GetBoundingBox().GetExtent()) * 2.f : FVector(100.f, 100.f, 100.f);
			int32 N = 0; for (int32 i = 1; i < 3; ++i) if (Ext[i] < Ext[N]) N = i; // the thin axis = the ring's normal
			const int32 U = (N + 1) % 3, V = (N + 2) % 3;
			FVector P1 = FVector::CrossProduct(D, FVector::UpVector); if (P1.IsNearlyZero()) P1 = FVector::CrossProduct(D, FVector::ForwardVector); P1.Normalize();
			const FVector P2 = FVector::CrossProduct(D, P1).GetSafeNormal();
			FVector Ax[3]; Ax[U] = D; Ax[N] = bAlt ? P2 : P1; Ax[V] = FVector::CrossProduct(Ax[(V + 1) % 3], Ax[(V + 2) % 3]); // right-handed
			FVector Sc; Sc[U] = Len / FMath::Max(1.f, Ext[U]); Sc[V] = Wid / FMath::Max(1.f, Ext[V]); Sc[N] = Thk / FMath::Max(1.f, Ext[N]);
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
		void PlaceChain(UWorld* Wd, const FVector& From, const FVector& To, bool bShow)
		{	// gold links from the anchor's eye to the Zoogi
			UStaticMesh* Lk = LinkMesh(); const float Pitch = 23.f; // link-to-link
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
				if (Lk) X->SetActorTransform(LinkXf(Lk, At, D, (i & 1) != 0, 32.f, 20.f, 6.f));
				else { X->SetActorLocationAndRotation(At, FRotationMatrix::MakeFromZ(D).Rotator()); X->SetActorScale3D(FVector(0.06f, 0.06f, 0.24f)); }
				X->SetActorHiddenInGame(false);
			}
		}
'''
rep('		void EdgeFinish()\n', HELP + '		void EdgeFinish()\n')
rep('			if (AStaticMeshActor* X = Ed.Vine.Get()) X->Destroy(); if (AStaticMeshActor* X = Ed.Hook.Get()) X->Destroy();',
    '			if (AStaticMeshActor* X = Ed.Vine.Get()) X->Destroy(); if (AStaticMeshActor* X = Ed.Hook.Get()) X->Destroy();\n			if (AActor* X = Ed.Anchor.Get()) X->Destroy(); for (const FP& L : Ed.Links) if (AStaticMeshActor* X = L.Get()) X->Destroy(); Ed.Links.Reset();')
# start: the anchor instead of the vine + hook
i = s.index('			Ed.Vine = Spawn(Wd, TEXT("Cylinder"), Gm, false); Ed.Hook = Spawn(Wd, TEXT("Sphere"), Gm, false);')
j = s.index('\n', s.index('if (AStaticMeshActor* X = Ed.Hook.Get()) { X->SetActorLocation(Ed.A);', i)) + 1
s = s[:i] + '			(void)Gm; Ed.Anchor = BuildAnchor(Wd); Ed.Links.Reset(); Ed.AnchorAt = Ed.A - O * 28.f + FVector(0, 0, 6.f); // b434: the iron anchor bites just inside the lip\n			Ed.LandAt = Ed.A - O * 320.f + FVector(0, 0, ZoogiConst::ZoogiRadius);\n' + s[j:]
# the whole motion / effects / camera block
a = s.index('			const FVector Up(0, 0, 1), O = Ed.O, Sd = FVector::CrossProduct(Up, O); const float Rb = ZoogiConst::ZoogiRadius, Lv = 250.f;')
b = s.index('			if (t > EdLen) EdgeFinish();', a)
NEW = r'''			const FVector Up(0, 0, 1), O = Ed.O, Sd = FVector::CrossProduct(Up, O); const float Rb = ZoogiConst::ZoogiRadius, Lv = 320.f;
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
				if (t > eT3) { const float k = Seg(t, eT3, eT3 + 0.3f); Ap = FMath::Lerp(Ed.AnchorAt, Bp, k * k); An->SetActorScale3D(FVector(FMath::Max(0.05f, 1.f - k))); }
				else An->SetActorScale3D(FVector(1.f));
				An->SetActorLocationAndRotation(Ap, Aq);
				An->SetActorHiddenInGame(!(t >= eT0 && t < eT3 + 0.3f));
				const FVector Eye = Ap + Aq.RotateVector(FVector(0, 0, 124.f));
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
				FVector E, L;
				if (t < eT1) { const float k = Ease(Seg(t, 0.f, eT1)); E = Ed.A + O * FMath::Lerp(760.f, 700.f, k) + Sd * FMath::Lerp(520.f, 380.f, k) + Up * FMath::Lerp(140.f, 20.f, k); L = FMath::Lerp(Ed.A, Bp, 0.6f); }
				else if (t < eT2) { const float u = Seg(t, eT1, eT2); E = Ed.A + O * 820.f + Sd * FMath::Lerp(380.f, -420.f, Ease(u)) - Up * 120.f; L = FMath::Lerp(Ed.A, Bp, 0.65f); }
				else { const float u = Ease(Seg(t, eT2, EdLen)); E = Ed.A + O * FMath::Lerp(820.f, 520.f, u) - Sd * FMath::Lerp(420.f, 260.f, u) + Up * FMath::Lerp(-120.f, 640.f, u); L = FMath::Lerp(Bp, Ed.LandAt, 0.4f); }
				const FVector Cur = Cm->GetActorLocation();
				const FVector Ep = (t < 0.05f) ? E : FMath::VInterpTo(Cur, E, Dt, 7.f);
				const FVector J = Ed.Shake > 0.f ? FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * 16.f * Ed.Shake : FVector::ZeroVector;
				Cm->SetActorLocationAndRotation(Ep + J, (L - Ep).Rotation());
				Cm->GetCameraComponent()->SetFieldOfView(t >= eT2 && t < eTL ? 70.f : 60.f);
				if (B->Expression) B->Expression->LookOverride(Ep, 0.3f);
			}
'''
s = s[:a] + NEW + s[b:]
# landing spot = where EdgeFinish lets it roll in from
rep('B->Sphere->SetSimulatePhysics(true); B->Sphere->SetPhysicsLinearVelocity(-Ed.O * 420.f);',
    'B->SetActorLocation(Ed.LandAt, false, nullptr, ETeleportType::TeleportPhysics); B->Sphere->SetSimulatePhysics(true); B->Sphere->SetPhysicsLinearVelocity(-Ed.O * 420.f);')
# the KO check leaves the swinging Zoogi alone
rep('	bool Active() { return S.bCine || Ed.bCine; }', '	bool Active() { return S.bCine || Ed.bCine; }\n	bool Holds(const AZoogiBall* B) { return B && Ed.bCine && Ed.B.Get() == B; } // b434')
io.open(P, 'w', encoding='utf-8', newline='').write(s.replace('\n', nl))

def patch(path, a, b):
    t = io.open(path, encoding='utf-8', newline='').read(); n = '\r\n' if '\r\n' in t else '\n'
    a = a.replace('\n', n); b = b.replace('\n', n); assert t.count(a) == 1, (path, a[:60]); io.open(path, 'w', encoding='utf-8', newline='').write(t.replace(a, b, 1))
patch('Public/ZoogiScreenSmash.h', '	ZOOGIROLL_API bool Active();\n', '	ZOOGIROLL_API bool Active();\n	/** b434: this Zoogi is mid EDGE SAVE swing (over the edge on purpose) - not a ring-out */\n	ZOOGIROLL_API bool Holds(const AZoogiBall* B);\n')
patch('Private/ZoogiGameMode.cpp', '		if (!B || B->bOut || IsOnLaunchPad(B) || IsParked(B) || IsPadAirborne(B)) continue; // on pad / parked under pad / pad flight: not a ring-out\n',
      '		if (!B || B->bOut || IsOnLaunchPad(B) || IsParked(B) || IsPadAirborne(B)) continue; // on pad / parked under pad / pad flight: not a ring-out\n		if (ZoogiScreenSmash::Holds(B)) continue; // b434 (Evan Dec 4: "Edge save still resulted in a knockout"): the EDGE SAVE swing takes it over the edge on purpose\n')
print('ok')
