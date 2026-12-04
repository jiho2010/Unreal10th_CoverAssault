#include "Cover/CoverActor.h"
#include "Cover/CoverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "UI/HealthBarWidget.h"
#include "Gameplay/HealthComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACoverActor::ACoverActor()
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
    HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
    HealthComponent->MaximumHealth = 500.0f;
    HealthBarWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBarWidget"));
    HealthBarWidget->SetupAttachment(RootComponent);
    HealthBarWidget->SetRelativeLocation(FVector(0, 0, 170));
    HealthBarWidget->SetRelativeRotation(FRotator(0, 180, 0));
    HealthBarWidget->SetWidgetSpace(EWidgetSpace::World);
    HealthBarWidget->SetDrawSize(FVector2D(200, 5));
    HealthBarWidget->SetPivot(FVector2D(0.5, 0.5));
    HealthBarWidget->SetBlendMode(EWidgetBlendMode::Masked);
    HealthBarWidget->SetWidgetClass(UHealthBarWidget::StaticClass());
    HealthBarWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void ACoverActor::BeginPlay()
{
    Super::BeginPlay();
    HealthComponent->OnHealthChanged.AddDynamic(this, &ACoverActor::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.AddDynamic(this, &ACoverActor::BreakCover);
    HealthBarWidget->InitWidget();
    if (auto* Widget=Cast<UHealthBarWidget>(HealthBarWidget->GetUserWidgetObject())) Widget->SetFillColor(HealthBarColor);
    UpdateHealthBar(HealthComponent->GetCurrentHealth(), HealthComponent->MaximumHealth);
    InteractionArea->OnComponentBeginOverlap.AddDynamic(this, &ACoverActor::HandleBeginOverlap);
    InteractionArea->OnComponentEndOverlap.AddDynamic(this, &ACoverActor::HandleEndOverlap);
    TArray<AActor*> Overlapping;
    InteractionArea->GetOverlappingActors(Overlapping);
    for (AActor* Actor : Overlapping)
        if (UCoverComponent* User = Actor->FindComponentByClass<UCoverComponent>()) User->RegisterCandidate(this);
}
bool ACoverActor::IsAvailable() const { return HealthComponent->IsAlive() && !IsActorBeingDestroyed(); }
FTransform ACoverActor::GetCoverTransform() const { return CoverAnchor->GetComponentTransform(); }
bool ACoverActor::TryOccupy(UCoverComponent* CoverUser)
{
    if (!IsAvailable() || !IsValid(CoverUser) || !InteractionArea->IsOverlappingActor(CoverUser->GetOwner())
        || (Occupant.IsValid() && Occupant != CoverUser)) return false;
    Occupant = CoverUser;
    return true;
}
void ACoverActor::Release(UCoverComponent* CoverUser)
{
    if (Occupant == CoverUser) Occupant.Reset();
}
void ACoverActor::UpdateHealthBar(float Current, float Maximum)
{
    if (UHealthBarWidget* Widget = Cast<UHealthBarWidget>(HealthBarWidget->GetUserWidgetObject()))
        Widget->SetHealth(Current, Maximum);
    OnCoverHealthChanged(Current, Maximum);
}
void ACoverActor::BreakCover()
{
    if (Occupant.IsValid()) Occupant->HandleCoverUnavailable(this);
    Occupant.Reset();
    SetActorHiddenInGame(true);
    CoverMesh->SetVisibility(false);
    HealthBarWidget->SetVisibility(false);
    CoverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    InteractionArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetWorldTimerManager().SetTimer(RespawnTimer, this, &ACoverActor::RestoreCover, FMath::Max(0.01f, RespawnDelay));
    OnCoverBroken();
}
void ACoverActor::RestoreCover()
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
        if (UCoverComponent* User = Actor->FindComponentByClass<UCoverComponent>()) User->RegisterCandidate(this);
    OnCoverRestored();
}
void ACoverActor::HandleBeginOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    if (IsValid(Other))
        if (UCoverComponent* User = Other->FindComponentByClass<UCoverComponent>()) User->RegisterCandidate(this);
}
void ACoverActor::HandleEndOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32)
{
    if (IsValid(Other))
        if (UCoverComponent* User = Other->FindComponentByClass<UCoverComponent>()) User->UnregisterCandidate(this);
}
void ACoverActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    HealthComponent->OnHealthChanged.RemoveDynamic(this, &ACoverActor::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.RemoveDynamic(this, &ACoverActor::BreakCover);
    GetWorldTimerManager().ClearTimer(RespawnTimer);
    if (Occupant.IsValid()) Occupant->HandleCoverUnavailable(this);
    Super::EndPlay(EndPlayReason);
}
