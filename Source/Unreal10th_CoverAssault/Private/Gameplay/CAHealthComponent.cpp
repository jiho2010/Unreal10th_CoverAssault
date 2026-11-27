#include "Gameplay/CAHealthComponent.h"
#include "GameFramework/Actor.h"
UCAHealthComponent::UCAHealthComponent() { PrimaryComponentTick.bCanEverTick = false; }
void UCAHealthComponent::BeginPlay()
{
    Super::BeginPlay();
    ResetHealth();
    GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UCAHealthComponent::HandleDamage);
}
void UCAHealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetOwner()->OnTakeAnyDamage.RemoveDynamic(this, &UCAHealthComponent::HandleDamage);
    Super::EndPlay(EndPlayReason);
}
void UCAHealthComponent::ResetHealth()
{
    MaximumHealth = FMath::Max(1.0f, MaximumHealth);
    CurrentHealth = MaximumHealth;
    OnHealthChanged.Broadcast(CurrentHealth, MaximumHealth);
}
float UCAHealthComponent::ApplyDamage(float Amount)
{
    if (!IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.0f) return 0.0f;
    const float Applied = FMath::Min(CurrentHealth, Amount);
    CurrentHealth -= Applied;
    OnHealthChanged.Broadcast(CurrentHealth, MaximumHealth);
    if (!IsAlive()) OnHealthDepleted.Broadcast();
    return Applied;
}
void UCAHealthComponent::HandleDamage(AActor*, float Damage, const UDamageType*, AController*, AActor*)
{
    ApplyDamage(Damage);
}
