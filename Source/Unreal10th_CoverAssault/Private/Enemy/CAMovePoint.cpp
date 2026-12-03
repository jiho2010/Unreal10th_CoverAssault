#include "Enemy/CAMovePoint.h"
#include "Components/SceneComponent.h"

ACAMovePoint::ACAMovePoint()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool ACAMovePoint::TryReserve()
{
    if (bOccupied) return false;
    bOccupied = true;
    return true;
}

bool ACAMovePoint::BindDrone(AActor* Drone)
{
    if (!bOccupied || CurrentDrone.IsValid() || !IsValid(Drone) || Drone == this
        || Drone->IsActorBeingDestroyed() || Drone->GetWorld() != GetWorld()) return false;
    CurrentDrone = Drone;
    Drone->OnDestroyed.AddDynamic(this, &ACAMovePoint::HandleDroneDestroyed);
    return true;
}

bool ACAMovePoint::CancelReservation()
{
    if (!bOccupied || CurrentDrone.IsValid()) return false;
    bOccupied = false;
    CurrentDrone.Reset();
    return true;
}

bool ACAMovePoint::ReleaseDrone(AActor* Drone)
{
    if (!bOccupied || !Drone || CurrentDrone.Get() != Drone) return false;
    Drone->OnDestroyed.RemoveDynamic(this, &ACAMovePoint::HandleDroneDestroyed);
    CurrentDrone.Reset();
    bOccupied = false;
    return true;
}

void ACAMovePoint::HandleDroneDestroyed(AActor* Drone)
{
    ReleaseDrone(Drone);
}

void ACAMovePoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (AActor* Drone = CurrentDrone.Get())
        Drone->OnDestroyed.RemoveDynamic(this, &ACAMovePoint::HandleDroneDestroyed);
    CurrentDrone.Reset();
    bOccupied = false;
    Super::EndPlay(EndPlayReason);
}
