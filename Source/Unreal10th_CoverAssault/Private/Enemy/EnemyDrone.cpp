#include "Enemy/EnemyDrone.h"
#include "Enemy/MovePoint.h"
#include "Gameplay/HealthComponent.h"
#include "UI/HealthBarWidget.h"
#include "Components/WidgetComponent.h"
#include "Enemy/EnemyBullet.h"
#include "Character/PlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "AIController.h"
#include "Enemy/DroneFlightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AEnemyDrone::AEnemyDrone()
{
    PrimaryActorTick.bCanEverTick = true;
    FlightComponent = CreateDefaultSubobject<UDroneFlightComponent>(TEXT("FlightComponent"));
    BulletClass = AEnemyBullet::StaticClass();
    HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
    HealthComponent->MaximumHealth = 100.0f;
    HealthBarWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBarWidget"));
    HealthBarWidget->SetupAttachment(RootComponent);
    HealthBarWidget->SetRelativeLocation(FVector(10, 0, 100));
    HealthBarWidget->SetWidgetSpace(EWidgetSpace::World);
    HealthBarWidget->SetDrawSize(FVector2D(200, 10));
    HealthBarWidget->SetPivot(FVector2D(0.5, 0.5));
    HealthBarWidget->SetBlendMode(EWidgetBlendMode::Masked);
    HealthBarWidget->SetCollisionProfileName(TEXT("UI"));
    HealthBarWidget->SetGenerateOverlapEvents(true);
    HealthBarWidget->SetWidgetClass(UHealthBarWidget::StaticClass());
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = AAIController::StaticClass();
    bUseControllerRotationYaw = false;
    GetCapsuleComponent()->SetCanEverAffectNavigation(false);
    GetMesh()->SetCanEverAffectNavigation(false);
    GetCapsuleComponent()->InitCapsuleSize(80.0f, 80.0f);
    GetCharacterMovement()->MaxWalkSpeed = 600.0f;
    GetCharacterMovement()->MaxAcceleration = 2048.0f;
    GetCharacterMovement()->BrakingDecelerationWalking = 2048.0f;
    GetCharacterMovement()->GravityScale = 0.0f;
    GetCharacterMovement()->DefaultLandMovementMode = MOVE_Flying;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    GetCharacterMovement()->RotationRate = FRotator(0, 360, 0);
    GetMesh()->SetRelativeLocation(FVector(10, 0, 0));
    GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
    GetMesh()->SetRelativeScale3D(FVector(0.5));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(TEXT("/Game/As/Sphere_Drone/Meshes/SK_SphereDrone.SK_SphereDrone"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> White(TEXT("/Game/As/Sphere_Drone/Materials/M_White.M_White"));
    GetMesh()->SetSkeletalMeshAsset(MeshAsset.Object);
    GetMesh()->SetMaterial(0, White.Object);
}

void AEnemyDrone::BeginPlay()
{
    Super::BeginPlay();
    ConfigureDroneMovementIgnores(true);
    FlightComponent->OnFlightCompleted.AddUObject(this, &AEnemyDrone::FinishMovement);
    HealthComponent->OnHealthChanged.AddDynamic(this, &AEnemyDrone::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.AddDynamic(this, &AEnemyDrone::HandleHealthDepleted);
    HealthBarWidget->InitWidget();
    if (UHealthBarWidget* Widget = Cast<UHealthBarWidget>(HealthBarWidget->GetUserWidgetObject()))
        Widget->SetFillColor(HealthBarColor);
    UpdateHealthBar(HealthComponent->GetCurrentHealth(), HealthComponent->MaximumHealth);
    if (MovePoint.IsValid()) ScheduleMovement();
}

void AEnemyDrone::ConfigureDroneMovementIgnores(bool bIgnore)
{
    if (!GetWorld()) return;
    for (TActorIterator<AEnemyDrone> It(GetWorld()); It; ++It)
    {
        AEnemyDrone* Other = *It;
        if (Other == this || !IsValid(Other) || Other->IsActorBeingDestroyed()) continue;
        // Ignore only other drones for character movement. World, player and
        // weapon collision profiles keep their existing responses.
        GetCapsuleComponent()->IgnoreActorWhenMoving(Other,bIgnore);
        Other->GetCapsuleComponent()->IgnoreActorWhenMoving(this,bIgnore);
    }
}

bool AEnemyDrone::AssignMovePoint(AMovePoint* Point)
{
    if (bIsDead || IsActorBeingDestroyed() || MovementState == EDroneMovementState::Waiting || MovementState == EDroneMovementState::Moving
        || !IsValid(Point) || Point->IsActorBeingDestroyed() || Point->GetWorld() != GetWorld()) return false;
    if (AMovePoint* Previous = MovePoint.Get())
        Previous->OnDestroyed.RemoveDynamic(this, &AEnemyDrone::HandlePointDestroyed);
    StopAttacking();
    MovePoint = Point;
    MovementState = EDroneMovementState::Idle;
    if (HasActorBegunPlay()) ScheduleMovement();
    return true;
}

void AEnemyDrone::ScheduleMovement()
{
    MovementState = EDroneMovementState::Waiting;
    if (AMovePoint* Point = MovePoint.Get())
        Point->OnDestroyed.AddUniqueDynamic(this, &AEnemyDrone::HandlePointDestroyed);
    if (InitialMoveDelay <= 0.0f) StartMovement();
    else GetWorldTimerManager().SetTimer(MoveDelayTimer, this, &AEnemyDrone::StartMovement, InitialMoveDelay, false);
}

void AEnemyDrone::StartMovement()
{
    if (bIsDead || IsActorBeingDestroyed() || MovementState != EDroneMovementState::Waiting) return;
    AMovePoint* Point = MovePoint.Get();
    if (!IsValid(Point) || Point->IsActorBeingDestroyed()) { FinishMovement(false); return; }
    AttackTarget = Cast<APlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    MovementState = EDroneMovementState::Moving;
    if (!FlightComponent->FlyTo(Point->GetTargetLocation(), AcceptanceRadius)) FinishMovement(false);
}

void AEnemyDrone::FinishMovement(bool bSuccess)
{
    if (bIsDead || IsActorBeingDestroyed() || (MovementState != EDroneMovementState::Waiting && MovementState != EDroneMovementState::Moving)) return;
    MovementState = bSuccess ? EDroneMovementState::Arrived : EDroneMovementState::Failed;
    GetWorldTimerManager().ClearTimer(MoveDelayTimer);
    FlightComponent->CancelFlight();
    if (AMovePoint* Point = MovePoint.Get())
        Point->OnDestroyed.RemoveDynamic(this, &AEnemyDrone::HandlePointDestroyed);
    if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    GetCharacterMovement()->StopMovementImmediately();
    if (bSuccess) BeginAttacking();
    OnMovementFinished.Broadcast(bSuccess);
}

void AEnemyDrone::HandlePointDestroyed(AActor* Point)
{
    if (Point == MovePoint.Get()) FinishMovement(false);
}

void AEnemyDrone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ConfigureDroneMovementIgnores(false);
    HealthComponent->OnHealthChanged.RemoveDynamic(this, &AEnemyDrone::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.RemoveDynamic(this, &AEnemyDrone::HandleHealthDepleted);
    StopAttacking();
    AttackTarget.Reset();
    MovementState = EDroneMovementState::Idle;
    FlightComponent->OnFlightCompleted.RemoveAll(this);
    GetWorldTimerManager().ClearTimer(MoveDelayTimer);
    FlightComponent->CancelFlight();
    if (AMovePoint* Point = MovePoint.Get())
        Point->OnDestroyed.RemoveDynamic(this, &AEnemyDrone::HandlePointDestroyed);
    if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    MovePoint.Reset();
    Super::EndPlay(EndPlayReason);
}

void AEnemyDrone::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsArrived()) FaceAttackTarget();
}

void AEnemyDrone::FaceAttackTarget()
{
    APlayerCharacter* Target = AttackTarget.Get();
    if (IsValid(Target) && !Target->IsActorBeingDestroyed())
        SetActorRotation((Target->GetActorLocation() - GetActorLocation()).Rotation());
}

void AEnemyDrone::BeginAttacking()
{
    if (bIsDead || IsActorBeingDestroyed()) return;
    StopAttacking();
    bCanAttack = true;
    const float Interval = FMath::Max(0.01f, AttackInterval);
    // K2_SetTimerDelegate uses Time + InitialStartDelay: the original first burst waits 3 seconds.
    GetWorldTimerManager().SetTimer(AttackTimer, this, &AEnemyDrone::StartBurst, Interval, true, Interval);
}

void AEnemyDrone::StopAttacking()
{
    bCanAttack = false;
    BurstShotsRemaining = 0;
    GetWorldTimerManager().ClearTimer(AttackTimer);
    GetWorldTimerManager().ClearTimer(BurstTimer);
}

void AEnemyDrone::StartBurst()
{
    if (!bCanAttack || !IsArrived() || BurstShotsRemaining > 0) return;
    BurstShotsRemaining = FMath::Max(1,ShotsPerBurst);
    FireBurstShot();
}

void AEnemyDrone::FireBurstShot()
{
    if (!bCanAttack || !IsArrived() || IsActorBeingDestroyed()) return;
    APlayerCharacter* Target = AttackTarget.Get();
    if (!IsValid(Target) || Target->IsActorBeingDestroyed())
    {
        StopAttacking();
        return;
    }
    FaceAttackTarget();
    if (BulletClass)
    {
        const FTransform Muzzle = GetMesh()->GetSocketTransform(MuzzleSocketName, RTS_World);
        FActorSpawnParameters Params;
        // Owner/Instigator remain null, as on the original Fire graph.
        if (GetWorld()->SpawnActor<AEnemyBullet>(BulletClass, Muzzle, Params)) { ++ShotsFired; OnProjectileFired(); }
    }
    if (--BurstShotsRemaining > 0)
        GetWorldTimerManager().SetTimer(BurstTimer, this, &AEnemyDrone::FireBurstShot,
            FMath::Max(0.01f, BurstShotInterval), false);
}

void AEnemyDrone::UpdateHealthBar(float Current, float Maximum)
{
    if (UHealthBarWidget* Widget = Cast<UHealthBarWidget>(HealthBarWidget->GetUserWidgetObject()))
        Widget->SetHealth(Current, Maximum);
}

void AEnemyDrone::HandleHealthDepleted()
{
    if (bIsDead || IsActorBeingDestroyed()) return;
    bIsDead = true;
    FlightComponent->SetComponentTickEnabled(false);
    SetCanBeDamaged(false);
    StopAttacking();
    GetWorldTimerManager().ClearTimer(MoveDelayTimer);
    FlightComponent->CancelFlight();
    if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    GetCharacterMovement()->DisableMovement();
    MovementState = EDroneMovementState::Idle;
    SetActorTickEnabled(false);
    // Match the original release-before-destroy order without releasing somebody else's reservation.
    if (AMovePoint* Point = MovePoint.Get()) Point->ReleaseDrone(this);
    // An early death at the spawn origin must not obstruct the immediate replacement.
    SetActorEnableCollision(false);
    TWeakObjectPtr<APlayerCharacter> CreditPlayer = Cast<APlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    OnDefeated.Broadcast(this);
    Destroy();
    if (APlayerCharacter* Player = CreditPlayer.Get(); IsValid(Player) && !Player->IsActorBeingDestroyed())
        Player->RecordEnemyDefeat();
}
