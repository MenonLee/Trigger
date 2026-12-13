// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "AIController.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "TriggerMenu.generated.h"

class FOnlineSessionSearch;
class STriggerMenu;

UCLASS()
class STUDY02_API UTriggerSessions : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    void ShowCombatLoading(FIntPoint Players, int32 MapIndex);
    void HideCombatLoading();
    void SetMenuMusic(bool Enabled);
    void PlayMenuTone(float Pitch = 1.f);
    bool UsesEOS() const;
    static int32 RoomBotCount(const class FOnlineSessionSettings& Settings);
    static int32 RoomCapacity(const FOnlineSessionSettings& Settings);
    void Search();
    void Host(const FString& Name);
    void Join(int32 Index);
    void Direct(const FString& Address);
    void Leave();
    void Advertise(int32 Bots, bool Playing);
    IOnlineSessionPtr Sessions() const;
    TSharedPtr<FOnlineSessionSearch> Results;
    FString Nickname = TEXT("PLAYER_01"), RoomName = TEXT("트리거 연습방"), Status;
    static constexpr float MinMouseSensitivity = .01f;
    static constexpr float MaxMouseSensitivity = 3.f;
    float MouseSensitivity = 1.f;
    void SetMouseSensitivity(float Value);
    bool Busy = false, ReturnToBrowser = false;
    static bool ValidAddress(const FString& Address);
    static FString CleanName(const FString& Value, const FString& Fallback);
private:
    UPROPERTY() TSoftObjectPtr<class USoundWave> MenuTheme{FSoftObjectPath(TEXT("/Game/Game/Audio/SignalToNoiseNoPiano.SignalToNoiseNoPiano"))};
    UPROPERTY() TSoftObjectPtr<class USoundWave> MenuTone{FSoftObjectPath(TEXT("/Game/Game/Audio/Confirm.Confirm"))};
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Music;
    bool EnsureLogin(TFunction<void()> Resume);
    TSharedPtr<SWidget> CombatLoading;
    FIntPoint LoadingPlayers = FIntPoint::ZeroValue;
    IOnlineIdentityPtr LoginIdentity;
    FDelegateHandle LoginHandle;
    void BindSessions();
    IOnlineSessionPtr BoundSessions;
    FDelegateHandle Created, Found, Joined, NetworkFailed, TravelFailed;
};

UCLASS()
class STUDY02_API ATriggerPlayerState : public APlayerState
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) bool Ready = false;
    UPROPERTY(Replicated) bool Host = false;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 Deaths = 0;
    void AssignRoomNickname(const FString& Requested);
    virtual void SetPlayerName(const FString& Name) override;
    virtual void CopyProperties(APlayerState* NewState) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
    bool bHasRoomNickname = false;
};

USTRUCT()
struct FTriggerArena
{
    GENERATED_BODY()
    UPROPERTY() FString Name = TEXT("황무지");
    UPROPERTY() FString Level = TEXT("/Game/Game/Maps/PostApo_Rifle_Test");
    UPROPERTY() FString Preview = TEXT("BG_Wasteland");
};

UCLASS(Config=Game)
class STUDY02_API ATriggerLobbyState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(Config) TArray<FTriggerArena> Arenas;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Room") int32 Capacity = 6;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Room") int32 ArenaIndex = 0;
    static const FTriggerArena& ArenaAt(int32 Index);
    UPROPERTY(Replicated) FString RoomName;
    UPROPERTY(Replicated) int32 Bots = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Room") int32 MatchMinutes = 10;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Room") int32 KillLimit = 30;
    UPROPERTY(Replicated) bool Starting = false;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool CanStart() const;
};

