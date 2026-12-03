#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CAWall.generated.h"
class UBoxComponent;

UCLASS()
class UNREAL10TH_COVERASSAULT_API ACAWall : public AActor
{
    GENERATED_BODY()
public:
    ACAWall();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wall") TObjectPtr<UBoxComponent> Box;
};
