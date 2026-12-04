#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Cover/MainMapCoverActor.h"
#include "Cover/CoverComponent.h"
#include "Character/PlayerCharacter.h"
#include "Gameplay/HealthComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"
namespace MainMapCoverTests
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMainMapCoverPreset,
    "CoverAssault.Cover.MainMap.Preset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMainMapCoverPreset::RunTest(const FString&)
{
    MainMapCoverTests::FTestWorld Scope;
    AMainMapCoverActor* Cover = Scope.Spawn<AMainMapCoverActor>();
    if (!Cover) return false;
    TestEqual(TEXT("Main mesh placement"), Cover->CoverMesh->GetRelativeLocation(), FVector(0, 0, 75));
    TestEqual(TEXT("Trigger parent"), Cover->InteractionArea->GetAttachParent(), static_cast<USceneComponent*>(Cover->CoverMesh));
    TestEqual(TEXT("Anchor parent"), Cover->CoverAnchor->GetAttachParent(), static_cast<USceneComponent*>(Cover->InteractionArea));
    TestTrue(TEXT("Original nested anchor world location"), Cover->GetCoverTransform().GetLocation().Equals(FVector(-63.125, 0, 95), 0.001));
    TestTrue(TEXT("Original anchor yaw"), Cover->GetCoverTransform().Rotator().Equals(FRotator(0, 90, 0), 0.001));
    TestEqual(TEXT("Original box extent"), Cover->InteractionArea->GetUnscaledBoxExtent(), FVector(50));
    TestEqual(TEXT("Original trigger object channel"), Cover->InteractionArea->GetCollisionObjectType(), ECC_WorldStatic);
    // The material is placed-actor data now, not a C++ constructor asset.
    UMaterialInterface* Concrete = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/As/TreatmentStation/Materials/MaterialInstance/MI_Concrete_2.MI_Concrete_2"));
    TestNotNull(TEXT("Concrete material asset exists"), Concrete);
    Cover->CoverMaterial = Concrete;
    Cover->OnConstruction(Cover->GetActorTransform());
    TestEqual(TEXT("CoverMaterial applies to the main mesh"), Cover->CoverMesh->GetMaterial(0), Concrete);
    TestEqual(TEXT("CoverMaterial applies to the base mesh"), Cover->BaseMesh->GetMaterial(0), Concrete);
    TestEqual(TEXT("Original health"), Cover->HealthComponent->GetCurrentHealth(), 500.0f);
    TestEqual(TEXT("Original delay"), Cover->RespawnDelay, 5.0f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMainMapCoverEntry,
    "CoverAssault.Cover.MainMap.ExactEntryAndBreak", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMainMapCoverEntry::RunTest(const FString&)
{
    MainMapCoverTests::FTestWorld Scope;
    AMainMapCoverActor* Cover = Scope.Spawn<AMainMapCoverActor>(FVector(200, 260, 0));
    const FTransform Start(FVector(0, 260, 90));
    APlayerCharacter* Player = Scope.World->SpawnActorDeferred<APlayerCharacter>(APlayerCharacter::StaticClass(),
        Start, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Cover || !Player) return false;
    Player->WeaponClass = nullptr;Player->FinishSpawning(Start);
    Cover->InteractionArea->UpdateOverlaps();
    TestTrue(TEXT("Player enters actual original trigger"), Player->CoverComponent->TryEnterCover(Cover));
    TestTrue(TEXT("Entry does not adjust overlapping original anchor"), Player->GetActorLocation().Equals(Cover->GetCoverTransform().GetLocation(), 0.001));
    TestTrue(TEXT("Entry rotation preserved exactly"), Player->GetActorRotation().Equals(Cover->GetCoverTransform().Rotator(), 0.001));
    Cover->HealthComponent->ApplyDamage(500);
    TestFalse(TEXT("Break releases occupant"), Player->CoverComponent->IsInCover());
    TestTrue(TEXT("Break hides all geometry at actor level"), Cover->IsHidden());
    TestEqual(TEXT("Main collision disabled"), Cover->CoverMesh->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
    TestEqual(TEXT("Original secondary cube collision remains"), Cover->BaseMesh->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
    TestEqual(TEXT("Exit returns to the lane X recorded on entry"), Player->GetActorLocation().X, Start.GetLocation().X);
    return true;
}
#endif
