#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CAFlowWidget.generated.h"
class UTexture2D;
UENUM(BlueprintType)
enum class ECAUIScreen : uint8 { Start, Manual, Gameplay, Result };

// Original presentation rebuilt in native UMG; no gameplay Blueprint graphs.
UCLASS()
class UNREAL10TH_COVERASSAULT_API UCAFlowWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UCAFlowWidget(const FObjectInitializer& Initializer);
    void Configure(ECAUIScreen InScreen) { Screen = InScreen; }
    UFUNCTION(BlueprintPure) ECAUIScreen GetScreen() const { return Screen; }
    UFUNCTION(BlueprintPure) FString GetDisplayedText(FName Name) const;
    UFUNCTION(BlueprintPure) bool IsAimVisible() const;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    friend class ACAPlayerController;
    UPROPERTY(Transient) ECAUIScreen Screen = ECAUIScreen::Gameplay;
    UPROPERTY() TMap<FName,TObjectPtr<UTexture2D>> Textures;
    void BuildOriginalLayout();
    void Refresh();
    UFUNCTION() void StartClicked();
    UFUNCTION() void ManualClicked();
    UFUNCTION() void BackClicked();
    UFUNCTION() void RestartClicked();
    UFUNCTION() void QuitClicked();
};
