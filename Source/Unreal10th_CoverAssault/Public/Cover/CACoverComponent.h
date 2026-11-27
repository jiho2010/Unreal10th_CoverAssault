#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CACoverComponent.generated.h"
class ACACoverActor;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCACoverChanged, bool, bInCover);

UCLASS(ClassGroup=(CoverAssault), meta=(BlueprintSpawnableComponent))
class UNREAL10TH_COVERASSAULT_API UCACoverComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCACoverComponent();
    UFUNCTION(BlueprintPure) bool IsInCover() const { return CurrentCover.IsValid(); }
    UFUNCTION(BlueprintPure) ACACoverActor* GetCurrentCover() const { return CurrentCover.Get(); }
    UFUNCTION(BlueprintPure) ACACoverActor* GetAvailableCover() const;
    UFUNCTION(BlueprintCallable) bool ToggleCover();
    UFUNCTION(BlueprintCallable) bool TryEnterCover(ACACoverActor* Cover);
    bool ExitCover(bool bForced = false);
    void RegisterCandidate(ACACoverActor* Cover);
    void UnregisterCandidate(ACACoverActor* Cover);
    void HandleCoverUnavailable(ACACoverActor* Cover);
    UPROPERTY(BlueprintAssignable) FCACoverChanged OnCoverChanged;
protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    TSet<TWeakObjectPtr<ACACoverActor>> Candidates;
    UPROPERTY(Transient) TWeakObjectPtr<ACACoverActor> CurrentCover;
};
