#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Wall.generated.h"
class UBoxComponent;

UCLASS()
class UNREAL10TH_COVERASSAULT_API AWall : public AActor
{
    GENERATED_BODY()
public:
    AWall();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wall") TObjectPtr<UBoxComponent> Box;
};
