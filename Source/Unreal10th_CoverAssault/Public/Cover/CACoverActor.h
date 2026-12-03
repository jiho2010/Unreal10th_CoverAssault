#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CACoverActor.generated.h"
class UStaticMeshComponent;
class UBoxComponent;
class USceneComponent;
class UCAHealthComponent;
class UCACoverComponent;
class UWidgetComponent;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACACoverActor : public AActor
{
    GENERATED_BODY()
public:
    ACACoverActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> CoverMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UBoxComponent> InteractionArea;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> CoverAnchor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCAHealthComponent> HealthComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UWidgetComponent> HealthBarWidget;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cover", meta=(ClampMin="0.01", Units="s"))
    float RespawnDelay = 5.0f;
    UFUNCTION(BlueprintPure) bool IsAvailable() const;
    FTransform GetCoverTransform() const;
    bool TryOccupy(UCACoverComponent* CoverUser);
    void Release(UCACoverComponent* CoverUser);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient) TWeakObjectPtr<UCACoverComponent> Occupant;
    FTimerHandle RespawnTimer;
    UFUNCTION() void UpdateHealthBar(float Current, float Maximum);
    UFUNCTION() void BreakCover();
    void RestoreCover();
    UFUNCTION() void HandleBeginOverlap(UPrimitiveComponent* Overlapped, AActor* Other,
        UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);
    UFUNCTION() void HandleEndOverlap(UPrimitiveComponent* Overlapped, AActor* Other,
        UPrimitiveComponent* OtherComponent, int32 BodyIndex);
};
