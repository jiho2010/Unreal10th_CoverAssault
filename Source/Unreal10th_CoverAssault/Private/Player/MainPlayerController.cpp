#include "Player/MainPlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/MainGameMode.h"
#include "GameFramework/DamageType.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

void AMainPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    if (ULocalPlayer* LocalUser = GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* Input = LocalUser->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            if (DefaultMappingContext) Input->AddMappingContext(DefaultMappingContext, 0);
            if (MouseLookMappingContext) Input->AddMappingContext(MouseLookMappingContext, 1);
        }
    }
    SetInputMode(FInputModeGameOnly());
    bShowMouseCursor = false;
    if (auto* Mode=GetWorld()->GetAuthGameMode<AMainGameMode>()) Mode->OnRunEnded.AddUniqueDynamic(this,&AMainPlayerController::HandleRunEnded);
    const bool Menu=FName(*UGameplayStatics::GetCurrentLevelName(this,true))==MenuLevelName;
    ShowScreen(Menu?EUIScreen::Start:EUIScreen::Gameplay);
}

void AMainPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ULocalPlayer* LocalUser = GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* Input = LocalUser->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            if (DefaultMappingContext) Input->RemoveMappingContext(DefaultMappingContext);
            if (MouseLookMappingContext) Input->RemoveMappingContext(MouseLookMappingContext);
        }
    }
    if (auto* Mode=GetWorld()->GetAuthGameMode<AMainGameMode>()) Mode->OnRunEnded.RemoveDynamic(this,&AMainPlayerController::HandleRunEnded);
    if (FlowWidget) { FlowWidget->RemoveFromParent(); FlowWidget=nullptr; }
    Super::EndPlay(EndPlayReason);
}

void AMainPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AMainPlayerController::Restart);
}

void AMainPlayerController::Restart()
{
    const AMainGameMode* Mode = GetWorld()->GetAuthGameMode<AMainGameMode>();
    if (Mode && Mode->IsRunOver())
    {
        StartGame();
    }
}

void AMainPlayerController::Hit()
{
#if !UE_BUILD_SHIPPING
    if (APawn* ControlledPawn = GetPawn())
    {
        UGameplayStatics::ApplyDamage(ControlledPawn, 1.0f, this, this, UDamageType::StaticClass());
    }
#endif
}

void AMainPlayerController::ShowScreen(EUIScreen Screen)
{
    if (!IsLocalController()) return;
    if (FlowWidget) FlowWidget->RemoveFromParent();
    TSubclassOf<UFlowWidget> WidgetClass;
    switch (Screen)
    {
    case EUIScreen::Start: WidgetClass=StartWidgetClass; break;
    case EUIScreen::Manual: WidgetClass=ManualWidgetClass; break;
    case EUIScreen::Gameplay: WidgetClass=GameplayWidgetClass; break;
    case EUIScreen::Result: WidgetClass=ResultWidgetClass; break;
    }
    if (!WidgetClass) WidgetClass=UFlowWidget::StaticClass();
    FlowWidget=CreateWidget<UFlowWidget>(this,WidgetClass);
    if (!FlowWidget) return;
    FlowWidget->Configure(Screen);
    FlowWidget->SetVisibility(Screen==EUIScreen::Gameplay?ESlateVisibility::HitTestInvisible:ESlateVisibility::SelfHitTestInvisible);
    FlowWidget->AddToViewport();
    bUIOnly=Screen!=EUIScreen::Gameplay;
    bShowMouseCursor=bUIOnly;
    if (bUIOnly) { FInputModeUIOnly Mode; Mode.SetWidgetToFocus(FlowWidget->TakeWidget());Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);SetInputMode(Mode); }
    else { SetInputMode(FInputModeGameOnly());SetIgnoreMoveInput(false);SetIgnoreLookInput(false); }
}
void AMainPlayerController::StartGame() { UGameplayStatics::OpenLevel(this,GameplayLevelName); }
void AMainPlayerController::ShowManual() { if (bUIOnly && FlowWidget && FlowWidget->GetScreen()==EUIScreen::Start) ShowScreen(EUIScreen::Manual); }
void AMainPlayerController::ShowStart() { if (FlowWidget && FlowWidget->GetScreen()==EUIScreen::Manual) ShowScreen(EUIScreen::Start); }
void AMainPlayerController::HandleRunEnded() { ShowScreen(EUIScreen::Result); }
void AMainPlayerController::Quit() { UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false); }

void AMainPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if (FlowWidget) FlowWidget->Refresh();
}

