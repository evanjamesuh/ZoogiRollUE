import io,os
R=os.path.expanduser('~/mnt/dev/ZoogiRollUnreal-p5style/Source/ZoogiRoll/')
def rd(p): return io.open(R+p,encoding='utf-8',newline='').read()
def wr(p,s): io.open(R+p,'w',encoding='utf-8',newline='').write(s)
def nl(s): return '\r\n' if '\r\n' in s else '\n'
def sub(s,a,b,p):
    assert s.count(a)==1,(p,a[:70],s.count(a)); return s.replace(a,b)
def L(s,t): return t.replace('\n',nl(s))

# ---- ZoogiFX.cpp: a big blast outside a knockout becomes the small one (Skill Lab OTHER BIG BLASTS)
p='Private/ZoogiFX.cpp'; s=rd(p)
s=sub(s,'#include "ZoogiFX.h"','#include "ZoogiFX.h"\n#include "ZoogiSkillLab.h" // b431'.replace('\n',nl(s)),p)
s=sub(s,'namespace ZoogiFXSize { int32 KO = 0; }','namespace ZoogiFXSize { int32 KO = 0; int32 Picked = 0; }',p)
s=sub(s,'''		if (!bBig && ZoogiFXSize::KO <= 0 && (Nm.Contains(TEXT("Explosion")) || Nm.Contains(TEXT("Smoke")))) Scale *= 0.4f;
	}''',L(s,'''		if (!bBig && ZoogiFXSize::KO <= 0 && ZoogiFXSize::Picked <= 0 && (Nm.Contains(TEXT("Explosion")) || Nm.Contains(TEXT("Smoke")))) Scale *= 0.4f;
		// b431 (Evan: "remove the big purple explosion unrelated to knockouts and replace with smaller explosion"): outside a knockout, a BIG
		// cartoon blast becomes the Skill Lab's OTHER BIG BLASTS pick (default SMALL BILLOW, 60%) - unless the lab picked that blast for the
		// skill playing now, or a lab trigger asked for it (Picked scope). -ZoogiBigBlasts = the old sizes.
		if (!bBig && ZoogiFXSize::KO <= 0 && ZoogiFXSize::Picked <= 0 && Nm.Contains(TEXT("Big_Explosion")))
		{
			const TCHAR* Ch = ZoogiSkillLab::ChosenBlast();
			if (!(Ch && Nm == Ch))
			{
				const TCHAR* Ob = ZoogiSkillLab::BlastFor(FName(TEXT("ev_other")));
				if (Ob && !*Ob) return; // NONE
				Name = Ob ? Ob : TEXT("Mid_Explosion");
				Scale *= 0.6f * ZoogiSkillLab::BlastSizeFor(FName(TEXT("ev_other")));
			}
		}
	}'''),p)
wr(p,s)

# ---- ZoogiArenaReact: rolled-off blast, building / stands picks, lab previews
p='Private/ZoogiArenaReact.cpp'; s=rd(p)
s=sub(s,'namespace ZoogiFXSize { extern int32 KO; struct FKOScope { FKOScope() { ++KO; } ~FKOScope() { --KO; } }; }',
 'namespace ZoogiFXSize { extern int32 KO; extern int32 Picked; struct FKOScope { FKOScope() { ++KO; } ~FKOScope() { --KO; } }; struct FPickScope { FPickScope() { ++Picked; } ~FPickScope() { --Picked; } }; }',p)
s=sub(s,'''			AZoogiFX::BigBlastShake(W, 1.6f);
			AZoogiFX::Stylized(W, TEXT("Big_Explosion_v2"), At, 1.1f);''',L(s,'''			AZoogiFX::BigBlastShake(W, 1.6f);
			{	// b431: Skill Lab BUILDING BLAST (default SMALL BILLOW 2 - was the big purple blast)
				ZoogiFXSize::FPickScope Ps; const TCHAR* Bb = ZoogiSkillLab::BlastFor(FName(TEXT("ev_building")));
				if (!Bb) Bb = TEXT("Mid_Explosion_v2");
				if (*Bb) AZoogiFX::Stylized(W, Bb, At, 0.55f * ZoogiSkillLab::BlastSizeFor(FName(TEXT("ev_building"))));
			}'''),p)
