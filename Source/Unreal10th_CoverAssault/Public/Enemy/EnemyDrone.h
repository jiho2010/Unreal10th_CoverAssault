#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyDrone.generated.h"
class AMovePoint;
class UHealthComponent;
class UWidgetComponent;
class AEnemyBullet;
class APlayerCharacter;
class UDroneFlightComponent;

UENUM(BlueprintType)
enum class EDroneMovementState : uint8 { Idle, Waiting, Moving, Arrived, Failed };
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDroneMovementFinished, bool, bSuccess);

class AEnemyDrone;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDroneDefeated, AEnemyDrone*, Drone);

UCLASS()
class UNREAL10TH_COVERASSAULT_API AEnemyDrone : public ACharacter
{
    GENERATED_BODY()
public:
    AEnemyDrone();
    UPROPERTY(BlueprintAssignable, Category="Drone|Health") FDroneDefeated OnDefeated;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Drone|Movement") TObjectPtr<UDroneFlightComponent> FlightComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Drone|Health") TObjectPtr<UHealthComponent> HealthComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Drone|Health") TObjectPtr<UWidgetComponent> HealthBarWidget;
    UFUNCTION(BlueprintPure) bool IsDead() const { return bIsDead; }
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Attack", meta=(ClampMin="0.01")) float AttackInterval = 3.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Attack", meta=(ClampMin="0.01")) float BurstShotInterval = 0.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Attack") TSubclassOf<AEnemyBullet> BulletClass;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Attack", meta=(ClampMin="1")) int32 ShotsPerBurst = 3;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Drone|Attack") FName MuzzleSocketName = TEXT("Muzzle");
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Health") FLinearColor HealthBarColor = FLinearColor::Red;
    UFUNCTION(BlueprintPure) bool CanAttack() const { return bCanAttack; }
    UFUNCTION(BlueprintPure) int32 GetShotsFired() const { return ShotsFired; }
    UFUNCTION(BlueprintPure) APlayerCharacter* GetAttackTarget() const { return AttackTarget.Get(); }
    UFUNCTION(BlueprintCallable) void StopAttacking();
    UFUNCTION(BlueprintImplementableEvent, Category="Drone|Presentation") void OnProjectileFired();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Movement", meta=(ClampMin="0.0")) float InitialMoveDelay = 1.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Movement", meta=(ClampMin="0.0")) float AcceptanceRadius = 5.0f;
    UPROPERTY(BlueprintAssignable) FDroneMovementFinished OnMovementFinished;
    UFUNCTION(BlueprintCallable) bool AssignMovePoint(AMovePoint* Point);
    UFUNCTION(BlueprintPure) AMovePoint* GetMovePoint() const { return MovePoint.Get(); }
    UFUNCTION(BlueprintPure) EDroneMovementState GetMovementState() const { return MovementState; }
    UFUNCTION(BlueprintPure) bool IsArrived() const { return MovementState == EDroneMovementState::Arrived; }
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(EditInstanceOnly, Category="Drone|Movement") TWeakObjectPtr<AMovePoint> MovePoint;
    UPROPERTY(Transient, VisibleInstanceOnly, Category="Drone|Movement") EDroneMovementState MovementState = EDroneMovementState::Idle;
    FTimerHandle MoveDelayTimer;
    UPROPERTY(Transient) TWeakObjectPtr<APlayerCharacter> AttackTarget;
    FTimerHandle AttackTimer, BurstTimer;
    bool bCanAttack = false;
    int32 ShotsFired = 0, BurstShotsRemaining = 0;
    void BeginAttacking();
    void StartBurst();
    void FireBurstShot();
    void FaceAttackTarget();
    UPROPERTY(Transient, VisibleInstanceOnly, Category="Drone|Health") bool bIsDead = false;
    UFUNCTION() void UpdateHealthBar(float Current, float Maximum);
    UFUNCTION() void HandleHealthDepleted();
    void ConfigureDroneMovementIgnores(bool bIgnore);
    void ScheduleMovement();
    void StartMovement();
    void FinishMovement(bool bSuccess);
    UFUNCTION() void HandlePointDestroyed(AActor* Point);
};
