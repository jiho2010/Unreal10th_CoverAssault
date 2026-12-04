#include "Character/PlayerCharacter.h"
#include "Animation/AnimMontage.h"
#include "TimerManager.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "Curves/CurveFloat.h"
#include "Game/MainGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Gameplay/HealthComponent.h"
#include "InputActionValue.h"
#include "Engine/World.h"
#include "Cover/CoverComponent.h"
#include "Weapons/Weapon.h"

APlayerCharacter::APlayerCharacter()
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

    // Native fallback keeps code-only tests working; the real rifle is set in BP_Player.
    WeaponClass = AWeapon::StaticClass();
    CoverComponent = CreateDefaultSubobject<UCoverComponent>(TEXT("CoverComponent"));
    HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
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

void APlayerCharacter::BeginPlay()
{
    Super::BeginPlay();
    CameraBoom->TargetArmLength = HipCameraDistance;
    SetupAimCameraTimelines();
    HealthComponent->OnHealthDepleted.AddDynamic(this, &APlayerCharacter::HandleHealthDepleted);
    CoverComponent->OnCoverChanged.AddDynamic(this, &APlayerCharacter::HandleCoverChanged);
    if (WeaponClass)
    {
        FActorSpawnParameters Spawn;
        Spawn.Owner = this;
        Spawn.Instigator = this;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Weapon = GetWorld()->SpawnActor<AWeapon>(WeaponClass, GetActorTransform(), Spawn);
        if (Weapon)
        {
            Weapon->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocket);
            Weapon->SetActorRelativeTransform(WeaponOffset);
        }
    }
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!ensureMsgf(Input, TEXT("Cover Assault requires EnhancedInputComponent.")))
    {
        return;
    }

    if (FireAction) Input->BindAction(FireAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Fire);
    if (ReloadAction) Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &APlayerCharacter::Reload);
    if (CoverAction) Input->BindAction(CoverAction, ETriggerEvent::Started, this, &APlayerCharacter::ToggleCover);
    if (MoveAction) Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Move);
    if (LookAction) Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Look);
    if (MouseLookAction) Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Look);
    if (JumpAction)
    {
        Input->BindAction(JumpAction, ETriggerEvent::Started, this, &APlayerCharacter::StartJump);
        Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &APlayerCharacter::EndJump);
        Input->BindAction(JumpAction, ETriggerEvent::Canceled, this, &APlayerCharacter::EndJump);
    }
    if (AimAction)
    {
        Input->BindAction(AimAction, ETriggerEvent::Started, this, &APlayerCharacter::StartAim);
        Input->BindAction(AimAction, ETriggerEvent::Completed, this, &APlayerCharacter::EndAim);
        Input->BindAction(AimAction, ETriggerEvent::Canceled, this, &APlayerCharacter::EndAim);
    }
}

bool APlayerCharacter::IsAlive() const
{
    return HealthComponent && HealthComponent->IsAlive();
}

void APlayerCharacter::Move(const FInputActionValue& Value)
{
    if (Controller && IsAlive() && !CoverComponent->IsInCover())
    {
        // The original Move graph only supplies a non-zero direction for its X input axis.
        AddMovementInput(FVector::YAxisVector, Value.Get<FVector2D>().X);
    }
}

void APlayerCharacter::Look(const FInputActionValue& Value)
{
    if (Controller && IsAlive())
    {
        const FVector2D Axis = Value.Get<FVector2D>();
        AddControllerYawInput(Axis.X);
        AddControllerPitchInput(Axis.Y);
    }
}

void APlayerCharacter::StartJump()
{
    if (IsAlive() && !CoverComponent->IsInCover()) Jump();
}

void APlayerCharacter::EndJump() { StopJumping(); }
void APlayerCharacter::StartAim() { SetAiming(true); }
void APlayerCharacter::EndAim() { SetAiming(false); }

void APlayerCharacter::SetAiming(bool bNewAiming)
{
    const bool bShouldAim = bNewAiming && IsAlive() && !CoverComponent->IsInCover();
    if (IsAim == bShouldAim) return;
    IsAim = bShouldAim;
    // The original Blueprint starts independent ZoomIn/ZoomOut timelines.
    // It does not stop the opposite timeline when input changes quickly.
    if (IsAim) AimInCameraTimeline.PlayFromStart();
    else AimOutCameraTimeline.PlayFromStart();
}

