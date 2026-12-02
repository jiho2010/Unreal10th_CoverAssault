#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Enemy/CAEnemyDrone.h"
#include "Enemy/CAMovePoint.h"
#include "Gameplay/CAHealthComponent.h"
#include "UI/CAHealthBarWidget.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"
namespace CADroneHealthTests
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCADroneHealthDeathTest,
    "CoverAssault.Enemy.Health.LethalDamageCleanup", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCADroneHealthDeathTest::RunTest(const FString&)
{
    CADroneHealthTests::FTestWorld Scope;
    ACAEnemyDrone* Drone = Scope.Spawn<ACAEnemyDrone>(FVector(0, 0, 80));
    ACAMovePoint* Point = Scope.Spawn<ACAMovePoint>();
    if (!TestNotNull(TEXT("Drone exists"), Drone) || !TestNotNull(TEXT("Point exists"), Point)) return false;
    TestTrue(TEXT("Reserve"), Point->TryReserve());
    TestTrue(TEXT("Bind"), Point->BindDrone(Drone));
    TestTrue(TEXT("Assign"), Drone->AssignMovePoint(Point));
    UCAHealthComponent* Health = Drone->HealthComponent;
    UCAHealthBarWidget* Widget = Cast<UCAHealthBarWidget>(Drone->HealthBarWidget->GetUserWidgetObject());
    TestNotNull(TEXT("Native widget"), Widget);
    TestEqual(TEXT("Initial health"), Health->GetCurrentHealth(), 100.0f);
    Health->ApplyDamage(5);
    TestEqual(TEXT("Health component damage applied once"), Health->GetCurrentHealth(), 95.0f);
    TestFalse(TEXT("Nonlethal damage remains alive"), Drone->IsDead());
    if (Widget)
    {
        TestEqual(TEXT("Red fill"), Widget->GetFillColor(), FLinearColor::Red);
        TestEqual(TEXT("Nonlethal percent"), Widget->GetHealthPercent(), 0.95f);
    }
    Health->ApplyDamage(500);
    // C++ calls inspect state directly; Python ProcessEvent calls on destroyed actors return defaults.
    TestTrue(TEXT("Dead flag"), Drone->IsDead());
    TestTrue(TEXT("Actor destruction started"), Drone->IsActorBeingDestroyed());
    TestEqual(TEXT("Overkill clamps to zero"), Health->GetCurrentHealth(), 0.0f);
    if (Widget) TestEqual(TEXT("Final widget percent set before destruction"), Widget->GetHealthPercent(), 0.0f);
    TestFalse(TEXT("Attacks stopped"), Drone->CanAttack());
    TestEqual(TEXT("Velocity stopped"), Drone->GetVelocity(), FVector::ZeroVector);
    TestEqual(TEXT("Movement disabled"), Drone->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
    TestFalse(TEXT("Point released"), Point->IsOccupied());
    TestNull(TEXT("No stale occupant"), Point->GetCurrentDrone());
    TestFalse(TEXT("Dead actor cannot request movement"), Drone->AssignMovePoint(Point));
    TestFalse(TEXT("Damage disabled"), Drone->CanBeDamaged());
    Health->ApplyDamage(500);
    TestEqual(TEXT("Repeated damage leaves zero health"), Health->GetCurrentHealth(), 0.0f);
    TestFalse(TEXT("Repeated damage leaves point free"), Point->IsOccupied());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCADroneHealthOwnershipTest,
    "CoverAssault.Enemy.Health.PreserveOtherOccupant", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCADroneHealthOwnershipTest::RunTest(const FString&)
{
    CADroneHealthTests::FTestWorld Scope;
    ACAEnemyDrone* Drone = Scope.Spawn<ACAEnemyDrone>(FVector(0, 0, 80));
    ACAMovePoint* Point = Scope.Spawn<ACAMovePoint>();
    AActor* Other = Scope.Spawn<AActor>();
    if (!Drone || !Point || !Other) return false;
    TestTrue(TEXT("Reserve other occupant"), Point->TryReserve());
    TestTrue(TEXT("Bind other occupant"), Point->BindDrone(Other));
    TestTrue(TEXT("Separate movement target assignment"), Drone->AssignMovePoint(Point));
    Drone->HealthComponent->ApplyDamage(100);
    TestTrue(TEXT("Drone dies"), Drone->IsDead());
    TestTrue(TEXT("Foreign reservation remains"), Point->IsOccupied());
    TestEqual(TEXT("Foreign occupant remains"), Point->GetCurrentDrone(), Other);
    return true;
}
#endif
