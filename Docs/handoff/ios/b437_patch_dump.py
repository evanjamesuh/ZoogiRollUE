import io, os
os.chdir(os.path.expanduser('~/mnt/dev/ZoogiRollUnreal-p5style/Source/ZoogiRoll/Private'))
P='ZoogiReactChain.cpp'
s=io.open(P,encoding='utf-8',newline='').read(); nl='\r\n' if '\r\n' in s else '\n'; s=s.replace('\r\n','\n')
a="	void Tick(AZoogiGameMode* G, float RealDt)\n	{\n		if (!G || Off()) return;\n"
assert s.count(a)==1
b=a+'''		{	// b437 diagnostic (-ZoogiCentreDump): every visible part standing over the court centre (Evan: "the black star stack" on Arabian)
			static const bool bDump = FParse::Param(FCommandLine::Get(), TEXT("ZoogiCentreDump")); static double DumpAt = 0.0; static int32 Dumps = 0;
			if (bDump && G->Arena && Dumps < 2 && G->Phase == EZoogiPhase::Aiming && FPlatformTime::Seconds() - DumpAt > 6.0)
			{
				DumpAt = FPlatformTime::Seconds(); ++Dumps;
				const FVector Ct = G->Arena->GetActorLocation();
				for (TActorIterator<AActor> It(G->GetWorld()); It; ++It)
				{
					TInlineComponentArray<UPrimitiveComponent*> Pcs(*It);
					for (UPrimitiveComponent* Pc : Pcs)
					{
						if (!Pc || !Pc->IsVisible() || Pc->bHiddenInGame || It->IsHidden()) continue;
						const FBoxSphereBounds Bd = Pc->Bounds;
						if (FVector::Dist2D(Bd.Origin, Ct) > 260.f || Bd.BoxExtent.Size2D() > 900.f || Bd.Origin.Z + Bd.BoxExtent.Z < Ct.Z + 40.f) continue;
						FString Mesh; if (UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(Pc)) Mesh = GetNameSafe(Sm->GetStaticMesh());
						UE_LOG(LogZoogi, Log, TEXT("CENTRE %s [%s] %s [%s] mesh %s mat %s z %.0f..%.0f r %.0f"), *It->GetName(), *It->GetClass()->GetName(), *Pc->GetName(), *Pc->GetClass()->GetName(), *Mesh, *GetNameSafe(Pc->GetMaterial(0)), Bd.Origin.Z - Bd.BoxExtent.Z, Bd.Origin.Z + Bd.BoxExtent.Z, (float)Bd.BoxExtent.Size2D());
					}
				}
			}
		}
'''
s=s.replace(a,b,1)
for inc in ['#include "EngineUtils.h"\n','#include "ZoogiArena.h"\n','#include "Components/StaticMeshComponent.h"\n']:
    if inc not in s: s=s.replace('#include "ZoogiReactChain.h"\n','#include "ZoogiReactChain.h"\n'+inc,1)
io.open(P,'w',encoding='utf-8',newline='').write(s.replace('\n',nl)); print('ok')
