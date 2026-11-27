#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CAHealthBarWidget.generated.h"
class UProgressBar;

UCLASS()
class UNREAL10TH_COVERASSAULT_API UCAHealthBarWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable) void SetHealth(float Current, float Maximum);
    UFUNCTION(BlueprintPure) float GetHealthPercent() const { return HealthPercent; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<UProgressBar> ProgressBar;
    float HealthPercent = 1.0f;
};
