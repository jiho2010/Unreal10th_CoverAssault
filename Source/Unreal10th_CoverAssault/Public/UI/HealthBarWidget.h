#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HealthBarWidget.generated.h"
class UProgressBar;

UCLASS()
class UNREAL10TH_COVERASSAULT_API UHealthBarWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable) void SetFillColor(FLinearColor Color);
    UFUNCTION(BlueprintPure) FLinearColor GetFillColor() const { return FillColor; }
    UFUNCTION(BlueprintCallable) void SetHealth(float Current, float Maximum);
    UFUNCTION(BlueprintPure) float GetHealthPercent() const { return HealthPercent; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<UProgressBar> CachedProgressBar;
    float HealthPercent = 1.0f;
    UPROPERTY(EditDefaultsOnly, Category="Appearance") FLinearColor FillColor = FLinearColor(0.704348f, 0.451776f, 0.0f, 1.0f);
};