s=sub(s,'''			AZoogiFX::Stylized(W, TEXT("Smoke_v2"), At, 0.7f);
			ZoogiEpic::Hit(G, ZoogiEpic::EHit::Big);''',L(s,'''			{	// b431: Skill Lab STANDS CRASH (default the smoke billow as before)
				const TCHAR* Sb = ZoogiSkillLab::BlastFor(FName(TEXT("ev_stands")));
				if (!Sb) AZoogiFX::Stylized(W, TEXT("Smoke_v2"), At, 0.7f * ZoogiSkillLab::BlastSizeFor(FName(TEXT("ev_stands"))));
				else if (*Sb) { ZoogiFXSize::FPickScope Ps; AZoogiFX::Stylized(W, Sb, At, 0.4f * ZoogiSkillLab::BlastSizeFor(FName(TEXT("ev_stands")))); }
			}
			ZoogiEpic::Hit(G, ZoogiEpic::EHit::Big);'''),p)
a='''	void OrbOutBlast(UWorld* W, const FVector& At, bool bStar)
	{'''
s=sub(s,a,L(s,'''	// b431 (Evan: "remove the big purple explosion unrelated to knockouts"): a Zoogi that rolled off on its own (no rival hit it) is not
	// a knockout - a small blast (Skill Lab ROLLED OFF, default SMALL BILLOW), no screen shake
	void FallBlast(UWorld* W, const FVector& At)
	{
		if (!W) return;
		const FName Id(TEXT("ev_fall"));
		FLinearColor Col(1.f, 0.45f, 0.35f), Lc; if (ZoogiSkillLab::TintFor(Id, Lc)) Col = Lc;
		const float Sz = ZoogiSkillLab::BlastSizeFor(Id);
		AZoogiFX::Spawn(W, At, Col, 120.f * Sz, 0.5f, false, 5.f);
		AZoogiFX::Niagara(W, TEXT("NS_Burst_Red"), At, FRotator::ZeroRotator, 0.7f * Sz);
		const TCHAR* Bx = ZoogiSkillLab::BlastFor(Id); if (!Bx) Bx = TEXT("Mid_Explosion");
		ZoogiFXSize::FPickScope Ps;
		if (*Bx) AZoogiFX::Stylized(W, Bx, At, 0.4f * Sz);
	}

	void LabPreview(AZoogiGameMode* G, FName Id, const FVector& At)
	{	// b431: the Skill Lab's event triggers, played on the rack spot
		if (!G) return;
		UWorld* W = G->GetWorld();
		if (Id == FName(TEXT("ev_fall"))) FallBlast(W, At);
		else if (Id == FName(TEXT("ev_stands")))
		{
			const TCHAR* Sb = ZoogiSkillLab::BlastFor(Id);
			AZoogiFX::Spawn(W, At, FLinearColor(0.9f, 0.95f, 1.f), 300.f, 0.6f, true, 10.f);
			AZoogiFX::Niagara(W, TEXT("NS_Burst_Gold"), At, FRotator::ZeroRotator, 1.3f);
			if (!Sb) AZoogiFX::Stylized(W, TEXT("Smoke_v2"), At, 0.7f * ZoogiSkillLab::BlastSizeFor(Id));
			else if (*Sb) { ZoogiFXSize::FPickScope Ps; AZoogiFX::Stylized(W, Sb, At, 0.4f * ZoogiSkillLab::BlastSizeFor(Id)); }
		}
		else if (Id == FName(TEXT("ev_building")))
		{
			ZoogiFXSize::FPickScope Ps; const TCHAR* Bb = ZoogiSkillLab::BlastFor(Id); if (!Bb) Bb = TEXT("Mid_Explosion_v2");
			if (*Bb) AZoogiFX::Stylized(W, Bb, At, 0.55f * ZoogiSkillLab::BlastSizeFor(Id));
			AZoogiFX::Niagara(W, TEXT("NS_Burst_Gold"), At, FRotator::ZeroRotator, 1.6f);
		}
		else AZoogiFX::Stylized(W, TEXT("Big_Explosion_v2"), At, 1.0f); // ev_other: what any other big blast now becomes
		ZoogiUtil::PlaySfx(G, TEXT("CritBoom"), 0.6f, 1.f);
	}

'''+a),p)
wr(p,s)
p='Public/ZoogiArenaReact.h'; s=rd(p)
a='	ZOOGIROLL_API void OrbOutBlast(UWorld* W, const FVector& At, bool bStar);'
s=sub(s,a,L(s,a+'''
	/** b431: a Zoogi rolled off on its own (not a knockout) - the small blast (Skill Lab "ROLLED OFF"). */
	ZOOGIROLL_API void FallBlast(UWorld* W, const FVector& At);
	/** b431: the Skill Lab plays an event trigger (ev_fall / ev_stands / ev_building / ev_other) at At. */
	ZOOGIROLL_API void LabPreview(AZoogiGameMode* G, FName Id, const FVector& At);'''),p)
