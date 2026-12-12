#include "TriggerMenu.h"
#include "PilotDrone.h"
#include "TriggerMenuWidget.h"
#include "InputKeyEventArgs.h"
#include "TriggerMenuStyle.h"
#include "TriggerMatch.h"
#include "TriggerCombatArea.h"
#include "Components/CapsuleComponent.h"
#include "RifleViewCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/NetConnection.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Framework/Application/SlateApplication.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Navigation/PathFollowingComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Components/InputComponent.h"

void ATriggerPlayerState::SetPlayerName(const FString& Name)
{
    if (bHasRoomNickname) return;
    const FString Base = UTriggerSessions::CleanName(Name, TEXT("PLAYER"));
    TSet<FString> Taken;
    if (const auto* State = GetWorld()->GetGameState())
        for (const APlayerState* Other : State->PlayerArray)
            if (Other && Other != this) Taken.Add(Other->GetPlayerName().ToLower());
    // The lobby displays these bot slots before their PlayerStates exist.
    if (Cast<APlayerController>(GetOwner()))
        for (int32 I = 1; I <= 5; ++I) Taken.Add(FString::Printf(TEXT("bot_%02d"), I));

    FString Candidate = Base;
    for (int32 I = 2; Taken.Contains(Candidate.ToLower()); ++I)
    {
        const FString Suffix = FString::Printf(TEXT("_%d"), I);
        Candidate = Base.Left(24 - Suffix.Len()) + Suffix;
    }
    Super::SetPlayerName(Candidate);
}

void ATriggerPlayerState::AssignRoomNickname(const FString& Requested)
{
    SetPlayerName(Requested);
    bHasRoomNickname = true;
}

void ATriggerPlayerState::CopyProperties(APlayerState* NewState)
{
    Super::CopyProperties(NewState);
    if (auto* Next = Cast<ATriggerPlayerState>(NewState))
        Next->bHasRoomNickname = bHasRoomNickname;
}

void ATriggerPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATriggerPlayerState, Ready);
    DOREPLIFETIME(ATriggerPlayerState, Host);
    DOREPLIFETIME(ATriggerPlayerState, Deaths);
}
const FTriggerArena& ATriggerLobbyState::ArenaAt(int32 Index)
{
    const auto& Maps = GetDefault<ATriggerLobbyState>()->Arenas;
    static const FTriggerArena DefaultArena;
    return Maps.IsValidIndex(Index) ? Maps[Index] : DefaultArena;
}

void ATriggerLobbyState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATriggerLobbyState, RoomName);
    DOREPLIFETIME(ATriggerLobbyState, Capacity);
    DOREPLIFETIME(ATriggerLobbyState, ArenaIndex);
    DOREPLIFETIME(ATriggerLobbyState, Bots);
    DOREPLIFETIME(ATriggerLobbyState, MatchMinutes);
    DOREPLIFETIME(ATriggerLobbyState, KillLimit);
    DOREPLIFETIME(ATriggerLobbyState, Starting);
}
bool ATriggerLobbyState::CanStart() const
{
    if (Starting || PlayerArray.Num() + Bots < 2) return false;
    for (const APlayerState* P : PlayerArray)
        if (const auto* State = Cast<ATriggerPlayerState>(P); !State || (!State->Host && !State->Ready)) return false;
    return true;
}
ATriggerMenuMode::ATriggerMenuMode()
{
    bUseSeamlessTravel = true;
    PlayerControllerClass = ATriggerMenuController::StaticClass();
    PlayerStateClass = ATriggerPlayerState::StaticClass();
    GameStateClass = ATriggerLobbyState::StaticClass();
    DefaultPawnClass = nullptr;
    HUDClass = nullptr;
}
void ATriggerMenuMode::BeginPlay()
{
    Super::BeginPlay();
    auto* State = GetGameState<ATriggerLobbyState>();
    auto* Session = GetGameInstance()->GetSubsystem<UTriggerSessions>();
    State->RoomName = Session->RoomName;
    const int32 MapIndex = UGameplayStatics::GetIntOption(OptionsString,TEXT("Arena"),0);
    State->ArenaIndex = State->Arenas.IsValidIndex(MapIndex) ? MapIndex : 0;
    State->MatchMinutes = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("MatchSeconds"),600) / 60,1,60);
    State->KillLimit = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("KillLimit"),30),1,100);
    State->Capacity = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("Capacity"),6),2,6);
    State->Bots = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("Bots"),0),0,State->Capacity-1);
    Session->Advertise(State->Bots, false);
}
void ATriggerMenuMode::GenericPlayerInitialization(AController* Player)
{
    Super::GenericPlayerInitialization(Player);
    if (auto* P = Player->GetPlayerState<ATriggerPlayerState>())
    {
        P->Host = Player->IsLocalController();
        P->Ready = P->Host;
    }
}
void ATriggerMenuMode::Logout(AController* Player)
{
    Super::Logout(Player);
    auto* State=GetGameState<ATriggerLobbyState>();
    // PIE teardown can destroy the session subsystem before the last controller logs out.
    auto* Instance=GetGameInstance();
    auto* Session=Instance ? Instance->GetSubsystem<UTriggerSessions>() : nullptr;
    if (State && Session) Session->Advertise(State->Bots, State->Starting);
}
void ATriggerMenuMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
    Super::PreLogin(Options, Address, Id, Error);
    auto* State = GetGameState<ATriggerLobbyState>();
    if (State && (State->Starting || GetNumPlayers() + State->Bots >= State->Capacity)) Error = TEXT("Room full or starting");
}
bool ATriggerMenuController::IsRoom() const { return GetNetMode() != NM_Standalone || GetWorld()->URL.HasOption(TEXT("LocalRoom")); }
void ATriggerMenuController::PreClientTravel(const FString& URL, ETravelType Type, bool Seamless)
{
    Super::PreClientTravel(URL, Type, Seamless);
    if (IsLocalController() && URL.Contains(TEXT("game=/Script/Study02.TriggerCombatMode")))
    {
        const auto* Lobby = GetWorld()->GetGameState<ATriggerLobbyState>();
        GetGameInstance()->GetSubsystem<UTriggerSessions>()->ShowCombatLoading(
            FIntPoint(0, Lobby ? Lobby->PlayerArray.Num() : 0), UGameplayStatics::GetIntOption(URL,TEXT("Arena"),0));
    }
}

