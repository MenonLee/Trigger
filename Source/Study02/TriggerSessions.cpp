// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "TriggerMenu.h"
#include "OnlineSubsystem.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"
#include "OnlineSubsystemUtils.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

static const FName RoomKey(TEXT("TRIGGER_ROOM"));
static const FString MenuMap(TEXT("/Game/Game/Maps/Trigger_Menu"));

bool UTriggerSessions::UsesEOS() const
{
    return GConfig->GetStr(TEXT("OnlineSubsystem"), TEXT("DefaultPlatformService"), GEngineIni).Equals(TEXT("EOS"), ESearchCase::IgnoreCase);
}

bool UTriggerSessions::EnsureLogin(TFunction<void()> Resume)
{
    if (!UsesEOS()) return true;
    auto* OSS = Online::GetSubsystem(GetWorld(), TEXT("EOS"));
    LoginIdentity = OSS ? OSS->GetIdentityInterface() : nullptr;
    if (!LoginIdentity)
    {
        Status = TEXT("EOS 초기화 실패 · 프로젝트의 Artifact 설정을 확인해 주세요.");
        return false;
    }
    if (LoginIdentity->GetLoginStatus(0) == ELoginStatus::LoggedIn) return true;
    Busy = true;
    Status = TEXT("Epic 계정 로그인 중...");
    LoginHandle = LoginIdentity->AddOnLoginCompleteDelegate_Handle(0, FOnLoginCompleteDelegate::CreateWeakLambda(this,
        [this, Resume = MoveTemp(Resume)](int32 User, bool Ok, const FUniqueNetId& Id, const FString&) mutable
        {
            Busy = false;
            if (!Ok)
            {
                Status = TEXT("Epic 로그인 실패 · 새로고침으로 다시 시도하세요.");
                LoginIdentity->ClearOnLoginCompleteDelegate_Handle(User, LoginHandle);
                return;
            }
            if (auto* Local = GetGameInstance()->GetFirstGamePlayer())
                Local->SetCachedUniqueNetId(FUniqueNetIdRepl(LoginIdentity->GetUniquePlayerId(User)));
            // Removing the delegate destroys its captures.
            auto ContinueAfterLogin = MoveTemp(Resume);
            LoginIdentity->ClearOnLoginCompleteDelegate_Handle(User, LoginHandle);
            ContinueAfterLogin();
        }));
    if (!LoginIdentity->AutoLogin(0) && LoginHandle.IsValid())
    {
        LoginIdentity->ClearOnLoginCompleteDelegate_Handle(0, LoginHandle);
        Busy = false;
        Status = TEXT("Epic 로그인을 시작하지 못했습니다.");
    }
    return false;
}

IOnlineSessionPtr UTriggerSessions::Sessions() const
{
    IOnlineSubsystem* OSS = Online::GetSubsystem(GetWorld(), UsesEOS() ? TEXT("EOS") : TEXT("NULL"));
    return OSS ? OSS->GetSessionInterface() : nullptr;
}

FString UTriggerSessions::CleanName(const FString& Value, const FString& Fallback)
{
    FString Result;
    for (TCHAR C : Value.TrimStartAndEnd())
        if (C >= 32 && C != '?' && C != '&' && C != '/' && C != '\\' && C != '=' && C != '%') Result.AppendChar(C);
    Result = Result.Left(24).TrimStartAndEnd();
    return Result.IsEmpty() ? Fallback : Result;
}

bool UTriggerSessions::ValidAddress(const FString& Value)
{
    auto Digits = [](const FString& S) { if (S.IsEmpty()) return false; for (TCHAR C:S) if (C<'0' || C>'9') return false; return true; };
    FString IP, Port;
    if (!Value.Split(TEXT(":"), &IP, &Port)) IP = Value;
    else if (Port.Len()>5 || !Digits(Port) || FCString::Atoi(*Port) < 1 || FCString::Atoi(*Port) > 65535) return false;
    TArray<FString> Parts;
    IP.ParseIntoArray(Parts, TEXT("."), false);
    if (Parts.Num() != 4) return false;
    for (const FString& P : Parts)
        if (P.Len() > 3 || !Digits(P) || FCString::Atoi(*P) > 255) return false;
    return true;
}

