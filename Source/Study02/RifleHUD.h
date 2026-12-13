// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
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
    UFUNCTION(BlueprintPure) bool IsScoreboardVisible() const;
    UFUNCTION(BlueprintPure) TArray<class APlayerState*> GetScoreboardPlayers() const;
private:
    void DrawCombatHUD();
    void DrawScoreboard();
    TWeakObjectPtr<class ATriggerCombatArea> MapArea;
    UPROPERTY() TObjectPtr<class UTexture2D> ArenaMap;
    UPROPERTY() TObjectPtr<class UTexture2D> RadioIcon;
    UPROPERTY() TObjectPtr<class UTexture2D> DroneIcon;
    UPROPERTY() TObjectPtr<class UTexture2D> DroneBezel;
    UPROPERTY() TObjectPtr<class UTexture2D> DroneMark;
    UPROPERTY() TObjectPtr<class UTexture2D> RadioKey;
    UPROPERTY() TObjectPtr<class UTexture2D> DroneKey;
    UPROPERTY() TObjectPtr<class UTexture2D> PlayerArrow;
    UPROPERTY() TObjectPtr<class UTexture2D> HealthTicks;
    UPROPERTY() TObjectPtr<class UTexture2D> DialMarks;
    UPROPERTY() TObjectPtr<class UTexture2D> Reticle;
    UPROPERTY() TObjectPtr<class UTexture2D> TextShade;

    UPROPERTY()
    TObjectPtr<class UMaterialInterface> RifleIcon;
};
// [AI] 끝
