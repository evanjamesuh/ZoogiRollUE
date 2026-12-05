# Nov 29 (Claude): B399 - Tripo marble skins with 12 expression textures (Frosti / Bolt / Pinpoint / Nightshade)
import os
R = os.path.expanduser('~/mnt/dev/ZoogiRollUnreal-p5style/Source/ZoogiRoll')
def rep(fn, o, n, c=1):
    p = os.path.join(R, fn); s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    o = o.replace('\r\n', '\n').replace('\n', nl); n = n.replace('\r\n', '\n').replace('\n', nl)
    if n in s and o not in n: print('skip (done)', fn, o[:40].strip()); return
    if n in s and s.count(n) >= 1 and s.count(o) == s.count(n): print('skip (done)', fn, o[:40].strip()); return
    assert s.count(o) == c, (fn, o[:70], s.count(o)); s = s.replace(o, n); open(p, 'w', encoding='utf-8', newline='').write(s)
# header
rep('Public/ZoogiExpressionComponent.h', '''	void Setup();''', '''	void Setup();
	/** b399: a ball-skin Zoogi (Evan's Tripo marbles): the face is a whole texture per expression (T_BallX_<Key>_<expr>) on its skin MID. */
	void SetupBallFace(UMaterialInstanceDynamic* MID, const FString& Key);
	static const TCHAR* BallFaceName(EZoogiExpr E, const FString& Key);''')
rep('Public/ZoogiExpressionComponent.h', '''	bool bSetup = false;''', '''	bool bSetup = false;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BallMID; // b399
	UPROPERTY() TMap<FName, TObjectPtr<UTexture>> BallTex;
	FString BallKey;
	FName BallShown;''')
# component
C = 'Private/ZoogiExpressionComponent.cpp'
rep(C, '#include "Materials/MaterialInstanceDynamic.h"\n', '#include "Materials/MaterialInstanceDynamic.h"\n#include "Engine/StaticMesh.h"\n#include "StaticMeshResources.h"\n#include "Engine/Texture.h"\n')
rep(C, '''void UZoogiExpressionComponent::Trigger(EZoogiExpr E, float Duration, const TCHAR* Why)''', '''// b399 (Evan: "add the expressions to these models"): the 12 painted faces on the marble skins
const TCHAR* UZoogiExpressionComponent::BallFaceName(EZoogiExpr E, const FString& Key)
{
	switch (E)
	{
	case EZoogiExpr::Focused: case EZoogiExpr::Determined: return TEXT("determined");
	case EZoogiExpr::Excited: return TEXT("happy");
	case EZoogiExpr::Happy: return TEXT("laughing");
	case EZoogiExpr::Dizzy: return TEXT("hurt_dizzy");
	case EZoogiExpr::Worried: return TEXT("scared");
	case EZoogiExpr::KO: return TEXT("crying");
	case EZoogiExpr::Sad: return TEXT("sad");
	case EZoogiExpr::Guard: return TEXT("angry");
	case EZoogiExpr::Flourish: return (Key == TEXT("pinpoint") || Key == TEXT("nightshade")) ? TEXT("smug") : TEXT("wink");
	default: return TEXT("happy");
	}
}
void UZoogiExpressionComponent::SetupBallFace(UMaterialInstanceDynamic* MID, const FString& Key)
{
	AZoogiBall* B = Ball();
	if (!B || !MID) return;
	BallMID = MID; BallKey = Key; BallShown = NAME_None; EyeMID = nullptr; CoreMID = nullptr;
	Persona = FPersona(); Persona.bVisor = true; // no blink cell - the whole face is one texture
	NextIdleFlourish = FMath::FRandRange(Persona.IdleFlourishMin, Persona.IdleFlourishMax);
	LastKOs = B->KnockOuts; LastOrbs = B->OrbsScored; LastStun = B->StunTurns; LastBound = B->BoundShots; LastScore = B->Score;
	SpawnZ = B->GetActorLocation().Z;
	bSetup = true; Logged = EZoogiExpr::Num;
#if WITH_EDITOR
	static bool bLogged = false; // calibration: which way the painted front faces on the engine sphere
	if (!bLogged && B->Visual && B->Visual->GetStaticMesh() && B->Visual->GetStaticMesh()->GetRenderData())
	{
		bLogged = true;
		const FStaticMeshLODResources& L = B->Visual->GetStaticMesh()->GetRenderData()->LODResources[0];
		const FVector2f Want[] = { FVector2f(0.25f, 0.5f), FVector2f(0.5f, 0.5f), FVector2f(0.25f, 0.1f) };
		for (const FVector2f& W : Want)
		{
			int32 Best = 0; float Bd = 1e9f;
			for (uint32 v = 0; v < L.VertexBuffers.StaticMeshVertexBuffer.GetNumVertices(); ++v) { const float D = (L.VertexBuffers.StaticMeshVertexBuffer.GetVertexUV(v, 0) - W).Size(); if (D < Bd) { Bd = D; Best = v; } }
			const FVector P = FVector(L.VertexBuffers.PositionVertexBuffer.VertexPosition(Best)).GetSafeNormal();
			UE_LOG(LogZoogi, Log, TEXT("BALLFACE calib uv (%.2f, %.2f) -> local dir (%.2f, %.2f, %.2f) (uv err %.3f)"), W.X, W.Y, P.X, P.Y, P.Z, Bd);
		}
	}
#endif
	UE_LOG(LogZoogi, Log, TEXT("Expr setup P%d %s: ball face %s"), B->PlayerIndex + 1, *B->Def.Name, *Key);
}

void UZoogiExpressionComponent::Trigger(EZoogiExpr E, float Duration, const TCHAR* Why)''')
rep(C, '''void UZoogiExpressionComponent::Apply(EZoogiExpr Shown, float Dt)
{
	AZoogiBall* B = Ball();''', '''void UZoogiExpressionComponent::Apply(EZoogiExpr Shown, float Dt)
{
	AZoogiBall* B = Ball();
	if (BallMID)
	{	// b399: swap the whole marble face texture when the mood changes
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("ZoogiNoBallFaces"));
		const FName Nm(BallFaceName(Current, BallKey));
		if (!bOff && Nm != BallShown)
		{
			TObjectPtr<UTexture>* Hit = BallTex.Find(Nm);
			UTexture* T = Hit ? Hit->Get() : nullptr;
			if (!Hit)
			{
				const FString P = FString::Printf(TEXT("/Game/Zoogis/Balls/Faces/T_BallX_%s_%s.T_BallX_%s_%s"), *BallKey, *Nm.ToString(), *BallKey, *Nm.ToString());
				T = LoadObject<UTexture>(nullptr, *P, nullptr, LOAD_NoWarn | LOAD_Quiet);
				BallTex.Add(Nm, T);
			}
			if (T) BallMID->SetTextureParameterValue(TEXT("Tex"), T);
			BallShown = Nm;
		}
	}''')
