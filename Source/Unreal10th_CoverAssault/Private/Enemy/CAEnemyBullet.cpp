#include "Enemy/CAEnemyBullet.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ACAEnemyBullet::ACAEnemyBullet()
{
    PrimaryActorTick.bCanEverTick = false;
    InitialLifeSpan = 5.0f;
    SetCanBeDamaged(false);
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Collision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleCollision"));
    Collision->SetupAttachment(RootComponent);
    Collision->InitCapsuleSize(2.5f, 5.0f);
    Collision->SetRelativeRotation(FRotator(-90, 0, 0));
    Collision->SetRelativeScale3D(FVector(2.5, 2.5, 2.75));
    Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Collision->SetCollisionObjectType(ECC_WorldStatic);
    Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
    Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
    Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Collision->SetGenerateOverlapEvents(true);
    Collision->SetCanEverAffectNavigation(false);
    Cylinder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cylinder"));
    Cylinder->SetupAttachment(Collision);
    Cylinder->SetRelativeLocation(FVector(0, 0, -2.2));
    Cylinder->SetRelativeScale3D(FVector(0.05, 0.05, 0.04));
    Cone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cone"));
    Cone->SetupAttachment(Cylinder);
    Cone->SetRelativeLocation(FVector(0, 0, 125));
    Cone->SetRelativeScale3D(FVector(1, 1, 1.5));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeAsset(TEXT("/Engine/BasicShapes/Cone.Cone"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/Enemy/Materials/M_EnemyBullet.M_EnemyBullet"));
    Cylinder->SetStaticMesh(CylinderAsset.Object);
    Cone->SetStaticMesh(ConeAsset.Object);
    for (UStaticMeshComponent* Mesh : {Cylinder.Get(), Cone.Get()})
    {
        Mesh->SetMaterial(0, Material.Object);
        Mesh->SetCollisionProfileName(TEXT("OverlapAll"));
        Mesh->SetGenerateOverlapEvents(true);
        Mesh->SetCanEverAffectNavigation(false);
    }
    ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
    // Keep the original scene root/child overlap layout rather than adding a swept hit response.
    ProjectileMovement->SetUpdatedComponent(RootComponent);
    ProjectileMovement->InitialSpeed = 1000.0f;
    ProjectileMovement->MaxSpeed = 1000.0f;
    ProjectileMovement->ProjectileGravityScale = 0.0f;
    ProjectileMovement->bRotationFollowsVelocity = true;
    ProjectileMovement->bShouldBounce = false;
    ProjectileMovement->Velocity = FVector::ForwardVector;
}

void ACAEnemyBullet::BeginPlay()
{
    Super::BeginPlay();
    Collision->OnComponentBeginOverlap.AddUniqueDynamic(this, &ACAEnemyBullet::HandleOverlap);
    // Also consume an initial overlap established during component registration.
    TArray<AActor*> Overlapping;
    Collision->GetOverlappingActors(Overlapping);
    for (AActor* Actor : Overlapping)
    {
        if (bConsumed) break;
        HandleOverlap(Collision, Actor, nullptr, 0, false, FHitResult());
    }
}

void ACAEnemyBullet::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (bConsumed || !IsValid(OtherActor) || OtherActor == this || OtherActor->IsActorBeingDestroyed()) return;
    bConsumed = true;
    // Original ApplyDamage leaves EventInstigator and DamageCauser unconnected.
    UGameplayStatics::ApplyDamage(OtherActor, Damage, nullptr, nullptr, nullptr);
    Destroy();
}
