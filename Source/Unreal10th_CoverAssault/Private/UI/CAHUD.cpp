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
    Super::DrawHUD();
    const ACAPlayerCharacter* Player = Cast<ACAPlayerCharacter>(GetOwningPawn());
    if (!Canvas || !Player) return;
    const UCAHealthComponent* Health = Player->GetHealthComponent();
    const float HealthFraction = FMath::Clamp(Health->GetCurrentHealth()
        / FMath::Max(1.0f, Health->MaximumHealth), 0.0f, 1.0f);
    DrawText(FString::Printf(TEXT("HEALTH %.0f / %.0f"),
        Health->GetCurrentHealth(), Health->MaximumHealth),
        FLinearColor::White, 32.0f, 24.0f, nullptr, 1.4f);
    DrawRect(FLinearColor(0.18f, 0.18f, 0.18f), 32.0f, 60.0f, 240.0f, 18.0f);
    DrawRect(FLinearColor(0.85f, 0.1f, 0.15f), 32.0f, 60.0f,
        240.0f * HealthFraction, 18.0f);

    if (const ACAWeapon* Weapon = Player->GetWeapon())
        DrawText(FString::Printf(TEXT("AMMO %d / %d%s"), Weapon->GetAmmo(), Weapon->MagazineCapacity,
            Weapon->IsReloading() ? TEXT("  RELOADING") : TEXT("")),
            FLinearColor::White, 32, 90, nullptr, 1.2f);
    const ACACoverActor* Cover = Player->CoverComponent->GetCurrentCover();
    if (Cover)
        DrawText(FString::Printf(TEXT("COVER %.0f / %.0f   R: Reload   F: Exit"),
            Cover->HealthComponent->GetCurrentHealth(), Cover->HealthComponent->MaximumHealth),
            FLinearColor::White, 32, 120);
    else if (Player->CoverComponent->GetAvailableCover())
        DrawText(TEXT("F: Take cover"), FLinearColor::White, 32, 120);
    DrawText(TEXT("A/D: Move   Space: Jump   RMB: Aim   LMB: Fire"), FLinearColor::White, 32, Canvas->ClipY - 40);
    if (Player->IsAiming())
    {
        const float X = Canvas->ClipX * 0.5f;
        const float Y = Canvas->ClipY * 0.5f;
        DrawLine(X - 7.0f, Y, X + 7.0f, Y, FLinearColor::White, 1.5f);
        DrawLine(X, Y - 7.0f, X, Y + 7.0f, FLinearColor::White, 1.5f);
    }
    const ACAGameMode* Mode = GetWorld()->GetAuthGameMode<ACAGameMode>();
    if (Mode && Mode->IsRunOver())
    {
        DrawText(TEXT("GAME OVER"), FLinearColor::White,
            Canvas->ClipX * 0.5f - 100.0f, Canvas->ClipY * 0.45f, nullptr, 2.0f);
        DrawText(TEXT("Press Enter to restart"), FLinearColor::White,
            Canvas->ClipX * 0.5f - 100.0f, Canvas->ClipY * 0.45f + 40.0f);
    }
}
