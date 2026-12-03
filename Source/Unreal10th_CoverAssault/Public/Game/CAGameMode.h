#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CAGameMode.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCAOnRunEnded);

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACAGameMode();
    virtual void StartPlay() override;

    UFUNCTION(BlueprintCallable, Category="Run")
    void FinishRun();

    UFUNCTION(BlueprintPure, Category="Run")
    bool IsRunOver() const { return bRunOver; }

    UFUNCTION(BlueprintPure, Category="Run") int32 GetResultKillCount() const { return ResultKillCount; }

    UPROPERTY(BlueprintAssignable, Category="Run")
    FCAOnRunEnded OnRunEnded;

private:
    bool bRunOver = false;
    UPROPERTY(Transient) int32 ResultKillCount = 0;
};