void APlayerCharacter::SetupAimCameraTimelines()
{
    const float Duration = FMath::Max(AimCameraBlendDuration, 0.001f);
    AimCameraAlphaCurve = NewObject<UCurveFloat>(this, NAME_None, RF_Transient);
    const FKeyHandle FirstKey = AimCameraAlphaCurve->FloatCurve.AddKey(0.0f, 0.0f);
    const FKeyHandle LastKey = AimCameraAlphaCurve->FloatCurve.AddKey(Duration, 1.0f);
    AimCameraAlphaCurve->FloatCurve.SetKeyInterpMode(FirstKey, RCIM_Linear);
    AimCameraAlphaCurve->FloatCurve.SetKeyInterpMode(LastKey, RCIM_Linear);

    FOnTimelineFloat AimInUpdate;
    AimInUpdate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(APlayerCharacter, HandleAimInCamera));
    AimInCameraTimeline.AddInterpFloat(AimCameraAlphaCurve, AimInUpdate);
    AimInCameraTimeline.SetTimelineLengthMode(TL_TimelineLength);
    AimInCameraTimeline.SetTimelineLength(Duration);
    AimInCameraTimeline.SetLooping(false);

    FOnTimelineFloat AimOutUpdate;
    AimOutUpdate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(APlayerCharacter, HandleAimOutCamera));
    AimOutCameraTimeline.AddInterpFloat(AimCameraAlphaCurve, AimOutUpdate);
    AimOutCameraTimeline.SetTimelineLengthMode(TL_TimelineLength);
    AimOutCameraTimeline.SetTimelineLength(Duration);
    AimOutCameraTimeline.SetLooping(false);
}

void APlayerCharacter::ApplyAimCamera(float Alpha, bool bTowardAim)
{
    const float AimAlpha = bTowardAim ? FMath::Clamp(Alpha, 0.0f, 1.0f)
        : 1.0f - FMath::Clamp(Alpha, 0.0f, 1.0f);
    CameraBoom->TargetArmLength = FMath::Lerp(HipCameraDistance, AimCameraDistance, AimAlpha);
    CameraBoom->SocketOffset = FMath::Lerp(FVector::ZeroVector, AimCameraOffset, AimAlpha);
    bUseControllerRotationYaw = bTowardAim;
    GetCharacterMovement()->bOrientRotationToMovement = !bTowardAim;
}

void APlayerCharacter::HandleAimInCamera(float Alpha) { ApplyAimCamera(Alpha, true); }
void APlayerCharacter::HandleAimOutCamera(float Alpha) { ApplyAimCamera(Alpha, false); }

void APlayerCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // Explicit ZoomIn-then-ZoomOut order; overlapping tracks can both write.
    AimInCameraTimeline.TickTimeline(DeltaSeconds);
    AimOutCameraTimeline.TickTimeline(DeltaSeconds);
}

float APlayerCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
    AController* EventInstigator, AActor* DamageCauser)
{
    if (!FMath::IsFinite(DamageAmount) || DamageAmount <= 0.0f || !IsAlive())
    {
        return 0.0f;
    }
    // HealthComponent receives OnTakeAnyDamage from the parent damage route.
    const float HealthBefore = HealthComponent->GetCurrentHealth();
    const float Result = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
    const float Applied = HealthBefore - HealthComponent->GetCurrentHealth();
    if (Applied > 0.0f) OnDamaged(Applied, HealthComponent->GetCurrentHealth());
    return Result;
}

void APlayerCharacter::HandleHealthDepleted()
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
    GetWorldTimerManager().SetTimer(DeathResultTimer, this, &APlayerCharacter::CompleteDeath, FMath::Max(0.01f,DeathResultDelay), false);
    OnDied();
}

void APlayerCharacter::CompleteDeath()
{
    if (!IsDeath || IsActorBeingDestroyed()) return;
    // Original result widget reads the current kill count after the delay.
    if (AMainGameMode* Mode = GetWorld()->GetAuthGameMode<AMainGameMode>()) Mode->FinishRun();
}

void APlayerCharacter::Fire() { if (Weapon) Weapon->TryFire(); }
void APlayerCharacter::Reload() { if (Weapon) Weapon->TryReload(); }
void APlayerCharacter::ToggleCover() { CoverComponent->ToggleCover(); }
void APlayerCharacter::HandleCoverChanged(bool bInCover) { IsInCover = bInCover; OnCoverStateChanged(bInCover); }

#if WITH_EDITOR
EDataValidationResult APlayerCharacter::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);
    // Only Blueprint children carry the real assets; the native class is a code fallback.
    if (GetClass()->HasAnyClassFlags(CLASS_Native)) return Result;
    if (!WeaponClass || WeaponClass->HasAnyClassFlags(CLASS_Native))
        Context.AddWarning(NSLOCTEXT("CoverAssault", "PlayerWeaponClass", "WeaponClass is empty or the mesh-less native AWeapon; assign a weapon Blueprint (e.g. BP_Rifle)."));
    if (!DeathMontage)
        Context.AddWarning(NSLOCTEXT("CoverAssault", "PlayerDeathMontage", "DeathMontage is not assigned; the player will die without an animation."));
    return Result;
}
#endif
void APlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(DeathResultTimer);
    AimInCameraTimeline.Stop();
    AimOutCameraTimeline.Stop();
    if (Weapon) { Weapon->CancelReload(); Weapon->Destroy(); }
    Super::EndPlay(EndPlayReason);
}

void APlayerCharacter::RecordEnemyDefeat()
{
    if (DefeatedEnemyCount < MAX_int32) ++DefeatedEnemyCount;
}
