#pragma once
#include "CoreMinimal.h"
#include "AITypes.h"
#include "GameFramework/Character.h"
#include "CAEnemyDrone.generated.h"
class ACAMovePoint;
class UCAHealthComponent;
class UWidgetComponent;
class ACAEnemyBullet;
class ACAPlayerCharacter;
class UPathFollowingComponent;
struct FPathFollowingResult;

UENUM(BlueprintType)
enum class ECADroneMovementState : uint8 { Idle, Waiting, Moving, Arrived, Failed };
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCADroneMovementFinished, bool, bSuccess);

class ACAEnemyDrone;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCADroneDefeated, ACAEnemyDrone*, Drone);

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAEnemyDrone : public ACharacter
{
    GENERATED_BODY()
public:
    ACAEnemyDrone();
    UPROPERTY(BlueprintAssignable, Category="Drone|Health") FCADroneDefeated OnDefeated;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Drone|Health") TObjectPtr<UCAHealthComponent> HealthComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Drone|Health") TObjectPtr<UWidgetComponent> HealthBarWidget;
    UFUNCTION(BlueprintPure) bool IsDead() const { return bIsDead; }
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Attack", meta=(ClampMin="0.01")) float AttackInterval = 3.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Attack", meta=(ClampMin="0.01")) float BurstShotInterval = 0.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Attack") TSubclassOf<ACAEnemyBullet> BulletClass;
    UFUNCTION(BlueprintPure) bool CanAttack() const { return bCanAttack; }
    UFUNCTION(BlueprintPure) int32 GetShotsFired() const { return ShotsFired; }
    UFUNCTION(BlueprintPure) ACAPlayerCharacter* GetAttackTarget() const { return AttackTarget.Get(); }
    UFUNCTION(BlueprintCallable) void StopAttacking();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Movement", meta=(ClampMin="0.0")) float InitialMoveDelay = 1.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drone|Movement", meta=(ClampMin="0.0")) float AcceptanceRadius = 5.0f;
    UPROPERTY(BlueprintAssignable) FCADroneMovementFinished OnMovementFinished;
    UFUNCTION(BlueprintCallable) bool AssignMovePoint(ACAMovePoint* Point);
    UFUNCTION(BlueprintPure) ACAMovePoint* GetMovePoint() const { return MovePoint.Get(); }
    UFUNCTION(BlueprintPure) ECADroneMovementState GetMovementState() const { return MovementState; }
    UFUNCTION(BlueprintPure) bool IsArrived() const { return MovementState == ECADroneMovementState::Arrived; }
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(EditInstanceOnly, Category="Drone|Movement") TWeakObjectPtr<ACAMovePoint> MovePoint;
    UPROPERTY(Transient, VisibleInstanceOnly, Category="Drone|Movement") ECADroneMovementState MovementState = ECADroneMovementState::Idle;
    TWeakObjectPtr<UPathFollowingComponent> BoundPathFollowing;
    FDelegateHandle MoveCompletedHandle;
    FAIRequestID ActiveMoveRequest = FAIRequestID::InvalidRequest;
    FTimerHandle MoveDelayTimer, InstantResultTimer;
    UPROPERTY(Transient) TWeakObjectPtr<ACAPlayerCharacter> AttackTarget;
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
    void ScheduleMovement();
    void StartMovement();
    void FinishMovement(bool bSuccess);
    void ClearMoveBinding();
    void HandleMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result);
    UFUNCTION() void HandlePointDestroyed(AActor* Point);
};