void ATriggerMenuController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    bAutoManageActiveCameraTarget = false;
    bShowMouseCursor = true;
    auto* Session = GetGameInstance()->GetSubsystem<UTriggerSessions>();
    Session->HideCombatLoading();
    Session->SetMenuMusic(true);
    Session->Busy = false;
    if (IsRoom()) Session->Status.Empty();
    ServerName(Session->Nickname);
    OldFrameLimit = GEngine->GetGameUserSettings()->GetFrameRateLimit();
    GEngine->GetGameUserSettings()->SetFrameRateLimit(60);
    GEngine->GetGameUserSettings()->ApplyNonResolutionSettings();
    SAssignNew(Menu, STriggerMenu, this);
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(Menu.ToSharedRef(), 100);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(Menu);
    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Input);
    ShowPage(IsRoom() ? 2 : Session->ReturnToBrowser ? 1 : 0);
    Session->ReturnToBrowser = false;
}
void ATriggerMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Menu && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Menu.ToSharedRef());
    Menu.Reset();
    if (IsLocalController())
    {
        GEngine->GetGameUserSettings()->SetFrameRateLimit(OldFrameLimit);
        GEngine->GetGameUserSettings()->ApplyNonResolutionSettings();
        SetInputMode(FInputModeGameOnly());
        bShowMouseCursor = false;
    }
    Super::EndPlay(Reason);
}
void ATriggerMenuController::ShowPage(int32 NewPage)
{
    if (Page != NewPage) GetGameInstance()->GetSubsystem<UTriggerSessions>()->PlayMenuTone();
    Page = NewPage;
    Rebuild();
}
void ATriggerMenuController::Tick(float Dt)
{
    Super::Tick(Dt);
    if (Menu) Menu->Refresh();
}
void ATriggerMenuController::Rebuild() { if (Menu) Menu->Build(); }
void ATriggerMenuController::ServerName_Implementation(const FString& Name)
{
    if (auto* State = GetPlayerState<ATriggerPlayerState>()) State->AssignRoomNickname(Name);
}
void ATriggerMenuController::ServerReady_Implementation()
{
    auto* State = GetWorld()->GetGameState<ATriggerLobbyState>();
    if (auto* P = GetPlayerState<ATriggerPlayerState>(); State && !State->Starting && P && !P->Host) { P->Ready = !P->Ready; P->ForceNetUpdate(); }
}
void ATriggerMenuController::ServerBots_Implementation(int32 Delta)
{
    auto* State = GetWorld()->GetGameState<ATriggerLobbyState>();
    auto* P = GetPlayerState<ATriggerPlayerState>();
    if (!State || !P || !P->Host || State->Starting || FMath::Abs(Delta) != 1) return;
    State->Bots = FMath::Clamp(State->Bots + Delta, 0, FMath::Max(0,State->Capacity - State->PlayerArray.Num()));
    State->ForceNetUpdate();
    GetGameInstance()->GetSubsystem<UTriggerSessions>()->Advertise(State->Bots, false);
}
void ATriggerMenuController::ServerSetRules_Implementation(int32 Minutes, int32 Kills, int32 MapIndex, int32 Capacity)
{
    auto* State = GetWorld()->GetGameState<ATriggerLobbyState>();
    const auto* HostState = GetPlayerState<ATriggerPlayerState>();
    if (!State || State->Starting || !HostState || !HostState->Host) return;
    if (MapIndex != 0 && !State->Arenas.IsValidIndex(MapIndex)) return;
    if (Capacity<2 || Capacity>6 || Capacity<State->PlayerArray.Num()+State->Bots) return;
    State->Capacity = Capacity;
    State->ArenaIndex = MapIndex;
    GetGameInstance()->GetSubsystem<UTriggerSessions>()->Advertise(State->Bots,false);
    State->MatchMinutes = FMath::Clamp(Minutes,1,60);
    State->KillLimit = FMath::Clamp(Kills,1,100);
    State->ForceNetUpdate();
}

void ATriggerMenuController::ServerStart_Implementation()
{
    auto* State = GetWorld()->GetGameState<ATriggerLobbyState>();
    auto* P = GetPlayerState<ATriggerPlayerState>();
    if (!State || !P || !P->Host || !State->CanStart()) return;
    State->Starting = true;
    GetGameInstance()->GetSubsystem<UTriggerSessions>()->Advertise(State->Bots, true);
    GetWorld()->ServerTravel(FString::Printf(TEXT("%s?game=/Script/Study02.TriggerCombatMode?Arena=%d?Bots=%d?MatchSeconds=%d?KillLimit=%d?Capacity=%d"), *State->ArenaAt(State->ArenaIndex).Level, State->ArenaIndex, State->Bots, State->MatchMinutes * 60, State->KillLimit, State->Capacity));
}
void ATriggerMenuController::MenuAction(const FString& Action)
{
    auto* S = GetGameInstance()->GetSubsystem<UTriggerSessions>();
    if (Action == TEXT("browse")) { ShowPage(1); S->Search(); }
    else if (Action == TEXT("settings")) ShowPage(5);
    else if (Action == TEXT("host")) S->Host(S->RoomName);
    else if (Action == TEXT("ready")) ServerReady();
    else if (Action == TEXT("bot")) ServerBots(1);
    else if (Action == TEXT("start")) ServerStart();
    else if (Action == TEXT("leave")) S->Leave();
    else if (Action == TEXT("join")) S->Join(0);
}
ATriggerCombatMode::ATriggerCombatMode()
{
    bUseSeamlessTravel = true;
    static ConstructorHelpers::FClassFinder<APawn> Pawn(TEXT("/Game/Assets/Weapons/Rifle/Blueprints/BP_DemoCharacter"));
    DefaultPawnClass = Pawn.Class;
    PlayerControllerClass = ATriggerCombatController::StaticClass();
    PlayerStateClass = ATriggerPlayerState::StaticClass();
    GameStateClass = ATriggerMatchState::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}
void ATriggerCombatMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
    Super::PreLogin(Options,Address,Id,Error);
    const int32 Bots=FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("Bots"),0),0,5);
    if (GetNumPlayers()+Bots>=FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("Capacity"),6),2,6)) Error=TEXT("Room full");
}
void ATriggerCombatController::ClientPlayRadio_Implementation(USoundWave* Sound)
{
    if (!Sound || !IsLocalController()) return;
    if (ActiveRadio.IsValid()) ActiveRadio->Stop();
    RadioSubtitle = Sound->Subtitles.IsEmpty() ? FText::GetEmpty() : Sound->Subtitles[0].Text;
    RadioSubtitleEndsAt = GetWorld()->GetAudioTimeSeconds() + Sound->GetDuration();
    if (UAudioComponent* Radio = UGameplayStatics::CreateSound2D(this, Sound))
    {
        Radio->bSuppressSubtitles = true;
        ActiveRadio = Radio;
        Radio->Play();
    }
}

ATriggerCombatController::ATriggerCombatController()
{
    static ConstructorHelpers::FObjectFinder<USoundWave> Music(TEXT("/Game/Game/Audio/MechanolithResults"));
    ResultsMusic = Music.Object;
}

void ATriggerCombatController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController())
    {
        SetInputMode(FInputModeGameOnly());
        bShowMouseCursor=false;
        GetGameInstance()->GetSubsystem<UTriggerSessions>()->SetMenuMusic(false);
        ServerNickname(GetGameInstance()->GetSubsystem<UTriggerSessions>()->Nickname);
    }
}
void ATriggerCombatController::ServerNickname_Implementation(const FString& Name)
{
    if (auto* State = GetPlayerState<ATriggerPlayerState>()) State->AssignRoomNickname(Name);
}
bool ATriggerCombatController::InputKey(const FInputKeyEventArgs& Params)
{
    if (Params.Key == EKeys::MouseX || Params.Key == EKeys::MouseY)
    {
        // DroneLook has its own turn rate. Feed it the same input as infantry sensitivity 1.0.
        if (Cast<APilotDrone>(GetViewTarget())) return Super::InputKey(Params);
        if (auto* Settings = GetGameInstance()->GetSubsystem<UTriggerSessions>())
        {
            FInputKeyEventArgs Scaled = Params;
            Scaled.AmountDepressed *= Settings->MouseSensitivity;
            return Super::InputKey(Scaled);
        }
    }
    return Super::InputKey(Params);
}

void ATriggerCombatController::UpdateRotation(float DeltaTime)
{
    if (auto* RiflePawn = Cast<ARifleViewCharacter>(GetPawn()))
    {
        if (auto* Drone=RiflePawn->PilotDrone.Get())
        {
            const double Now=GetWorld()->GetTimeSeconds();
            if (Now-RiflePawn->PadRaisedAt<.85) return;
            if (GetViewTarget()!=Drone)
            {
                DroneLook=Drone->GetActorRotation();
                SetViewTarget(Drone);
                RiflePawn->GetMesh()->UnHideBoneByName(TEXT("head"));
            }
            float DX=0,DY=0;
            if (!ExitMenu && !ResultsMenu) GetInputMouseDelta(DX,DY);
            DroneLook.Yaw=FRotator::NormalizeAxis(DroneLook.Yaw+DX*.24f);
            DroneLook.Pitch=FMath::Clamp(DroneLook.Pitch+DY*.24f,-80.f,65.f);
            Drone->SetPilotLook(DroneLook);
            if (Now>=NextDroneInput)
            {
                NextDroneInput=Now+.025;
                auto Axis=[&](FKey A,FKey B){return float(IsInputKeyDown(A))-float(IsInputKeyDown(B));};
                const FVector Move(Axis(EKeys::W,EKeys::S),Axis(EKeys::D,EKeys::A),Axis(EKeys::SpaceBar,EKeys::LeftControl));
                Drone->ServerCommand(ExitMenu || ResultsMenu ? FVector::ZeroVector : Move.GetClampedToMaxSize(1.),DroneLook,
                    !ExitMenu && !ResultsMenu && IsInputKeyDown(EKeys::LeftMouseButton));
            }
            return;
        }
        USpringArmComponent* Boom = RiflePawn->ThirdPersonBoom;
        const bool bOrbit = RiflePawn->bThirdPerson && RiflePawn->Health > 0 && !ExitMenu && !ResultsMenu
            && (IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt));
        if (bOrbit)
        {
            FRotator Orbit = Boom->bUsePawnControlRotation ? GetControlRotation() : Boom->GetComponentRotation();
            Orbit.Yaw = FRotator::NormalizeAxis(Orbit.Yaw + RotationInput.Yaw);
            Orbit.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Orbit.Pitch) + RotationInput.Pitch, -80.f, 80.f);
            Boom->bUsePawnControlRotation = false;
            Boom->SetWorldRotation(Orbit);
            RotationInput = FRotator::ZeroRotator;
        }
        else if (!Boom->bUsePawnControlRotation)
        {
            Boom->SetRelativeRotation(FRotator::ZeroRotator);
            Boom->bUsePawnControlRotation = true;
        }
    }
    Super::UpdateRotation(DeltaTime);
}

