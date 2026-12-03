#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MainGameMode.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRunEnded);

UCLASS()
class UNREAL10TH_COVERASSAULT_API AMainGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AMainGameMode();
    virtual void StartPlay() override;

    UFUNCTION(BlueprintCallable, Category="Run")
    void FinishRun();

    UFUNCTION(BlueprintPure, Category="Run")
    bool IsRunOver() const { return bRunOver; }

    UFUNCTION(BlueprintPure, Category="Run") int32 GetResultKillCount() const { return ResultKillCount; }

    UPROPERTY(BlueprintAssignable, Category="Run")
    FOnRunEnded OnRunEnded;

private:
    bool bRunOver = false;
    UPROPERTY(Transient) int32 ResultKillCount = 0;
};
