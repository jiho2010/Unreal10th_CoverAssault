#include "Enemy/DroneFlightComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Curves/RichCurve.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"

UDroneFlightComponent::UDroneFlightComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
    FRichCurve* Curve = HeightCurve.GetRichCurve();
    const FVector2D Defaults[] = { {0.f,0.f},{0.08f,-0.04f},{0.25f,0.4f},{0.65f,0.9f},{1.f,1.f} };
    TArray<FKeyHandle> Keys;
    for (const FVector2D& Point : Defaults)
    {
        const FKeyHandle Key = Curve->AddKey(Point.X,Point.Y);
        Curve->SetKeyInterpMode(Key,RCIM_Cubic);
        Curve->SetKeyTangentMode(Key,RCTM_Auto);
        Keys.Add(Key);
    }
    Curve->AutoSetTangents();
    for (const FKeyHandle Key : { Keys[0],Keys.Last() })
    {
        Curve->SetKeyTangentMode(Key,RCTM_User,false);
        Curve->GetKey(Key).ArriveTangent = 0.f;
        Curve->GetKey(Key).LeaveTangent = 0.f;
    }
}

void UDroneFlightComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = Cast<ACharacter>(GetOwner());
    if (ACharacter* C = Character.Get())
    {
        MeshOrigin = C->GetMesh()->GetRelativeLocation();
        HoverTime = FMath::FRandRange(0.f, HoverPeriod);
        auto* Movement = C->GetCharacterMovement();
        Movement->SetPlaneConstraintNormal(FVector::UpVector);
        Movement->SetPlaneConstraintOrigin(C->GetActorLocation());
        Movement->SetPlaneConstraintEnabled(true);
        Movement->SetMovementMode(MOVE_Flying);
        Movement->GravityScale = 0.f;
        Movement->bRequestedMoveUseAcceleration = false; // Acceleration/braking are limited below.
        Movement->AddTickPrerequisiteComponent(this);
    }
}

bool UDroneFlightComponent::FlyTo(const FVector& GroundTarget, float AcceptanceRadius)
{
    CancelFlight();
    ACharacter* C = Character.Get();
    if (!C || GroundTarget.ContainsNaN()) return false;
    Destination = GroundTarget + FVector(0, 0, FlightHeight);
    Radius = FMath::Max(1.f, AcceptanceRadius);
    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    FNavLocation Start, Goal;
    if (!Nav) return false;
    const FVector GroundStart(C->GetActorLocation().X, C->GetActorLocation().Y, GroundTarget.Z);
    const bool bStartProjected = Nav->ProjectPointToNavigation(GroundStart, Start, FVector(3000,3000,20000));
    const bool bGoalProjected = Nav->ProjectPointToNavigation(GroundTarget, Goal, FVector(200,200,600));
    if (!bStartProjected || !bGoalProjected)
    {
        UE_LOG(LogTemp, Warning, TEXT("Drone flight projection failed: start=%d goal=%d location=%s"), bStartProjected, bGoalProjected, *GroundStart.ToString());
        return false;
    }
    // A purely vertical request needs no ground route; a zero-length NavMesh
    // path may be reported invalid even though the air column is clear.
    if (FVector::Dist2D(C->GetActorLocation(),Destination) > Radius)
    {
        // Search from the destination's connected nav region. A partial reverse path
        // supplies its reachable entry edge when the aerial spawn is outside that region.
        UNavigationPath* Path = Nav->FindPathToLocationSynchronously(GetWorld(), Goal.Location, Start.Location);
        if (!Path || !Path->IsValid() || Path->PathPoints.IsEmpty())
        {
            UE_LOG(LogTemp, Warning, TEXT("Drone flight has no reachable entry route: %s"), *GroundStart.ToString());
            return false;
        }
        if (FVector::Dist2D(C->GetActorLocation(), Path->PathPoints.Last()) > 3500.f) return false;
        for (int32 I=Path->PathPoints.Num()-1; I>=0; --I)
        {
            const FVector& Point = Path->PathPoints[I];
            NavigationRoute.Add(FVector(Point.X, Point.Y, Destination.Z));
        }
    }
    NavigationRoute.Add(Destination);
    NavigationStart = C->GetActorLocation();
    NavigationIndex = 0;
    NavigationDistances.Reset();
    TotalHorizontalDistance = 0.f;
    FVector Previous = NavigationStart;
    for (const FVector& Point : NavigationRoute)
    {
        TotalHorizontalDistance += FVector::Dist2D(Previous,Point);
        NavigationDistances.Add(TotalHorizontalDistance);
        Previous = Point;
    }
    HorizontalProgress = 0.f;
    ResetHeightProfile(NavigationStart,0.f,true);
    C->GetCharacterMovement()->SetPlaneConstraintEnabled(false);
    LastProgress = C->GetActorLocation();
    StuckTime = 0.f;
    bMoving = true;
    return true;
}