wr(p,s)

# ---- GameMode: only a real knockout (a rival hit it) gets the knockout blast
p='Private/ZoogiGameMode.cpp'; s=rd(p)
s=sub(s,'			if (!bZeroG) ZoogiArenaReact::PlayerKOBlast(GetWorld(), KOAt, KOTint);',
 '			if (!bZeroG) { if (Balls.IsValidIndex(B->LastHitPlayer) && B->LastHitPlayer != B->PlayerIndex) ZoogiArenaReact::PlayerKOBlast(GetWorld(), KOAt, KOTint); else ZoogiArenaReact::FallBlast(GetWorld(), KOAt); } // b431: rolled off alone = the small blast',p)
wr(p,s)

# ---- EarthEvents: smaller spikes (Skill Lab ARENA EVENT SPIKES), rock-hit pick (SPIKE / ROCK HIT), lab preview
p='Private/ZoogiEarthEvents.cpp'; s=rd(p)
s=sub(s,'		FString FxPath(int32 V) {',L(s,'''		// b431 (Evan: "the event spikes ... too big"): every event eruption at 62% x the Skill Lab ARENA EVENT SPIKES FX SIZE
		float SpikeK() { return 0.62f * ZoogiSkillLab::SizeOf(FName(TEXT("ev_spikes"))); }
		FString FxPath(int32 V) {'''),p)
s=sub(s,'			AZoogiFabFX* Fx = AZoogiFabFX::Play(W, *FxPath(E.V), At, Scl, 8.f);','			AZoogiFabFX* Fx = AZoogiFabFX::Play(W, *FxPath(E.V), At, Scl * SpikeK(), 8.f); // b431',p)
s=sub(s,'					AZoogiFabFX* Hf = AZoogiFabFX::Play(G->GetWorld(), *FxPath(Vh), P, 1.2f, 8.f);','					AZoogiFabFX* Hf = AZoogiFabFX::Play(G->GetWorld(), *FxPath(Vh), P, 1.2f * SpikeK(), 8.f); // b431',p)
s=sub(s,'			const int32 Style = BlastStyle();','			const TCHAR* LabRh = ZoogiSkillLab::BlastFor(FName(TEXT("ev_rock_hit"))); // b431: Skill Lab SPIKE / ROCK HIT pick replaces the style\n			const int32 Style = LabRh ? 1 : BlastStyle();'.replace('\n',nl(s)),p)
s=sub(s,'''			const TCHAR* Bx = bDone ? TEXT("") : ZoogiSkillLab::BlastFor(FName(TEXT("ko_orb")));
			if (!Bx) Bx = TEXT("Big_Explosion"); // Evan's pick: BIG BLAST
			const float Sz = FMath::Clamp(ZoogiSkillLab::BlastSizeFor(FName(TEXT("ko_orb"))), 0.5f, 2.f) * FMath::Lerp(0.32f, 0.6f, K);''',L(s,'''			const TCHAR* Bx = bDone ? TEXT("") : (LabRh ? LabRh : TEXT("Mid_Explosion")); // b431: was ko_orb's pick / BIG BLAST
			const float Sz = FMath::Clamp(ZoogiSkillLab::BlastSizeFor(FName(TEXT("ev_rock_hit"))), 0.3f, 3.f) * FMath::Lerp(0.32f, 0.6f, K) * (LabRh ? 0.5f : 1.f);
			extern int32 GZoogiFXPicked; struct FPk { bool b; FPk(bool x) : b(x) { if (b) ++GZoogiFXPicked; } ~FPk() { if (b) --GZoogiFXPicked; } } PkScope(LabRh != nullptr);'''),p)
