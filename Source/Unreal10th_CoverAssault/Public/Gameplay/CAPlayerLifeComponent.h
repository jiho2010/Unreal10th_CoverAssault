#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CAPlayerLifeComponent.generated.h"

UENUM(BlueprintType)
enum class ECALifeRecoveryTrigger : uint8
{
    Disabled,
    PageClear,
    BossClear
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCAOnLivesChanged, int32, CurrentLives, int32, MaximumLives);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCAOnLivesDepleted);

// Player hit points are discrete lives. Enemy and cover health will remain a separate concern.
UCLASS(ClassGroup=(CoverAssault), meta=(BlueprintSpawnableComponent))
class UNREAL10TH_COVERASSAULT_API UCAPlayerLifeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCAPlayerLifeComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lives", meta=(ClampMin="1"))
    int32 StartingLives = 5;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lives", meta=(ClampMin="1"))
    int32 MaximumLives = 5;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lives", meta=(ClampMin="1"))
    int32 LivesLostPerHit = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lives", meta=(ClampMin="0.0", Units="s"))
    float InvulnerabilitySeconds = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recovery")
    ECALifeRecoveryTrigger RecoveryTrigger = ECALifeRecoveryTrigger::BossClear;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recovery", meta=(ClampMin="0"))
    int32 RecoveryAmount = 2;

    UPROPERTY(BlueprintAssignable, Category="Lives")
    FCAOnLivesChanged OnLivesChanged;

    UPROPERTY(BlueprintAssignable, Category="Lives")
    FCAOnLivesDepleted OnLivesDepleted;

    UFUNCTION(BlueprintCallable, Category="Lives")
    void InitializeLives();

    UFUNCTION(BlueprintCallable, Category="Lives")
    bool ApplyHit();

    UFUNCTION(BlueprintCallable, Category="Recovery")
    int32 TryRecover(ECALifeRecoveryTrigger Trigger);

    UFUNCTION(BlueprintPure, Category="Lives")
    int32 GetCurrentLives() const { return CurrentLives; }

    UFUNCTION(BlueprintPure, Category="Lives")
    bool IsAlive() const { return CurrentLives > 0; }

    UFUNCTION(BlueprintPure, Category="Lives")
    bool IsInvulnerable() const;

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Lives", meta=(AllowPrivateAccess="true"))
    int32 CurrentLives = 0;

    double LastHitTime = -1.0e30;
    double GetClockSeconds() const;
};
