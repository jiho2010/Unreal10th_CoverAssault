#include "Gameplay/PlayerLifeComponent.h"
#include "Engine/World.h"

UPlayerLifeComponent::UPlayerLifeComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UPlayerLifeComponent::BeginPlay()
{
    Super::BeginPlay();
    InitializeLives();
}

void UPlayerLifeComponent::InitializeLives()
{
    MaximumLives = FMath::Max(1, MaximumLives);
    CurrentLives = FMath::Clamp(StartingLives, 1, MaximumLives);
    LastHitTime = -1.0e30;
    OnLivesChanged.Broadcast(CurrentLives, MaximumLives);
}

double UPlayerLifeComponent::GetClockSeconds() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetTimeSeconds() : 0.0;
}

bool UPlayerLifeComponent::IsInvulnerable() const
{
    return InvulnerabilitySeconds > 0.0f
        && GetClockSeconds() - LastHitTime < InvulnerabilitySeconds;
}

bool UPlayerLifeComponent::ApplyHit()
{
    if (!IsAlive() || IsInvulnerable())
    {
        return false;
    }

    CurrentLives = FMath::Max(0, CurrentLives - FMath::Max(1, LivesLostPerHit));
    LastHitTime = GetClockSeconds();
    OnLivesChanged.Broadcast(CurrentLives, MaximumLives);
    if (!IsAlive())
    {
        OnLivesDepleted.Broadcast();
    }
    return true;
}

int32 UPlayerLifeComponent::TryRecover(ELifeRecoveryTrigger Trigger)
{
    if (!IsAlive() || Trigger == ELifeRecoveryTrigger::Disabled
        || RecoveryTrigger != Trigger || RecoveryAmount <= 0)
    {
        return 0;
    }

    const int32 Recovered = FMath::Min(RecoveryAmount, FMath::Max(0, MaximumLives - CurrentLives));
    if (Recovered > 0)
    {
        CurrentLives += Recovered;
        OnLivesChanged.Broadcast(CurrentLives, MaximumLives);
    }
    return Recovered;
}
