#include "TriggerMenu.h"
#include "TriggerMenuWidget.h"
#include "TriggerMenuStyle.h"
#include "TriggerMatch.h"
#include "TriggerCombatArea.h"
#include "Components/CapsuleComponent.h"
#include "RifleViewCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Framework/Application/SlateApplication.h"
#include "NavigationSystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Components/InputComponent.h"

void ATriggerPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATriggerPlayerState, Ready);
    DOREPLIFETIME(ATriggerPlayerState, Host);
    DOREPLIFETIME(ATriggerPlayerState, Deaths);
}
void ATriggerLobbyState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATriggerLobbyState, RoomName);
    DOREPLIFETIME(ATriggerLobbyState, Bots);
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
    State->Bots = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("Bots"),0),0,5);
    Session->Advertise(State->Bots, false);
}
void ATriggerMenuMode::PostLogin(APlayerController* Player)
{
    Super::PostLogin(Player);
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
    if (State && (State->Starting || GetNumPlayers() + State->Bots >= 6)) Error = TEXT("Room full or starting");
}
bool ATriggerMenuController::IsRoom() const { return GetNetMode() != NM_Standalone; }
void ATriggerMenuController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    bAutoManageActiveCameraTarget = false;
    bShowMouseCursor = true;
    auto* Session = GetGameInstance()->GetSubsystem<UTriggerSessions>();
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
    if (PlayerState) PlayerState->SetPlayerName(UTriggerSessions::CleanName(Name,TEXT("PLAYER")));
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
    State->Bots = FMath::Clamp(State->Bots + Delta, 0, 6 - State->PlayerArray.Num());
    State->ForceNetUpdate();
    GetGameInstance()->GetSubsystem<UTriggerSessions>()->Advertise(State->Bots, false);
}
void ATriggerMenuController::ServerStart_Implementation()
{
    auto* State = GetWorld()->GetGameState<ATriggerLobbyState>();
    auto* P = GetPlayerState<ATriggerPlayerState>();
    if (!State || !P || !P->Host || !State->CanStart()) return;
    State->Starting = true;
    GetGameInstance()->GetSubsystem<UTriggerSessions>()->Advertise(State->Bots, true);
    GetWorld()->ServerTravel(FString::Printf(TEXT("/Game/Game/Maps/PostApo_Rifle_Test?game=/Script/Study02.TriggerCombatMode?Bots=%d"), State->Bots));
}
void ATriggerMenuController::MenuAction(const FString& Action)
{
    auto* S = GetGameInstance()->GetSubsystem<UTriggerSessions>();
    if (Action == TEXT("browse")) { ShowPage(1); S->Search(); }
    else if (Action == TEXT("host")) S->Host(S->RoomName);
    else if (Action == TEXT("ready")) ServerReady();
    else if (Action == TEXT("bot")) ServerBots(1);
    else if (Action == TEXT("start")) ServerStart();
    else if (Action == TEXT("leave")) S->Leave();
    else if (Action == TEXT("join")) S->Join(0);
}
ATriggerCombatMode::ATriggerCombatMode()
{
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
    if (GetNumPlayers()+Bots>=6) Error=TEXT("Room full");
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
    if (PlayerState) PlayerState->SetPlayerName(UTriggerSessions::CleanName(Name,TEXT("PLAYER")));
}
void ATriggerCombatController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&ATriggerCombatController::ToggleMenu);
}
void ATriggerCombatController::ToggleMenu()
{
    if (ResultsMenu) return;
    if (ExitMenu)
    {
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(ExitMenu.ToSharedRef());
        ExitMenu.Reset();
        SetInputMode(FInputModeGameOnly());
        bShowMouseCursor=false;
        SetIgnoreMoveInput(false); SetIgnoreLookInput(false);
        return;
    }
    TWeakObjectPtr<ATriggerCombatController> Weak(this);
    ExitMenu=SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0,0,0,.65f))
        .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(20)[SNew(SBox).WidthOverride(480)[SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(8)[SNew(STextBlock).Font(TriggerMenuStyle::Font(18)).ColorAndOpacity(FLinearColor::White).Text(FText::FromString(TEXT("게임은 계속 진행됩니다.")))]
        +SVerticalBox::Slot().AutoHeight().Padding(8)[SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button(true)).ContentPadding(16).OnClicked_Lambda([Weak]{if(Weak.IsValid())Weak->ToggleMenu();return FReply::Handled();})[SNew(STextBlock).Font(TriggerMenuStyle::Font(18)).Text(FText::FromString(TEXT("계속하기")))]]
        +SVerticalBox::Slot().AutoHeight().Padding(8)[SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button(true)).ContentPadding(16).OnClicked_Lambda([Weak]{if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave();return FReply::Handled();})[SNew(STextBlock).Font(TriggerMenuStyle::Font(16)).Text(FText::FromString(TEXT("방 나가기 · 방장이 나가면 게임 종료")))]]
    ]];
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
    State->PhaseEndsAt = State->GetServerWorldTimeSeconds() + 3;
    State->KillLimit = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("KillLimit"),30),1,100);
    MatchSeconds = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("MatchSeconds"),600),10,3600);
    MatchBots = FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString, TEXT("Bots"), 0),0,5);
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
ATriggerBotController::ATriggerBotController() { bWantsPlayerState=true; PrimaryActorTick.bCanEverTick=true; }
void ATriggerCombatMode::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State = GetGameState<ATriggerMatchState>();
    if (!State || Returning) return;
    if (CombatArea)
        for (TActorIterator<ARifleViewCharacter> It(GetWorld()); It; ++It)
            if (It->GetController()) It->UpdateCombatArea(CombatArea->ContainsLocation(It->GetActorLocation()));
    const double Now = State->GetServerWorldTimeSeconds();
    if (State->Phase == ETriggerMatchPhase::Countdown && Now >= State->PhaseEndsAt)
    {
        State->Phase = ETriggerMatchPhase::Playing;
        State->PhaseEndsAt = Now + MatchSeconds;
        State->ForceNetUpdate();
    }
    if (State->Phase == ETriggerMatchPhase::Playing) CheckMatchEnd();
    if (State->Phase == ETriggerMatchPhase::Results && Now >= State->PhaseEndsAt)
    {
        Returning = true;
        // Relative travel preserves the listening port used by connected clients.
        GetWorld()->ServerTravel(FString::Printf(TEXT("/Game/Game/Maps/Trigger_Menu?game=/Script/Study02.TriggerMenuMode?Bots=%d%s"),MatchBots,GetNetMode()==NM_ListenServer ? TEXT("?listen") : TEXT("")),false);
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
void ATriggerCombatController::Tick(float Dt)
{
    Super::Tick(Dt);
    const auto* State = GetWorld()->GetGameState<ATriggerMatchState>();
    if (!State) return;
    if (IsLocalController())
    {
        const auto* Fighter = Cast<ARifleViewCharacter>(GetPawn());
        int32 Seconds = INDEX_NONE;
        if (Fighter && Fighter->OutOfBoundsDeadline > 0)
            Seconds = FMath::Max(0,FMath::CeilToInt(Fighter->OutOfBoundsDeadline-State->GetServerWorldTimeSeconds()));
        if (Seconds >= 0 && Seconds <= 4 && Seconds != LastSignalSecond)
            GetGameInstance()->GetSubsystem<UTriggerSessions>()->PlayMenuTone(1.2f);
        LastSignalSecond = Seconds;
    }
    if (IsLocalController() && State->Phase == ETriggerMatchPhase::Results && !ResultsMenu && State->Results.Num()) ShowResults();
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
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(ResultsMenu.ToSharedRef(),110);
    SetInputMode(FInputModeUIOnly()); bShowMouseCursor=true;
}
void ATriggerBotController::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* Self = Cast<ARifleViewCharacter>(GetPawn());
    if (!HasAuthority() || !Self || Self->Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld()))
    {
        AimTarget.Reset();
        WalkDirection = FVector::ZeroVector;
        NextStep = 0;
        return;
    }
    const float Now = GetWorld()->GetTimeSeconds();
    const FVector Origin = Self->GetActorLocation();
    if (Now >= NextThink)
    {
        NextThink = Now + .13f;
        ARifleViewCharacter* Target = nullptr;
        double Best = FMath::Square(5000.);
        for (TActorIterator<ARifleViewCharacter> It(GetWorld()); It; ++It)
        {
            if (*It == Self || It->Health <= 0 || !It->GetController() || It->ProtectionEndsAt > Now) continue;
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
        if (AimTarget.Get() != Target)
        {
            AimTarget = Target;
            NextShot = Now + FMath::FRandRange(.35f,.7f);
            BurstRemaining = 0;
            NextStep = Now;
        }
        if (Target)
        {
            const FRotator Aim = (Target->GetActorLocation() - Self->GetPawnViewLocation()).Rotation();
            const FRotator Facing = FMath::RInterpConstantTo(Self->GetActorRotation(), FRotator(0,Aim.Yaw,0), .13f, 200.f);
            Self->SetActorRotation(Facing);
            SetControlRotation(Facing);
            if (Self->MagazineAmmo == 0) Self->Reload();
            else if (!Self->bReloading && Now >= NextShot && FMath::Abs(FMath::FindDeltaAngleDegrees(Facing.Yaw,Aim.Yaw)) < 6.f)
            {
                if (!BurstRemaining) BurstRemaining = FMath::RandRange(2,4);
                SetControlRotation(Aim + FRotator(FMath::FRandRange(-1.1f,1.1f),FMath::FRandRange(-1.5f,1.5f),0));
                Self->Fire();
                NextShot = Now + (--BurstRemaining ? .13f : FMath::FRandRange(.45f,.95f));
            }
        }
        if (Now >= NextStep)
        {
            NextStep = Now + FMath::FRandRange(.8f,1.6f);
            const float Turn = Target ? (FMath::RandBool() ? 90.f : -90.f) : FMath::FRandRange(-85.f,85.f);
            WalkDirection = Self->GetActorForwardVector().RotateAngleAxis(Turn,FVector::UpVector);
            if (!Target) Self->SetActorRotation(WalkDirection.Rotation());
        }
        const FVector Ahead = Origin + WalkDirection * 130.f;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BotStep),false,Self);
        FHitResult Ground;
        const bool bBlocked = GetWorld()->LineTraceTestByChannel(Origin,Ahead,ECC_Visibility,Query);
        const auto* Area = ATriggerCombatArea::Find(GetWorld());
        if (bBlocked || !GetWorld()->LineTraceSingleByChannel(Ground,Ahead,Ahead-FVector(0,0,155),ECC_Visibility,Query)
            || !Self->GetCharacterMovement()->IsWalkable(Ground)
            || (Area && !Area->ContainsLocation(Ahead)))
        {
            WalkDirection = FVector::ZeroVector;
            NextStep = Now;
        }
    }
    Self->AddMovementInput(WalkDirection, AimTarget.IsValid() ? .55f : .7f);
}
