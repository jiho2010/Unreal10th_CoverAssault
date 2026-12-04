#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CoverActor.generated.h"
class UStaticMeshComponent;
class UBoxComponent;
class USceneComponent;
class UHealthComponent;
class UCoverComponent;
class UWidgetComponent;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACoverActor : public AActor
{
    GENERATED_BODY()
public:
    ACoverActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> CoverMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UBoxComponent> InteractionArea;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> CoverAnchor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UHealthComponent> HealthComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UWidgetComponent> HealthBarWidget;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cover", meta=(ClampMin="0.01", Units="s"))
    float RespawnDelay = 5.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cover|Appearance") FLinearColor HealthBarColor = FLinearColor(0.704348f,0.451776f,0.f,1.f);
    UFUNCTION(BlueprintPure) bool IsAvailable() const;
    // Presentation hooks for Blueprint children (hit sparks, debris, break/respawn sounds).
    UFUNCTION(BlueprintImplementableEvent, Category="Cover|Presentation") void OnCoverHealthChanged(float CurrentHealth, float MaximumHealth);
    UFUNCTION(BlueprintImplementableEvent, Category="Cover|Presentation") void OnCoverBroken();
    UFUNCTION(BlueprintImplementableEvent, Category="Cover|Presentation") void OnCoverRestored();
    FTransform GetCoverTransform() const;
    bool TryOccupy(UCoverComponent* CoverUser);
    void Release(UCoverComponent* CoverUser);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient) TWeakObjectPtr<UCoverComponent> Occupant;
    FTimerHandle RespawnTimer;
    UFUNCTION() void UpdateHealthBar(float Current, float Maximum);
    UFUNCTION() void BreakCover();
    void RestoreCover();
    UFUNCTION() void HandleBeginOverlap(UPrimitiveComponent* Overlapped, AActor* Other,
        UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);
    UFUNCTION() void HandleEndOverlap(UPrimitiveComponent* Overlapped, AActor* Other,
        UPrimitiveComponent* OtherComponent, int32 BodyIndex);
};
