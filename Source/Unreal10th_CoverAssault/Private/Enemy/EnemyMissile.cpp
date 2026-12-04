#include "Enemy/EnemyMissile.h"
#include "Character/PlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/DecalComponent.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/WidgetComponent.h"
#include "Cover/CoverActor.h"

namespace
{
FCollisionQueryParams MissileObstacleQuery(UWorld* World, const AActor* Missile)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MissileObstacle),false,Missile);
    for (TActorIterator<APawn> It(World); It; ++It) Query.AddIgnoredActor(*It);
    for (TActorIterator<AEnemyMissile> It(World); It; ++It) Query.AddIgnoredActor(*It);
    for (TActorIterator<ACoverActor> It(World); It; ++It)
        Query.AddIgnoredComponent(It->HealthBarWidget.Get());
    return Query;
}
}


AEnemyMissile::AEnemyMissile()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    SetCanBeDamaged(false);
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    MissileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MissileMesh"));
    MissileMesh->SetupAttachment(RootComponent);
    MissileMesh->SetRelativeScale3D(FVector(0.18f));
    MissileMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MissileMesh->SetCanEverAffectNavigation(false);
    TrailVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("TrailVFX"));
    TrailVFX->SetupAttachment(RootComponent);
    TrailVFX->SetRelativeLocation(FVector(-32,0,0));
    TrailVFX->SetRelativeScale3D(FVector(0.2f));
    TrailVFX->SetAutoActivate(false);
    WarningCircle = CreateDefaultSubobject<UDecalComponent>(TEXT("WarningCircle"));
    WarningCircle->SetupAttachment(RootComponent);
    WarningCircle->SetAbsolute(true,true,true);
    WarningCircle->SetVisibility(false);
    WarningCircle->SetFadeScreenSize(0.f);
}

void AEnemyMissile::InitializeAttack(FVector GroundLocation, FVector GroundNormal)
{
    if (HasActorBegunPlay()) return;
    bTargetInitialized = !GroundLocation.ContainsNaN() && !GroundNormal.ContainsNaN();
    TargetLocation = GroundLocation;
    SurfaceNormal = GroundNormal.GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
}

void AEnemyMissile::BeginPlay()
{
    Super::BeginPlay();
    if (!bTargetInitialized || !FMath::IsFinite(FlightSpeed) || FlightSpeed <= 0.f
        || !FMath::IsFinite(WarningLeadTime) || !FMath::IsFinite(ExplosionRadius) || ExplosionRadius <= 0.f
        || !FMath::IsFinite(MinimumFlightTime) || !FMath::IsFinite(FlightArcHeight)
        || !FMath::IsFinite(Damage) || !FMath::IsFinite(ExplosionHeightTolerance)
        || !FMath::IsFinite(CollisionRadius) || CollisionRadius < 1.f)
    {
        Destroy();
        return;
    }
    LaunchLocation = GetActorLocation();
    TravelDuration = FMath::Max(FMath::Max(0.1f,MinimumFlightTime),float(FVector::Distance(LaunchLocation,TargetLocation))/FlightSpeed);
    SetLifeSpan(FMath::Max(0.f,WarningLeadTime)+TravelDuration+2.f);
    MissileMesh->SetVisibility(false,true);
    WarningCircle->SetWorldLocation(TargetLocation+SurfaceNormal*2.f);
    WarningCircle->SetWorldRotation((-SurfaceNormal).Rotation());
    WarningCircle->DecalSize = FVector(60.f,ExplosionRadius,ExplosionRadius);
    WarningCircle->SetDecalMaterial(WarningMaterial);
    WarningMID = WarningCircle->CreateDynamicMaterialInstance();
    WarningCircle->SetVisibility(true);
}