void ATriggerCombatController::SetupInputComponent()
{
    Super::SetupInputComponent();
#if WITH_EDITOR
    if (auto* Mode = GetWorld()->GetAuthGameMode<ATriggerCombatMode>())
        InputComponent->BindKey(EKeys::K, IE_Pressed, Mode, &ATriggerCombatMode::EndPracticeMatch);
#endif
    InputComponent->BindKey(EKeys::Four,IE_Pressed,this,&ATriggerCombatController::ToggleDrone);
    InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&ATriggerCombatController::ToggleMenu);
    InputComponent->BindKey(EKeys::M,IE_Pressed,this,&ATriggerCombatController::ToggleTacticalMap);
}
void ATriggerCombatController::ToggleDrone()
{
    if (ExitMenu || ResultsMenu || bTacticalMapOpen) return;
    if (auto* Fighter=Cast<ARifleViewCharacter>(GetPawn())) Fighter->ToggleDrone();
}
void ATriggerCombatController::ToggleTacticalMap()
{
    const auto* Match = GetWorld()->GetGameState<ATriggerMatchState>();
    if (!ExitMenu && !ResultsMenu && Match && Match->Phase == ETriggerMatchPhase::Playing
        && GetWorld()->GetMapName().EndsWith(TEXT("PostApo_Rifle_Test")))
        bTacticalMapOpen = !bTacticalMapOpen;
}
void ATriggerCombatController::ToggleMenu()
{
    if (ResultsMenu) return;
    if (bTacticalMapOpen) { bTacticalMapOpen=false; return; }
    if (ExitMenu)
    {
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(ExitMenu.ToSharedRef());
        ExitMenu.Reset();
        SetInputMode(FInputModeGameOnly());
        bShowMouseCursor=false;
        SetIgnoreMoveInput(false); SetIgnoreLookInput(false);
        return;
    }
    ExitMenu = SNew(STriggerCombatMenu, this);
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(ExitMenu.ToSharedRef(),100);
    FInputModeUIOnly Input; Input.SetWidgetToFocus(ExitMenu); SetInputMode(Input); bShowMouseCursor=true;
    SetIgnoreMoveInput(true); SetIgnoreLookInput(true);
}
void ATriggerCombatController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (ExitMenu && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(ExitMenu.ToSharedRef());
    ExitMenu.Reset();
    if (ResultsMenu && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(ResultsMenu.ToSharedRef());
    ResultsMenu.Reset();
    Super::EndPlay(Reason);
}
void ATriggerCombatMode::BeginPlay()
{
    Super::BeginPlay();
    CombatArea = ATriggerCombatArea::Find(GetWorld());
    auto* State = GetGameState<ATriggerMatchState>();
    State->KillLimit = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("KillLimit"),30),1,100);
    MatchSeconds = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("MatchSeconds"),600),10,3600);
    MatchBots = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString, TEXT("Bots"), 0),0,5);
#if WITH_EDITOR
    bReconPractice = GetNetMode() == NM_Standalone
        && GetWorld()->GetMapName().EndsWith(TEXT("PostApo_Rifle_Test"))
        && !UGameplayStatics::HasOption(OptionsString, TEXT("Bots"));
#endif
    for (int32 I=0; I<MatchBots; ++I)
    {
        auto* Bot = GetWorld()->SpawnActor<ATriggerBotController>();
        if (Bot && Bot->PlayerState)
        {
            Bot->PlayerState->SetPlayerName(FString::Printf(TEXT("BOT_%02d"),I+1));
            RestartPlayer(Bot);
        }
    }
}
#if WITH_EDITOR
void ATriggerCombatMode::EndPracticeMatch()
{
    auto* State = GetGameState<ATriggerMatchState>();
    if (!bReconPractice || !State || State->Phase != ETriggerMatchPhase::Playing) return;
    State->PhaseEndsAt = State->GetServerWorldTimeSeconds();
    CheckMatchEnd();
}

void ATriggerCombatMode::UpdatePracticeDrone(APawn* Observer, double Now)
{
    if (PracticeObserver.Get() != Observer)
    {
        if (PracticeDrone.IsValid()) PracticeDrone->Destroy();
        PracticeObserver = Observer;
        NextTargetSpawn = Now;
    }
    if (PracticeDrone.IsValid())
    {
        NextTargetSpawn = Now + 3.;
        return;
    }
    if (Now < NextTargetSpawn) return;
    NextTargetSpawn = Now + 1.;
    const FVector Eye = Observer->GetPawnViewLocation();
    const FRotator Facing(0,Observer->GetControlRotation().Yaw,0);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(PracticeDroneClearance),false,Observer);
    for (const float Angle : {0.f, 30.f, -30.f, 60.f, -60.f, 100.f, -100.f, 180.f})
    {
        const FVector Direction = Facing.Vector().RotateAngleAxis(Angle,FVector::UpVector);
        const FVector Position = Eye + Direction*330.f + FVector(0,0,75);
        if (GetWorld()->SweepTestByChannel(Eye,Position,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(69.f),Query)) continue;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
        if (auto* Target = GetWorld()->SpawnActor<APilotDrone>(Position,(-Direction).Rotation(),Params))
        {
            // A stationary target keeps the real drone mesh, collision and damage handling.
            Target->SetActorTickEnabled(false);
            Target->SetLifeSpan(0.f);
            PracticeDrone = Target;
            break;
        }
    }
}

