#include "Enemy/CAEnemyDrone.h"
#include "Enemy/CAMovePoint.h"
#include "Gameplay/CAHealthComponent.h"
#include "UI/CAHealthBarWidget.h"
#include "Components/WidgetComponent.h"
#include "Enemy/CAEnemyBullet.h"
#include "Character/CAPlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACAEnemyDrone::ACAEnemyDrone()
{
    PrimaryActorTick.bCanEverTick = true;
    BulletClass = ACAEnemyBullet::StaticClass();
    HealthComponent = CreateDefaultSubobject<UCAHealthComponent>(TEXT("HealthComponent"));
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
    HealthBarWidget->SetWidgetClass(UCAHealthBarWidget::StaticClass());
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = AAIController::StaticClass();
    bUseControllerRotationYaw = true;
    GetCapsuleComponent()->InitCapsuleSize(80.0f, 80.0f);
    GetCharacterMovement()->MaxWalkSpeed = 600.0f;
    GetCharacterMovement()->MaxAcceleration = 2048.0f;
    GetCharacterMovement()->BrakingDecelerationWalking = 2048.0f;
    GetCharacterMovement()->GravityScale = 1.0f;
    GetCharacterMovement()->DefaultLandMovementMode = MOVE_Walking;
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

void ACAEnemyDrone::BeginPlay()
{
    Super::BeginPlay();
    HealthComponent->OnHealthChanged.AddDynamic(this, &ACAEnemyDrone::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.AddDynamic(this, &ACAEnemyDrone::HandleHealthDepleted);
    HealthBarWidget->InitWidget();
    if (UCAHealthBarWidget* Widget = Cast<UCAHealthBarWidget>(HealthBarWidget->GetUserWidgetObject()))
        Widget->SetFillColor(FLinearColor::Red);
    UpdateHealthBar(HealthComponent->GetCurrentHealth(), HealthComponent->MaximumHealth);
    if (MovePoint.IsValid()) ScheduleMovement();
}

bool ACAEnemyDrone::AssignMovePoint(ACAMovePoint* Point)
{
    if (bIsDead || IsActorBeingDestroyed() || MovementState == ECADroneMovementState::Waiting || MovementState == ECADroneMovementState::Moving
        || !IsValid(Point) || Point->IsActorBeingDestroyed() || Point->GetWorld() != GetWorld()) return false;
    if (ACAMovePoint* Previous = MovePoint.Get())
        Previous->OnDestroyed.RemoveDynamic(this, &ACAEnemyDrone::HandlePointDestroyed);
    StopAttacking();
    MovePoint = Point;
    MovementState = ECADroneMovementState::Idle;
    if (HasActorBegunPlay()) ScheduleMovement();
    return true;
}

void ACAEnemyDrone::ScheduleMovement()
{
    MovementState = ECADroneMovementState::Waiting;
    if (ACAMovePoint* Point = MovePoint.Get())
        Point->OnDestroyed.AddUniqueDynamic(this, &ACAEnemyDrone::HandlePointDestroyed);
    if (InitialMoveDelay <= 0.0f) StartMovement();
    else GetWorldTimerManager().SetTimer(MoveDelayTimer, this, &ACAEnemyDrone::StartMovement, InitialMoveDelay, false);
}

void ACAEnemyDrone::StartMovement()
{
    if (bIsDead || IsActorBeingDestroyed() || MovementState != ECADroneMovementState::Waiting) return;
    ACAMovePoint* Point = MovePoint.Get();
    AAIController* AI = Cast<AAIController>(GetController());
    if (!IsValid(Point) || Point->IsActorBeingDestroyed() || !AI || !AI->GetPathFollowingComponent())
    {
        FinishMovement(false);
        return;
    }
    FAIMoveRequest Request;
    Request.SetUsePathfinding(true);
    Request.SetGoalLocation(Point->GetTargetLocation());
    Request.SetAcceptanceRadius(FMath::Max(0.0f, AcceptanceRadius));
    Request.SetReachTestIncludesAgentRadius(false);
    Request.SetNavigationFilter(AI->GetDefaultNavigationFilterClass());
    Request.SetCanStrafe(AI->bAllowStrafe);
    const FPathFollowingRequestResult Result = AI->MoveTo(Request);
    AttackTarget = Cast<ACAPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (Result.Code == EPathFollowingRequestResult::RequestSuccessful)
    {
        MovementState = ECADroneMovementState::Moving;
        ActiveMoveRequest = Result.MoveId;
        BoundPathFollowing = AI->GetPathFollowingComponent();
        MoveCompletedHandle = BoundPathFollowing->OnRequestFinished.AddUObject(this, &ACAEnemyDrone::HandleMoveCompleted);
    }
    else
    {
        // The original AI MoveTo proxy delays immediate success/failure by 0.1 seconds.
        FTimerDelegate Completion;
        Completion.BindUObject(this, &ACAEnemyDrone::FinishMovement, Result.Code == EPathFollowingRequestResult::AlreadyAtGoal);
        GetWorldTimerManager().SetTimer(InstantResultTimer, Completion, 0.1f, false);
    }
}

void ACAEnemyDrone::HandleMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
    if (MovementState == ECADroneMovementState::Moving && RequestID.IsEquivalent(ActiveMoveRequest))
        FinishMovement(Result.IsSuccess());
}

void ACAEnemyDrone::ClearMoveBinding()
{
    if (UPathFollowingComponent* Following = BoundPathFollowing.Get())
        Following->OnRequestFinished.Remove(MoveCompletedHandle);
    BoundPathFollowing.Reset();
    MoveCompletedHandle.Reset();
    ActiveMoveRequest = FAIRequestID::InvalidRequest;
}

void ACAEnemyDrone::FinishMovement(bool bSuccess)
{
    if (bIsDead || IsActorBeingDestroyed() || (MovementState != ECADroneMovementState::Waiting && MovementState != ECADroneMovementState::Moving)) return;
    MovementState = bSuccess ? ECADroneMovementState::Arrived : ECADroneMovementState::Failed;
    GetWorldTimerManager().ClearTimer(MoveDelayTimer);
    GetWorldTimerManager().ClearTimer(InstantResultTimer);
    ClearMoveBinding();
    if (ACAMovePoint* Point = MovePoint.Get())
        Point->OnDestroyed.RemoveDynamic(this, &ACAEnemyDrone::HandlePointDestroyed);
    if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    GetCharacterMovement()->StopMovementImmediately();
    if (bSuccess) BeginAttacking();
    OnMovementFinished.Broadcast(bSuccess);
}

void ACAEnemyDrone::HandlePointDestroyed(AActor* Point)
{
    if (Point == MovePoint.Get()) FinishMovement(false);
}

void ACAEnemyDrone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    HealthComponent->OnHealthChanged.RemoveDynamic(this, &ACAEnemyDrone::UpdateHealthBar);
    HealthComponent->OnHealthDepleted.RemoveDynamic(this, &ACAEnemyDrone::HandleHealthDepleted);
    StopAttacking();
    AttackTarget.Reset();
    MovementState = ECADroneMovementState::Idle;
    GetWorldTimerManager().ClearTimer(MoveDelayTimer);
    GetWorldTimerManager().ClearTimer(InstantResultTimer);
    ClearMoveBinding();
    if (ACAMovePoint* Point = MovePoint.Get())
        Point->OnDestroyed.RemoveDynamic(this, &ACAEnemyDrone::HandlePointDestroyed);
    if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    MovePoint.Reset();
    Super::EndPlay(EndPlayReason);
}

