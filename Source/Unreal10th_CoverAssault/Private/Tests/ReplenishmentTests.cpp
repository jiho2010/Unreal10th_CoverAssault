#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Enemy/SpawnManager.h"
#include "Enemy/EnemyDrone.h"
#include "Enemy/DroneFlightComponent.h"
#include "Enemy/MovePoint.h"
#include "Gameplay/HealthComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"
namespace ReplenishmentTests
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
namespace ReplenishmentTests
{
    ASpawnManager* Start(FTestWorld& Scope)
    {
        const FTransform Transform(FVector(0, 0, 880));
        ASpawnManager* Manager = Scope.World->SpawnActorDeferred<ASpawnManager>(ASpawnManager::StaticClass(),
            Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        Manager->bAutoStartInitialSpawn = false;
        Manager->FinishSpawning(Transform);
        Manager->StartInitialSpawning();
        return Manager;
    }
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplacementOnce,
    "CoverAssault.Enemy.Replenishment.ImmediateAndOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReplacementOnce::RunTest(const FString&)
{
    ReplenishmentTests::FTestWorld Scope;
    AMovePoint* Point = Scope.Spawn<AMovePoint>(FVector(900, 0, 0));
    ASpawnManager* Manager = ReplenishmentTests::Start(Scope);
    AEnemyDrone* Drone = Cast<AEnemyDrone>(Point->GetCurrentDrone());
    if (!TestNotNull(TEXT("Initial drone"), Drone)) return false;
    Drone->HealthComponent->ApplyDamage(100);
    AEnemyDrone* Replacement = Cast<AEnemyDrone>(Point->GetCurrentDrone());
    if (!TestNotNull(TEXT("Immediate replacement"), Replacement)) return false;
    TestTrue(TEXT("Different actor"), Replacement != Drone);
    TestTrue(TEXT("Old drone dead"), Drone->IsDead());
    const FVector SpawnOffset = Replacement->GetActorLocation() - Manager->GetActorLocation();
    TestTrue(TEXT("Spawn stays within configured horizontal radius"), SpawnOffset.Size2D() <= Manager->SpawnRadius + .01f);
    TestTrue(TEXT("Spawn stays within configured height range around manager Z"), FMath::Abs(SpawnOffset.Z) <= Manager->SpawnHeightRange + .01f);
    TestEqual(TEXT("Replacement full health"), Replacement->HealthComponent->GetCurrentHealth(), 100.0f);
    TestEqual(TEXT("Replacement target"), Replacement->GetMovePoint(), Point);
    TestEqual(TEXT("Original move delay state"), Replacement->GetMovementState(), EDroneMovementState::Waiting);
    TestEqual(TEXT("One initial attempt"), Manager->GetSpawnAttemptCount(), 1);
    TestEqual(TEXT("One replacement attempt"), Manager->GetReplacementAttemptCount(), 1);
    TestEqual(TEXT("One replacement success"), Manager->GetReplacementSpawnedCount(), 1);
    TestEqual(TEXT("Two total spawns"), Manager->GetTotalSpawnedCount(), 2);
    TestEqual(TEXT("One active drone"), Manager->GetActiveDroneCount(), 1);
    Drone->OnDefeated.Broadcast(Drone);
    Drone->HealthComponent->ApplyDamage(100);
    TestEqual(TEXT("Repeated notification does not respawn"), Manager->GetTotalSpawnedCount(), 2);
    TestEqual(TEXT("Old cleanup preserves replacement occupant"), Point->GetCurrentDrone(), static_cast<AActor*>(Replacement));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplacementDeletion,
    "CoverAssault.Enemy.Replenishment.DeletionAndManagerEndPlay", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReplacementDeletion::RunTest(const FString&)
{
    {
        ReplenishmentTests::FTestWorld Scope;
        AMovePoint* Point = Scope.Spawn<AMovePoint>();
        ASpawnManager* Manager = ReplenishmentTests::Start(Scope);
        AEnemyDrone* Drone = Cast<AEnemyDrone>(Point->GetCurrentDrone());
        if (!Drone) return false;
        Drone->OnDefeated.Broadcast(Drone);
        TestEqual(TEXT("Living notification ignored"), Manager->GetTotalSpawnedCount(), 1);
        Drone->Destroy();
        TestEqual(TEXT("Ordinary deletion never replenishes"), Manager->GetReplacementAttemptCount(), 0);
        TestEqual(TEXT("No active drone after deletion"), Manager->GetActiveDroneCount(), 0);
        TestFalse(TEXT("Ordinary deletion releases point"), Point->IsOccupied());
    }
    {
        ReplenishmentTests::FTestWorld Scope;
        AMovePoint* Point = Scope.Spawn<AMovePoint>();
        ASpawnManager* Manager = ReplenishmentTests::Start(Scope);
        AEnemyDrone* Drone = Cast<AEnemyDrone>(Point->GetCurrentDrone());
        if (!Drone) return false;
        Manager->Destroy();
        Drone->HealthComponent->ApplyDamage(100);
        TestFalse(TEXT("Death after manager shutdown releases point"), Point->IsOccupied());
        TestEqual(TEXT("Shutdown manager never replenishes"), Manager->GetReplacementAttemptCount(), 0);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplacementFailure,
    "CoverAssault.Enemy.Replenishment.FailureAndDisabledMode", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReplacementFailure::RunTest(const FString&)
{
    {
        ReplenishmentTests::FTestWorld Scope;
        AMovePoint* Point = Scope.Spawn<AMovePoint>();
        ASpawnManager* Manager = ReplenishmentTests::Start(Scope);
        AEnemyDrone* Drone = Cast<AEnemyDrone>(Point->GetCurrentDrone());
        if (!Drone) return false;
        Manager->DroneClass = nullptr;
        Drone->HealthComponent->ApplyDamage(100);
        TestEqual(TEXT("Failure attempted once"), Manager->GetReplacementAttemptCount(), 1);
        TestEqual(TEXT("Failure counted"), Manager->GetFailedReplacementCount(), 1);
        TestEqual(TEXT("Total failures counted"), Manager->GetFailedSpawnCount(), 1);
        TestEqual(TEXT("No false spawn success"), Manager->GetTotalSpawnedCount(), 1);
        TestFalse(TEXT("Failure rolls back reservation"), Point->IsOccupied());
        TestNull(TEXT("Failure has no stale occupant"), Point->GetCurrentDrone());
    }
    {
        ReplenishmentTests::FTestWorld Scope;
        AMovePoint* Point = Scope.Spawn<AMovePoint>();
        ASpawnManager* Manager = ReplenishmentTests::Start(Scope);
        AEnemyDrone* Drone = Cast<AEnemyDrone>(Point->GetCurrentDrone());
        if (!Drone) return false;
        Manager->bReplenishOnDeath = false;
        Drone->HealthComponent->ApplyDamage(100);
        TestEqual(TEXT("Disabled replacement makes no attempt"), Manager->GetReplacementAttemptCount(), 0);
        TestFalse(TEXT("Disabled mode still returns point"), Point->IsOccupied());
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplacementNoFreePoint,
    "CoverAssault.Enemy.Replenishment.NoFreePointAndForeignSource", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FReplacementNoFreePoint::RunTest(const FString&)
{
    ReplenishmentTests::FTestWorld Scope;
    AMovePoint* Point = Scope.Spawn<AMovePoint>();
    ASpawnManager* Manager = ReplenishmentTests::Start(Scope);
    AEnemyDrone* Drone = Cast<AEnemyDrone>(Point->GetCurrentDrone());
    if (!Drone) return false;
    AActor* Other = Scope.Spawn<AActor>();
    TestTrue(TEXT("Fixture returns old reservation"), Point->ReleaseDrone(Drone));
    TestTrue(TEXT("Fixture reserves for another actor"), Point->TryReserve());
    TestTrue(TEXT("Fixture binds other actor"), Point->BindDrone(Other));
    Drone->HealthComponent->ApplyDamage(100);
    TestEqual(TEXT("No free point does not spawn"), Manager->GetTotalSpawnedCount(), 1);
    TestEqual(TEXT("No reservation means no spawn attempt"), Manager->GetReplacementAttemptCount(), 0);
    TestEqual(TEXT("Other occupant preserved"), Point->GetCurrentDrone(), Other);
    AEnemyDrone* Foreign = Scope.Spawn<AEnemyDrone>(FVector(2000, 0, 80));
    Foreign->HealthComponent->ApplyDamage(100);
    TestEqual(TEXT("Unmanaged death does not trigger this manager"), Manager->GetTotalSpawnedCount(), 1);
    return true;
}
#endif
