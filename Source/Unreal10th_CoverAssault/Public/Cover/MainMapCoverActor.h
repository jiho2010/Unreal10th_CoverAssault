#pragma once
#include "CoreMinimal.h"
#include "Cover/CoverActor.h"
#include "MainMapCoverActor.generated.h"

class UMaterialInterface;

// Original BP_Cover geometry preset; gameplay remains in ACoverActor.
// Component layout is structural (C++); the surface material is level/Blueprint data.
UCLASS()
class UNREAL10TH_COVERASSAULT_API AMainMapCoverActor : public ACoverActor
{
    GENERATED_BODY()
public:
    AMainMapCoverActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Cover") TObjectPtr<UStaticMeshComponent> BaseMesh;
    // Applied to both CoverMesh and BaseMesh. Set per placed actor or in a Blueprint child.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover|Appearance") TObjectPtr<UMaterialInterface> CoverMaterial;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
private:
    void ApplyCoverMaterial();
};