void UDroneFlightComponent::ResetHeightProfile(const FVector& Start, float Progress, bool bAllowRise)
{
    HeightStartZ = Start.Z;
    HeightStartProgress = FMath::Clamp(Progress,0.f,1.f);
    bAllowInitialRise = bAllowRise;
}

float UDroneFlightComponent::GetHeightAtProgress(float Progress) const
{
    if (Progress >= 1.f-KINDA_SMALL_NUMBER) return Destination.Z;
    const float U = FMath::Clamp((Progress-HeightStartProgress)/FMath::Max(0.001f,1.f-HeightStartProgress),0.f,1.f);
    const FRichCurve* Curve = HeightCurve.GetRichCurveConst();
    float Blend = U*U*(3.f-2.f*U);
    if (Curve && Curve->GetNumKeys() >= 2)
    {
        const float First = Curve->Eval(0.f), Span = Curve->Eval(1.f)-First;
        if (FMath::Abs(Span) > KINDA_SMALL_NUMBER) Blend = (Curve->Eval(U)-First)/Span;
    }
    const float HeightChange = Destination.Z-HeightStartZ;
    if (Blend < 0.f)
    {
        if (!bAllowInitialRise || HeightChange >= 0.f) return HeightStartZ;
        return HeightStartZ+FMath::Min(FMath::Max(0.f,InitialRiseHeight),-Blend*FMath::Abs(HeightChange));
    }
    return FMath::Lerp(HeightStartZ,float(Destination.Z),FMath::Min(1.f,Blend));
}

void UDroneFlightComponent::CancelFlight()
{
    bMoving = false;
    bAltitudeBlocked = false;
    NavigationRoute.Reset();
    NavigationDistances.Reset();
    TotalHorizontalDistance = 0.f;
    HorizontalProgress = 0.f;
    bAllowInitialRise = false;
    NavigationIndex = 0;
    if (ACharacter* C = Character.Get())
    {
        auto* Movement = C->GetCharacterMovement();
        Movement->StopMovementImmediately();
        Movement->SetPlaneConstraintNormal(FVector::UpVector);
        Movement->SetPlaneConstraintOrigin(C->GetActorLocation());
        Movement->SetPlaneConstraintEnabled(true);
    }
}

void UDroneFlightComponent::Complete(bool bSuccess)
{
    CancelFlight();
    OnFlightCompleted.Broadcast(bSuccess);
}

void UDroneFlightComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Function)
{
    Super::TickComponent(Dt, Type, Function);
    ACharacter* C = Character.Get();
    if (!C || Dt <= 0.f) return;
    HoverTime += Dt;
    C->GetMesh()->SetRelativeLocation(MeshOrigin + FVector(0,0,HoverAmplitude * FMath::Sin(2.f*PI*HoverTime/FMath::Max(.1f,HoverPeriod))));
    if (!bMoving) return;
    const FVector Location = C->GetActorLocation();
    const float Distance = FVector::Dist(Location, Destination);
    auto* Movement = C->GetCharacterMovement();
    if (Distance <= Radius && Movement->Velocity.Size() < 20.f) { Complete(true); return; }
    while (NavigationIndex < NavigationRoute.Num()-1)
    {
        FVector Segment = NavigationRoute[NavigationIndex]-(NavigationIndex ? NavigationRoute[NavigationIndex-1] : NavigationStart);
        FVector Beyond = Location-NavigationRoute[NavigationIndex];
        Segment.Z = 0.f; Beyond.Z = 0.f;
        if (Beyond.Size() < 65.f || (Segment.SizeSquared()>1.f && FVector::DotProduct(Beyond,Segment)>0.f)) ++NavigationIndex;
        else break;
    }
    FVector Direction = NavigationRoute[NavigationIndex]-Location;
    Direction.Z = 0.f; Direction.Normalize();
    float Remaining = FVector::Dist2D(Location,NavigationRoute[NavigationIndex]);
    for (int32 I=NavigationIndex; I<NavigationRoute.Num()-1; ++I)
        Remaining += FVector::Dist2D(NavigationRoute[I],NavigationRoute[I+1]);

    // Use projection on the actual horizontal route, not elapsed time or falling distance.
    const FVector SegmentStart = NavigationIndex ? NavigationRoute[NavigationIndex-1] : NavigationStart;
    FVector Segment = NavigationRoute[NavigationIndex]-SegmentStart; Segment.Z = 0.f;
    FVector Along = Location-SegmentStart; Along.Z = 0.f;
    const float Length = Segment.Size();
    const float Before = NavigationIndex ? NavigationDistances[NavigationIndex-1] : 0.f;
    const float OnSegment = Length > 1.f ? FMath::Clamp(float(FVector::DotProduct(Along,Segment)/Length),0.f,Length) : 0.f;
    const float Progress = TotalHorizontalDistance > 1.f ? FMath::Clamp((Before+OnSegment)/TotalHorizontalDistance,0.f,1.f) : 1.f;
    HorizontalProgress = FMath::Max(HorizontalProgress,Progress);
    const float HeightLookAhead = FMath::Min(Remaining,FMath::Max(10.f,HeightLookAheadDistance));
    const float HeightProgress = TotalHorizontalDistance > 1.f ? FMath::Min(1.f,HorizontalProgress+HeightLookAhead/TotalHorizontalDistance) : 1.f;
    const float HeightError = GetHeightAtProgress(HeightProgress)-Location.Z;
    const float SteeringDistance = FMath::Sqrt(FMath::Square(HeightLookAhead)+FMath::Square(HeightError));
    const float Remaining3D = FMath::Sqrt(FMath::Square(Remaining)+FMath::Square(float(Destination.Z-Location.Z)));
    const float SpeedBudget = FMath::Min(FMath::Max(1.f,MaxSpeed),FMath::Sqrt(2.f*FMath::Max(1.f,Deceleration)*FMath::Max(0.f,Remaining3D-Radius*.5f)));
    float Speed = SpeedBudget*HeightLookAhead/FMath::Max(1.f,SteeringDistance);
    float VerticalSpeed = SpeedBudget*HeightError/FMath::Max(1.f,SteeringDistance);
    const float VerticalLimit = VerticalSpeed < 0.f ? MaxDescentSpeed : MaxVerticalSpeed;
    const float VerticalScale = FMath::Min(1.f,FMath::Max(1.f,VerticalLimit)/FMath::Max(1.f,FMath::Abs(VerticalSpeed)));
    Speed *= VerticalScale;
    VerticalSpeed *= VerticalScale;
    const bool bWasAltitudeBlocked = bAltitudeBlocked;
    TArray<FOverlapResult> Nearby;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DroneSeparation), false, C);
    GetWorld()->OverlapMultiByObjectType(Nearby, Location, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(FMath::Max(600.f,MaxSpeed*ObstacleLookAheadTime+200.f)), Query);
    for (const FOverlapResult& Hit : Nearby)
    {
        AActor* Other = Hit.GetActor();
        if (Other) Query.AddIgnoredActor(Other); // Drone movement ignores and geometry probes both exclude peers.

    }
    bAltitudeBlocked = false;
    if (FMath::Abs(VerticalSpeed) > 0.1f)
    {
        const UCapsuleComponent* Capsule = C->GetCapsuleComponent();
        const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
        const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
        const float LookAhead = FMath::Max(0.1f,ObstacleLookAheadTime);
        const float StoppingDistance = FMath::Square(Movement->Velocity.Z)/(2.f*FMath::Max(1.f,Deceleration));
        const FVector HorizontalProbe = Direction*FMath::Min(Remaining,Speed*LookAhead);
        const float VerticalProbe = VerticalSpeed*LookAhead+FMath::Sign(VerticalSpeed)*(StoppingDistance+FMath::Max(0.f,ObstacleClearance));
        auto IsBlocked = [&](const FVector& Offset)
        {
            FHitResult Hit;
            return GetWorld()->SweepSingleByChannel(Hit,Location,Location+Offset,C->GetActorQuat(),ECC_Pawn,Shape,Query,Responses);
        };
        if (IsBlocked(HorizontalProbe+FVector(0,0,VerticalProbe)))
        {
            bAltitudeBlocked = true;
            if (!IsBlocked(HorizontalProbe))
            {
                // There is room to move across the ledge/under the ceiling, but
                // not to change height yet. Resume coordinated flight once clear.
                VerticalSpeed = 0.f;
                Speed = FMath::Min(FMath::Max(1.f,MaxSpeed),FMath::Sqrt(2.f*FMath::Max(1.f,Deceleration)*FMath::Max(0.f,Remaining-Radius*.5f)));
            }
            else if (!IsBlocked(FVector(0,0,FMath::Max(1.f,MaxVerticalSpeed)*LookAhead+ObstacleClearance)))
            {
                // A frontal obstacle needs clearance before forward travel resumes.
                Speed = 0.f;
                VerticalSpeed = FMath::Max(1.f,MaxVerticalSpeed);
            }
            else { Speed = 0.f; VerticalSpeed = 0.f; }
        }
    }
    // Resume the remaining Z profile from this height, without repeating launch rise.
    if (bWasAltitudeBlocked && !bAltitudeBlocked) ResetHeightProfile(Location,HorizontalProgress,false);
    const FVector Desired = (Direction * Speed + FVector(0,0,VerticalSpeed)).GetClampedToMaxSize(FMath::Max(1.f,MaxSpeed));
    const float Rate = Desired.SizeSquared() < Movement->Velocity.SizeSquared() ? Deceleration : Acceleration;
    const FVector Velocity = FMath::VInterpConstantTo(Movement->Velocity, Desired, Dt, FMath::Max(1.f,Rate));
    Movement->MaxFlySpeed = FMath::Max(1.f,MaxSpeed);
    Movement->RequestDirectMove(Velocity, false);
    FRotator Facing = C->GetActorRotation();
    Facing.Pitch = 0.f; Facing.Roll = 0.f;
    // A vertical vector has no heading. Keep yaw instead of rotating to yaw zero.
    if (Velocity.SizeSquared2D() > FMath::Square(5.f)) Facing.Yaw = Velocity.Rotation().Yaw;
    C->SetActorRotation(FMath::RInterpTo(C->GetActorRotation(), Facing, Dt, TurnSpeed));
    if (FVector::DistSquared(Location, LastProgress) > FMath::Square(15.f)) { LastProgress=Location; StuckTime=0.f; }
    else if ((StuckTime += Dt) > 8.f) Complete(false); // Never teleport through a blocked flight path.
}

void UDroneFlightComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    CancelFlight();
    OnFlightCompleted.Clear();
    if (ACharacter* C = Character.Get()) C->GetMesh()->SetRelativeLocation(MeshOrigin);
    Super::EndPlay(Reason);
}
