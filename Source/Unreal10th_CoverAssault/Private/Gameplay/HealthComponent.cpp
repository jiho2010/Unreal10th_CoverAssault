#include "Gameplay/HealthComponent.h"
#include "GameFramework/Actor.h"
UHealthComponent::UHealthComponent() { PrimaryComponentTick.bCanEverTick = false; }
void UHealthComponent::BeginPlay()
{
    Super::BeginPlay();
    ResetHealth();
    GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleDamage);
}
void UHealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetOwner()->OnTakeAnyDamage.RemoveDynamic(this, &UHealthComponent::HandleDamage);
    Super::EndPlay(EndPlayReason);
}
void UHealthComponent::ResetHealth()
{
    MaximumHealth = FMath::Max(1.0f, MaximumHealth);
    CurrentHealth = MaximumHealth;
    OnHealthChanged.Broadcast(CurrentHealth, MaximumHealth);
}
float UHealthComponent::ApplyDamage(float Amount)
{
    if (!IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.0f) return 0.0f;
    const float Applied = FMath::Min(CurrentHealth, Amount);
    CurrentHealth -= Applied;
    OnHealthChanged.Broadcast(CurrentHealth, MaximumHealth);
    if (!IsAlive()) OnHealthDepleted.Broadcast();
    return Applied;
}
void UHealthComponent::HandleDamage(AActor*, float Damage, const UDamageType*, AController*, AActor*)
{
    ApplyDamage(Damage);
}
