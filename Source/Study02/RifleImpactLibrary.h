#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RifleImpactLibrary.generated.h"

class APawn;
class UDecalComponent;
class UMaterialInterface;

UCLASS()
class STUDY02_API URifleImpactLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    // Call once per accepted shot, before recoil changes the aim.
    UFUNCTION(BlueprintCallable, Category="Rifle|Impact")
    static UDecalComponent* SpawnRifleImpact(APawn* Shooter, UMaterialInterface* MetalDecal, UMaterialInterface* WoodDecal);
};
