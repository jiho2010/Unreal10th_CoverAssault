#include "Player/CAPlayerController.h"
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
        const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
        UGameplayStatics::OpenLevel(this, FName(*CurrentMap));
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
