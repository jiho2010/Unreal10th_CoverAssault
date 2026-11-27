#include "Game/CAGameMode.h"
#include "Character/CAPlayerCharacter.h"
#include "Player/CAPlayerController.h"
#include "UI/CAHUD.h"

ACAGameMode::ACAGameMode()
{
    DefaultPawnClass = ACAPlayerCharacter::StaticClass();
    PlayerControllerClass = ACAPlayerController::StaticClass();
    HUDClass = ACAHUD::StaticClass();
}

void ACAGameMode::FinishRun()
{
    if (bRunOver) return;
    bRunOver = true;
    OnRunEnded.Broadcast();
}

#if !UE_BUILD_SHIPPING
#include "Tests/CAFoundationSmoke.h"
#include "Tests/CACombatSmoke.h"
#endif

void ACAGameMode::StartPlay()
{
    Super::StartPlay();
#if !UE_BUILD_SHIPPING
    CAFoundationSmoke::StartIfRequested(this);
    CACombatSmoke::StartIfRequested(this);
#endif
}
