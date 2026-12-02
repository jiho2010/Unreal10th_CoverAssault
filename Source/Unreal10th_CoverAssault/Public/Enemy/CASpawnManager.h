#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CASpawnManager.generated.h"
class ACAMovePoint;
class ACAEnemyDrone;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACASpawnManager : public AActor
{
    GENERATED_BODY()
public:
    ACASpawnManager();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn") bool bAutoStartInitialSpawn = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn") bool bReplenishOnDeath = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0.01")) float SpawnInterval = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn") TSubclassOf<ACAEnemyDrone> DroneClass;
    UFUNCTION(BlueprintCallable) bool StartInitialSpawning();
    UFUNCTION(BlueprintPure) bool IsInitialSpawning() const { return bInitialSpawning; }
    UFUNCTION(BlueprintPure) int32 GetInitialPointCount() const { return InitialPointCount; }
    UFUNCTION(BlueprintPure) int32 GetSpawnAttemptCount() const { return SpawnAttempts; }
    UFUNCTION(BlueprintPure) int32 GetTotalSpawnedCount() const { return TotalSpawned; }
    UFUNCTION(BlueprintPure) int32 GetFailedSpawnCount() const { return FailedSpawns; }
    UFUNCTION(BlueprintPure) int32 GetActiveDroneCount() const;
    UFUNCTION(BlueprintPure) int32 GetReplacementAttemptCount() const { return ReplacementAttempts; }
    UFUNCTION(BlueprintPure) int32 GetReplacementSpawnedCount() const { return ReplacementSpawned; }
    UFUNCTION(BlueprintPure) int32 GetFailedReplacementCount() const { return FailedReplacements; }
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient) TArray<TWeakObjectPtr<ACAMovePoint>> MovePoints;
    UPROPERTY(Transient) TArray<TWeakObjectPtr<ACAEnemyDrone>> SpawnedDrones;
    FTimerHandle SpawnTimer;
    bool bInitialStarted = false, bInitialSpawning = false, bEndingPlay = false;
    int32 InitialPointCount = 0, SpawnAttempts = 0, TotalSpawned = 0, FailedSpawns = 0;
    int32 ReplacementAttempts = 0, ReplacementSpawned = 0, FailedReplacements = 0;
    UFUNCTION() void HandleDroneDefeated(ACAEnemyDrone* Drone);
    ACAMovePoint* ReserveRandomPoint();
    bool HasFreePoint() const;
    bool SpawnAtPoint(ACAMovePoint* Point);
    void SpawnNextInitial();
};
