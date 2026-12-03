#include "UI/CAFlowWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "Character/CAPlayerCharacter.h"
#include "Game/CAGameMode.h"
#include "Gameplay/CAHealthComponent.h"
#include "Player/CAPlayerController.h"
#include "Weapons/CAWeapon.h"

// Generated from the archived original WidgetTree exports, without their graphs.
#include "CAOriginalLayouts.inl"

TSharedRef<SWidget> UCAFlowWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this,TEXT("WidgetTree"),RF_Transient);
    if (!WidgetTree->RootWidget) BuildOriginalLayout();
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("StartGame")))) B->OnClicked.AddUniqueDynamic(this,&UCAFlowWidget::StartClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("Manual")))) B->OnClicked.AddUniqueDynamic(this,&UCAFlowWidget::ManualClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("Back")))) B->OnClicked.AddUniqueDynamic(this,&UCAFlowWidget::BackClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("Continue")))) B->OnClicked.AddUniqueDynamic(this,&UCAFlowWidget::RestartClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("GameOver")))) B->OnClicked.AddUniqueDynamic(this,&UCAFlowWidget::QuitClicked);
    Refresh();
    return Super::RebuildWidget();
}
void UCAFlowWidget::Refresh()
{
    if (!WidgetTree) return;
    auto Number=[this](const TCHAR* Name,int32 Value)
    {
        if (auto* Text=Cast<UTextBlock>(WidgetTree->FindWidget(FName(Name)))) Text->SetText(FText::AsNumber(Value));
    };
    if (Screen==ECAUIScreen::Gameplay)
    {
        if (auto* P=Cast<ACAPlayerCharacter>(GetOwningPlayerPawn()))
        {
            const auto* Health=P->GetHealthComponent();
            Number(TEXT("PlayerHealth"),FMath::RoundToInt(Health->GetCurrentHealth()));
            Number(TEXT("MaxPlayerHealth"),FMath::RoundToInt(Health->MaximumHealth));
            Number(TEXT("killCount"),P->GetDefeatedEnemyCount());
            if (auto* W=P->GetWeapon()) { Number(TEXT("PlayerBullet"),W->GetAmmo());Number(TEXT("MaxPlayerBullet"),W->MagazineCapacity); }
            if (auto* Bar=Cast<UProgressBar>(WidgetTree->FindWidget(TEXT("WBP_PlayerHealthBar"))))
                Bar->SetPercent(Health->MaximumHealth>0 ? Health->GetCurrentHealth()/Health->MaximumHealth : 0);
            if (auto* Aim=WidgetTree->FindWidget(TEXT("Aim"))) Aim->SetVisibility(P->IsAiming()?ESlateVisibility::HitTestInvisible:ESlateVisibility::Hidden);
        }
    }
    else if (Screen==ECAUIScreen::Result)
    {
        const UWorld* World=GetWorld();
        if (const auto* Mode=World ? World->GetAuthGameMode<ACAGameMode>() : nullptr) Number(TEXT("KillCount"),Mode->GetResultKillCount());
    }
}
FString UCAFlowWidget::GetDisplayedText(FName Name) const
{
    const auto* T=WidgetTree?Cast<UTextBlock>(WidgetTree->FindWidget(Name)):nullptr;
    return T?T->GetText().ToString():FString();
}
bool UCAFlowWidget::IsAimVisible() const
{
    const auto* Aim=WidgetTree?WidgetTree->FindWidget(TEXT("Aim")):nullptr;
    return Aim && Aim->GetVisibility()!=ESlateVisibility::Hidden;
}
void UCAFlowWidget::StartClicked() { if (auto* PC=Cast<ACAPlayerController>(GetOwningPlayer())) PC->CAStartGame(); }
void UCAFlowWidget::ManualClicked() { if (auto* PC=Cast<ACAPlayerController>(GetOwningPlayer())) PC->CAShowManual(); }
void UCAFlowWidget::BackClicked() { if (auto* PC=Cast<ACAPlayerController>(GetOwningPlayer())) PC->CAShowStart(); }
void UCAFlowWidget::RestartClicked() { if (auto* PC=Cast<ACAPlayerController>(GetOwningPlayer())) PC->CARestart(); }
void UCAFlowWidget::QuitClicked() { if (auto* PC=Cast<ACAPlayerController>(GetOwningPlayer())) PC->CAQuit(); }
