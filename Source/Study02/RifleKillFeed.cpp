// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "RifleKillFeed.h"
#include "RifleViewCharacter.h"
#include "TriggerMenu.h"
#include "TriggerMatch.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

ARifleKillFeed::ARifleKillFeed()
{
    bReplicates = true;
    bAlwaysRelevant = true;
}

void ARifleKillFeed::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARifleKillFeed, Entries);
}

ARifleKillFeed* ARifleKillFeed::Find(UWorld* World)
{
    for (TActorIterator<ARifleKillFeed> It(World); It; ++It) return *It;
    return nullptr;
}

void ARifleKillFeed::RecordKill(UWorld* World, APlayerState* Killer, APlayerState* Victim, bool bDroneKill)
{
    if (!ATriggerMatchState::AllowsCombat(World) || !World || World->GetNetMode() == NM_Client || !IsValid(Killer) || !IsValid(Victim) || Killer == Victim) return;
    // Score is the kill count in this free-for-all mode; PlayerState survives respawning.
    Killer->SetScore(Killer->GetScore() + 1.f);
    if (auto* Shooter = Cast<ARifleViewCharacter>(Killer->GetPawn())) Shooter->CreditRadioKill();
    Killer->ForceNetUpdate();
    if (auto* Mode = World->GetAuthGameMode<ATriggerCombatMode>()) Mode->CheckMatchEnd();
    ARifleKillFeed* Feed = Find(World);
    if (!Feed) Feed = World->SpawnActor<ARifleKillFeed>();
    if (!Feed) return;
    FRifleKillEntry Entry;
    Entry.KillerName = Killer->GetPlayerName();
    Entry.VictimName = Victim->GetPlayerName();
    Entry.bDroneKill = bDroneKill;
    Entry.KillerId = Killer->GetPlayerId();
    const AGameStateBase* State = World->GetGameState();
    Entry.ServerTime = State ? State->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
    Feed->Entries.Insert(Entry, 0);
    if (Feed->Entries.Num() > 5) Feed->Entries.SetNum(5);
    Feed->ForceNetUpdate();
}
// [AI] 끝
