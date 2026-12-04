#include "Game/MainGameMode.h"
#include "Character/PlayerCharacter.h"
#include "Player/MainPlayerController.h"
#include "UI/MainHUD.h"
#include "Kismet/GameplayStatics.h"

AMainGameMode::AMainGameMode()
{
    DefaultPawnClass = APlayerCharacter::StaticClass();
    PlayerControllerClass = AMainPlayerController::StaticClass();
    HUDClass = AMainHUD::StaticClass();
}

void AMainGameMode::FinishRun()
{
    if (bRunOver) return;
    if (const APlayerCharacter* Player = Cast<APlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        ResultKillCount = Player->GetDefeatedEnemyCount();
    bRunOver = true;
    OnRunEnded.Broadcast();
}

#if !UE_BUILD_SHIPPING
#include "Tests/FoundationSmoke.h"
#include "Tests/CombatSmoke.h"
#endif

void AMainGameMode::StartPlay()
{
    Super::StartPlay();
#if !UE_BUILD_SHIPPING
    FoundationSmoke::StartIfRequested(this);
    CombatSmoke::StartIfRequested(this);
#endif
}
