#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RifleHUD.generated.h"

UCLASS()
class STUDY02_API ARifleHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
