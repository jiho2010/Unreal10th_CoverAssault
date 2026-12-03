#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"


#include "UI/FlowWidget.h"
#include "MainPlayerController.generated.h"
class UInputMappingContext;

UCLASS()
class UNREAL10TH_COVERASSAULT_API AMainPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI") TSubclassOf<UFlowWidget> StartWidgetClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI") TSubclassOf<UFlowWidget> ManualWidgetClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI") TSubclassOf<UFlowWidget> GameplayWidgetClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI") TSubclassOf<UFlowWidget> ResultWidgetClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flow") FName MenuLevelName = TEXT("Lv_StartMap");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flow") FName GameplayLevelName = TEXT("/Game/Map/Lv_MainMap");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input")
    TObjectPtr<UInputMappingContext> DefaultMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input")
    TObjectPtr<UInputMappingContext> MouseLookMappingContext;

    UFUNCTION(Exec, BlueprintCallable, Category="UI|Actions")
    void Restart();

    UFUNCTION(Exec, BlueprintCallable, Category="UI|Actions") void StartGame();
    UFUNCTION(Exec, BlueprintCallable, Category="UI|Actions") void ShowManual();
    UFUNCTION(Exec, BlueprintCallable, Category="UI|Actions") void ShowStart();
    UFUNCTION(Exec, BlueprintCallable, Category="UI|Actions") void Quit();
    UFUNCTION(BlueprintPure) UFlowWidget* GetFlowWidget() const { return FlowWidget; }
    UFUNCTION(BlueprintPure) bool IsUIOnly() const { return bUIOnly; }

    // Development-only manual test hook. Does not apply damage in Shipping.
    UFUNCTION(Exec)
    void Hit();

protected:
    virtual void PlayerTick(float DeltaTime) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupInputComponent() override;

private:
    UPROPERTY(Transient) TObjectPtr<UFlowWidget> FlowWidget;
    bool bUIOnly=false;
    void ShowScreen(EUIScreen Screen);
    UFUNCTION() void HandleRunEnded();
};