void AEnemyMissile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bExploded || !bTargetInitialized || DeltaSeconds <= 0.f) return;
    Elapsed += DeltaSeconds;
    if (WarningMID) WarningMID->SetScalarParameterValue(TEXT("Pulse"),0.8f+0.2f*FMath::Sin(Elapsed*10.f));
    const float FlightElapsed = Elapsed-FMath::Max(0.f,WarningLeadTime);
    if (FlightElapsed < 0.f) return;
    if (!bLaunched)
    {
        bLaunched = true;
        MissileMesh->SetVisibility(true,true);
        TrailVFX->Activate(true);
        OnLaunched();
        if (IsActorBeingDestroyed()) return;
    }
    const float T = FMath::Clamp(FlightElapsed/TravelDuration,0.f,1.f);
    const float PreviousT = FMath::Clamp((FlightElapsed-DeltaSeconds)/TravelDuration,0.f,1.f);
    const int32 Steps = FMath::Clamp(FMath::CeilToInt((T-PreviousT)*TravelDuration*60.f),1,128);
    const FCollisionQueryParams Query = MissileObstacleQuery(GetWorld(),this);
    // Sweep each short arc segment, so thin walls and low frame rates do not
    // allow the missile to pass through an obstacle between ticks.
    for (int32 I=1; I<=Steps; ++I)
    {
        const float U = FMath::Lerp(PreviousT,T,float(I)/Steps);
        const FVector Position = FMath::Lerp(LaunchLocation,TargetLocation,U)
            + FVector::UpVector*(4.f*FMath::Max(0.f,FlightArcHeight)*U*(1.f-U));
        const FVector Tangent = TargetLocation-LaunchLocation
            + FVector::UpVector*(4.f*FMath::Max(0.f,FlightArcHeight)*(1.f-2.f*U));
        FHitResult Hit;
        if (GetWorld()->SweepSingleByChannel(Hit,GetActorLocation(),Position,FQuat::Identity,
            ECC_Visibility,FCollisionShape::MakeSphere(CollisionRadius),Query))
        {
            ImpactObstacle = Hit.GetActor();
            TargetLocation = Hit.bStartPenetrating ? GetActorLocation() : Hit.ImpactPoint;
            SurfaceNormal = Hit.ImpactNormal.GetSafeNormal(UE_SMALL_NUMBER,(-Tangent).GetSafeNormal());
            SetActorLocation(Hit.Location);
            Explode();
            return;
        }
        SetActorLocationAndRotation(Position,Tangent.IsNearlyZero() ? GetActorRotation() : Tangent.Rotation());
    }
    if (T >= 1.f) Explode();
}

void AEnemyMissile::Explode()
{
    if (bExploded) return;
    bExploded = true;
    WarningCircle->SetVisibility(false);
    MissileMesh->SetVisibility(false,true);
    TrailVFX->DeactivateImmediate();
    if (ExplosionVFX)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,ExplosionVFX,TargetLocation,
            FRotator::ZeroRotator,FVector(FMath::Max(0.01f,ExplosionVFXScale)));
    // The circle is the horizontal blast radius; only players on the same floor
    // can be hit. One missile applies damage once, never to drones or move points.
    for (TActorIterator<APlayerCharacter> It(GetWorld()); It; ++It)
    {
        APlayerCharacter* Player = *It;
        if (!IsValid(Player) || !Player->IsAlive() || Player->IsActorBeingDestroyed()) continue;
        FVector Feet = Player->GetActorLocation();
        Feet.Z -= Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        if (FVector::DistSquared2D(Feet,TargetLocation) > FMath::Square(ExplosionRadius)
            || FMath::Abs(Feet.Z-TargetLocation.Z) > FMath::Max(0.f,ExplosionHeightTolerance)) continue;
        // Start outside the impacted surface, on the missile's side of a wall.
        // Never ignore the impact obstacle: it must shield a player behind it.
        const FVector BlastOrigin = TargetLocation+SurfaceNormal*(CollisionRadius+2.f);
        FHitResult Blocker;
        const FCollisionQueryParams DamageQuery = MissileObstacleQuery(GetWorld(),this);
        if (!GetWorld()->LineTraceSingleByChannel(Blocker,BlastOrigin,Player->GetActorLocation(),ECC_Visibility,DamageQuery))
            UGameplayStatics::ApplyDamage(Player,FMath::Max(0.f,Damage),GetInstigatorController(),this,nullptr);
    }
    // Evaluate player shielding before damaging the impact obstacle. A cover
    // destroyed by this hit still absorbs this missile, but not the next one.
    if (AActor* Obstacle = ImpactObstacle.Get(); IsValid(Obstacle) && !Obstacle->IsActorBeingDestroyed())
        UGameplayStatics::ApplyDamage(Obstacle,FMath::Max(0.f,Damage),GetInstigatorController(),this,nullptr);
    OnExploded(TargetLocation);
    Destroy();
}

void AEnemyMissile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    WarningCircle->SetVisibility(false);
    TrailVFX->DeactivateImmediate();
    Super::EndPlay(EndPlayReason);
}
