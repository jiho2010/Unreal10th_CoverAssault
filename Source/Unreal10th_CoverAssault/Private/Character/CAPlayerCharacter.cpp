#include "Character/CAPlayerCharacter.h"
#include "Animation/AnimMontage.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "Curves/CurveFloat.h"
#include "Game/CAGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Gameplay/CAHealthComponent.h"
#include "InputActionValue.h"
#include "Engine/World.h"
#include "Cover/CACoverComponent.h"
#include "Weapons/CAWeapon.h"

ACAPlayerCharacter::ACAPlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(35.0f, 90.0f);
    GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -89.0f));
    GetMesh()->SetRelativeRotation(FRotator(0.0f, 270.0f, 0.0f));
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->MaxWalkSpeed = 600.0f;
    Movement->MaxAcceleration = 1500.0f;
    Movement->BrakingDecelerationWalking = 2000.0f;
    Movement->JumpZVelocity = 500.0f;
    Movement->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
    Movement->bOrientRotationToMovement = true;

    static ConstructorHelpers::FObjectFinder<UAnimMontage> DeathAsset(TEXT("/Game/Characters/Mannequins/Anims/Death/AM_Death.AM_Death"));
    DeathMontage = DeathAsset.Object;
    WeaponClass = ACAWeapon::StaticClass();
    CoverComponent = CreateDefaultSubobject<UCACoverComponent>(TEXT("CoverComponent"));
    HealthComponent = CreateDefaultSubobject<UCAHealthComponent>(TEXT("HealthComponent"));
    HealthComponent->MaximumHealth = 100.0f;
    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(GetRootComponent());
    CameraBoom->SetRelativeLocation(FVector(0.0f, 0.0f, 68.492264f));
    CameraBoom->TargetArmLength = HipCameraDistance;
    CameraBoom->bUsePawnControlRotation = true;
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
}

void ACAPlayerCharacter::BeginPlay()
{
    Super::BeginPlay();
    CameraBoom->TargetArmLength = HipCameraDistance;
    SetupAimCameraTimelines();
    HealthComponent->OnHealthDepleted.AddDynamic(this, &ACAPlayerCharacter::HandleHealthDepleted);
    CoverComponent->OnCoverChanged.AddDynamic(this, &ACAPlayerCharacter::HandleCoverChanged);
    if (WeaponClass)
    {
        FActorSpawnParameters Spawn;
        Spawn.Owner = this;
        Spawn.Instigator = this;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Weapon = GetWorld()->SpawnActor<ACAWeapon>(WeaponClass, GetActorTransform(), Spawn);
        if (Weapon)
        {
            Weapon->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocket);
            Weapon->SetActorRelativeTransform(WeaponOffset);
        }
    }
}

void ACAPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!ensureMsgf(Input, TEXT("Cover Assault requires EnhancedInputComponent.")))
    {
        return;
    }

    if (FireAction) Input->BindAction(FireAction, ETriggerEvent::Triggered, this, &ACAPlayerCharacter::Fire);
    if (ReloadAction) Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &ACAPlayerCharacter::Reload);
    if (CoverAction) Input->BindAction(CoverAction, ETriggerEvent::Started, this, &ACAPlayerCharacter::ToggleCover);
    if (MoveAction) Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ACAPlayerCharacter::Move);
    if (LookAction) Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ACAPlayerCharacter::Look);
    if (MouseLookAction) Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ACAPlayerCharacter::Look);
    if (JumpAction)
    {
        Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACAPlayerCharacter::StartJump);
        Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACAPlayerCharacter::EndJump);
        Input->BindAction(JumpAction, ETriggerEvent::Canceled, this, &ACAPlayerCharacter::EndJump);
    }
    if (AimAction)
    {
        Input->BindAction(AimAction, ETriggerEvent::Started, this, &ACAPlayerCharacter::StartAim);
        Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ACAPlayerCharacter::EndAim);
        Input->BindAction(AimAction, ETriggerEvent::Canceled, this, &ACAPlayerCharacter::EndAim);
    }
}

bool ACAPlayerCharacter::IsAlive() const
{
    return HealthComponent && HealthComponent->IsAlive();
}

void ACAPlayerCharacter::Move(const FInputActionValue& Value)
{
    if (Controller && IsAlive() && !CoverComponent->IsInCover())
    {
        // The original Move graph only supplies a non-zero direction for its X input axis.
        AddMovementInput(FVector::YAxisVector, Value.Get<FVector2D>().X);
    }
}

void ACAPlayerCharacter::Look(const FInputActionValue& Value)
{
    if (Controller && IsAlive())
    {
        const FVector2D Axis = Value.Get<FVector2D>();
        AddControllerYawInput(Axis.X);
        AddControllerPitchInput(Axis.Y);
    }
}

void ACAPlayerCharacter::StartJump()
{
    if (IsAlive() && !CoverComponent->IsInCover()) Jump();
}

void ACAPlayerCharacter::EndJump() { StopJumping(); }
void ACAPlayerCharacter::StartAim() { SetAiming(true); }
void ACAPlayerCharacter::EndAim() { SetAiming(false); }

