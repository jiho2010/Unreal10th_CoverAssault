#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CAHealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCAHealthChanged, float, Current, float, Maximum);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCAHealthDepleted);

UCLASS(ClassGroup=(CoverAssault), meta=(BlueprintSpawnableComponent))
class UNREAL10TH_COVERASSAULT_API UCAHealthComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCAHealthComponent();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health", meta=(ClampMin="1.0"))
    float MaximumHealth = 100.0f;
    UPROPERTY(BlueprintAssignable) FCAHealthChanged OnHealthChanged;
    UPROPERTY(BlueprintAssignable) FCAHealthDepleted OnHealthDepleted;
    UFUNCTION(BlueprintPure) float GetCurrentHealth() const { return CurrentHealth; }
    UFUNCTION(BlueprintPure) bool IsAlive() const { return CurrentHealth > 0.0f; }
    UFUNCTION(BlueprintCallable) void ResetHealth();
    UFUNCTION(BlueprintCallable) float ApplyDamage(float Amount);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(VisibleInstanceOnly, Category="Health") float CurrentHealth = 0.0f;
    UFUNCTION() void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
        AController* InstigatorController, AActor* DamageCauser);
};
