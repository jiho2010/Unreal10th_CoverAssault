#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Curves/CurveFloat.h"
#include "DroneFlightComponent.generated.h"

class ACharacter;
DECLARE_MULTICAST_DELEGATE_OneParam(FDroneFlightCompleted, bool);

/** Horizontal navigation with a distance-driven Z curve and swept flying movement. */
UCLASS(ClassGroup=(Drone), meta=(BlueprintSpawnableComponent))
class UNREAL10TH_COVERASSAULT_API UDroneFlightComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UDroneFlightComponent();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="100")) float FlightHeight = 240.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1")) float MaxSpeed = 600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1")) float MaxVerticalSpeed = 120.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1")) float MaxDescentSpeed = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1")) float Acceleration = 600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1")) float Deceleration = 450.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0")) float HoverAmplitude = 6.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0.1")) float HoverPeriod = 2.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1")) float TurnSpeed = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Obstacles", meta=(ClampMin="0.1")) float ObstacleLookAheadTime = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Obstacles", meta=(ClampMin="0")) float ObstacleClearance = 20.f;
    // X: horizontal route progress 0..1. Y: height blend, 0=start and 1=goal.
    // Negative values add a capped launch rise on descending trips.
    UPROPERTY(EditAnywhere, Category="Flight|Height Curve") FRuntimeFloatCurve HeightCurve;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Height Curve", meta=(ClampMin="0")) float InitialRiseHeight = 80.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Height Curve", meta=(ClampMin="10")) float HeightLookAheadDistance = 120.f;
    UFUNCTION(BlueprintPure) bool IsAltitudeBlocked() const { return bAltitudeBlocked; }
    UFUNCTION(BlueprintPure) bool IsFlyingToTarget() const { return bMoving; }
    UFUNCTION(BlueprintPure) FVector GetFlightDestination() const { return Destination; }
    bool FlyTo(const FVector& GroundTarget, float AcceptanceRadius);
    void CancelFlight();
    FDroneFlightCompleted OnFlightCompleted;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
private:
    TWeakObjectPtr<ACharacter> Character;
    TArray<FVector> NavigationRoute;
    TArray<float> NavigationDistances;
    float TotalHorizontalDistance = 0.f, HorizontalProgress = 0.f;
    float HeightStartProgress = 0.f, HeightStartZ = 0.f;
    bool bAllowInitialRise = false;
    FVector NavigationStart = FVector::ZeroVector;
    int32 NavigationIndex = 0;
    FVector Destination = FVector::ZeroVector, MeshOrigin = FVector::ZeroVector;
    float Radius = 5.f, HoverTime = 0.f, StuckTime = 0.f;
    FVector LastProgress = FVector::ZeroVector;
    bool bMoving = false, bAltitudeBlocked = false;
    void ResetHeightProfile(const FVector& Start, float Progress, bool bAllowRise);
    float GetHeightAtProgress(float Progress) const;
    void Complete(bool bSuccess);
};
