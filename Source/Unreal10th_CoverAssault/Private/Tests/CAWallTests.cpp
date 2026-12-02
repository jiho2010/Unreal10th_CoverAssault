#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/CAWall.h"
#include "Character/CAPlayerCharacter.h"
#include "Enemy/CAEnemyDrone.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"
namespace CAWallTests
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCAWallDefaults,
    "CoverAssault.World.Wall.DefaultsAndTraces", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCAWallDefaults::RunTest(const FString&)
{
    CAWallTests::FTestWorld Scope;
    ACAWall* Wall = Scope.Spawn<ACAWall>();
    if (!TestNotNull(TEXT("Wall"), Wall)) return false;
    TestFalse(TEXT("No actor tick"), Wall->PrimaryActorTick.bCanEverTick);
    TestEqual(TEXT("Original unscaled extent"), Wall->Box->GetUnscaledBoxExtent(), FVector(10000, 10, 10000));
    TestEqual(TEXT("Original component scale"), Wall->Box->GetRelativeScale3D(), FVector(0.1));
    TestEqual(TEXT("World dynamic object"), Wall->Box->GetCollisionObjectType(), ECC_WorldDynamic);
    TestEqual(TEXT("Query only"), Wall->Box->GetCollisionEnabled(), ECollisionEnabled::QueryOnly);
    TestTrue(TEXT("Overlap events preserved"), Wall->Box->GetGenerateOverlapEvents());
    TestTrue(TEXT("Hidden in game"), Wall->Box->bHiddenInGame);
    TestTrue(TEXT("Navigation relevant"), Wall->Box->CanEverAffectNavigation());
    TestFalse(TEXT("Not a dynamic obstacle modifier"), Wall->Box->bDynamicObstacle);
    for (int32 Index = 0; Index < ECC_MAX; ++Index)
        TestEqual(TEXT("Only Pawn blocks"), Wall->Box->GetCollisionResponseToChannel(static_cast<ECollisionChannel>(Index)),
            Index == ECC_Pawn ? ECR_Block : ECR_Ignore);
    for (ECollisionChannel Channel : {ECC_Pawn, ECC_Camera, ECC_Visibility, ECC_WorldStatic, ECC_WorldDynamic})
    {
        FHitResult Hit;
        const bool bHit = Scope.World->LineTraceSingleByChannel(Hit, FVector(0, -200, 90), FVector(0, 200, 90), Channel);
        TestEqual(TEXT("Trace matches original Pawn-only response"), bHit, Channel == ECC_Pawn);
        if (bHit) TestEqual(TEXT("Pawn trace hits wall"), Hit.GetActor(), static_cast<AActor*>(Wall));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCAWallPawnSweeps,
    "CoverAssault.World.Wall.PlayerAndDroneSweeps", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCAWallPawnSweeps::RunTest(const FString&)
{
    CAWallTests::FTestWorld Scope;
    ACAWall* Wall = Scope.Spawn<ACAWall>();
    const FTransform PlayerTransform(FVector(-500, -400, 90));
    ACAPlayerCharacter* Player = Scope.World->SpawnActorDeferred<ACAPlayerCharacter>(ACAPlayerCharacter::StaticClass(),
        PlayerTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Player)
    {
        Player->WeaponClass = nullptr; // Only the player's real capsule is needed in this physics fixture.
        Player->FinishSpawning(PlayerTransform);
    }
    ACAEnemyDrone* Drone = Scope.Spawn<ACAEnemyDrone>(FVector(500, -400, 80));
    if (!Wall || !Player || !Drone) return false;
    for (AActor* Pawn : {static_cast<AActor*>(Player), static_cast<AActor*>(Drone)})
    {
        FHitResult Hit;
        FVector Goal = Pawn->GetActorLocation();Goal.Y = 400;
        Pawn->SetActorLocation(Goal, true, &Hit);
        TestTrue(TEXT("Swept Pawn stopped on negative side"), Pawn->GetActorLocation().Y < 0);
        TestTrue(TEXT("Blocking collision reported"), Hit.bBlockingHit);
        TestEqual(TEXT("Sweep hits native wall"), Hit.GetActor(), static_cast<AActor*>(Wall));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCAWallPlacements,
    "CoverAssault.World.Wall.SevenOriginalBounds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCAWallPlacements::RunTest(const FString&)
{
    CAWallTests::FTestWorld Scope;
    struct FPlacement { FVector Location; FRotator Rotation; FVector Scale; FVector Center; FVector Extent; };
    const FPlacement Placements[] = {
        { FVector(0.0, 3000.0, 0.0), FRotator(0, 0, 0), FVector(1, 1, 1), FVector(0.0, 3000.0, 0.0), FVector(1000.0, 1.0, 1000.0) },
        { FVector(2690.0, -2010.0, 80.0), FRotator(0.0, 90.0, 60.0), FVector(0.25, 0.25, 0.25), FVector(2690.0, -2010.0, 80.00000000000001), FVector(216.6313509461097, 250.0, 125.21650635094608) },
        { FVector(80.0, -3030.0, 100.0), FRotator(0.0, 180.0, 0.0), FVector(1, 1, 1), FVector(79.99999999999989, -3030.0, 100.0), FVector(999.9999999999995, 1.0, 1000.0) },
        { FVector(2800.0, -1010.0, 80.0), FRotator(0.0, 90.0, 60.0), FVector(0.25, 0.25, 0.25), FVector(2800.0, -1010.0, 80.00000000000001), FVector(216.6313509461097, 250.0, 125.21650635094608) },
        { FVector(2800.0, 1000.0, 80.0), FRotator(0.0, 90.0, 60.0), FVector(0.25, 0.25, 0.25), FVector(2800.0, 1000.0, 80.00000000000001), FVector(216.6313509461097, 250.0, 125.21650635094608) },
        { FVector(2690.0, 2050.0, 80.0), FRotator(0.0, 90.0, 60.0), FVector(0.25, 0.25, 0.25), FVector(2690.0, 2050.0, 80.00000000000001), FVector(216.6313509461097, 250.0, 125.21650635094608) },
        { FVector(2800.0, -60.0, 80.0), FRotator(0.0, 90.0, 60.0), FVector(0.25, 0.25, 0.25), FVector(2800.0, -60.0, 80.00000000000001), FVector(216.6313509461097, 250.0, 125.21650635094608) },
    };
    for (const FPlacement& Placement : Placements)
    {
        ACAWall* Wall = Scope.Spawn<ACAWall>(Placement.Location);
        if (!Wall) return false;
        Wall->SetActorRotation(Placement.Rotation);
        Wall->SetActorScale3D(Placement.Scale);
        FVector Center, Extent;
        Wall->GetActorBounds(false, Center, Extent);
        TestTrue(TEXT("Original transformed bounds center"), Center.Equals(Placement.Center, 0.1));
        TestTrue(TEXT("Original transformed bounds extent"), Extent.Equals(Placement.Extent, 0.1));
    }
    return true;
}
#endif
