#include "Enemy/SpawnManager.h"
#include "Enemy/EnemyDrone.h"
#include "Enemy/DroneFlightComponent.h"
#include "Enemy/MovePoint.h"
#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult ASpawnManager::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);
    if (!HasAnyFlags(RF_ClassDefaultObject) && (!DroneClass || DroneClass->HasAnyClassFlags(CLASS_Native)))
        Context.AddWarning(NSLOCTEXT("CoverAssault", "SpawnDroneClass", "DroneClass is empty or the mesh-less native AEnemyDrone; assign BP_EnemyDrone."));
    return Result;
}
#endif

ASpawnManager::ASpawnManager()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    DroneClass = AEnemyDrone::StaticClass();
}

void ASpawnManager::BeginPlay()
{
    Super::BeginPlay();
    if (bAutoStartInitialSpawn) StartInitialSpawning();
}

bool ASpawnManager::StartInitialSpawning()
{
    if (bEndingPlay || bInitialStarted || !HasActorBegunPlay() || IsActorBeingDestroyed()) return false;
    bInitialStarted = true;
    TArray<AActor*> Actors;
    UGameplayStatics::GetAllActorsOfClass(this, AMovePoint::StaticClass(), Actors);
    for (AActor* Actor : Actors)
        if (AMovePoint* Point = Cast<AMovePoint>(Actor); IsValid(Point) && !Point->IsActorBeingDestroyed()) MovePoints.Add(Point);
    InitialPointCount = MovePoints.Num();
    bInitialSpawning = InitialPointCount > 0;
    if (bInitialSpawning) SpawnNextInitial();
    return true;
}

AMovePoint* ASpawnManager::ReserveRandomPoint()
{
    TArray<AMovePoint*> Available;
    for (const auto& WeakPoint : MovePoints)
        if (AMovePoint* Point = WeakPoint.Get(); IsValid(Point) && !Point->IsActorBeingDestroyed() && !Point->IsOccupied()) Available.Add(Point);
    if (Available.IsEmpty()) return nullptr;
    AMovePoint* Point = Available[FMath::RandHelper(Available.Num())];
    return Point->TryReserve() ? Point : nullptr;
}

bool ASpawnManager::HasFreePoint() const
{
    for (const auto& WeakPoint : MovePoints)
        if (AMovePoint* Point = WeakPoint.Get(); IsValid(Point) && !Point->IsActorBeingDestroyed() && !Point->IsOccupied()) return true;
    return false;
}

bool ASpawnManager::SpawnAtPoint(AMovePoint* Point)
{
    if (!DroneClass)
    {
        Point->CancelReservation();
        return false;
    }
    FTransform SpawnTransform = GetActorTransform();
    const FVector SpawnCenter = SpawnTransform.GetLocation();
    FVector SpawnLocation = SpawnCenter;
    const UCapsuleComponent* Capsule = DroneClass.GetDefaultObject()->GetCapsuleComponent();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DroneLaunch), false, this);
    TArray<AActor*> ExistingDrones;
    UGameplayStatics::GetAllActorsOfClass(this,AEnemyDrone::StaticClass(),ExistingDrones);
    const float MinimumDistanceSquared = FMath::Square(FMath::Max(0.f,MinSpawnDistance));
    bool bFoundSlot = false;
    for (int32 Attempt = 0; Attempt < 160; ++Attempt)
    {
        // Scale a uniform disk independently on X/Y. Y retains its saved radius and distribution.
        const float Angle = FMath::FRandRange(0.f, 2.f*PI);
        const float DiskRadius = FMath::Sqrt(FMath::FRand());
        const FVector Candidate = SpawnCenter + FVector(FMath::Cos(Angle)*DiskRadius*FMath::Max(0.f,SpawnXRadius), FMath::Sin(Angle)*DiskRadius*FMath::Max(0.f,SpawnRadius),
            FMath::FRandRange(-FMath::Max(0.f,SpawnHeightRange), FMath::Max(0.f,SpawnHeightRange)));
        bool bTooClose = false;
        for (AActor* Existing : ExistingDrones)
        {
            const AEnemyDrone* Other = Cast<AEnemyDrone>(Existing);
            if (IsValid(Other) && !Other->IsActorBeingDestroyed() && !Other->IsDead()
                && FVector::DistSquared(Candidate,Other->GetActorLocation()) < MinimumDistanceSquared)
            {
                bTooClose = true;
                break;
            }
        }
        if (bTooClose) continue;
        if (!GetWorld()->OverlapBlockingTestByProfile(Candidate, SpawnTransform.GetRotation(), Capsule->GetCollisionProfileName(), Shape, Query))
        { SpawnLocation = Candidate; bFoundSlot = true; break; }
    }
    if (!bFoundSlot) { Point->CancelReservation(); return false; }
    SpawnTransform.SetLocation(SpawnLocation);
    // The manager's editor rotation is not the drone's initial facing.
    // Use the player immediately, before BeginPlay and the launch delay.
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    FVector Facing = (Player ? Player->GetActorLocation() : Point->GetMoveLocation()) - SpawnLocation;
    Facing.Z = 0.f;
    if (!Facing.IsNearlyZero()) SpawnTransform.SetRotation(Facing.Rotation().Quaternion());
    AEnemyDrone* Drone = GetWorld()->SpawnActorDeferred<AEnemyDrone>(DroneClass, SpawnTransform,
        nullptr, nullptr, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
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
    SpawnedDrones.RemoveAll([](const TWeakObjectPtr<AEnemyDrone>& Previous)
    {
        return !Previous.IsValid() || Previous->IsActorBeingDestroyed();
    });
    SpawnedDrones.Add(Drone);
    Drone->OnDefeated.AddUniqueDynamic(this, &ASpawnManager::HandleDroneDefeated);
    return true;
}