void ACAEnemyDrone::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsArrived()) FaceAttackTarget();
}

void ACAEnemyDrone::FaceAttackTarget()
{
    ACAPlayerCharacter* Target = AttackTarget.Get();
    if (IsValid(Target) && !Target->IsActorBeingDestroyed())
        SetActorRotation((Target->GetActorLocation() - GetActorLocation()).Rotation());
}

void ACAEnemyDrone::BeginAttacking()
{
    if (bIsDead || IsActorBeingDestroyed()) return;
    StopAttacking();
    bCanAttack = true;
    const float Interval = FMath::Max(0.01f, AttackInterval);
    // K2_SetTimerDelegate uses Time + InitialStartDelay: the original first burst waits 3 seconds.
    GetWorldTimerManager().SetTimer(AttackTimer, this, &ACAEnemyDrone::StartBurst, Interval, true, Interval);
}

void ACAEnemyDrone::StopAttacking()
{
    bCanAttack = false;
    BurstShotsRemaining = 0;
    GetWorldTimerManager().ClearTimer(AttackTimer);
    GetWorldTimerManager().ClearTimer(BurstTimer);
}

void ACAEnemyDrone::StartBurst()
{
    if (!bCanAttack || !IsArrived() || BurstShotsRemaining > 0) return;
    BurstShotsRemaining = 3;
    FireBurstShot();
}

void ACAEnemyDrone::FireBurstShot()
{
    if (!bCanAttack || !IsArrived() || IsActorBeingDestroyed()) return;
    ACAPlayerCharacter* Target = AttackTarget.Get();
    if (!IsValid(Target) || Target->IsActorBeingDestroyed())
    {
        StopAttacking();
        return;
    }
    FaceAttackTarget();
    if (BulletClass)
    {
        const FTransform Muzzle = GetMesh()->GetSocketTransform(TEXT("Muzzle"), RTS_World);
        FActorSpawnParameters Params;
        // Owner/Instigator remain null, as on the original Fire graph.
        if (GetWorld()->SpawnActor<ACAEnemyBullet>(BulletClass, Muzzle, Params)) ++ShotsFired;
    }
    if (--BurstShotsRemaining > 0)
        GetWorldTimerManager().SetTimer(BurstTimer, this, &ACAEnemyDrone::FireBurstShot,
            FMath::Max(0.01f, BurstShotInterval), false);
}

void ACAEnemyDrone::UpdateHealthBar(float Current, float Maximum)
{
    if (UCAHealthBarWidget* Widget = Cast<UCAHealthBarWidget>(HealthBarWidget->GetUserWidgetObject()))
        Widget->SetHealth(Current, Maximum);
}

void ACAEnemyDrone::HandleHealthDepleted()
{
    if (bIsDead || IsActorBeingDestroyed()) return;
    bIsDead = true;
    SetCanBeDamaged(false);
    StopAttacking();
    GetWorldTimerManager().ClearTimer(MoveDelayTimer);
    GetWorldTimerManager().ClearTimer(InstantResultTimer);
    ClearMoveBinding();
    if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    GetCharacterMovement()->DisableMovement();
    MovementState = ECADroneMovementState::Idle;
    SetActorTickEnabled(false);
    // Match the original release-before-destroy order without releasing somebody else's reservation.
    if (ACAMovePoint* Point = MovePoint.Get()) Point->ReleaseDrone(this);
    // An early death at the spawn origin must not obstruct the immediate replacement.
    SetActorEnableCollision(false);
    TWeakObjectPtr<ACAPlayerCharacter> CreditPlayer = Cast<ACAPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    OnDefeated.Broadcast(this);
    Destroy();
    if (ACAPlayerCharacter* Player = CreditPlayer.Get(); IsValid(Player) && !Player->IsActorBeingDestroyed())
        Player->RecordEnemyDefeat();
}
