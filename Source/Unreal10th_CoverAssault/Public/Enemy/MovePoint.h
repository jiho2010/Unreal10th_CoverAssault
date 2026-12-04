#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MovePoint.generated.h"

UCLASS()
class UNREAL10TH_COVERASSAULT_API AMovePoint : public AActor
{
    GENERATED_BODY()
public:
    AMovePoint();
    // Original data field; the original spawn manager filters only occupancy.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="MovePoint") bool bCanSpawn = true;
    // Named GetMoveLocation so it does not hide AActor::GetTargetLocation(AActor*).
    UFUNCTION(BlueprintPure) FVector GetMoveLocation() const { return GetActorLocation(); }
    UFUNCTION(BlueprintPure) bool IsOccupied() const { return bOccupied; }
    UFUNCTION(BlueprintPure) AActor* GetCurrentDrone() const { return CurrentDrone.Get(); }
    // Reservation protocol owned by ASpawnManager/AEnemyDrone. BlueprintProtected keeps other
    // Blueprints from calling it and breaking occupancy; editor Python tests can still reach it.
    UFUNCTION(BlueprintCallable, meta=(BlueprintProtected="true")) bool TryReserve();
    UFUNCTION(BlueprintCallable, meta=(BlueprintProtected="true")) bool BindDrone(AActor* Drone);
    UFUNCTION(BlueprintCallable, meta=(BlueprintProtected="true")) bool CancelReservation();
    UFUNCTION(BlueprintCallable, meta=(BlueprintProtected="true")) bool ReleaseDrone(AActor* Drone);
protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient, VisibleInstanceOnly, Category="MovePoint") bool bOccupied = false;
    UPROPERTY(Transient, VisibleInstanceOnly, Category="MovePoint") TWeakObjectPtr<AActor> CurrentDrone;
    UFUNCTION() void HandleDroneDestroyed(AActor* Drone);
};
