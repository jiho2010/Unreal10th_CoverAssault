#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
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

    // Development-only manual test hook. Does not apply damage in Shipping.
    UFUNCTION(Exec)
    void CAHit();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupInputComponent() override;

};
