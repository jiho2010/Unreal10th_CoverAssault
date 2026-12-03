#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CADamageEventProbe.generated.h"
class AActor;
class AController;
class UDamageType;
class UPrimitiveComponent;

// Transient fixture for development smoke tests; never spawned as gameplay content.
UCLASS(Transient, NotBlueprintable)
class UCADamageEventProbe : public UObject
{
    GENERATED_BODY()
public:
    int32 AnyDamageCalls = 0;
    int32 PointDamageCalls = 0;
    int32 HealthChanges = 0;
    float LastDamage = 0.0f;
    float LastHealth = 0.0f;
    UFUNCTION() void HandleAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
        AController* InstigatorController, AActor* DamageCauser)
    {
        ++AnyDamageCalls;
        LastDamage = Damage;
    }
    UFUNCTION() void HandlePointDamage(AActor* DamagedActor, float Damage, AController* InstigatorController,
        FVector HitLocation, UPrimitiveComponent* HitComponent, FName BoneName, FVector ShotDirection,
        const UDamageType* DamageType, AActor* DamageCauser)
    {
        ++PointDamageCalls;
    }
    UFUNCTION() void HandleHealthChanged(float Current, float Maximum)
    {
        ++HealthChanges;
        LastHealth = Current;
    }
};
