#include "UI/FlowWidget.h"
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
#include "Character/PlayerCharacter.h"
#include "Game/MainGameMode.h"
#include "Gameplay/HealthComponent.h"
#include "Player/MainPlayerController.h"
#include "Weapons/Weapon.h"

// Generated from the archived original WidgetTree exports, without their graphs.
#include "OriginalLayouts.inl"

TSharedRef<SWidget> UFlowWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this,TEXT("WidgetTree"),RF_Transient);
    if (!WidgetTree->RootWidget) BuildOriginalLayout();
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("StartGame")))) B->OnClicked.AddUniqueDynamic(this,&UFlowWidget::StartClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("Manual")))) B->OnClicked.AddUniqueDynamic(this,&UFlowWidget::ManualClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("Back")))) B->OnClicked.AddUniqueDynamic(this,&UFlowWidget::BackClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("Continue")))) B->OnClicked.AddUniqueDynamic(this,&UFlowWidget::RestartClicked);
    if (auto* B=Cast<UButton>(WidgetTree->FindWidget(TEXT("GameOver")))) B->OnClicked.AddUniqueDynamic(this,&UFlowWidget::QuitClicked);
    Refresh();
    return Super::RebuildWidget();
}
void UFlowWidget::Refresh()
{
    if (!WidgetTree) return;
    auto Number=[this](const TCHAR* Name,int32 Value)
    {
        if (auto* Text=Cast<UTextBlock>(WidgetTree->FindWidget(FName(Name)))) Text->SetText(FText::AsNumber(Value));
    };
    if (Screen==EUIScreen::Gameplay)
    {
        if (auto* P=Cast<APlayerCharacter>(GetOwningPlayerPawn()))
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
    else if (Screen==EUIScreen::Result)
    {
        const UWorld* World=GetWorld();
        if (const auto* Mode=World ? World->GetAuthGameMode<AMainGameMode>() : nullptr) Number(TEXT("KillCount"),Mode->GetResultKillCount());
    }
}
FString UFlowWidget::GetDisplayedText(FName Name) const
{
    const auto* T=WidgetTree?Cast<UTextBlock>(WidgetTree->FindWidget(Name)):nullptr;
    return T?T->GetText().ToString():FString();
}
bool UFlowWidget::IsAimVisible() const
{
    const auto* Aim=WidgetTree?WidgetTree->FindWidget(TEXT("Aim")):nullptr;
    return Aim && Aim->GetVisibility()!=ESlateVisibility::Hidden;
}
void UFlowWidget::StartClicked() { if (auto* PC=Cast<AMainPlayerController>(GetOwningPlayer())) PC->StartGame(); }
void UFlowWidget::ManualClicked() { if (auto* PC=Cast<AMainPlayerController>(GetOwningPlayer())) PC->ShowManual(); }
void UFlowWidget::BackClicked() { if (auto* PC=Cast<AMainPlayerController>(GetOwningPlayer())) PC->ShowStart(); }
void UFlowWidget::RestartClicked() { if (auto* PC=Cast<AMainPlayerController>(GetOwningPlayer())) PC->Restart(); }
void UFlowWidget::QuitClicked() { if (auto* PC=Cast<AMainPlayerController>(GetOwningPlayer())) PC->Quit(); }
