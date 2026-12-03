#include "Player/CAPlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/CAGameMode.h"
#include "GameFramework/DamageType.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

void ACAPlayerController::BeginPlay()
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
    if (auto* Mode=GetWorld()->GetAuthGameMode<ACAGameMode>()) Mode->OnRunEnded.AddUniqueDynamic(this,&ACAPlayerController::HandleRunEnded);
    const bool Menu=UGameplayStatics::GetCurrentLevelName(this,true)==TEXT("Lv_StartMap");
    ShowScreen(Menu?ECAUIScreen::Start:ECAUIScreen::Gameplay);
}

void ACAPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ULocalPlayer* LocalUser = GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* Input = LocalUser->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            if (DefaultMappingContext) Input->RemoveMappingContext(DefaultMappingContext);
            if (MouseLookMappingContext) Input->RemoveMappingContext(MouseLookMappingContext);
        }
    }
    if (auto* Mode=GetWorld()->GetAuthGameMode<ACAGameMode>()) Mode->OnRunEnded.RemoveDynamic(this,&ACAPlayerController::HandleRunEnded);
    if (FlowWidget) { FlowWidget->RemoveFromParent(); FlowWidget=nullptr; }
    Super::EndPlay(EndPlayReason);
}

void ACAPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACAPlayerController::CARestart);
}

void ACAPlayerController::CARestart()
{
    const ACAGameMode* Mode = GetWorld()->GetAuthGameMode<ACAGameMode>();
    if (Mode && Mode->IsRunOver())
    {
        CAStartGame();
    }
}

void ACAPlayerController::CAHit()
{
#if !UE_BUILD_SHIPPING
    if (APawn* ControlledPawn = GetPawn())
    {
        UGameplayStatics::ApplyDamage(ControlledPawn, 1.0f, this, this, UDamageType::StaticClass());
    }
#endif
}

void ACAPlayerController::ShowScreen(ECAUIScreen Screen)
{
    if (!IsLocalController()) return;
    if (FlowWidget) FlowWidget->RemoveFromParent();
    FlowWidget=CreateWidget<UCAFlowWidget>(this,UCAFlowWidget::StaticClass());
    if (!FlowWidget) return;
    FlowWidget->Configure(Screen);
    FlowWidget->SetVisibility(Screen==ECAUIScreen::Gameplay?ESlateVisibility::HitTestInvisible:ESlateVisibility::SelfHitTestInvisible);
    FlowWidget->AddToViewport();
    bUIOnly=Screen!=ECAUIScreen::Gameplay;
    bShowMouseCursor=bUIOnly;
    if (bUIOnly) { FInputModeUIOnly Mode; Mode.SetWidgetToFocus(FlowWidget->TakeWidget());Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);SetInputMode(Mode); }
    else { SetInputMode(FInputModeGameOnly());SetIgnoreMoveInput(false);SetIgnoreLookInput(false); }
}
void ACAPlayerController::CAStartGame() { UGameplayStatics::OpenLevel(this,TEXT("/Game/Map/Lv_MainMap")); }
void ACAPlayerController::CAShowManual() { if (bUIOnly && FlowWidget && FlowWidget->GetScreen()==ECAUIScreen::Start) ShowScreen(ECAUIScreen::Manual); }
void ACAPlayerController::CAShowStart() { if (FlowWidget && FlowWidget->GetScreen()==ECAUIScreen::Manual) ShowScreen(ECAUIScreen::Start); }
void ACAPlayerController::HandleRunEnded() { ShowScreen(ECAUIScreen::Result); }
void ACAPlayerController::CAQuit() { UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false); }

void ACAPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if (FlowWidget) FlowWidget->Refresh();
}

