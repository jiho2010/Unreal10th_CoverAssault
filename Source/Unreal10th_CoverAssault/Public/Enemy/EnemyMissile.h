#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyMissile.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UDecalComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** A telegraphed, single missile aimed at a fixed ground position. */
UCLASS()
class UNREAL10TH_COVERASSAULT_API AEnemyMissile : public AActor
{
    GENERATED_BODY()
public:
    AEnemyMissile();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Missile") TObjectPtr<UStaticMeshComponent> MissileMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Missile") TObjectPtr<UNiagaraComponent> TrailVFX;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Missile") TObjectPtr<UDecalComponent> WarningCircle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Flight", meta=(ClampMin="1")) float FlightSpeed = 900.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Flight", meta=(ClampMin="0.1")) float MinimumFlightTime = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Flight", meta=(ClampMin="0")) float FlightArcHeight = 150.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Warning", meta=(ClampMin="0")) float WarningLeadTime = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Warning") TObjectPtr<UMaterialInterface> WarningMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Explosion", meta=(ClampMin="1")) float ExplosionRadius = 180.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Explosion", meta=(ClampMin="0")) float Damage = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Explosion", meta=(ClampMin="0")) float ExplosionHeightTolerance = 150.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Explosion") TObjectPtr<UNiagaraSystem> ExplosionVFX;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Explosion", meta=(ClampMin="0.01")) float ExplosionVFXScale = 0.168f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Missile|Flight", meta=(ClampMin="1")) float CollisionRadius = 6.f;
    // Call before FinishSpawning; the target remains fixed even if the player moves.
    UFUNCTION(BlueprintCallable, Category="Missile") void InitializeAttack(FVector GroundLocation, FVector GroundNormal);
    UFUNCTION(BlueprintPure, Category="Missile") FVector GetImpactLocation() const { return TargetLocation; }
    UFUNCTION(BlueprintPure, Category="Missile") bool HasLaunched() const { return bLaunched; }
    UFUNCTION(BlueprintImplementableEvent, Category="Missile|Presentation") void OnLaunched();
    UFUNCTION(BlueprintImplementableEvent, Category="Missile|Presentation") void OnExploded(FVector Location);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WarningMID;
    UPROPERTY(Transient) TWeakObjectPtr<AActor> ImpactObstacle;
    FVector TargetLocation = FVector::ZeroVector;
    FVector SurfaceNormal = FVector::UpVector;
    FVector LaunchLocation = FVector::ZeroVector;
    float Elapsed = 0.f, TravelDuration = 1.f;
    bool bTargetInitialized = false, bLaunched = false, bExploded = false;
    void Explode();
};
