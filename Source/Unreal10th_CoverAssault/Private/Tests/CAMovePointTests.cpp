#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Enemy/CAMovePoint.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"

namespace CAMovePointTests
{
    struct FTestWorld
    {
        UWorld* World;
        FTestWorld()
        {
            const UWorld::InitializationValues Values = UWorld::InitializationValues()
                .AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false)
                .CreateAISystem(false).ShouldSimulatePhysics(false);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCAMovePointReservationTest,
    "CoverAssault.Enemy.MovePoint.ReservationAndLocation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCAMovePointReservationTest::RunTest(const FString& Parameters)
{
    CAMovePointTests::FTestWorld Scope;
    ACAMovePoint* Point = Scope.Spawn<ACAMovePoint>(FVector(120, -340, 250));
    AActor* Drone = Scope.Spawn<AActor>();
    if (!TestNotNull(TEXT("Point spawns in an isolated test world"), Point)
        || !TestNotNull(TEXT("Drone test actor spawns"), Drone)) return false;
    TestFalse(TEXT("New point is free"), Point->IsOccupied());
    TestNull(TEXT("New point has no drone"), Point->GetCurrentDrone());
    TestTrue(TEXT("Target is the point actor world location"), Point->GetTargetLocation().Equals(FVector(120, -340, 250)));
    Point->SetActorLocation(FVector(-20, 50, 310));
    TestTrue(TEXT("Target follows an edited point location"), Point->GetTargetLocation().Equals(FVector(-20, 50, 310)));
    TestFalse(TEXT("Binding without a reservation fails"), Point->BindDrone(Drone));
    TestTrue(TEXT("First reservation succeeds"), Point->TryReserve());
    TestTrue(TEXT("Reserved point is unavailable"), Point->IsOccupied());
    TestNull(TEXT("Reservation precedes drone creation"), Point->GetCurrentDrone());
    TestFalse(TEXT("Duplicate reservation fails"), Point->TryReserve());
    TestTrue(TEXT("Failed spawn can roll back its reservation"), Point->CancelReservation());
    TestFalse(TEXT("Canceled point becomes free"), Point->IsOccupied());
    TestFalse(TEXT("Repeated cancellation is harmless"), Point->CancelReservation());
    Point->bCanSpawn = false;
    TestTrue(TEXT("Original unused CanSpawn data does not introduce a new filter"), Point->TryReserve());
    TestTrue(TEXT("Reservation can be canceled again"), Point->CancelReservation());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCAMovePointOwnershipTest,
    "CoverAssault.Enemy.MovePoint.DroneOwnershipAndReuse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCAMovePointOwnershipTest::RunTest(const FString& Parameters)
{
    CAMovePointTests::FTestWorld Scope;
    ACAMovePoint* Point = Scope.Spawn<ACAMovePoint>();
    AActor* First = Scope.Spawn<AActor>();
    AActor* Second = Scope.Spawn<AActor>();
    if (!Point || !First || !Second) { AddError(TEXT("Test actors failed to spawn")); return false; }
    TestTrue(TEXT("Reserve and bind first drone"), Point->TryReserve() && Point->BindDrone(First));
    TestTrue(TEXT("Bound drone is tracked"), Point->GetCurrentDrone() == First);
    TestFalse(TEXT("Occupied point cannot be reserved twice"), Point->TryReserve());
    TestFalse(TEXT("Another drone cannot replace the occupant"), Point->BindDrone(Second));
    TestFalse(TEXT("Canceling a reservation cannot evict a drone"), Point->CancelReservation());
    TestFalse(TEXT("Unrelated drone cannot release the point"), Point->ReleaseDrone(Second));
    TestFalse(TEXT("Null drone cannot release the point"), Point->ReleaseDrone(nullptr));
    TestTrue(TEXT("Owner releases the point"), Point->ReleaseDrone(First));
    TestFalse(TEXT("Released point is free"), Point->IsOccupied());
    TestNull(TEXT("Released drone reference is cleared"), Point->GetCurrentDrone());
    TestFalse(TEXT("Duplicate release fails without side effects"), Point->ReleaseDrone(First));
    TestTrue(TEXT("Second drone can reuse the point"), Point->TryReserve() && Point->BindDrone(Second));
    TestFalse(TEXT("Old owner cannot release a new reservation"), Point->ReleaseDrone(First));
    First->Destroy();
    TestTrue(TEXT("Old drone destruction cannot clear a new occupant"), Point->IsOccupied() && Point->GetCurrentDrone() == Second);
    Second->Destroy();
    TestFalse(TEXT("Current drone destruction frees the point without ticking"), Point->IsOccupied());
    TestNull(TEXT("Destroyed drone reference is cleared"), Point->GetCurrentDrone());
    TestTrue(TEXT("Point is reusable after occupant destruction"), Point->TryReserve());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCAMovePointInvalidBindingTest,
    "CoverAssault.Enemy.MovePoint.InvalidBindingAndPointCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCAMovePointInvalidBindingTest::RunTest(const FString& Parameters)
{
    CAMovePointTests::FTestWorld Scope, OtherScope;
    ACAMovePoint* Point = Scope.Spawn<ACAMovePoint>();
    AActor* Drone = Scope.Spawn<AActor>();
    AActor* Foreign = OtherScope.Spawn<AActor>();
    AActor* Destroyed = Scope.Spawn<AActor>();
    if (!Point || !Drone || !Foreign || !Destroyed) { AddError(TEXT("Test actors failed to spawn")); return false; }
    TestTrue(TEXT("Reserve before validation attempts"), Point->TryReserve());
    TestFalse(TEXT("Null binding is rejected"), Point->BindDrone(nullptr));
    TestFalse(TEXT("Point cannot bind itself as its drone"), Point->BindDrone(Point));
    TestFalse(TEXT("A drone from another world is rejected"), Point->BindDrone(Foreign));
    Destroyed->Destroy();
    TestFalse(TEXT("Destroyed actor cannot occupy the point"), Point->BindDrone(Destroyed));
    TestTrue(TEXT("Rejected bindings preserve the reservation"), Point->IsOccupied());
    TestNull(TEXT("Rejected bindings leave no occupant"), Point->GetCurrentDrone());
    TestTrue(TEXT("A valid actor can bind after rejected attempts"), Point->BindDrone(Drone));
    TestTrue(TEXT("Point can be destroyed while occupied"), Point->Destroy());
    TestFalse(TEXT("Point cleanup does not destroy its drone"), Drone->IsActorBeingDestroyed());
    TestFalse(TEXT("Point cleanup removes its destruction subscription"), Drone->OnDestroyed.IsBound());
    TestTrue(TEXT("Drone can be destroyed after point cleanup"), Drone->Destroy());
    return true;
}
#endif