void ATriggerCombatMode::SpawnReconTargets(APawn* Observer)
{
    for (const bool bNear : {true, false})
    {
        auto* Bot = GetWorld()->SpawnActor<ATriggerBotController>();
        if (!Bot) continue;
        if (Bot->PlayerState) Bot->PlayerState->SetPlayerName(bNear ? TEXT("BOT_NEAR") : TEXT("BOT_FAR"));
        if (bNear)
        {
            const auto* Capsule = CastChecked<ACharacter>(Observer)->GetCapsuleComponent();
            FCollisionQueryParams Params(SCENE_QUERY_STAT(ReconPracticeGround), true, Observer);
            for (int32 Index = 0; Index < 8 && !Bot->GetPawn(); ++Index)
            {
                const FVector Offset = Observer->GetActorForwardVector().RotateAngleAxis(Index * 45.f, FVector::UpVector) * 950.f;
                const FVector Point = Observer->GetActorLocation() + Offset;
                FHitResult Hit;
                if (!GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0,0,350), Point - FVector(0,0,700), ECC_Visibility, Params)
                    || Hit.ImpactNormal.Z < .75 || (CombatArea && !CombatArea->ContainsLocation(Hit.ImpactPoint))) continue;
                const FVector Spawn = Hit.ImpactPoint + FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()+5.f);
                RestartPlayerAtTransform(Bot,FTransform((-Offset).Rotation(),Spawn));
            }
        }
        if (!Bot->GetPawn()) RestartPlayer(Bot);
    }
}
#endif
ATriggerBotController::ATriggerBotController() { bWantsPlayerState=true; PrimaryActorTick.bCanEverTick=true; }
void ATriggerBotController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if (auto* Fighter = Cast<ARifleViewCharacter>(InPawn))
    {
        // Tick turns toward the visible opponent or velocity; path following only drives translation.
        Fighter->bUseControllerRotationYaw = false;
        auto* Movement = Fighter->GetCharacterMovement();
        Movement->bOrientRotationToMovement = false;
        Movement->bUseControllerDesiredRotation = false;
        Movement->GetNavMovementProperties()->bUseAccelerationForPaths = true;
    }
}
void ATriggerCombatMode::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State = GetGameState<ATriggerMatchState>();
    if (!State || Returning) return;
    if (CombatArea)
        for (TActorIterator<ARifleViewCharacter> It(GetWorld()); It; ++It)
            if (It->GetController()) It->UpdateCombatArea(CombatArea->ContainsLocation(It->GetActorLocation()));
    const double Now = State->GetServerWorldTimeSeconds();
    if (State->Phase == ETriggerMatchPhase::WaitingForPlayers)
    {
        // Count remote connections even while their controllers still belong to the lobby.
        FIntPoint Players(0, 0);
        auto CountPlayer = [&](APlayerController* Controller)
        {
            ++Players.Y;
            const auto* Player = Cast<ATriggerCombatController>(Controller);
            if (Player && Player->GetWorld() == GetWorld() && Player->GetPawn() && Player->HasLoadedCombat())
                ++Players.X;
        };
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
            if (It->IsValid() && (*It)->IsLocalController()) CountPlayer(It->Get());
        if (const auto* Driver = GetNetDriver())
            for (const auto& Connection : Driver->ClientConnections) CountPlayer(Connection->PlayerController);
        if (State->LoadingPlayers != Players)
        {
            State->LoadingPlayers = Players;
            State->ForceNetUpdate();
        }
        if (!Players.Y || Players.X != Players.Y) return;
        State->Phase = ETriggerMatchPhase::Countdown;
        State->PhaseEndsAt = Now + 3.;
        State->ForceNetUpdate();
    }
    if (State->Phase == ETriggerMatchPhase::Countdown && Now >= State->PhaseEndsAt)
    {
#if WITH_EDITOR
        if (bReconPractice)
        {
            auto* PC = GetWorld()->GetFirstPlayerController();
            if (!PC || !PC->GetPawn()) return;
            SpawnReconTargets(PC->GetPawn());
        }
#endif
        State->Phase = ETriggerMatchPhase::Playing;
        State->PhaseEndsAt = Now + MatchSeconds;
        State->ForceNetUpdate();
    }
#if WITH_EDITOR
    if (bReconPractice && State->Phase == ETriggerMatchPhase::Playing)
    {
        auto* PC = GetWorld()->GetFirstPlayerController();
        auto* Observer = PC ? Cast<ARifleViewCharacter>(PC->GetPawn()) : nullptr;
        if (Observer && Observer->Health > 0 && !Observer->PilotDrone)
        {
            UpdatePracticeDrone(Observer,Now);
            if (!Observer->bRadioReady && Observer->ReconScan.EndsAt == 0.)
                Observer->GrantRadio();
            if (!Observer->bDroneReady && Now - Observer->RadioEarnedAt >= 3.)
                Observer->GrantDrone();
        }
    }
#endif
    if (State->Phase == ETriggerMatchPhase::Playing) CheckMatchEnd();
    if (State->Phase == ETriggerMatchPhase::Results)
    {
        if (Now < State->PhaseEndsAt)
        {
            for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
            {
                const auto* Player = Cast<ATriggerCombatController>(It->Get());
                if (!Player || !Player->HasRequestedLobbyReturn()) return;
            }
        }
        Returning = true;
        // The lobby restores bot slots from MatchBots. AI controllers with PlayerStates
        // otherwise travel alongside humans and occupy an extra player slot each.
        for (TActorIterator<ATriggerBotController> It(GetWorld()); It; ++It)
            It->Destroy();

        // Relative travel preserves the listening port used by connected clients.
        GetWorld()->ServerTravel(FString::Printf(TEXT("/Game/Game/Maps/Trigger_Menu?game=/Script/Study02.TriggerMenuMode?Arena=%d?Bots=%d?MatchSeconds=%d?KillLimit=%d?Capacity=%d%s"),UGameplayStatics::GetIntOption(OptionsString,TEXT("Arena"),0),MatchBots,FMath::RoundToInt(MatchSeconds),State->KillLimit,UGameplayStatics::GetIntOption(OptionsString,TEXT("Capacity"),6),GetNetMode()==NM_ListenServer ? TEXT("?listen") : TEXT("?LocalRoom")),false);
    }
}

