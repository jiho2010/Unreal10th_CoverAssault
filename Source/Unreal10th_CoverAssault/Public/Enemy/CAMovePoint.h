#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CAMovePoint.generated.h"

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAMovePoint : public AActor
{
    GENERATED_BODY()
public:
    ACAMovePoint();
    // Original data field; the original spawn manager filters only occupancy.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="MovePoint") bool bCanSpawn = true;
    UFUNCTION(BlueprintPure) FVector GetTargetLocation() const { return GetActorLocation(); }
    UFUNCTION(BlueprintPure) bool IsOccupied() const { return bOccupied; }
    UFUNCTION(BlueprintPure) AActor* GetCurrentDrone() const { return CurrentDrone.Get(); }
    UFUNCTION(BlueprintCallable) bool TryReserve();
    UFUNCTION(BlueprintCallable) bool BindDrone(AActor* Drone);
    UFUNCTION(BlueprintCallable) bool CancelReservation();
    UFUNCTION(BlueprintCallable) bool ReleaseDrone(AActor* Drone);
protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient, VisibleInstanceOnly, Category="MovePoint") bool bOccupied = false;
    UPROPERTY(Transient, VisibleInstanceOnly, Category="MovePoint") TWeakObjectPtr<AActor> CurrentDrone;
    UFUNCTION() void HandleDroneDestroyed(AActor* Drone);
};
