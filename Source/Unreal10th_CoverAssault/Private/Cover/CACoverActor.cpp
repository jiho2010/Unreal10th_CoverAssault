#include "Cover/CACoverActor.h"
#include "Cover/CACoverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "UI/CAHealthBarWidget.h"
#include "Gameplay/CAHealthComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACACoverActor::ACACoverActor()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    CoverMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoverMesh"));
    CoverMesh->SetupAttachment(RootComponent);
    CoverMesh->SetRelativeLocation(FVector(0, 0, 80));
    CoverMesh->SetRelativeScale3D(FVector(0.5, 1.8, 1.6));
    CoverMesh->SetCollisionProfileName(TEXT("BlockAll"));
    CoverMesh->SetCollisionObjectType(ECC_WorldDynamic);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    CoverMesh->SetStaticMesh(Cube.Object);
    InteractionArea = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionArea"));
    InteractionArea->SetupAttachment(RootComponent);
    InteractionArea->SetRelativeLocation(FVector(-110, 0, 90));
    InteractionArea->SetBoxExtent(FVector(90, 130, 100));
    InteractionArea->SetCollisionProfileName(TEXT("Trigger"));
    InteractionArea->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionArea->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    CoverAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("CoverAnchor"));
    CoverAnchor->SetupAttachment(RootComponent);
    CoverAnchor->SetRelativeLocation(FVector(-95, 0, 90));
    HealthComponent = CreateDefaultSubobject<UCAHealthComponent>(TEXT("HealthComponent"));
    HealthComponent->MaximumHealth = 500.0f;
    HealthBarWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBarWidget"));
    HealthBarWidget->SetupAttachment(RootComponent);
    HealthBarWidget->SetRelativeLocation(FVector(0, 0, 170));
    HealthBarWidget->SetRelativeRotation(FRotator(0, 180, 0));
    HealthBarWidget->SetWidgetSpace(EWidgetSpace::World);
    HealthBarWidget->SetDrawSize(FVector2D(200, 5));
    HealthBarWidget->SetPivot(FVector2D(0.5, 0.5));
    HealthBarWidget->SetBlendMode(EWidgetBlendMode::Masked);
    HealthBarWidget->SetWidgetClass(UCAHealthBarWidget::StaticClass());
    HealthBarWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void ACACoverActor::BeginPlay()
{
    Super::BeginPlay();
    HealthComponent->OnHealthChanged.AddDynamic(this, &ACACoverActor::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.AddDynamic(this, &ACACoverActor::BreakCover);
    HealthBarWidget->InitWidget();
    UpdateHealthBar(HealthComponent->GetCurrentHealth(), HealthComponent->MaximumHealth);
    InteractionArea->OnComponentBeginOverlap.AddDynamic(this, &ACACoverActor::HandleBeginOverlap);
    InteractionArea->OnComponentEndOverlap.AddDynamic(this, &ACACoverActor::HandleEndOverlap);
    TArray<AActor*> Overlapping;
    InteractionArea->GetOverlappingActors(Overlapping);
    for (AActor* Actor : Overlapping)
        if (UCACoverComponent* User = Actor->FindComponentByClass<UCACoverComponent>()) User->RegisterCandidate(this);
}
bool ACACoverActor::IsAvailable() const { return HealthComponent->IsAlive() && !IsActorBeingDestroyed(); }
FTransform ACACoverActor::GetCoverTransform() const { return CoverAnchor->GetComponentTransform(); }
bool ACACoverActor::TryOccupy(UCACoverComponent* CoverUser)
{
    if (!IsAvailable() || !IsValid(CoverUser) || !InteractionArea->IsOverlappingActor(CoverUser->GetOwner())
        || (Occupant.IsValid() && Occupant != CoverUser)) return false;
    Occupant = CoverUser;
    return true;
}
void ACACoverActor::Release(UCACoverComponent* CoverUser)
{
    if (Occupant == CoverUser) Occupant.Reset();
}
void ACACoverActor::UpdateHealthBar(float Current, float Maximum)
{
    if (UCAHealthBarWidget* Widget = Cast<UCAHealthBarWidget>(HealthBarWidget->GetUserWidgetObject()))
        Widget->SetHealth(Current, Maximum);
}
void ACACoverActor::BreakCover()
{
    if (Occupant.IsValid()) Occupant->HandleCoverUnavailable(this);
    Occupant.Reset();
    SetActorHiddenInGame(true);
    CoverMesh->SetVisibility(false);
    HealthBarWidget->SetVisibility(false);
    CoverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    InteractionArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetWorldTimerManager().SetTimer(RespawnTimer, this, &ACACoverActor::RestoreCover, FMath::Max(0.01f, RespawnDelay));
}
void ACACoverActor::RestoreCover()
{
    HealthComponent->ResetHealth();
    SetActorHiddenInGame(false);
    CoverMesh->SetVisibility(true);
    HealthBarWidget->SetVisibility(true);
    CoverMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    InteractionArea->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionArea->UpdateOverlaps();
    TArray<AActor*> Overlapping;
    InteractionArea->GetOverlappingActors(Overlapping);
    for (AActor* Actor : Overlapping)
        if (UCACoverComponent* User = Actor->FindComponentByClass<UCACoverComponent>()) User->RegisterCandidate(this);
}
void ACACoverActor::HandleBeginOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    if (IsValid(Other))
        if (UCACoverComponent* User = Other->FindComponentByClass<UCACoverComponent>()) User->RegisterCandidate(this);
}
void ACACoverActor::HandleEndOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32)
{
    if (IsValid(Other))
        if (UCACoverComponent* User = Other->FindComponentByClass<UCACoverComponent>()) User->UnregisterCandidate(this);
}
void ACACoverActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    HealthComponent->OnHealthChanged.RemoveDynamic(this, &ACACoverActor::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.RemoveDynamic(this, &ACACoverActor::BreakCover);
    GetWorldTimerManager().ClearTimer(RespawnTimer);
    if (Occupant.IsValid()) Occupant->HandleCoverUnavailable(this);
    Super::EndPlay(EndPlayReason);
}
