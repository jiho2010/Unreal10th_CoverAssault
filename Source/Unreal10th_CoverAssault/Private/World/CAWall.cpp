#include "World/CAWall.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"

ACAWall::ACAWall()
{
    PrimaryActorTick.bCanEverTick = false;
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
    Box->SetupAttachment(RootComponent);
    Box->InitBoxExtent(FVector(10000, 10, 10000));
    Box->SetRelativeScale3D(FVector(0.1));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionObjectType(ECC_WorldDynamic);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Box->SetGenerateOverlapEvents(true);
    Box->SetHiddenInGame(true);
    Box->SetCanEverAffectNavigation(true);
    Box->bDynamicObstacle = false;
    // Original uses regular shape geometry, not a dynamic navigation-area modifier.
}