void ACAPlayerCharacter::SetAiming(bool bNewAiming)
{
    const bool bShouldAim = bNewAiming && IsAlive() && !CoverComponent->IsInCover();
    if (IsAim == bShouldAim) return;
    IsAim = bShouldAim;
    // The original Blueprint starts independent ZoomIn/ZoomOut timelines.
    // It does not stop the opposite timeline when input changes quickly.
    if (IsAim) AimInCameraTimeline.PlayFromStart();
    else AimOutCameraTimeline.PlayFromStart();
}

void ACAPlayerCharacter::SetupAimCameraTimelines()
{
    const float Duration = FMath::Max(AimCameraBlendDuration, 0.001f);
    AimCameraAlphaCurve = NewObject<UCurveFloat>(this, NAME_None, RF_Transient);
    const FKeyHandle FirstKey = AimCameraAlphaCurve->FloatCurve.AddKey(0.0f, 0.0f);
    const FKeyHandle LastKey = AimCameraAlphaCurve->FloatCurve.AddKey(Duration, 1.0f);
    AimCameraAlphaCurve->FloatCurve.SetKeyInterpMode(FirstKey, RCIM_Linear);
    AimCameraAlphaCurve->FloatCurve.SetKeyInterpMode(LastKey, RCIM_Linear);

    FOnTimelineFloat AimInUpdate;
    AimInUpdate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(ACAPlayerCharacter, HandleAimInCamera));
    AimInCameraTimeline.AddInterpFloat(AimCameraAlphaCurve, AimInUpdate);
    AimInCameraTimeline.SetTimelineLengthMode(TL_TimelineLength);
    AimInCameraTimeline.SetTimelineLength(Duration);
    AimInCameraTimeline.SetLooping(false);

    FOnTimelineFloat AimOutUpdate;
    AimOutUpdate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(ACAPlayerCharacter, HandleAimOutCamera));
    AimOutCameraTimeline.AddInterpFloat(AimCameraAlphaCurve, AimOutUpdate);
    AimOutCameraTimeline.SetTimelineLengthMode(TL_TimelineLength);
    AimOutCameraTimeline.SetTimelineLength(Duration);
    AimOutCameraTimeline.SetLooping(false);
}

void ACAPlayerCharacter::ApplyAimCamera(float Alpha, bool bTowardAim)
{
    const float AimAlpha = bTowardAim ? FMath::Clamp(Alpha, 0.0f, 1.0f)
        : 1.0f - FMath::Clamp(Alpha, 0.0f, 1.0f);
    CameraBoom->TargetArmLength = FMath::Lerp(HipCameraDistance, AimCameraDistance, AimAlpha);
    CameraBoom->SocketOffset = FMath::Lerp(FVector::ZeroVector, AimCameraOffset, AimAlpha);
    bUseControllerRotationYaw = bTowardAim;
    GetCharacterMovement()->bOrientRotationToMovement = !bTowardAim;
}

void ACAPlayerCharacter::HandleAimInCamera(float Alpha) { ApplyAimCamera(Alpha, true); }
void ACAPlayerCharacter::HandleAimOutCamera(float Alpha) { ApplyAimCamera(Alpha, false); }

void ACAPlayerCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // Explicit ZoomIn-then-ZoomOut order; overlapping tracks can both write.
    AimInCameraTimeline.TickTimeline(DeltaSeconds);
    AimOutCameraTimeline.TickTimeline(DeltaSeconds);
}

float ACAPlayerCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
    AController* EventInstigator, AActor* DamageCauser)
{
    if (!FMath::IsFinite(DamageAmount) || DamageAmount <= 0.0f || !IsAlive())
    {
        return 0.0f;
    }
    // HealthComponent receives OnTakeAnyDamage from the parent damage route.
    return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void ACAPlayerCharacter::HandleHealthDepleted()
{
    if (IsDeath || IsActorBeingDestroyed()) return;
    IsDeath = true;
    if (Weapon) Weapon->CancelReload();
    CoverComponent->ExitCover(true);
    SetAiming(false);
    StopJumping();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    if (APlayerController* PC = Cast<APlayerController>(Controller)) DisableInput(PC);
    if (DeathMontage) PlayAnimMontage(DeathMontage, 1.0f);
    // Original PlayMontage exec -> Delay(2): independent of montage completion.
    GetWorldTimerManager().SetTimer(DeathResultTimer, this, &ACAPlayerCharacter::CompleteDeath, 2.0f, false);
}

void ACAPlayerCharacter::CompleteDeath()
{
    if (!IsDeath || IsActorBeingDestroyed()) return;
    // Original result widget reads the current kill count after the delay.
    if (ACAGameMode* Mode = GetWorld()->GetAuthGameMode<ACAGameMode>()) Mode->FinishRun();
}

void ACAPlayerCharacter::Fire() { if (Weapon) Weapon->TryFire(); }
void ACAPlayerCharacter::Reload() { if (Weapon) Weapon->TryReload(); }
void ACAPlayerCharacter::ToggleCover() { CoverComponent->ToggleCover(); }
void ACAPlayerCharacter::HandleCoverChanged(bool bInCover) { IsInCover = bInCover; }
void ACAPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(DeathResultTimer);
    AimInCameraTimeline.Stop();
    AimOutCameraTimeline.Stop();
    if (Weapon) { Weapon->CancelReload(); Weapon->Destroy(); }
    Super::EndPlay(EndPlayReason);
}

void ACAPlayerCharacter::RecordEnemyDefeat()
{
    if (DefeatedEnemyCount < MAX_int32) ++DefeatedEnemyCount;
}
