#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TriggerCombatArea.generated.h"

UCLASS()
class STUDY02_API ATriggerCombatArea : public AActor
{
    GENERATED_BODY()
public:
    ATriggerCombatArea();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class USplineComponent> Boundary;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinimumZ = -1200;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaximumZ = 6000;
    UFUNCTION(BlueprintPure) bool ContainsLocation(FVector Location) const;
    static bool ContainsPolygon(const TArray<FVector2D>& Polygon, FVector2D Point);
    static ATriggerCombatArea* Find(UWorld* World);
};
