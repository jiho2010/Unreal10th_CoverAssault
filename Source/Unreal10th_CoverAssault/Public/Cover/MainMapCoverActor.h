#pragma once
#include "CoreMinimal.h"
#include "Cover/CoverActor.h"
#include "MainMapCoverActor.generated.h"

// Original BP_Cover geometry preset; gameplay remains in ACoverActor.
UCLASS()
class UNREAL10TH_COVERASSAULT_API AMainMapCoverActor : public ACoverActor
{
    GENERATED_BODY()
public:
    AMainMapCoverActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Cover") TObjectPtr<UStaticMeshComponent> BaseMesh;
};
