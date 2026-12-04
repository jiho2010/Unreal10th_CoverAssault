#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MainHUD.generated.h"

// Minimal foundation HUD. Final screen composition will be supplied by UMG.
UCLASS()
class UNREAL10TH_COVERASSAULT_API AMainHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
    UFUNCTION(BlueprintPure) int32 GetDisplayedKillCount() const;
    UFUNCTION(BlueprintPure) int32 GetDisplayedResultCount() const;
};
