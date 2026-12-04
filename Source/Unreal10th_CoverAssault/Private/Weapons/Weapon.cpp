#include "Weapons/Weapon.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/PlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Cover/CoverActor.h"
#include "Cover/CoverComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

AWeapon::AWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
    WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
    SetRootComponent(WeaponMesh);
    WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
    Muzzle->SetupAttachment(WeaponMesh);
    Muzzle->SetRelativeLocation(FVector(60, 0, 0));
}
void AWeapon::BeginPlay()
{
    Super::BeginPlay();
    MagazineCapacity = FMath::Max(1, MagazineCapacity);
    Ammo = MagazineCapacity;
    OnAmmoChanged.Broadcast(Ammo, MagazineCapacity);
}
bool AWeapon::TryFire()
{
    APlayerCharacter* Character = Cast<APlayerCharacter>(GetOwner());
    if (!Character || !Character->IsAlive() || !Character->IsAiming()
        || Character->CoverComponent->IsInCover() || bReloading || Ammo <= 0
        || GetWorld()->GetTimeSeconds() < NextShotTime) return false;
    APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
    if (!Camera) return false;
    // Check availability before consuming, so the final round is a real shot.
    --Ammo;
    NextShotTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.0f, FireInterval);
    OnAmmoChanged.Broadcast(Ammo, MagazineCapacity);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(WeaponTrace), false, Character);
    Query.AddIgnoredActor(this);
    const FVector TraceStart = Camera->GetCameraLocation();
    const FVector ShotDirection = Camera->GetCameraRotation().Vector();
    const FVector TraceEnd = TraceStart + ShotDirection * FMath::Max(1.0f, TraceRange);
    FHitResult Hit;
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, TraceChannel, Query);
    if (AActor* Victim = bHit ? Hit.GetActor() : nullptr)
        UGameplayStatics::ApplyDamage(Victim, Damage, Character->GetController(), this, nullptr);
#if !UE_BUILD_SHIPPING
    if (bDrawShotTrace) DrawDebugLine(GetWorld(), TraceStart,
        bHit ? Hit.ImpactPoint : TraceEnd, FColor::Red, false, 0.15f, 0, 0.0f);
#endif
    if (FireMontage) Character->PlayAnimMontage(FireMontage, 1.0f);
    OnWeaponFired();
    if (bHit) OnShotHit(Hit);
    return true;
}
bool AWeapon::TryReload()
{
    APlayerCharacter* Character = Cast<APlayerCharacter>(GetOwner());
    if (!Character || !Character->IsAlive() || !Character->CoverComponent->IsInCover()
        || bReloading || Ammo >= MagazineCapacity) return false;
    ReloadCover = Character->CoverComponent->GetCurrentCover();
    if (!ReloadCover.IsValid() || !ReloadCover->IsAvailable()) return false;
    UAnimInstance* Animation = Character->GetMesh()->GetAnimInstance();
    if (!ReloadMontage || !Animation || Animation->Montage_Play(ReloadMontage, FMath::Max(0.01f,ReloadPlayRate),
        EMontagePlayReturnType::MontageLength, 0.0f, false) <= 0.0f)
    {
        ReloadCover.Reset();
        return false;
    }
    bReloading = true;
    FOnMontageEnded Ended;
    Ended.BindUObject(this, &AWeapon::HandleReloadMontageEnded);
    Animation->Montage_SetEndDelegate(Ended, ReloadMontage);
    OnReloadStarted();
    return true;
}
void AWeapon::CancelReload()
{
    const bool bWasReloading = bReloading;
    bReloading = false;
    ReloadCover.Reset();
    APlayerCharacter* Character = Cast<APlayerCharacter>(GetOwner());
    UAnimInstance* Animation = Character ? Character->GetMesh()->GetAnimInstance() : nullptr;
    if (bWasReloading && Animation && ReloadMontage)
    {
        FOnMontageEnded Empty;
        Animation->Montage_SetEndDelegate(Empty, ReloadMontage);
        Animation->Montage_Stop(0.1f, ReloadMontage);
    }
    if (bWasReloading) OnReloadFinished(false);
}
void AWeapon::CompleteReload()
{
    APlayerCharacter* Character = Cast<APlayerCharacter>(GetOwner());
    const bool bCanFinish = bReloading && Character && Character->IsAlive()
        && ReloadCover.IsValid() && ReloadCover->IsAvailable()
        && Character->CoverComponent->GetCurrentCover() == ReloadCover.Get();
    // The montage has already ended here, so only the reload state needs clearing.
    bReloading = false;
    ReloadCover.Reset();
    if (bCanFinish)
    {
        Ammo = FMath::Max(1, MagazineCapacity);
        OnAmmoChanged.Broadcast(Ammo, MagazineCapacity);
    }
    OnReloadFinished(bCanFinish);
}
void AWeapon::HandleReloadMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
    if (!bReloading || Montage != ReloadMontage) return;
    if (bInterrupted) CancelReload();
    else CompleteReload();
}
void AWeapon::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CancelReload();
    Super::EndPlay(EndPlayReason);
}
