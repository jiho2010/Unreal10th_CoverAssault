#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FlowWidget.generated.h"
class UTexture2D;
UENUM(BlueprintType)
enum class EUIScreen : uint8 { Start, Manual, Gameplay, Result };

// Original presentation rebuilt in native UMG; no gameplay Blueprint graphs.
UCLASS()
class UNREAL10TH_COVERASSAULT_API UFlowWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFlowWidget(const FObjectInitializer& Initializer);
    void Configure(EUIScreen InScreen) { Screen = InScreen; }
    UFUNCTION(BlueprintPure) EUIScreen GetScreen() const { return Screen; }
    UFUNCTION(BlueprintPure) FString GetDisplayedText(FName Name) const;
    UFUNCTION(BlueprintPure) bool IsAimVisible() const;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    friend class AMainPlayerController;
    friend class FCoverAssaultEditorAssets;
    UPROPERTY(EditDefaultsOnly, Category="UI") EUIScreen Screen = EUIScreen::Gameplay;
    UPROPERTY() TMap<FName,TObjectPtr<UTexture2D>> Textures;
    void BuildOriginalLayout();
    void Refresh();
    UFUNCTION() void StartClicked();
    UFUNCTION() void ManualClicked();
    UFUNCTION() void BackClicked();
    UFUNCTION() void RestartClicked();
    UFUNCTION() void QuitClicked();
};
