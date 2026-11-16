#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RifleHUD.generated.h"

UCLASS()
class STUDY02_API ARifleHUD : public AHUD
{
    GENERATED_BODY()
public:
    ARifleHUD();
    virtual void DrawHUD() override;
private:
    UPROPERTY()
    TObjectPtr<class UMaterialInterface> RifleIcon;
};