AActor* ATriggerCombatMode::ChoosePlayerStart_Implementation(AController* Player)
{
    auto* Area = ATriggerCombatArea::Find(GetWorld());
    if (!Area) return Super::ChoosePlayerStart_Implementation(Player);
    const auto* PawnType = GetDefaultPawnClassForController(Player);
    const auto* DefaultCharacter = PawnType ? Cast<ACharacter>(PawnType->GetDefaultObject()) : nullptr;
    if (!DefaultCharacter) return Super::ChoosePlayerStart_Implementation(Player);
    const auto* Capsule = DefaultCharacter->GetCapsuleComponent();
    const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
    APlayerStart* Best = nullptr;
    float BestScore = -FLT_MAX;
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        const FVector Position=It->GetActorLocation();
        if (!It->ActorHasTag(TEXT("ArenaSpawn")) || !Area->ContainsLocation(Position)) continue;
        if (GetWorld()->OverlapBlockingTestByProfile(Position,FQuat::Identity,TEXT("Pawn"),Shape)) continue;
        float Nearest = 100000.f;
        bool Exposed = false;
        for (TActorIterator<ARifleViewCharacter> Enemy(GetWorld()); Enemy; ++Enemy)
        {
            if (Enemy->Health<=0 || !Enemy->GetController() || Enemy->GetController()==Player) continue;
            const float Distance=FVector::Dist(Position,Enemy->GetActorLocation());
            Nearest=FMath::Min(Nearest,Distance);
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaSpawnSight),true,*Enemy);
            FHitResult Hit;
            if (Distance<8000 && !GetWorld()->LineTraceSingleByChannel(Hit,Enemy->GetPawnViewLocation(),Position,ECC_Visibility,Query)) Exposed=true;
        }
        const float Score=Nearest-(Exposed?6000.f:0.f)+FMath::FRandRange(0.f,150.f);
        if (Score>BestScore) { BestScore=Score; Best=*It; }
    }
    // No clear capsule means retry later instead of spawning inside another player or wall.
    return Best;
}
void ATriggerCombatMode::CheckMatchEnd()
{
    auto* State = GetGameState<ATriggerMatchState>();
    if (!State || State->Phase != ETriggerMatchPhase::Playing) return;
    int32 TopKills = 0;
    for (const APlayerState* Player : State->PlayerArray)
        if (IsValid(Player)) TopKills = FMath::Max(TopKills,FMath::RoundToInt(Player->GetScore()));
    if (!ATriggerMatchState::ShouldFinish(TopKills,State->KillLimit,State->PhaseEndsAt-State->GetServerWorldTimeSeconds())) return;
    State->Results.Reset();
    for (const APlayerState* Player : State->PlayerArray)
    {
        if (!IsValid(Player) || Player->IsOnlyASpectator()) continue;
        FTriggerResult Row;
        Row.Name = Player->GetPlayerName(); Row.PlayerId = Player->GetPlayerId();
        Row.Kills = FMath::RoundToInt(Player->GetScore());
        if (const auto* P = Cast<ATriggerPlayerState>(Player)) Row.Deaths = P->Deaths;
        State->Results.Add(Row);
    }
    State->Results.Sort([](const FTriggerResult& A,const FTriggerResult& B) { return A.Kills != B.Kills ? A.Kills > B.Kills : A.PlayerId < B.PlayerId; });
    State->Phase = ETriggerMatchPhase::Results;
    State->PhaseEndsAt = State->GetServerWorldTimeSeconds() + 15;
    State->ForceNetUpdate();
}
void ATriggerCombatController::ServerCombatLoaded_Implementation()
{
    bCombatLoaded = true;
}

void ATriggerCombatController::Tick(float Dt)
{
    Super::Tick(Dt);
    const auto* State = GetWorld()->GetGameState<ATriggerMatchState>();
    if (!State) return;
    if (IsLocalController())
    {
        auto* Session = GetGameInstance()->GetSubsystem<UTriggerSessions>();
        if (State->Phase == ETriggerMatchPhase::WaitingForPlayers)
        {
            Session->ShowCombatLoading(State->LoadingPlayers, FCString::Atoi(GetWorld()->URL.GetOption(TEXT("Arena="),TEXT("0"))));
            // Start in the destination world so blocked map travel cannot consume the viewing time.
            if (LoadingReadyAt == 0.) LoadingReadyAt = FPlatformTime::Seconds() + 3.;
        }
        else
            Session->HideCombatLoading();
        const auto* Fighter = Cast<ARifleViewCharacter>(GetPawn());
        if (!bCombatLoaded && State->Phase == ETriggerMatchPhase::WaitingForPlayers &&
            FPlatformTime::Seconds() >= LoadingReadyAt &&
            Fighter && Fighter->HasActorBegunPlay() && Fighter->IsLocallyControlled() &&
            GetWorld()->HasBegunPlay() && !GetWorld()->IsVisibilityRequestPending())
        {
            bCombatLoaded = true;
            ServerCombatLoaded();
        }
        // Replication may deliver the old corpse's camera update after possession of the replacement pawn.
        const auto* ViewedBody = Cast<ARifleViewCharacter>(GetViewTarget());
        if (Fighter && Fighter->Health>0 && !Fighter->PilotDrone && ViewedBody && ViewedBody!=Fighter && ViewedBody->Health<=0)
            SetViewTarget(GetPawn());
        int32 Seconds = INDEX_NONE;
        if (Fighter && Fighter->OutOfBoundsDeadline > 0)
            Seconds = FMath::Max(0,FMath::CeilToInt(Fighter->OutOfBoundsDeadline-State->GetServerWorldTimeSeconds()));
        if (Seconds >= 0 && Seconds <= 4 && Seconds != LastSignalSecond)
            GetGameInstance()->GetSubsystem<UTriggerSessions>()->PlayMenuTone(1.2f);
        LastSignalSecond = Seconds;
    }
    if (IsLocalController() && State->Phase == ETriggerMatchPhase::Results && !ResultsMenu && State->Results.Num()) ShowResults();
}
void ATriggerCombatController::ServerRequestLobbyReturn_Implementation()
{
    const auto* State = GetWorld()->GetGameState<ATriggerMatchState>();
    if (State && State->Phase == ETriggerMatchPhase::Results) bReturnRequested = true;
}

