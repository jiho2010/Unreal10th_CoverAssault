#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CAWeapon.generated.h"
class UStaticMeshComponent;
class USceneComponent;
class UAnimMontage;
class ACACoverActor;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCAAmmoChanged, int32, Current, int32, Maximum);

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAWeapon : public AActor
{
    GENERATED_BODY()
public:
    ACAWeapon();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> WeaponMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> Muzzle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin="1")) int32 MagazineCapacity = 50;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin="0.0", Units="s")) float FireInterval = 0.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin="0.0")) float Damage = 5.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin="1.0", Units="cm")) float TraceRange = 100000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon") TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Camera;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Animation") TObjectPtr<UAnimMontage> FireMontage;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Animation") TObjectPtr<UAnimMontage> ReloadMontage;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debug") bool bDrawShotTrace = true;
    UPROPERTY(BlueprintAssignable) FCAAmmoChanged OnAmmoChanged;
    UFUNCTION(BlueprintPure) int32 GetAmmo() const { return Ammo; }
    UFUNCTION(BlueprintPure) bool IsReloading() const { return bReloading; }
    UFUNCTION(BlueprintCallable) bool TryFire();
    UFUNCTION(BlueprintCallable) bool TryReload();
    UFUNCTION(BlueprintCallable) void CancelReload();
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(VisibleInstanceOnly, Category="Weapon") int32 Ammo = 0;
    UPROPERTY(VisibleInstanceOnly, Category="Weapon") bool bReloading = false;
    TWeakObjectPtr<ACACoverActor> ReloadCover;
    double NextShotTime = -1.0;
    void CompleteReload();
    void HandleReloadMontageEnded(UAnimMontage* Montage, bool bInterrupted);
};
