#pragma once
#include "CoreMinimal.h"
#include "Cover/CACoverActor.h"
#include "CAMainMapCoverActor.generated.h"

// Original BP_Cover geometry preset; gameplay remains in ACACoverActor.
UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAMainMapCoverActor : public ACACoverActor
{
    GENERATED_BODY()
public:
    ACAMainMapCoverActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Cover") TObjectPtr<UStaticMeshComponent> BaseMesh;
};
