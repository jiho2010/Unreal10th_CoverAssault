#include "UI/MainHUD.h"
#include "Character/PlayerCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Game/MainGameMode.h"
#include "Gameplay/HealthComponent.h"
#include "Cover/CoverComponent.h"
#include "Cover/CoverActor.h"
#include "Weapons/Weapon.h"

void AMainHUD::DrawHUD()
{
    Super::DrawHUD(); // Native UMG is owned by the controller.
}

int32 AMainHUD::GetDisplayedKillCount() const
{
    const APlayerCharacter* Player = Cast<APlayerCharacter>(GetOwningPawn());
    return Player ? Player->GetDefeatedEnemyCount() : 0;
}

int32 AMainHUD::GetDisplayedResultCount() const
{
    const AMainGameMode* Mode = GetWorld()->GetAuthGameMode<AMainGameMode>();
    return Mode ? Mode->GetResultKillCount() : 0;
}