void UTriggerSessions::BindSessions()
{
    if (BoundSessions == Sessions()) return;
    if (BoundSessions)
    {
        BoundSessions->ClearOnCreateSessionCompleteDelegate_Handle(Created);
        BoundSessions->ClearOnFindSessionsCompleteDelegate_Handle(Found);
        BoundSessions->ClearOnJoinSessionCompleteDelegate_Handle(Joined);
    }
    BoundSessions = Sessions();
    if (auto S = Sessions())
    {
        Created = S->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateWeakLambda(this,
            [this](FName, bool Ok)
            {
                Busy = false;
                if (Ok) UGameplayStatics::OpenLevel(this, FName(*MenuMap), true, TEXT("listen?Room=1"));
                else Status = TEXT("방을 만들지 못했습니다. 다시 시도해 주세요.");
            }));
        Found = S->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateWeakLambda(this,
            [this](bool Ok)
            {
                Busy = false;
                if (Results) Results->SearchResults.RemoveAll([](const FOnlineSessionSearchResult& R) { return !R.Session.SessionSettings.Settings.Contains(RoomKey); });
                Status = Ok ? TEXT("") : TEXT("방 검색에 실패했습니다. 새로고침으로 다시 시도하세요.");
            }));
        Joined = S->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateWeakLambda(this,
            [this](FName Name, EOnJoinSessionCompleteResult::Type Result)
            {
                FString Address;
                auto S = Sessions();
                if (Result == EOnJoinSessionCompleteResult::Success && S && S->GetResolvedConnectString(Name, Address))
                {
                    Status = TEXT("방에 연결 중...");
                    if (auto* PC = GetGameInstance()->GetFirstLocalPlayerController()) PC->ClientTravel(Address, TRAVEL_Absolute);
                }
                else { Busy = false; Status = TEXT("참가하지 못했습니다. 방이 닫혔거나 가득 찼습니다."); if (S) S->DestroySession(NAME_GameSession); }
            }));
    }
}

void UTriggerSessions::SetMouseSensitivity(float Value)
{
    MouseSensitivity = FMath::Clamp(FMath::RoundToFloat(Value * 100.f) / 100.f, MinMouseSensitivity, MaxMouseSensitivity);
    GConfig->SetFloat(TEXT("Trigger.Controls"), TEXT("MouseSensitivity"), MouseSensitivity, GGameUserSettingsIni);
}

void UTriggerSessions::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    float SavedSensitivity;
    if (GConfig->GetFloat(TEXT("Trigger.Controls"), TEXT("MouseSensitivity"), SavedSensitivity, GGameUserSettingsIni)
        && FMath::IsFinite(SavedSensitivity))
        MouseSensitivity = FMath::Clamp(SavedSensitivity, MinMouseSensitivity, MaxMouseSensitivity);
    NetworkFailed = GEngine->OnNetworkFailure().AddWeakLambda(this, [this](UWorld* World, UNetDriver*, ENetworkFailure::Type, const FString&)
    {
        if (World == GetWorld()) { Leave(); Status = TEXT("연결이 종료되었습니다. 방장이 나갔거나 연결에 실패했습니다."); }
    });
    TravelFailed = GEngine->OnTravelFailure().AddWeakLambda(this, [this](UWorld* World, ETravelFailure::Type, const FString&)
    {
        if (World == GetWorld()) { Leave(); Status = TEXT("맵 이동에 실패했습니다."); }
    });
}

void UTriggerSessions::SetMenuMusic(bool Enabled)
{
    if (Enabled && (!IsValid(Music) || !Music->IsPlaying()))
    {
        if (USoundWave* Theme = MenuTheme.LoadSynchronous())
            Music = UGameplayStatics::SpawnSound2D(this, Theme, .32f, 1.f, 0.f, nullptr, true, true);
    }
    else if (!Enabled && IsValid(Music))
    {
        Music->FadeOut(.7f, 0.f);
        Music = nullptr;
    }
}

void UTriggerSessions::PlayMenuTone(float Pitch)
{
    UGameplayStatics::PlaySound2D(this, MenuTone.LoadSynchronous(), .32f, Pitch);
}

void UTriggerSessions::Deinitialize()
{
    HideCombatLoading();
    if (LoginIdentity) LoginIdentity->ClearOnLoginCompleteDelegate_Handle(0, LoginHandle);
    if (IsValid(Music)) Music->Stop();
    if (auto S = BoundSessions)
    {
        S->ClearOnCreateSessionCompleteDelegate_Handle(Created);
        S->ClearOnFindSessionsCompleteDelegate_Handle(Found);
        S->ClearOnJoinSessionCompleteDelegate_Handle(Joined);
    }
    GEngine->OnNetworkFailure().Remove(NetworkFailed);
    GEngine->OnTravelFailure().Remove(TravelFailed);
    Super::Deinitialize();
}

void UTriggerSessions::Search()
{
    if (Busy || !EnsureLogin([this]{ Search(); })) return;
    BindSessions();
    auto S = Sessions();
    if (!S) { Status = TEXT("방 서비스를 사용할 수 없습니다."); return; }
    Results = MakeShared<FOnlineSessionSearch>();
    Results->bIsLanQuery = !UsesEOS();
    if (UsesEOS())
    {
        Results->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
        Results->QuerySettings.Set(FName(TEXT("TRIGGER_FFA")), true, EOnlineComparisonOp::Equals);
    }
    Results->MaxSearchResults = 50;
    Results->TimeoutInSeconds = 5;
    Busy = true;
    Status = TEXT("방 검색 중...");
    if (!S->FindSessions(0, Results.ToSharedRef())) { Busy = false; Status = TEXT("검색을 시작하지 못했습니다."); }
}

