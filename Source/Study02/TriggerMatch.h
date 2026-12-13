// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TriggerMatch.generated.h"

UENUM(BlueprintType)
enum class ETriggerMatchPhase : uint8 { Countdown, Playing, Results, WaitingForPlayers };

USTRUCT(BlueprintType)
struct FTriggerResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString Name;
    UPROPERTY(BlueprintReadOnly) int32 PlayerId = -1;
    UPROPERTY(BlueprintReadOnly) int32 Kills = 0;
    UPROPERTY(BlueprintReadOnly) int32 Deaths = 0;
};

UCLASS()
class STUDY02_API ATriggerMatchState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Match") FText ModeDisplayName = NSLOCTEXT("TriggerMatch", "FreeForAll", "개인전");
    UPROPERTY(Replicated, BlueprintReadOnly) ETriggerMatchPhase Phase = ETriggerMatchPhase::WaitingForPlayers;
    UPROPERTY(Replicated) FIntPoint LoadingPlayers = FIntPoint::ZeroValue;
    UPROPERTY(Replicated, BlueprintReadOnly) double PhaseEndsAt = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 KillLimit = 30;
    UPROPERTY(Replicated, BlueprintReadOnly) TArray<FTriggerResult> Results;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    int32 SecondsLeft() const;
    static bool AllowsCombat(const UWorld* World);
    static bool ShouldFinish(int32 TopKills, int32 Limit, double Remaining);
};
// [AI] 끝
