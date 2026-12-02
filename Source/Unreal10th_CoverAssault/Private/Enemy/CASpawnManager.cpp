#include "Enemy/CASpawnManager.h"
#include "Enemy/CAEnemyDrone.h"
#include "Enemy/CAMovePoint.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ACASpawnManager::ACASpawnManager()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    DroneClass = ACAEnemyDrone::StaticClass();
}

void ACASpawnManager::BeginPlay()
{
    Super::BeginPlay();
    if (bAutoStartInitialSpawn) StartInitialSpawning();
}

bool ACASpawnManager::StartInitialSpawning()
{
    if (bEndingPlay || bInitialStarted || !HasActorBegunPlay() || IsActorBeingDestroyed()) return false;
    bInitialStarted = true;
    TArray<AActor*> Actors;
    UGameplayStatics::GetAllActorsOfClass(this, ACAMovePoint::StaticClass(), Actors);
    for (AActor* Actor : Actors)
        if (ACAMovePoint* Point = Cast<ACAMovePoint>(Actor); IsValid(Point) && !Point->IsActorBeingDestroyed()) MovePoints.Add(Point);
    InitialPointCount = MovePoints.Num();
    bInitialSpawning = InitialPointCount > 0;
    if (bInitialSpawning) SpawnNextInitial();
    return true;
}

ACAMovePoint* ACASpawnManager::ReserveRandomPoint()
{
    TArray<ACAMovePoint*> Available;
    for (const auto& WeakPoint : MovePoints)
        if (ACAMovePoint* Point = WeakPoint.Get(); IsValid(Point) && !Point->IsActorBeingDestroyed() && !Point->IsOccupied()) Available.Add(Point);
    if (Available.IsEmpty()) return nullptr;
    ACAMovePoint* Point = Available[FMath::RandHelper(Available.Num())];
    return Point->TryReserve() ? Point : nullptr;
}

bool ACASpawnManager::HasFreePoint() const
{
    for (const auto& WeakPoint : MovePoints)
        if (ACAMovePoint* Point = WeakPoint.Get(); IsValid(Point) && !Point->IsActorBeingDestroyed() && !Point->IsOccupied()) return true;
    return false;
}

bool ACASpawnManager::SpawnAtPoint(ACAMovePoint* Point)
{
    if (!DroneClass)
    {
        Point->CancelReservation();
        return false;
    }
    const FTransform SpawnTransform = GetActorTransform();
    ACAEnemyDrone* Drone = GetWorld()->SpawnActorDeferred<ACAEnemyDrone>(DroneClass, SpawnTransform,
        nullptr, nullptr, ESpawnActorCollisionHandlingMethod::Undefined);
    if (!IsValid(Drone))
    {
        Point->CancelReservation();
        return false;
    }
    if (!Drone->AssignMovePoint(Point) || !Point->BindDrone(Drone))
    {
        Point->CancelReservation();
        Drone->Destroy();
        return false;
    }
    // Assignment precedes BeginPlay, so the drone starts its delay with a valid target.
    Drone->FinishSpawning(SpawnTransform);
    if (!IsValid(Drone) || Drone->IsActorBeingDestroyed() || !IsValid(Point)
        || Point->IsActorBeingDestroyed() || Point->GetCurrentDrone() != Drone)
    {
        if (IsValid(Drone) && !Drone->IsActorBeingDestroyed()) Drone->Destroy();
        return false; // The point's destruction subscription returns a bound reservation.
    }
    SpawnedDrones.RemoveAll([](const TWeakObjectPtr<ACAEnemyDrone>& Previous)
    {
        return !Previous.IsValid() || Previous->IsActorBeingDestroyed();
    });
    SpawnedDrones.Add(Drone);
    Drone->OnDefeated.AddUniqueDynamic(this, &ACASpawnManager::HandleDroneDefeated);
    return true;
}

void ACASpawnManager::SpawnNextInitial()
{
    if (!bInitialSpawning) return;
    ACAMovePoint* Point = ReserveRandomPoint();
    if (!Point)
    {
        bInitialSpawning = false;
        return;
    }
    ++SpawnAttempts;
    if (SpawnAtPoint(Point)) ++TotalSpawned;
    else ++FailedSpawns;
    if (!bInitialSpawning) return;
    if (!DroneClass || SpawnAttempts >= InitialPointCount || !HasFreePoint())
    {
        bInitialSpawning = false;
        return;
    }
    GetWorldTimerManager().SetTimer(SpawnTimer, this, &ACASpawnManager::SpawnNextInitial,
        FMath::Max(0.01f, SpawnInterval), false);
}

int32 ACASpawnManager::GetActiveDroneCount() const
{
    int32 Count = 0;
    for (const auto& Drone : SpawnedDrones)
        if (Drone.IsValid() && !Drone->IsActorBeingDestroyed() && !Drone->IsDead()) ++Count;
    return Count;
}

void ACASpawnManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    bEndingPlay = true;
    bInitialSpawning = false;
    GetWorldTimerManager().ClearTimer(SpawnTimer);
    for (const auto& WeakDrone : SpawnedDrones)
        if (ACAEnemyDrone* Drone = WeakDrone.Get())
            Drone->OnDefeated.RemoveDynamic(this, &ACASpawnManager::HandleDroneDefeated);
    MovePoints.Reset();
    SpawnedDrones.Reset();
    Super::EndPlay(EndPlayReason);
}

void ACASpawnManager::HandleDroneDefeated(ACAEnemyDrone* Drone)
{
    if (bEndingPlay || IsActorBeingDestroyed() || !IsValid(Drone) || !Drone->IsDead()
        || Drone->IsActorBeingDestroyed() || Drone->GetWorld() != GetWorld()) return;
    const int32 Removed = SpawnedDrones.RemoveAll([Drone](const TWeakObjectPtr<ACAEnemyDrone>& Tracked)
    {
        return Tracked.Get() == Drone;
    });
    if (Removed == 0) return;
    Drone->OnDefeated.RemoveDynamic(this, &ACASpawnManager::HandleDroneDefeated);
    if (!bReplenishOnDeath) return;
    ACAMovePoint* Point = ReserveRandomPoint();
    if (!Point) return;
    ++ReplacementAttempts;
    if (SpawnAtPoint(Point))
    {
        ++ReplacementSpawned;
        ++TotalSpawned;
    }
    else
    {
        ++FailedReplacements;
        ++FailedSpawns;
    }
}