a='	void BlastStyleAt(AZoogiGameMode* G, const FVector& P, const FVector& Out, float Vn, int32 Style)\n'.replace('\n',nl(s))
s=sub(s,a,L(s,'''	void LabPreview(AZoogiGameMode* G, FName Id, const FVector& At)
	{	// b431: Skill Lab ARENA EVENT SPIKES (an eruption on the rack spot, the arena's own kind) / SPIKE / ROCK HIT (a hit out of a rock face)
		if (!G) return;
		const FSet& Set = SetFor(G);
		if (Id == FName(TEXT("ev_spikes")))
		{
			TArray<const FEv*> Pool; for (const FEv& E : Set.Ev) if (E.K == EK::Shift) Pool.Add(&E);
			if (!Pool.Num()) return;
			const FEv& E = *Pool[R.RandRange(0, Pool.Num() - 1)];
			if (AZoogiFabFX* Fx = Erupt(G, E, At, E.bWall ? 1.1f : 1.3f, 300.f)) Fx->DieAt = Fx->BornAt + 3.0;
			UE_LOG(LogZoogi, Log, TEXT("SKILL LAB spikes %s x%.2f"), E.Name, SpikeK());
		}
		else BlastStyleAt(G, At + FVector(0, 0, 60.f), FVector(1.f, 0.f, 0.f), 900.f, 1);
	}

'''+a),p)
wr(p,s)
p='Public/ZoogiEarthEvents.h'; s=rd(p)
a='	ZOOGIROLL_API void AddSolid('
s=sub(s,a,'	/** b431: the Skill Lab plays ev_spikes (an eruption) / ev_rock_hit (a rock-face blast) at At. */'+nl(s)+'	ZOOGIROLL_API void LabPreview(AZoogiGameMode* G, FName Id, const FVector& At);'+nl(s)+a,p)
wr(p,s)

# ---- SkillLab: the new triggers
p='Private/ZoogiSkillLab.cpp'; s=rd(p)
s=sub(s,'#include "ZoogiArenaReact.h"','#include "ZoogiArenaReact.h"'+nl(s)+'#include "ZoogiEarthEvents.h" // b431',p)
s=sub(s,'TEXT("ko_orb"), TEXT("ko_player") };','TEXT("ko_orb"), TEXT("ko_player"),'+nl(s)+'			/* b431 (Evan: "allow me to edit specific trigger explosion in skills lab") */ TEXT("ev_fall"), TEXT("ev_spikes"), TEXT("ev_rock_hit"), TEXT("ev_building"), TEXT("ev_stands"), TEXT("ev_other") };',p)
s=sub(s,'			if (Id == TEXT("ko_player")) return TEXT("PLAYER KNOCKOUT");',L(s,'''			if (Id == TEXT("ko_player")) return TEXT("PLAYER KNOCKOUT");
			if (Id == TEXT("ev_fall")) return TEXT("ROLLED OFF (NOT A KO)"); // b431
			if (Id == TEXT("ev_spikes")) return TEXT("ARENA EVENT SPIKES");
			if (Id == TEXT("ev_rock_hit")) return TEXT("SPIKE / ROCK HIT");
			if (Id == TEXT("ev_building")) return TEXT("BUILDING BLAST");
			if (Id == TEXT("ev_stands")) return TEXT("STANDS CRASH");
			if (Id == TEXT("ev_other")) return TEXT("OTHER BIG BLASTS");'''),p)
s=sub(s,'''			else if (Id == FName(TEXT("wolf_pack")))''',L(s,'''			else if (Id.ToString().StartsWith(TEXT("ev_")))
			{	// b431: an event trigger on the rack spot
				const FVector At = GSpot + FVector(0.f, 0.f, (GOrbZ > -1e8f ? GOrbZ : 40.f) + 10.f);
				if (Id == FName(TEXT("ev_spikes")) || Id == FName(TEXT("ev_rock_hit"))) ZoogiEarthEvents::LabPreview(G, Id, GSpot + FVector(0.f, 0.f, GOrbZ > -1e8f ? GOrbZ - 30.f : 0.f));
				else ZoogiArenaReact::LabPreview(G, Id, At);
			}
			else if (Id == FName(TEXT("wolf_pack")))'''),p)
wr(p,s)
print('ok')
