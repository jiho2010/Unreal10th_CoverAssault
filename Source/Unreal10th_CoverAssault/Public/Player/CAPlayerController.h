#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"


#include "UI/CAFlowWidget.h"
#include "CAPlayerController.generated.h"
class UInputMappingContext;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input")
    TObjectPtr<UInputMappingContext> DefaultMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input")
    TObjectPtr<UInputMappingContext> MouseLookMappingContext;

    UFUNCTION(Exec)
    void CARestart();

    UFUNCTION(Exec) void CAStartGame();
    UFUNCTION(Exec) void CAShowManual();
    UFUNCTION(Exec) void CAShowStart();
    UFUNCTION(Exec) void CAQuit();
    UFUNCTION(BlueprintPure) UCAFlowWidget* GetFlowWidget() const { return FlowWidget; }
    UFUNCTION(BlueprintPure) bool IsUIOnly() const { return bUIOnly; }

    // Development-only manual test hook. Does not apply damage in Shipping.
    UFUNCTION(Exec)
    void CAHit();

protected:
    virtual void PlayerTick(float DeltaTime) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupInputComponent() override;

private:
    UPROPERTY(Transient) TObjectPtr<UCAFlowWidget> FlowWidget;
    bool bUIOnly=false;
    void ShowScreen(ECAUIScreen Screen);
    UFUNCTION() void HandleRunEnded();
};

