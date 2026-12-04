#if WITH_EDITOR
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "HAL/IConsoleManager.h"

static void ConfigureExplosionScale(const TArray<FString>& Args)
{
    UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/As/TheLastMessage/Main/VFX/Boss/NS_BossCircularMissileBurst.NS_BossCircularMissileBurst"));
    if (!System) { UE_LOG(LogTemp,Error,TEXT("CA.FXScale Missing explosion system")); return; }
    const bool bApply = Args.Num()>0 && Args[0]==TEXT("apply");
    int32 Count=0;
    if (bApply) System->Modify();
    for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
    {
        const FVersionedNiagaraEmitter Versioned=Handle.GetInstance();
        FVersionedNiagaraEmitterData* Data=Versioned.GetEmitterData();
        if (!Data || !Versioned.Emitter) continue;
        const bool bBefore=Data->bLocalSpace;
        if (bApply && !bBefore)
        {
            Versioned.Emitter->Modify();
            Data->bLocalSpace=true;
            Versioned.Emitter->PostEditChange();
        }
        UE_LOG(LogTemp,Display,TEXT("CA.FXScale Emitter=%s Enabled=%d Before=%d LocalSpace=%d"),
            *Handle.GetName().ToString(),Handle.GetIsEnabled(),bBefore,Data->bLocalSpace);
        ++Count;
    }
    if (bApply)
    {
        System->MarkPackageDirty();
        System->RequestCompile(true);
        System->WaitForCompilationComplete(true,false);
    }
    UE_LOG(LogTemp,Display,TEXT("CA.FXScale Checked=%d Applied=%d"),Count,bApply);
}
static FAutoConsoleCommand ExplosionScaleCommand(TEXT("CA.Editor.SetExplosionLocalSpace"),
    TEXT("Inspect copied explosion emitter spaces; 'apply' makes the copied explosion follow component scale."),
    FConsoleCommandWithArgsDelegate::CreateStatic(&ConfigureExplosionScale));
#endif
