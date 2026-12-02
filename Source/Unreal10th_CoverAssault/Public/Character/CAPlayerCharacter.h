#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Components/TimelineComponent.h"
#include "CAPlayerCharacter.generated.h"
class UAnimMontage;
class ACAEnemyDrone;
class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UCurveFloat;
class UCAHealthComponent;
class UCACoverComponent;
class ACAWeapon;
struct FInputActionValue;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAPlayerCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ACAPlayerCharacter();
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
        AController* EventInstigator, AActor* DamageCauser) override;
    UFUNCTION(BlueprintPure, Category="Player") bool IsAlive() const;
    UFUNCTION(BlueprintPure, Category="Player") int32 GetDefeatedEnemyCount() const { return DefeatedEnemyCount; }
    UFUNCTION(BlueprintPure, Category="Player") bool IsAiming() const { return IsAim; }
    UFUNCTION(BlueprintPure, Category="Player") UCAHealthComponent* GetHealthComponent() const { return HealthComponent; }
    UFUNCTION(BlueprintPure, Category="Player") ACAWeapon* GetWeapon() const { return Weapon; }
    UFUNCTION(BlueprintCallable, Category="Player") void SetAiming(bool bNewAiming);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UCAHealthComponent> HealthComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UCACoverComponent> CoverComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USpringArmComponent> CameraBoom;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UCameraComponent> FollowCamera;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Player|Death") TObjectPtr<UAnimMontage> DeathMontage;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="State") bool IsDeath = false;
    // Read-only presentation state retains the original animation Blueprint's property names.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="State") bool IsAim = false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="State") bool IsInCover = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> MoveAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> LookAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> MouseLookAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> JumpAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> AimAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> FireAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> ReloadAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input") TObjectPtr<UInputAction> CoverAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon") TSubclassOf<ACAWeapon> WeaponClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon") FName WeaponSocket = TEXT("hand_r");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon") FTransform WeaponOffset = FTransform::Identity;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0.0", Units="cm")) float HipCameraDistance = 400.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0.0", Units="cm")) float AimCameraDistance = 150.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") FVector AimCameraOffset = FVector(0.0f, 50.0f, 1.0f);
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0.001", Units="s")) float AimCameraBlendDuration = 0.15f;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    friend class ACAEnemyDrone;
    UPROPERTY(Transient, VisibleInstanceOnly, Category="Player") int32 DefeatedEnemyCount = 0;
    void RecordEnemyDefeat();
    FTimerHandle DeathResultTimer;
    void CompleteDeath();
    UPROPERTY(Transient) TObjectPtr<ACAWeapon> Weapon;
    UPROPERTY(Transient) TObjectPtr<UCurveFloat> AimCameraAlphaCurve;
    FTimeline AimInCameraTimeline;
    FTimeline AimOutCameraTimeline;
    void SetupAimCameraTimelines();
    void ApplyAimCamera(float Alpha, bool bTowardAim);
    UFUNCTION() void HandleAimInCamera(float Alpha);
    UFUNCTION() void HandleAimOutCamera(float Alpha);
    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void StartJump();
    void EndJump();
    void StartAim();
    void EndAim();
    void Fire();
    void Reload();
    void ToggleCover();
    UFUNCTION() void HandleCoverChanged(bool bInCover);
    UFUNCTION() void HandleHealthDepleted();
};