void ATriggerCombatController::ShowResults()
{
    const auto* State = GetWorld()->GetGameState<ATriggerMatchState>();
    if (!State) return;
    if (ExitMenu) ToggleMenu();
    auto Text = [](const FString& Value,int32 Size,FLinearColor Color=FLinearColor(.9f,.86f,.77f))
    { return SNew(STextBlock).Text(FText::FromString(Value)).Font(TriggerMenuStyle::Font(Size)).ColorAndOpacity(Color); };
    TSharedPtr<SVerticalBox> Rows;
    ResultsMenu = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(0.015f,.018f,.02f,.92f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(850)[SAssignNew(Rows,SVerticalBox)]];
    Rows->AddSlot().AutoHeight().Padding(0,0,0,18)[Text(TEXT("경기 종료"),36)];
    Rows->AddSlot().AutoHeight().Padding(0,0,0,20)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(.18f)[Text(TEXT("순위"),16)]
        +SHorizontalBox::Slot().FillWidth(.62f)[Text(TEXT("플레이어"),16)]
        +SHorizontalBox::Slot().FillWidth(.2f).HAlign(HAlign_Right)[Text(TEXT("킬 / 데스"),16)]];
    int32 Rank = 1;
    for (int32 I=0; I<State->Results.Num(); ++I)
    {
        const auto& Row = State->Results[I];
        if (I && Row.Kills != State->Results[I-1].Kills) Rank = I+1;
        const FLinearColor Color = PlayerState && PlayerState->GetPlayerId()==Row.PlayerId ? FLinearColor(.95f,.57f,.12f) : FLinearColor(.9f,.86f,.77f);
        Rows->AddSlot().AutoHeight().Padding(0,10)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.18f)[Text(FString::Printf(TEXT("#%d"),Rank),22,Color)]
            +SHorizontalBox::Slot().FillWidth(.62f)[Text(Row.Name,22,Color)]
            +SHorizontalBox::Slot().FillWidth(.2f).HAlign(HAlign_Right)[Text(FString::Printf(TEXT("%d / %d"),Row.Kills,Row.Deaths),22,Color)]];
    }
    TWeakObjectPtr<ATriggerMatchState> WeakState(GetWorld()->GetGameState<ATriggerMatchState>());
    Rows->AddSlot().AutoHeight().Padding(0,30,0,0)[SNew(STextBlock).Font(TriggerMenuStyle::Font(18)).ColorAndOpacity(FLinearColor(.95f,.57f,.12f))
        .Text_Lambda([WeakState] { return FText::FromString(FString::Printf(TEXT("%d초 후 모두 로비로 돌아갑니다."),WeakState.IsValid()?WeakState->SecondsLeft():0)); })];
    Rows->AddSlot().AutoHeight().Padding(0,14,0,0)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,10,0)[SNew(SButton)
            .ButtonStyle(&TriggerMenuStyle::Button()).ContentPadding(FMargin(14,8))
            .IsEnabled_Lambda([this]{return !bReturnRequested;})
            .OnClicked_Lambda([this]{bReturnRequested=true; ServerRequestLobbyReturn(); return FReply::Handled();})
            [SNew(STextBlock).Font(TriggerMenuStyle::Font(17)).Text_Lambda([this]{
                return FText::FromString(bReturnRequested ? TEXT("다른 플레이어 대기 중") : TEXT("대기실로 돌아가기"));})]]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SButton)
            .ButtonStyle(&TriggerMenuStyle::Button()).ContentPadding(FMargin(14,8))
            .OnClicked_Lambda([this]{GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave(); return FReply::Handled();})
            [Text(TEXT("로비로 나가기"),17)]]];
    if (GetNetMode()==NM_ListenServer)
        Rows->AddSlot().AutoHeight().Padding(0,6)[Text(TEXT("방장이 로비로 나가면 방이 종료됩니다."),14)];
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(ResultsMenu.ToSharedRef(),110);
    UGameplayStatics::SpawnSound2D(this, ResultsMusic, .55f);
    SetInputMode(FInputModeUIOnly()); bShowMouseCursor=true;
}
void ATriggerBotController::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* Self = Cast<ARifleViewCharacter>(GetPawn());
    if (!HasAuthority() || !Self || Self->Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld()))
    {
        AimTarget.Reset();
        if (GetMoveStatus() != EPathFollowingStatus::Idle) StopMovement();
        NextStep = 0;
        SearchUntil = 0;
        LastHeardShot = GetWorld()->GetTimeSeconds();
        return;
    }
    const float Now = GetWorld()->GetTimeSeconds();
    const FVector Origin = Self->GetActorLocation();
    if (Now >= NextThink)
    {
        NextThink = Now + .13f;
        ARifleViewCharacter* Target = nullptr;
        const FRifleShotPing* Heard = nullptr;
        double Best = FMath::Square(5000.);
        for (TActorIterator<ARifleViewCharacter> It(GetWorld()); It; ++It)
        {
            if (*It == Self || It->Health <= 0 || !It->GetController() || It->ProtectionEndsAt > Now) continue;
            const FRifleShotPing& Shot = It->LastShotPing;
            if (Shot.ServerTime > LastHeardShot && Now-Shot.ServerTime < 1.2 &&
                FVector::DistSquared(Origin,Shot.Location) < FMath::Square(2400.f) &&
                (!Heard || Shot.ServerTime > Heard->ServerTime))
                Heard = &Shot;
            const FVector Offset = It->GetActorLocation() - Origin;
            const double Distance = Offset.SizeSquared();
            if (Distance > FMath::Square(5000.)) continue;
            if (Distance > FMath::Square(350.) && FVector::DotProduct(Self->GetActorForwardVector(), Offset.GetSafeNormal2D()) < .25f) continue;
            const double Priority = Distance * (*It == AimTarget.Get() ? .65 : 1.);
            if (Priority < Best && LineOfSightTo(*It))
            {
                Best = Priority;
                Target = *It;
            }
        }
        bool NewGoal = AimTarget.Get() != Target;
        if (NewGoal)
        {
            AimTarget = Target;
            NextShot = Now + FMath::FRandRange(.35f,.7f);
            BurstRemaining = 0;
            NextStep = Now;
        }
        if (Heard)
        {
            LastHeardShot = Heard->ServerTime;
            if (!Target)
            {
                NewGoal |= Now >= SearchUntil || FVector::DistSquared2D(SearchLocation,Heard->Location) > FMath::Square(150.f);
                SearchLocation = Heard->Location;
                SearchUntil = Now + 2.f;
            }
        }
        const bool ShouldAim = Target && !Self->bReloading && Self->MagazineAmmo > 0;
        // Start on long path segments and ease back to normal speed before the next turn.
        const bool ShouldSprint = !Target && !Self->bReloading && Self->MagazineAmmo >= 12 &&
            Self->GetCharacterMovement()->IsMovingOnGround() && GetMoveStatus() == EPathFollowingStatus::Moving &&
            FVector::DistSquared2D(Origin,GetPathFollowingComponent()->GetCurrentTargetLocation()) >
                FMath::Square(Self->bSprinting ? 300.f : 700.f);
        if (ShouldAim != Self->bAiming || ShouldSprint != Self->bSprinting)
            Self->ServerSetStance(ShouldAim,ShouldSprint);
        if (Target)
        {
            SearchUntil = Now + 3.f;
            SearchLocation = Target->GetActorLocation();
            const FRotator Aim = (Target->GetActorLocation() - Self->GetPawnViewLocation()).Rotation();
            if (Self->MagazineAmmo == 0) Self->Reload();
            else if (!Self->bReloading && Now >= NextShot && FMath::Abs(FMath::FindDeltaAngleDegrees(Self->GetActorRotation().Yaw,Aim.Yaw)) < 6.f)
            {
                if (!BurstRemaining) BurstRemaining = FMath::RandRange(2,4);
                SetControlRotation(Aim + FRotator(FMath::FRandRange(-1.1f,1.1f),FMath::FRandRange(-1.5f,1.5f),0));
                Self->Fire();
                NextShot = Now + (--BurstRemaining ? .13f : FMath::FRandRange(.45f,.95f));
            }
        }
        else if (Self->MagazineAmmo < 12 && !Self->bReloading)
            Self->Reload();
        const bool Moving = GetMoveStatus() == EPathFollowingStatus::Moving;
        if (NewGoal || (Now >= NextStep && (Target || !Moving)))
        {
            NextStep = Now + (Target ? FMath::FRandRange(1.2f,2.f) : .6f);
            FVector Goal = SearchLocation;
            if (Target)
            {
                const FVector Toward = (SearchLocation-Origin).GetSafeNormal2D();
                const FVector Side(-Toward.Y,Toward.X,0);
                const bool Retreat = Self->bReloading || Self->Health < Self->MaxHealth*.4f ||
                    FVector::DistSquared2D(Origin,SearchLocation) < FMath::Square(550.f);
                const float Advance = Retreat ? -1.f :
                    (FVector::DistSquared2D(Origin,SearchLocation) > FMath::Square(1800.f) ? 1.f : .12f);
                Goal = Origin + (Toward*Advance + Side*(FMath::RandBool() ? .8f : -.8f)).GetSafeNormal2D()*550.f;
            }
            else if (Now >= SearchUntil || FVector::DistSquared2D(Origin,Goal) < FMath::Square(100.f))
            {
                FNavLocation Patrol;
                auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
                if (!Nav || !Nav->GetRandomReachablePointInRadius(Origin,1800.f,Patrol)) return;
                Goal = Patrol.Location;
            }
            const auto* Area = ATriggerCombatArea::Find(GetWorld());
            if (!Area || Area->ContainsLocation(Goal))
            {
                FAIMoveRequest Request(Goal);
                Request.SetAcceptanceRadius(35.f);
                Request.SetUsePathfinding(true);
                Request.SetAllowPartialPath(false);
                Request.SetCanStrafe(true);
                FNavPathSharedPtr Route;
                MoveTo(Request,&Route);
                if (Area && Route && Route->GetPathPoints().ContainsByPredicate(
                    [Area](const FNavPathPoint& Point){ return !Area->ContainsLocation(Point.Location); }))
                    StopMovement();
            }
        }
    }
    const FVector Look = AimTarget.IsValid() ? SearchLocation-Self->GetPawnViewLocation() : Self->GetVelocity().GetSafeNormal2D();
    if (!Look.IsNearlyZero())
    {
        const FRotator Facing = FMath::RInterpConstantTo(Self->GetActorRotation(), FRotator(0,Look.Rotation().Yaw,0), Dt, 220.f);
        Self->SetActorRotation(Facing);
        SetControlRotation(FRotator(Look.Rotation().Pitch,Facing.Yaw,0));
    }

}
