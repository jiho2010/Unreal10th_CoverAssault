#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CAEnemyBullet.generated.h"
class UCapsuleComponent;
class UProjectileMovementComponent;
class UStaticMeshComponent;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAEnemyBullet : public AActor
{
    GENERATED_BODY()
public:
    ACAEnemyBullet();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bullet") float Damage = 10.0f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCapsuleComponent> Collision;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UProjectileMovementComponent> ProjectileMovement;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Cylinder;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Cone;
protected:
    virtual void BeginPlay() override;
private:
    bool bConsumed = false;
    UFUNCTION() void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
