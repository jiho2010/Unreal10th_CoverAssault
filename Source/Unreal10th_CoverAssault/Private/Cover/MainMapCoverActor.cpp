#include "Cover/MainMapCoverActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

void AMainMapCoverActor::ApplyCoverMaterial()
{
    if (!CoverMaterial) return;
    CoverMesh->SetMaterial(0, CoverMaterial);
    BaseMesh->SetMaterial(0, CoverMaterial);
}

void AMainMapCoverActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyCoverMaterial();
}

// Cooked builds do not rerun construction for level actors, so apply again at load.
void AMainMapCoverActor::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    ApplyCoverMaterial();
}

#if WITH_EDITOR
EDataValidationResult AMainMapCoverActor::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);
    if (!HasAnyFlags(RF_ClassDefaultObject) && !CoverMaterial)
        Context.AddWarning(NSLOCTEXT("CoverAssault", "CoverMaterial", "CoverMaterial is not assigned; this cover renders with the default material."));
    return Result;
}
#endif

AMainMapCoverActor::AMainMapCoverActor()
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
    // Engine basic shape only: a placeholder primitive, not a game asset.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    BaseMesh->SetStaticMesh(Cube.Object);
    HealthBarWidget->SetCollisionProfileName(TEXT("UI"));
    HealthBarWidget->SetGenerateOverlapEvents(true);
}