void ASpawnManager::SpawnNextInitial()
{
    if (!bInitialSpawning || bEndingPlay || IsActorBeingDestroyed()) return;
    AMovePoint* Point = ReserveRandomPoint();
    if (!Point)
    {
        bInitialSpawning = false;
        return;
    }
    ++SpawnAttempts;
    const bool bSpawned = SpawnAtPoint(Point);
    if (bSpawned) { ++InitialSpawned; ++TotalSpawned; }
    else ++FailedSpawns;
    if (!bInitialSpawning) return;
    // Space/spacing failures don't consume the initial population quota.
    // A missing class is a configuration error, not a temporary lack of space.
    if (!DroneClass || InitialSpawned >= InitialPointCount || !HasFreePoint())
    {
        bInitialSpawning = false;
        return;
    }
    const float Delay = bSpawned ? SpawnInterval : SpawnRetryDelay;
    GetWorldTimerManager().SetTimer(SpawnTimer,this,&ASpawnManager::SpawnNextInitial,
        FMath::Max(0.01f,Delay),false);
}

int32 ASpawnManager::GetActiveDroneCount() const
{
    int32 Count = 0;
    for (const auto& Drone : SpawnedDrones)
        if (Drone.IsValid() && !Drone->IsActorBeingDestroyed() && !Drone->IsDead()) ++Count;
    return Count;
}

void ASpawnManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    bEndingPlay = true;
    bInitialSpawning = false;
    GetWorldTimerManager().ClearTimer(SpawnTimer);
    GetWorldTimerManager().ClearTimer(ReplacementRetryTimer);
    PendingReplacements = 0;
    for (const auto& WeakDrone : SpawnedDrones)
        if (AEnemyDrone* Drone = WeakDrone.Get())
            Drone->OnDefeated.RemoveDynamic(this, &ASpawnManager::HandleDroneDefeated);
    MovePoints.Reset();
    SpawnedDrones.Reset();
    Super::EndPlay(EndPlayReason);
}

void ASpawnManager::HandleDroneDefeated(AEnemyDrone* Drone)
{
    if (bEndingPlay || IsActorBeingDestroyed() || !IsValid(Drone) || !Drone->IsDead()
        || Drone->IsActorBeingDestroyed() || Drone->GetWorld() != GetWorld()) return;
    const int32 Removed = SpawnedDrones.RemoveAll([Drone](const TWeakObjectPtr<AEnemyDrone>& Tracked)
    {
        return Tracked.Get() == Drone;
    });
    if (Removed == 0) return;
    Drone->OnDefeated.RemoveDynamic(this,&ASpawnManager::HandleDroneDefeated);
    if (!bReplenishOnDeath) return;
    ++PendingReplacements;
    TrySpawnPendingReplacement();
}

void ASpawnManager::TrySpawnPendingReplacement()
{
    if (bEndingPlay || IsActorBeingDestroyed()) return;
    GetWorldTimerManager().ClearTimer(ReplacementRetryTimer);
    if (!bReplenishOnDeath) { PendingReplacements=0; return; }
    int32 ValidPoints = 0;
    for (const auto& WeakPoint : MovePoints)
        if (const AMovePoint* Point=WeakPoint.Get(); IsValid(Point) && !Point->IsActorBeingDestroyed()) ++ValidPoints;
    // If points were removed, discard debt that no longer has a destination.
    PendingReplacements=FMath::Min(PendingReplacements,FMath::Max(0,ValidPoints-GetActiveDroneCount()));
    if (PendingReplacements <= 0) return;
    AMovePoint* Point = ReserveRandomPoint();
    if (!Point) { ScheduleReplacementRetry(); return; }
    ++ReplacementAttempts;
    if (SpawnAtPoint(Point))
    {
        --PendingReplacements;
        ++ReplacementSpawned;
        ++TotalSpawned;
    }
    else
    {
        ++FailedReplacements;
        ++FailedSpawns;
        // SpawnAtPoint returns the reservation; keep the missing drone queued.
        if (!DroneClass) --PendingReplacements;
    }
    ScheduleReplacementRetry();
}

void ASpawnManager::ScheduleReplacementRetry()
{
    if (!bEndingPlay && !IsActorBeingDestroyed() && bReplenishOnDeath && DroneClass && PendingReplacements>0)
        GetWorldTimerManager().SetTimer(ReplacementRetryTimer,this,&ASpawnManager::TrySpawnPendingReplacement,
            FMath::Max(0.01f,SpawnRetryDelay),false);
}
