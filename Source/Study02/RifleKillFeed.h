// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "RifleKillFeed.generated.h"

USTRUCT(BlueprintType)
struct FRifleKillEntry
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString KillerName;
    UPROPERTY(BlueprintReadOnly) FString VictimName;
    UPROPERTY(BlueprintReadOnly) int32 KillerId = -1;
    UPROPERTY(BlueprintReadOnly) float ServerTime = 0;
    UPROPERTY(BlueprintReadOnly) bool bDroneKill = false;
};

// One replicated feed per world, independent of pawn destruction and respawning.
UCLASS()
class STUDY02_API ARifleKillFeed : public AInfo
{
    GENERATED_BODY()
public:
    ARifleKillFeed();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    static ARifleKillFeed* Find(UWorld* World);
    static void RecordKill(UWorld* World, class APlayerState* Killer, class APlayerState* Victim, bool bDroneKill);
    UPROPERTY(Replicated, BlueprintReadOnly) TArray<FRifleKillEntry> Entries;
    static constexpr float DisplaySeconds = 8.f;
};
// [AI] 끝
