#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Enemy/SpawnManager.h"
#include "Enemy/EnemyDrone.h"
#include "Enemy/DroneFlightComponent.h"
#include "Enemy/MovePoint.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"
namespace SpawnManagerTests
{
    struct FTestWorld
    {
        UWorld* World;
        FTestWorld()
        {
            const UWorld::InitializationValues Values = UWorld::InitializationValues()
                .AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
                .CreateAISystem(true).ShouldSimulatePhysics(false);
            World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
                ERHIFeatureLevel::Num, &Values);
            if (World)
            {
                GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
                World->InitializeActorsForPlay(FURL());
                World->GetWorldSettings()->NotifyBeginPlay();
            }
        }
        ~FTestWorld()
        {
            if (World)
            {
                World->EndPlay(EEndPlayReason::Quit);
                World->DestroyWorld(false);
                GEngine->DestroyWorldContext(World);
            }
        }
        template<typename T> T* Spawn(FVector Location = FVector::ZeroVector)
        {
            if (!World) return nullptr;
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            T* Actor = World->SpawnActor<T>(Location, FRotator::ZeroRotator, Params);
            return Actor;
        }
    };
}


namespace SpawnManagerTests
{
    ASpawnManager* Manager(FTestWorld& Scope, bool bAutoStart, FVector Origin = FVector(0, 0, 880))
    {
        const FTransform Transform(FRotator::ZeroRotator, Origin);
        ASpawnManager* Result = Scope.World->SpawnActorDeferred<ASpawnManager>(ASpawnManager::StaticClass(),
            Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (Result)
        {
            Result->bAutoStartInitialSpawn = bAutoStart;
            Result->FinishSpawning(Transform);
        }
        return Result;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpawnManagerInitialTest,
    "CoverAssault.Enemy.SpawnManager.EmptyAndAutomaticSpawn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpawnManagerInitialTest::RunTest(const FString& Parameters)
{
    SpawnManagerTests::FTestWorld Empty;
    ASpawnManager* NoPoints = SpawnManagerTests::Manager(Empty, true);
    if (!TestNotNull(TEXT("Empty-world manager spawns"), NoPoints)) return false;
    TestEqual(TEXT("Empty world has zero initial points"), NoPoints->GetInitialPointCount(), 0);
    TestFalse(TEXT("Empty world does not leave a running batch"), NoPoints->IsInitialSpawning());
    TestEqual(TEXT("Empty world spawns no drones"), NoPoints->GetTotalSpawnedCount(), 0);
    TestFalse(TEXT("An initialized manager cannot start twice"), NoPoints->StartInitialSpawning());
    SpawnManagerTests::FTestWorld Scope;
    AMovePoint* Point = Scope.Spawn<AMovePoint>(FVector(1000, 50, 100));
    ASpawnManager* Manager = SpawnManagerTests::Manager(Scope, true);
    if (!Point || !Manager) { AddError(TEXT("Spawn setup failed")); return false; }
    TestEqual(TEXT("Original interval defaults to half a second"), Manager->SpawnInterval, 0.5f);
    TestEqual(TEXT("First spawn happens in BeginPlay without waiting for interval"), Manager->GetTotalSpawnedCount(), 1);
    TestEqual(TEXT("One point requires one attempt"), Manager->GetSpawnAttemptCount(), 1);
    TestEqual(TEXT("Successful spawn records no failure"), Manager->GetFailedSpawnCount(), 0);
    AEnemyDrone* Drone = Cast<AEnemyDrone>(Point->GetCurrentDrone());
    if (!TestNotNull(TEXT("Point tracks an actual drone"), Drone)) return false;
    TestTrue(TEXT("Point and drone reference one another"), Point->IsOccupied() && Drone->GetMovePoint() == Point);
    const FVector SpawnOffset = Drone->GetActorLocation() - Manager->GetActorLocation();
    TestTrue(TEXT("Spawn stays within configured horizontal radius"), SpawnOffset.Size2D() <= Manager->SpawnRadius + .01f);
    TestTrue(TEXT("Spawn stays within configured height range around manager Z"), FMath::Abs(SpawnOffset.Z) <= Manager->SpawnHeightRange + .01f);
    TestTrue(TEXT("Deferred spawn assigns target before delayed movement starts"), Drone->GetMovementState() == EDroneMovementState::Waiting);
    TestFalse(TEXT("Initial batch ends after filling its point"), Manager->IsInitialSpawning());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpawnManagerRollbackTest,
    "CoverAssault.Enemy.SpawnManager.FailureReturnsReservation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpawnManagerRollbackTest::RunTest(const FString& Parameters)
{
    SpawnManagerTests::FTestWorld Scope;
    AMovePoint* Point = Scope.Spawn<AMovePoint>();
    ASpawnManager* Manager = SpawnManagerTests::Manager(Scope, false);
    if (!Point || !Manager) { AddError(TEXT("Spawn setup failed")); return false; }
    Manager->DroneClass = nullptr;
    TestTrue(TEXT("A configured batch can start"), Manager->StartInitialSpawning());
    TestEqual(TEXT("Missing class counts one failed attempt"), Manager->GetFailedSpawnCount(), 1);
    TestEqual(TEXT("Failed spawn does not increment total"), Manager->GetTotalSpawnedCount(), 0);
    TestFalse(TEXT("Failed spawn returns its reservation"), Point->IsOccupied());
    TestNull(TEXT("Failed spawn leaves no occupant"), Point->GetCurrentDrone());
    TestFalse(TEXT("Invalid class does not retry indefinitely"), Manager->IsInitialSpawning());
    TestFalse(TEXT("Duplicate start cannot create another batch"), Manager->StartInitialSpawning());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpawnManagerPoolTest,
    "CoverAssault.Enemy.SpawnManager.SharedPoolAndCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpawnManagerPoolTest::RunTest(const FString& Parameters)
{
    SpawnManagerTests::FTestWorld Scope;
    AMovePoint* Held = Scope.Spawn<AMovePoint>();
    AMovePoint* Free = Scope.Spawn<AMovePoint>(FVector(600, 0, 100));
    if (!Held || !Free) { AddError(TEXT("Point setup failed")); return false; }
    Held->TryReserve();
    Free->bCanSpawn = false;
    ASpawnManager* Manager = SpawnManagerTests::Manager(Scope, true);
    if (!Manager) { AddError(TEXT("Manager setup failed")); return false; }
    TestEqual(TEXT("Snapshot includes all points"), Manager->GetInitialPointCount(), 2);
    TestEqual(TEXT("Only the unoccupied point receives a drone"), Manager->GetTotalSpawnedCount(), 1);
    TestNull(TEXT("Existing reservation is not stolen"), Held->GetCurrentDrone());
    AEnemyDrone* Drone = Cast<AEnemyDrone>(Free->GetCurrentDrone());
    if (!TestNotNull(TEXT("Original unused CanSpawn flag is not introduced as a filter"), Drone)) return false;
    TestFalse(TEXT("No free points finishes the initial batch"), Manager->IsInitialSpawning());
    Drone->Destroy();
    TestFalse(TEXT("Destroyed drone returns its point"), Free->IsOccupied());
    TestEqual(TEXT("Destroyed drone is excluded from live count"), Manager->GetActiveDroneCount(), 0);
    TestEqual(TEXT("Destruction does not start replenishment in this stage"), Manager->GetTotalSpawnedCount(), 1);
    Held->CancelReservation();
    ASpawnManager* Pending = SpawnManagerTests::Manager(Scope, true, FVector(1200,0,880));
    if (!Pending) { AddError(TEXT("Pending manager setup failed")); return false; }
    TestTrue(TEXT("Two free points leave a pending interval"), Pending->IsInitialSpawning());
    TestTrue(TEXT("Manager can be destroyed mid-batch"), Pending->Destroy());
    TestFalse(TEXT("Manager EndPlay stops its batch"), Pending->IsInitialSpawning());
    return true;
}
#endif
