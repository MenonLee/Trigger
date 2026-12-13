// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "TriggerMatch.h"
#include "Net/UnrealNetwork.h"

void ATriggerMatchState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATriggerMatchState, Phase);
    DOREPLIFETIME(ATriggerMatchState, LoadingPlayers);
    DOREPLIFETIME(ATriggerMatchState, PhaseEndsAt);
    DOREPLIFETIME(ATriggerMatchState, KillLimit);
    DOREPLIFETIME(ATriggerMatchState, Results);
}
int32 ATriggerMatchState::SecondsLeft() const
{
    return FMath::Max(0, FMath::CeilToInt(PhaseEndsAt - GetServerWorldTimeSeconds()));
}
bool ATriggerMatchState::AllowsCombat(const UWorld* World)
{
    const auto* State = World ? World->GetGameState<ATriggerMatchState>() : nullptr;
    return !State || State->Phase == ETriggerMatchPhase::Playing;
}
bool ATriggerMatchState::ShouldFinish(int32 TopKills, int32 Limit, double Remaining)
{
    return TopKills >= Limit || Remaining <= 0;
}
// [AI] 끝