UCLASS()
class STUDY02_API ATriggerMenuController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Dt) override;
    virtual void PreClientTravel(const FString& URL, ETravelType Type, bool Seamless) override;
    UFUNCTION(Server, Reliable) void ServerName(const FString& Name);
    UFUNCTION(Server, Reliable) void ServerReady();
    UFUNCTION(Server, Reliable) void ServerBots(int32 Delta);
    UFUNCTION(Server, Reliable) void ServerSetRules(int32 Minutes, int32 Kills, int32 MapIndex, int32 Capacity);
    UFUNCTION(Server, Reliable) void ServerStart();
    UFUNCTION(Exec) void MenuAction(const FString& Action);
    void ShowPage(int32 Page);
    void Rebuild();
    bool IsRoom() const;
    int32 Page = 0;
    TSharedPtr<STriggerMenu> Menu;
private:
    float OldFrameLimit = 0;
};

UCLASS()
class STUDY02_API ATriggerMenuMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATriggerMenuMode();
    virtual void BeginPlay() override;
    virtual void GenericPlayerInitialization(AController* Player) override;
    virtual void Logout(AController* Player) override;
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& Error) override;
};

UCLASS()
class STUDY02_API ATriggerCombatMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATriggerCombatMode();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    void CheckMatchEnd();
#if WITH_EDITOR
    bool IsPracticeMap() const { return bReconPractice; }
    void EndPracticeMatch();
#endif
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& Error) override;
private:
#if WITH_EDITOR
    bool bReconPractice = false;
    void SpawnReconTargets(APawn* Observer);
    void UpdatePracticeDrone(APawn* Observer, double Now);
    TWeakObjectPtr<class APilotDrone> PracticeDrone;
    TWeakObjectPtr<APawn> PracticeObserver;
    double NextTargetSpawn = 0.;
#endif
    float MatchSeconds = 600;
    int32 MatchBots = 0;
    bool Returning = false;
    UPROPERTY() TObjectPtr<class ATriggerCombatArea> CombatArea;
};

UCLASS()
class STUDY02_API ATriggerCombatController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void SetupInputComponent() override;
    virtual void UpdateRotation(float DeltaTime) override;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    ATriggerCombatController();
    UFUNCTION(Server, Reliable) void ServerNickname(const FString& Name);
    UFUNCTION(Server, Reliable) void ServerCombatLoaded();
    UFUNCTION(Server, Reliable) void ServerRequestLobbyReturn();
    bool HasRequestedLobbyReturn() const { return bReturnRequested; }
    bool HasLoadedCombat() const { return bCombatLoaded; }
    UFUNCTION(Client, Reliable) void ClientPlayRadio(class USoundWave* Sound);
    FText RadioSubtitle;
    double RadioSubtitleEndsAt = 0.;
    void ToggleMenu();
    bool IsTacticalMapOpen() const { return bTacticalMapOpen; }
private:
    UPROPERTY() TObjectPtr<class USoundWave> ResultsMusic;
    TWeakObjectPtr<class UAudioComponent> ActiveRadio;
    bool bCombatLoaded = false;
    double LoadingReadyAt = 0.;
    bool bReturnRequested = false;
    bool bTacticalMapOpen = false;
    void ToggleTacticalMap();
    void ToggleDrone();
    double NextDroneInput=0.;
    FRotator DroneLook;
    TSharedPtr<class SWidget> ExitMenu;
    TSharedPtr<class SWidget> ResultsMenu;
    void ShowResults();
    int32 LastSignalSecond = INDEX_NONE;
};

UCLASS()
class STUDY02_API ATriggerBotController : public AAIController
{
    GENERATED_BODY()
public:
    ATriggerBotController();
    virtual void OnPossess(APawn* InPawn) override;
    virtual void Tick(float Dt) override;
private:
    float NextThink = 0;
    float NextShot = 0;
    float NextStep = 0;
    float SearchUntil = 0;
    FVector SearchLocation = FVector::ZeroVector;
    double LastHeardShot = -1.;
    int32 BurstRemaining = 0;
    TWeakObjectPtr<class ARifleViewCharacter> AimTarget;
};
// [AI] 끝
