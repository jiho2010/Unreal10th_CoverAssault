#include "Enemy/MovePoint.h"
#include "Components/SceneComponent.h"

AMovePoint::AMovePoint()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool AMovePoint::TryReserve()
{
    if (bOccupied) return false;
    bOccupied = true;
    return true;
}

bool AMovePoint::BindDrone(AActor* Drone)
{
    if (!bOccupied || CurrentDrone.IsValid() || !IsValid(Drone) || Drone == this
        || Drone->IsActorBeingDestroyed() || Drone->GetWorld() != GetWorld()) return false;
    CurrentDrone = Drone;
    Drone->OnDestroyed.AddDynamic(this, &AMovePoint::HandleDroneDestroyed);
    return true;
}

bool AMovePoint::CancelReservation()
{
    if (!bOccupied || CurrentDrone.IsValid()) return false;
    bOccupied = false;
    CurrentDrone.Reset();
    return true;
}

bool AMovePoint::ReleaseDrone(AActor* Drone)
{
    if (!bOccupied || !Drone || CurrentDrone.Get() != Drone) return false;
    Drone->OnDestroyed.RemoveDynamic(this, &AMovePoint::HandleDroneDestroyed);
    CurrentDrone.Reset();
    bOccupied = false;
    return true;
}

void AMovePoint::HandleDroneDestroyed(AActor* Drone)
{
    ReleaseDrone(Drone);
}

void AMovePoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (AActor* Drone = CurrentDrone.Get())
        Drone->OnDestroyed.RemoveDynamic(this, &AMovePoint::HandleDroneDestroyed);
    CurrentDrone.Reset();
    bOccupied = false;
    Super::EndPlay(EndPlayReason);
}
