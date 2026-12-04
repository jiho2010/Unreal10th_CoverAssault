#include "Enemy/EnemyDrone.h"
#include "Enemy/MovePoint.h"
#include "Gameplay/HealthComponent.h"
#include "UI/HealthBarWidget.h"
#include "Components/WidgetComponent.h"
#include "Enemy/EnemyMissile.h"
#include "Character/PlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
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
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#if WITH_EDITOR
EDataValidationResult AEnemyDrone::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);
    // Only Blueprint children carry the real assets; the native class is a code fallback.
    if (GetClass()->HasAnyClassFlags(CLASS_Native)) return Result;
    if (!GetMesh() || !GetMesh()->GetSkeletalMeshAsset())
        Context.AddWarning(NSLOCTEXT("CoverAssault", "DroneMesh", "Drone skeletal mesh is not assigned; the drone will be invisible."));
    if (!MissileClass || MissileClass->HasAnyClassFlags(CLASS_Native))
        Context.AddWarning(NSLOCTEXT("CoverAssault", "DroneMissileClass", "MissileClass is empty or the mesh-less native AEnemyMissile; assign BP_EnemyMissile."));
    return Result;
}
#endif

AEnemyDrone::AEnemyDrone()
{
    PrimaryActorTick.bCanEverTick = true;
    FlightComponent = CreateDefaultSubobject<UDroneFlightComponent>(TEXT("FlightComponent"));
    MissileClass = AEnemyMissile::StaticClass();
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
    // Mesh and material are assigned in BP_EnemyDrone; C++ keeps only the component layout.
}

void AEnemyDrone::BeginPlay()
{
    Super::BeginPlay();
    ConfigureDroneMovementIgnores(true);
    FlightComponent->OnFlightCompleted.AddUObject(this, &AEnemyDrone::FinishMovement);
    HealthComponent->OnHealthChanged.AddDynamic(this, &AEnemyDrone::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.AddDynamic(this, &AEnemyDrone::HandleHealthDepleted);
    // Keep the widget orientation independent of movement/aim rotation.
    HealthBarWidget->SetUsingAbsoluteRotation(true);
    HealthBarWidget->InitWidget();
    if (UHealthBarWidget* Widget = Cast<UHealthBarWidget>(HealthBarWidget->GetUserWidgetObject()))
        Widget->SetFillColor(HealthBarColor);
    UpdateHealthBar(HealthComponent->GetCurrentHealth(), HealthComponent->MaximumHealth);
    FaceHealthBarToCamera();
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
    if (!FlightComponent->FlyTo(Point->GetMoveLocation(), AcceptanceRadius)) FinishMovement(false);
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
    if (IsArrived()) FaceAttackTarget(DeltaSeconds);
    FaceHealthBarToCamera();
}

void AEnemyDrone::FaceHealthBarToCamera()
{
    if (!HealthBarWidget || HealthBarWidget->GetWidgetSpace() != EWidgetSpace::World) return;
    const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
    if (!Camera) return;
    const FVector ToCamera = Camera->GetCameraLocation()-HealthBarWidget->GetComponentLocation();
    if (!ToCamera.IsNearlyZero())
        HealthBarWidget->SetWorldRotation(ToCamera.Rotation());
}

void AEnemyDrone::FaceAttackTarget(float DeltaSeconds)
{
    APlayerCharacter* Target = AttackTarget.Get();
    if (!IsValid(Target) || Target->IsActorBeingDestroyed() || DeltaSeconds <= 0.f) return;
    const FVector Direction = Target->GetActorLocation()-GetActorLocation();
    if (Direction.IsNearlyZero()) return;
    SetActorRotation(FMath::RInterpTo(GetActorRotation(),Direction.Rotation(),DeltaSeconds,FMath::Max(0.01f,AimTurnSpeed)));
}

void AEnemyDrone::BeginAttacking()
{
    if (bIsDead || IsActorBeingDestroyed()) return;
    StopAttacking();
    bCanAttack = true;
    const float Interval = FMath::Max(0.01f,AttackInterval);
    GetWorldTimerManager().SetTimer(AttackTimer,this,&AEnemyDrone::FireMissile,Interval,true,Interval);
}

void AEnemyDrone::StopAttacking()
{
    bCanAttack = false;
    GetWorldTimerManager().ClearTimer(AttackTimer);
}

void AEnemyDrone::FireMissile()
{
    if (!bCanAttack || bIsDead || !IsArrived() || IsActorBeingDestroyed() || !MissileClass) return;
    APlayerCharacter* Target = AttackTarget.Get();
    if (!IsValid(Target) || Target->IsActorBeingDestroyed() || !Target->IsAlive())
    {
        StopAttacking();
        return;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DroneMissileGround),false,this);
    Query.AddIgnoredActor(Target);
    for (TActorIterator<AEnemyDrone> It(GetWorld());It;++It) Query.AddIgnoredActor(*It);
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_WorldStatic);
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    FHitResult Ground;
    const FVector Start = Target->GetActorLocation();
    // Lock the floor below the player once per attack, including while jumping.
    if (!GetWorld()->LineTraceSingleByObjectType(Ground,Start,Start-FVector(0,0,10000.f),Objects,Query)
        || Ground.ImpactNormal.Z < 0.4f) return;
    const FVector Muzzle = GetMesh()->GetSocketLocation(MuzzleSocketName);
    const FVector Aim = Ground.ImpactPoint-Muzzle;
    const FTransform SpawnTransform(Aim.Rotation(),Muzzle);
    AEnemyMissile* Missile = GetWorld()->SpawnActorDeferred<AEnemyMissile>(MissileClass,SpawnTransform,
        this,this,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Missile) return;
    Missile->InitializeAttack(Ground.ImpactPoint,Ground.ImpactNormal);
    Missile->FinishSpawning(SpawnTransform);
    if (IsValid(Missile) && !Missile->IsActorBeingDestroyed()) { ++ShotsFired; OnProjectileFired(); }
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
