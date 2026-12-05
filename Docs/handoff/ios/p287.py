import os
B=os.path.expanduser('~/mnt/dev/ZoogiRollUnreal-p5style/Source/ZoogiRoll/')
def edf(f,pairs):
    p=B+f; s=open(p,encoding='utf-8').read()
    for old,new in pairs:
        assert s.count(old)==1,(f,old[:70],s.count(old)); s=s.replace(old,new)
    open(p,'w',encoding='utf-8').write(s)
edf('Private/ZoogiParty.cpp',[
("TArray<FKWall> KWalls; int32 KLastTurn = -1, KTurnPlayer = -1, KFortRound = -1;",
 "TArray<FKWall> KWalls; int32 KLastTurn = -1, KTurnPlayer = -1, KFortRound = -1, KScoreTurn = -1;"),
("KWalls.Reset(); KLastTurn = -1; KTurnPlayer = -1; KFortRound = -1;",
 "KWalls.Reset(); KLastTurn = -1; KTurnPlayer = -1; KFortRound = -1; KScoreTurn = -1;"),
("""			if (Now > Next) { Next = Now + 1.4; AZoogiFX::SpawnMark(W, C + FVector(0, 0, 5.f), Gold, ZoneR, 1.3f); }
			static const bool bNoFort""",
"""			if (Now > Next) { Next = Now + 1.4; AZoogiFX::SpawnMark(W, C + FVector(0, 0, 5.f), Gold, ZoneR, 1.3f); }
			// b287 (Evan: "took too long to gain points - points start to accumulate while in the ring"): every turn that ends,
			// each Zoogi sitting in the ring scores +5 (the +10 at the end of a round stays on top)
			if (G->TurnCounter != KScoreTurn)
			{
				const bool bFirst = KScoreTurn < 0; KScoreTurn = G->TurnCounter;
				if (!bFirst)
					for (AZoogiBall* B : G->Balls)
					{
						if (!B || B->bOut || FVector::Dist2D(B->BallLocation(), C) > ZoneR) continue;
						B->Score += 5;
						G->PublicPopup(TEXT("+5 HOLDING"), B->BallLocation() + FVector(0, 0, 170.f), Gold);
						UE_LOG(LogZoogi, Log, TEXT("PARTY KOTH: P%d holds the ring this turn (+5, score %d)"), B->PlayerIndex + 1, B->Score);
					}
			}
			static const bool bNoFort"""),
("TEXT(\"BREAK INTO THE FORT - HOLD THE RING = +10 - BUILD WALLS\")","TEXT(\"BREAK INTO THE FORT - +5 EVERY TURN IN THE RING - BUILD WALLS\")"),
])
edf('Private/ZoogiLoadScreen.cpp',[(
"TEXT(\"Every Zoogi inside the centre ring when the round ends scores 10. Knock rivals out of it.\")",
"TEXT(\"Every turn you sit in the centre ring = +5, and +10 more when the round ends. Knock rivals out of it.\")")])
f=B+'Private/ZoogiFront.cpp'; t=open(f,encoding='utf-8').read(); a='{ TEXT("B286"),'; assert t.count(a)==1
t=t.replace(a,'{ TEXT("B287"), TEXT("KING OF THE HILL: POINTS WHILE YOU HOLD"), TEXT("Points now build up while you hold the ring: every turn that ends with your Zoogi inside the centre ring scores +5, on top of the +10 at the end of each round.") },\n'+a)
open(f,'w',encoding='utf-8').write(t)
print('ok')
