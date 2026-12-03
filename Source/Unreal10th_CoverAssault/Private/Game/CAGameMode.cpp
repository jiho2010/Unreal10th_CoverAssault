#include "Game/CAGameMode.h"
#include "Character/CAPlayerCharacter.h"
#include "Player/CAPlayerController.h"
#include "UI/CAHUD.h"
#include "Kismet/GameplayStatics.h"

ACAGameMode::ACAGameMode()
{
    DefaultPawnClass = ACAPlayerCharacter::StaticClass();
    PlayerControllerClass = ACAPlayerController::StaticClass();
    HUDClass = ACAHUD::StaticClass();
}

void ACAGameMode::FinishRun()
{
    if (bRunOver) return;
    if (const ACAPlayerCharacter* Player = Cast<ACAPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        ResultKillCount = Player->GetDefeatedEnemyCount();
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
