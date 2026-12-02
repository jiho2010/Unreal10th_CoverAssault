#include "Cover/CAMainMapCoverActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ACAMainMapCoverActor::ACAMainMapCoverActor()
{
    CoverMesh->SetRelativeLocation(FVector(0, 0, 75));
    CoverMesh->SetRelativeScale3D(FVector(0.75, 1.5, 1.5));
    CoverMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    CoverMesh->SetGenerateOverlapEvents(true);
    InteractionArea->SetupAttachment(CoverMesh);
    InteractionArea->SetRelativeLocation(FVector(-156.66666666666669, 0, 0));
    InteractionArea->SetRelativeScale3D(FVector(3.75, 1, 1));
    InteractionArea->SetBoxExtent(FVector(50));
    InteractionArea->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionArea->SetCollisionObjectType(ECC_WorldStatic);
    InteractionArea->SetGenerateOverlapEvents(true);
    CoverAnchor->SetupAttachment(InteractionArea);
    CoverAnchor->SetRelativeLocation(FVector(19.333333333333343, 0, 13.333333333333334));
    CoverAnchor->SetRelativeRotation(FRotator(0, 90, 0));
    BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
    BaseMesh->SetupAttachment(CoverMesh);
    BaseMesh->SetRelativeLocation(FVector(9, 0, -30));
    BaseMesh->SetRelativeScale3D(FVector(1.2, 1.1666666666666665, 0.41666666666666663));
    BaseMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    BaseMesh->SetGenerateOverlapEvents(true);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/As/TreatmentStation/Materials/MaterialInstance/MI_Concrete_2.MI_Concrete_2"));
    BaseMesh->SetStaticMesh(Cube.Object);
    CoverMesh->SetMaterial(0, Material.Object);
    BaseMesh->SetMaterial(0, Material.Object);
    HealthBarWidget->SetCollisionProfileName(TEXT("UI"));
    HealthBarWidget->SetGenerateOverlapEvents(true);
}