void UTriggerSessions::Host(const FString& Name)
{
    if (Busy || !EnsureLogin([this, Name]{ Host(Name); })) return;
    BindSessions();
    auto S = Sessions();
    if (!S) { Status = TEXT("방 서비스를 사용할 수 없습니다."); return; }
    if (S->GetNamedSession(NAME_GameSession)) { Status = TEXT("이전 방을 정리 중입니다. 잠시 후 다시 시도해 주세요."); S->DestroySession(NAME_GameSession); return; }
    RoomName = CleanName(Name, TEXT("트리거 연습방"));
    FOnlineSessionSettings Settings;
    Settings.bIsLANMatch = !UsesEOS();
    Settings.bUseLobbiesIfAvailable = UsesEOS();
    if (UsesEOS())
    {
        Settings.Set(FName(TEXT("TRIGGER_FFA")), true, EOnlineDataAdvertisementType::ViaOnlineService);
        Settings.Set(SETTING_HOST_MIGRATION, false, EOnlineDataAdvertisementType::DontAdvertise);
    }
    Settings.bShouldAdvertise = true;
    Settings.bAllowJoinInProgress = true;
    Settings.NumPublicConnections = 6;
    Settings.Set(RoomKey, RoomName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
    Settings.Set(FName(TEXT("BOTS")), 0, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
    Settings.Set(FName(TEXT("PLAYING")), false, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
    Busy = true;
    Status = TEXT("방 생성 중...");
    if (!S->CreateSession(0, NAME_GameSession, Settings)) { Busy = false; Status = TEXT("방 생성을 시작하지 못했습니다."); }
}

static int32 RoomAttribute(const FOnlineSessionSettings& Settings,FName Key,int32 Default,int32 Min,int32 Max)
{
    // EOS returns integer attributes as int64, LAN as int32.
    const auto* Setting=Settings.Settings.Find(Key);
    if(Setting && Setting->Data.GetType()==EOnlineKeyValuePairDataType::Int64){
        int64 Value=0;
        Setting->Data.GetValue(Value);
        return FMath::Clamp<int64>(Value,Min,Max);
    }
    int32 Value=Default;
    return Settings.Get(Key,Value)?FMath::Clamp(Value,Min,Max):Default;
}

int32 UTriggerSessions::RoomBotCount(const FOnlineSessionSettings& Settings)
{
    return RoomAttribute(Settings,TEXT("BOTS"),0,0,6);
}

int32 UTriggerSessions::RoomCapacity(const FOnlineSessionSettings& Settings)
{
    return RoomAttribute(Settings,TEXT("ROOM_CAPACITY"),6,2,6);
}

void UTriggerSessions::Join(int32 Index)
{
    if (Busy || !Results || !Results->SearchResults.IsValidIndex(Index) || !EnsureLogin([this, Index]{ Join(Index); })) return;
    BindSessions();
    const auto& R = Results->SearchResults[Index];
    bool Playing = false;
    const int32 Bots = RoomBotCount(R.Session.SessionSettings);
    R.Session.SessionSettings.Get(FName(TEXT("PLAYING")), Playing);
    if (Playing || R.Session.SessionSettings.NumPublicConnections - R.Session.NumOpenPublicConnections + Bots >= RoomCapacity(R.Session.SessionSettings)) { Status = TEXT("참가 가능한 대기실을 선택해 주세요."); return; }
    if (auto S = Sessions())
    {
        Busy = true;
        Status = TEXT("방에 참가 중...");
        if (!S->JoinSession(0, NAME_GameSession, R)) { Busy = false; Status = TEXT("방 참가를 시작하지 못했습니다."); }
    }
}

void UTriggerSessions::Direct(const FString& Address)
{
    if (Busy) return;
    const FString Clean = Address.TrimStartAndEnd();
    if (!ValidAddress(Clean)) { Status = TEXT("IPv4 주소 또는 IPv4:포트를 입력해 주세요."); return; }
    Busy = true;
    Status = TEXT("직접 연결 중...");
    if (auto* PC = GetGameInstance()->GetFirstLocalPlayerController()) PC->ClientTravel(Clean, TRAVEL_Absolute);
}

void UTriggerSessions::Leave()
{
    HideCombatLoading();
    Busy = false;
    Results.Reset();
    ReturnToBrowser = true;
    if (auto S = Sessions()) S->DestroySession(NAME_GameSession);
    UGameplayStatics::OpenLevel(this, FName(*MenuMap));
}

void UTriggerSessions::Advertise(int32 Bots, bool Playing)
{
    if (auto S = Sessions())
        if (auto* Room = S->GetNamedSession(NAME_GameSession))
        {
            if (const auto* Lobby=GetWorld()->GetGameState<ATriggerLobbyState>())
            {
                Room->SessionSettings.Set(FName(TEXT("ROOM_CAPACITY")),Lobby->Capacity,EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
                Room->SessionSettings.Set(FName(TEXT("ARENA_INDEX")),Lobby->ArenaIndex,EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
            }
            Room->SessionSettings.Set(FName(TEXT("BOTS")), Bots, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
            Room->SessionSettings.Set(FName(TEXT("PLAYING")), Playing, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
            S->UpdateSession(NAME_GameSession, Room->SessionSettings);
        }
}
// [AI] 끝
