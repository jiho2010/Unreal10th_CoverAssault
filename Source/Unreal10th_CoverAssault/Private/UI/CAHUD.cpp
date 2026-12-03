#include "UI/CAHUD.h"
#include "Character/CAPlayerCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Game/CAGameMode.h"
#include "Gameplay/CAHealthComponent.h"
#include "Cover/CACoverComponent.h"
#include "Cover/CACoverActor.h"
#include "Weapons/CAWeapon.h"

void ACAHUD::DrawHUD()
{
    Super::DrawHUD(); // Native UMG is owned by the controller.
}

int32 ACAHUD::GetDisplayedKillCount() const
{
    const ACAPlayerCharacter* Player = Cast<ACAPlayerCharacter>(GetOwningPawn());
    return Player ? Player->GetDefeatedEnemyCount() : 0;
}

int32 ACAHUD::GetDisplayedResultCount() const
{
    const ACAGameMode* Mode = GetWorld()->GetAuthGameMode<ACAGameMode>();
    return Mode ? Mode->GetResultKillCount() : 0;
}
