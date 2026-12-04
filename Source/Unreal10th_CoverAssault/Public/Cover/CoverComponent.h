#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CoverComponent.generated.h"
class ACoverActor;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCoverChanged, bool, bInCover);

UCLASS(ClassGroup=(CoverAssault), meta=(BlueprintSpawnableComponent))
class UNREAL10TH_COVERASSAULT_API UCoverComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCoverComponent();
    UFUNCTION(BlueprintPure) bool IsInCover() const { return CurrentCover.IsValid(); }
    UFUNCTION(BlueprintPure) ACoverActor* GetCurrentCover() const { return CurrentCover.Get(); }
    UFUNCTION(BlueprintPure) ACoverActor* GetAvailableCover() const;
    UFUNCTION(BlueprintCallable) bool ToggleCover();
    UFUNCTION(BlueprintCallable) bool TryEnterCover(ACoverActor* Cover);
    bool ExitCover(bool bForced = false);
    void RegisterCandidate(ACoverActor* Cover);
    void UnregisterCandidate(ACoverActor* Cover);
    void HandleCoverUnavailable(ACoverActor* Cover);
    UPROPERTY(BlueprintAssignable) FCoverChanged OnCoverChanged;
protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    TSet<TWeakObjectPtr<ACoverActor>> Candidates;
    UPROPERTY(Transient) TWeakObjectPtr<ACoverActor> CurrentCover;
    // Player's lane X recorded on entry; ExitCover returns here instead of a fixed world X.
    double ExitLaneX = 0.0;
};
