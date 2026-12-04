#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpawnManager.generated.h"
class AMovePoint;
class AEnemyDrone;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ASpawnManager : public AActor
{
    GENERATED_BODY()
public:
    ASpawnManager();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn") bool bAutoStartInitialSpawn = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn") bool bReplenishOnDeath = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0.01")) float SpawnInterval = 0.8f;
    // World-space ellipse. Keep SpawnRadius's serialized name for existing Y settings.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0", Units="cm", DisplayName="Spawn Y Radius")) float SpawnRadius = 600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0", Units="cm")) float SpawnXRadius = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0")) float SpawnHeightRange = 100.f;
    // Minimum 3D center-to-center distance from live drones at creation time.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0")) float MinSpawnDistance = 200.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn", meta=(ClampMin="0.01", Units="s")) float SpawnRetryDelay = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spawn") TSubclassOf<AEnemyDrone> DroneClass;
    UFUNCTION(BlueprintCallable) bool StartInitialSpawning();
#if WITH_EDITOR
    // Flags placed managers that would spawn the mesh-less native drone.
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
    UFUNCTION(BlueprintPure) bool IsInitialSpawning() const { return bInitialSpawning; }
    UFUNCTION(BlueprintPure) int32 GetInitialPointCount() const { return InitialPointCount; }
    UFUNCTION(BlueprintPure) int32 GetSpawnAttemptCount() const { return SpawnAttempts; }
    UFUNCTION(BlueprintPure) int32 GetTotalSpawnedCount() const { return TotalSpawned; }
    UFUNCTION(BlueprintPure) int32 GetFailedSpawnCount() const { return FailedSpawns; }
    UFUNCTION(BlueprintPure) int32 GetActiveDroneCount() const;
    UFUNCTION(BlueprintPure) int32 GetPendingReplacementCount() const { return PendingReplacements; }
    UFUNCTION(BlueprintPure) int32 GetReplacementAttemptCount() const { return ReplacementAttempts; }
    UFUNCTION(BlueprintPure) int32 GetReplacementSpawnedCount() const { return ReplacementSpawned; }
    UFUNCTION(BlueprintPure) int32 GetFailedReplacementCount() const { return FailedReplacements; }
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient) TArray<TWeakObjectPtr<AMovePoint>> MovePoints;
    UPROPERTY(Transient) TArray<TWeakObjectPtr<AEnemyDrone>> SpawnedDrones;
    FTimerHandle SpawnTimer, ReplacementRetryTimer;
    int32 InitialSpawned = 0, PendingReplacements = 0;
    bool bInitialStarted = false, bInitialSpawning = false, bEndingPlay = false;
    int32 InitialPointCount = 0, SpawnAttempts = 0, TotalSpawned = 0, FailedSpawns = 0;
    int32 ReplacementAttempts = 0, ReplacementSpawned = 0, FailedReplacements = 0;
    UFUNCTION() void HandleDroneDefeated(AEnemyDrone* Drone);
    AMovePoint* ReserveRandomPoint();
    bool HasFreePoint() const;
    bool SpawnAtPoint(AMovePoint* Point);
    void SpawnNextInitial();
    void TrySpawnPendingReplacement();
    void ScheduleReplacementRetry();
};