# ball
Bc = 'Private/ZoogiBall.cpp'
rep(Bc, '''		if (!OverrideTN.IsEmpty()) TN = *OverrideTN;''', '''		if (!OverrideTN.IsEmpty()) TN = *OverrideTN;
		// b399 (Evan's Tripo marbles + the 12 faces): Frosti (blue), Bolt, Pinpoint, Nightshade roll in their painted marble and change face
		FString FaceKey;
		{
			static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("ZoogiOldMarbles"));
			if (!bOld && OverrideTN.IsEmpty()) FaceKey = (N == TEXT("blue") || N.Contains(TEXT("frosti"))) ? TEXT("frosti") : N == TEXT("bolt") ? TEXT("bolt") : N == TEXT("pinpoint") ? TEXT("pinpoint") : N == TEXT("nightshade") ? TEXT("nightshade") : TEXT("");
		}
		UTexture* FaceTex = FaceKey.IsEmpty() ? nullptr : LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Zoogis/Balls/Faces/T_BallX_%s_happy.T_BallX_%s_happy"), *FaceKey, *FaceKey), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (FaceTex && !TN) TN = TEXT("T_Ball_Blue"); // only so the skin branch runs''')
rep(Bc, '''		UTexture* BT = TN ? LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Zoogis/Balls/%s.%s"), TN, TN), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;''', '''		UTexture* BT = TN ? LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Zoogis/Balls/%s.%s"), TN, TN), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (FaceTex) BT = FaceTex;''')
rep(Bc, '''			Nubs->SetVisibility(false);
			FitVisual();
			bBallSkin = true;''', '''			Nubs->SetVisibility(false);
			FitVisual();
			bBallSkin = true;
			if (FaceTex && Expression) { BaseVisualRot = FQuat(FRotator(0.f, BallFaceYaw(), 0.f)); ResetVisualHooks(); Expression->SetupBallFace(BMID, FaceKey); }''')
rep(Bc, '''void AZoogiBall::ResetVisualHooks()''', '''// b399: the yaw that turns the painted marble's face onto the model front (+X); -ZoogiBallFaceYaw= to tune
float AZoogiBall::BallFaceYaw()
{
	static float Y = [](){ float V = 0.f; FParse::Value(FCommandLine::Get(), TEXT("ZoogiBallFaceYaw="), V); return V; }();
	return Y;
}

void AZoogiBall::ResetVisualHooks()''')
rep('Public/ZoogiBall.h', '''	void SetFaceTarget(bool bActive, const FQuat& WorldFace, float Rate = 4.f);''', '''	void SetFaceTarget(bool bActive, const FQuat& WorldFace, float Rate = 4.f);
	static float BallFaceYaw(); // b399''')
print('patched')
