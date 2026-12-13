// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "TriggerMenuWidget.h"
#include "TriggerMenuStyle.h"
#include "TriggerMenu.h"
#include "TriggerMatch.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "OnlineSessionSettings.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Misc/ConfigCacheIni.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Styling/CoreStyle.h"
#include "Kismet/KismetSystemLibrary.h"

#include "Brushes/SlateImageBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/SlateStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"

static const FSlateBrush* Art(const TCHAR* Name)
{
    static const TSharedRef<FSlateStyleSet> Style = []
    {
        auto Set = MakeShared<FSlateStyleSet>("GoldenRadio");
        const FString Root = FPaths::ProjectContentDir() / TEXT("Slate/GoldenRadio");
        for (const TCHAR* Key : {TEXT("ConsoleKey"), TEXT("OutpostDesk"), TEXT("LobbyConsole"), TEXT("KeyStart"), TEXT("KeySettings"), TEXT("KeyLeave"), TEXT("KeyReady"), TEXT("KeyUnready"), TEXT("BadgeHost"), TEXT("BadgePlayer"), TEXT("BadgeBot"), TEXT("BadgeEmpty"), TEXT("BotAddKey"), TEXT("BotRemoveKey"), TEXT("RosterPlate"), TEXT("BG_Wasteland"), TEXT("BG_Title"), TEXT("BG_Rooms"), TEXT("BG_Lobby"), TEXT("Title_Wordmark"),
             TEXT("Menu_Wordmark"), TEXT("Lobby_Wordmark"), TEXT("Reticle"), TEXT("Post_Apo"), TEXT("Player"),
             TEXT("Bot_Remove"), TEXT("Add"), TEXT("Back"), TEXT("Refresh"), TEXT("Leave"), TEXT("Play"),
             TEXT("Title_Focus"), TEXT("Neutral"), TEXT("Selected_Amber"), TEXT("Selected_Blue"), TEXT("Divider")})
        {
            const FString Path = Root / (FString(Key) + TEXT(".png"));
            Set->Set(Key, new FSlateImageBrush(Path, FVector2D(64,64)));
        }
        for (const auto& Arena : GetDefault<ATriggerLobbyState>()->Arenas)
            if (!Set->GetOptionalBrush(*Arena.Preview,nullptr,nullptr))
                Set->Set(*Arena.Preview,new FSlateImageBrush(Root/(Arena.Preview+TEXT(".png")),FVector2D(64,64)));
        FSlateApplication::Get().GetRenderer()->LoadStyleResources(*Set);
        return Set;
    }();
    return Style->GetBrush(Name);
}
static const FButtonStyle& ConsoleHover()
{
    static const FButtonStyle Style=FButtonStyle(TriggerMenuStyle::Button())
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(.65f,.36f,.09f,.20f),2.f,FLinearColor(1.f,.68f,.28f),2.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.45f,.24f,.06f,.35f),2.f,FLinearColor(.9f,.53f,.17f),2.f))
        .SetNormalForeground(FLinearColor::White)
        .SetHoveredForeground(FLinearColor(1.35f,1.23f,1.08f))
        .SetPressedForeground(FLinearColor(.82f,.75f,.65f));
    return Style;
}
static const FButtonStyle& SelectedRoomStyle()
{
    static const FButtonStyle Style=FButtonStyle(TriggerMenuStyle::Button())
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(.26f,.17f,.055f,.72f),1.f,FLinearColor(.74f,.47f,.17f),1.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(.36f,.23f,.07f,.84f),1.f,FLinearColor(.95f,.62f,.22f),1.f));
    return Style;
}
static TSharedRef<SWidget> Picture(const TCHAR* Name, float Width, float Height, FSlateColor Tint=FLinearColor::White)
{
    return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
        [SNew(SImage).Image(Art(Name)).ColorAndOpacity(Tint).Visibility(EVisibility::HitTestInvisible)];
}
static const FLinearColor Ivory(.95f,.95f,.94f), Amber(.9f,.53f,.17f);
static TSharedRef<STextBlock> Label(const FString& Text, int32 Size=18, FLinearColor Color=Ivory, bool Bold=false)
{
    return SNew(STextBlock).Text(FText::FromString(Text)).Font(TriggerMenuStyle::MenuFont(Size,Bold)).ColorAndOpacity(Color)
        .ShadowOffset(FVector2D(1,1)).ShadowColorAndOpacity(FLinearColor(0,0,0,.55f));
}
static TSharedRef<SWidget> Button(const FString& Text, TFunction<void()> Action, bool Enabled=true, int32 Size=16, const TCHAR* Icon=nullptr)
{
    TSharedRef<SHorizontalBox> Content = SNew(SHorizontalBox);
    if (Icon) Content->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[Picture(Icon,18,18)];
    Content->AddSlot().AutoWidth().VAlign(VAlign_Center)[Label(Text,Size)];
    return SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button()).HAlign(HAlign_Left).ContentPadding(FMargin(14,10)).IsEnabled(Enabled)
        .OnClicked_Lambda([Action] { Action(); return FReply::Handled(); })[Content];
}
static TSharedRef<SWidget> RadioPanel(TSharedRef<SWidget> Content)
{
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SImage).Image(Art(TEXT("RosterPlate"))).Visibility(EVisibility::HitTestInvisible)]
        +SOverlay::Slot().Padding(36,28)[Content];
}

static TSharedRef<SWidget> RadioKey(const FString& Caption,TFunction<void()> Action,TAttribute<bool> Enabled=true)
{
    return SNew(SBox).WidthOverride(152).HeightOverride(46)[SNew(SButton).ButtonStyle(&ConsoleHover())
        .ContentPadding(2).HAlign(HAlign_Fill).VAlign(VAlign_Fill).Cursor(EMouseCursor::Hand).IsEnabled(Enabled)
        .OnClicked_Lambda([Action]{Action();return FReply::Handled();})[SNew(SOverlay)
            +SOverlay::Slot()[SNew(SImage).Image(Art(TEXT("ConsoleKey"))).ColorAndOpacity(FSlateColor::UseForeground())]
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(STextBlock)
                .Font(TriggerMenuStyle::MenuFont(18,true)).ColorAndOpacity(FLinearColor(.025f,.018f,.01f)).Text(FText::FromString(Caption))]]];
}

static TSharedRef<SWidget> SettingsHeader(TFunction<void()> GoBack)
{
    return SNew(SOverlay)
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Label(TEXT("설정"),30)]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[Button(TEXT("뒤로"),MoveTemp(GoBack),true,16,TEXT("Back"))];
}

static TSharedRef<SWidget> Line()
{
    return SNew(SBox).HeightOverride(1)[SNew(SImage).Image(Art(TEXT("Divider")))];
}
void STriggerMenu::Construct(const FArguments&, ATriggerMenuController* Owner) { PC=Owner; Build(); }

static TSharedRef<SWidget> SensitivityControl(UTriggerSessions* Settings)
{
    const TWeakObjectPtr<UTriggerSessions> Weak(Settings);
    const auto Save = []{ GConfig->Flush(false, GGameUserSettingsIni); };
    return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("마우스 감도"),18)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(18,true)).ColorAndOpacity(Amber)
                .Text_Lambda([Weak]{return FText::FromString(FString::Printf(TEXT("%.2f×"),Weak.IsValid()?Weak->MouseSensitivity:1.f));})]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,10)[SNew(SSlider).MinValue(UTriggerSessions::MinMouseSensitivity).MaxValue(UTriggerSessions::MaxMouseSensitivity).StepSize(.01f)
            .SliderBarColor(Ivory).SliderHandleColor(Amber)
            .Value_Lambda([Weak]{return Weak.IsValid()?Weak->MouseSensitivity:1.f;})
            .OnValueChanged_Lambda([Weak](float V){if(Weak.IsValid()) Weak->SetMouseSensitivity(V);})
            .OnMouseCaptureEnd_Lambda(Save).OnControllerCaptureEnd_Lambda(Save)]
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Button(TEXT("기본값 복원"),[Weak,Save]{
            if(Weak.IsValid()){Weak->SetMouseSensitivity(1.f); Save();}
        },true,14)]
    ;
}

static TSharedRef<SWidget> GraphicsQualityControl()
{
    const TCHAR* Names[] = {TEXT("낮음"), TEXT("보통"), TEXT("높음"), TEXT("매우 높음")};
    auto* Settings = GEngine->GetGameUserSettings();
    const auto Choices = SNew(SHorizontalBox);
    for (int32 Level = 0; Level < UE_ARRAY_COUNT(Names); ++Level)
    {
        Choices->AddSlot().FillWidth(1).Padding(Level ? 6.f : 0.f,0,0,0)
            [SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button(true)).HAlign(HAlign_Center).ContentPadding(FMargin(6,9))
            .OnClicked_Lambda([Settings,Level]{
                Settings->SetOverallScalabilityLevel(Level);
                Settings->ApplyNonResolutionSettings();
                Settings->SaveSettings();
                return FReply::Handled();
            })[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(16,true)).Text(FText::FromString(Names[Level]))
                .ColorAndOpacity_Lambda([Settings,Level]{return FSlateColor(Settings->GetOverallScalabilityLevel()==Level ? Amber : Ivory);})]];
    }
    return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)[Label(TEXT("그래픽 품질"),18)]
        +SVerticalBox::Slot().AutoHeight()[Choices];
}

void STriggerCombatMenu::Construct(const FArguments&, ATriggerCombatController* Owner)
{
    PC = Owner;
    ShowPage(false);
}

void STriggerCombatMenu::ShowPage(bool Settings)
{
    if (!PC.IsValid()) return;
    const bool bChangingPage = bSettings != Settings;
    bSettings = Settings;
    auto* Session = PC->GetGameInstance()->GetSubsystem<UTriggerSessions>();
    TSharedPtr<SVerticalBox> Panel;
    ChildSlot[SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.008f,.009f,.01f,.48f))]
        +SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [SNew(SBox).WidthOverride(1280).HeightOverride(720)
            [SNew(SBox).HAlign(Settings ? HAlign_Center : HAlign_Left).VAlign(VAlign_Center).Padding(64,0)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(.023f,.021f,.017f,.96f)).Padding(FMargin(34,26))
            [SNew(SBox).WidthOverride(Settings ? 480 : 340)[SAssignNew(Panel,SVerticalBox)]]]]]]
    ];
    if (Settings)
        Panel->AddSlot().AutoHeight().Padding(0,0,0,12)[SettingsHeader([this]{ShowPage(false);})];
    else
    {
        Panel->AddSlot().AutoHeight().HAlign(HAlign_Left)[Picture(TEXT("Menu_Wordmark"),138,23)];
        Panel->AddSlot().AutoHeight().Padding(0,18,0,12)[Label(TEXT("전투 메뉴"),30)];
    }
    Panel->AddSlot().AutoHeight().Padding(0,0,0,16)[Line()];
    if (Settings)
    {
        Panel->AddSlot().AutoHeight().Padding(0,6,0,18)[SensitivityControl(Session)];
        Panel->AddSlot().AutoHeight().Padding(0,0,0,18)[GraphicsQualityControl()];
    }
    else
    {
        Panel->AddSlot().AutoHeight()[Button(TEXT("전투 복귀"),[Weak=PC]{if(Weak.IsValid()) Weak->ToggleMenu();},true,20,TEXT("Play"))];
        Panel->AddSlot().AutoHeight().Padding(0,4)[Button(TEXT("설정"),[this]{ShowPage(true);},true,18)];
#if WITH_EDITOR
        if (auto* Mode=PC->GetWorld()->GetAuthGameMode<ATriggerCombatMode>(); Mode && Mode->IsPracticeMap())
            Panel->AddSlot().AutoHeight().Padding(0,4)[Button(TEXT("경기 종료 테스트  [K]"),[Weak=MakeWeakObjectPtr(Mode)]{
                if (Weak.IsValid()) Weak->EndPracticeMatch();
            },true,18)];
#endif
        Panel->AddSlot().AutoHeight()[Button(TEXT("방 나가기"),[Weak=PC]{
            if(Weak.IsValid()) Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave();
        },true,18,TEXT("Leave"))];
        Panel->AddSlot().AutoHeight().Padding(0,18,0,0)[Label(PC->GetNetMode()==NM_ListenServer
            ? TEXT("방장이 나가면 경기가 종료됩니다.") : TEXT("메뉴를 열어도 경기는 계속됩니다."),14,Amber)];
    }
    if (bChangingPage)
        FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
}

FReply STriggerCombatMenu::OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    if (Event.GetKey()!=EKeys::Escape) return FReply::Unhandled();
    if (!Event.IsRepeat() && PC.IsValid())
    {
        if (bSettings) ShowPage(false);
        else PC->ToggleMenu();
    }
    return FReply::Handled();
}
FReply STriggerMenu::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    if (Event.GetKey()==EKeys::Escape && PC.IsValid())
    {
        if (PC->Page==2) PC->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave();
        else PC->ShowPage((PC->Page==6 || PC->Page==7) ? 2 : PC->Page>=3 ? 1 : 0);
        return FReply::Handled();
    }
    return FReply::Unhandled();
}
void STriggerMenu::Build()
{
    if (!PC.IsValid()) return;
    const int32 Page=PC->Page;
    auto* Session=PC->GetGameInstance()->GetSubsystem<UTriggerSessions>();
    Rows.Reset(); Entry.Reset(); Signature.Empty();
    TSharedPtr<SVerticalBox> Body;
    TSharedPtr<SHorizontalBox> Footer;
    TSharedPtr<SVerticalBox> Root;
    const bool Title = Page==0;
    const bool Lobby = Page==2 || Page==6 || Page==7;
    const TCHAR* Background = Title || Page==5 ? TEXT("BG_Title") : Page==2 ? TEXT("LobbyConsole") : (Lobby || Page==3 || Page==8) ? TEXT("OutpostDesk") : TEXT("BG_Rooms");
    TSharedRef<SOverlay> Layers = SNew(SOverlay).Clipping(EWidgetClipping::ClipToBounds);
    ChildSlot[Layers];
    Layers->AddSlot()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.012f,.010f,.008f)).Padding(0)
        [SNew(SScaleBox).Stretch(Page==2 ? EStretch::ScaleToFit : EStretch::ScaleToFill)[Picture(Background,1440,810)]]];
    if (Page==7)
    {
        const auto Weak=PC;
        const auto* Solid=FCoreStyle::Get().GetBrush("WhiteBrush");
        TSharedPtr<SVerticalBox> Panel;
        Layers->AddSlot()[SNew(SBorder).BorderImage(Solid).BorderBackgroundColor(FLinearColor(0,0,0,.56f))
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SBox).WidthOverride(1440).HeightOverride(810)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(644)[SNew(SOverlay)
            +SOverlay::Slot()[SNew(SImage).Image(Art(TEXT("RosterPlate")))]
            +SOverlay::Slot().Padding(38,30)[SAssignNew(Panel,SVerticalBox)]]]]]];
        Panel->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("맵 선택"),29)]
            +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("닫기"),[Weak]{if(Weak.IsValid()) Weak->ShowPage(2);})]];
        Panel->AddSlot().AutoHeight().Padding(0,10,0,16)[Line()];
        TSharedPtr<SHorizontalBox> Choices;
        Panel->AddSlot().AutoHeight()[SNew(SScrollBox).Orientation(Orient_Horizontal)+SScrollBox::Slot()[SAssignNew(Choices,SHorizontalBox)]];
        const int32 Count=FMath::Max(1,GetDefault<ATriggerLobbyState>()->Arenas.Num());
        for (int32 Index=0;Index<Count;++Index)
        {
            const auto& Arena=ATriggerLobbyState::ArenaAt(Index);
            Choices->AddSlot().AutoWidth().Padding(0,0,12,0)[SNew(SBox).WidthOverride(275).HeightOverride(157)
                [SNew(SButton).ButtonStyle(&ConsoleHover()).ContentPadding(3)
                .HAlign(HAlign_Fill).VAlign(VAlign_Fill).Cursor(EMouseCursor::Hand)
                .OnClicked_Lambda([Weak,Index]{
                    if(Weak.IsValid()){
                        const auto* P=Weak->GetPlayerState<ATriggerPlayerState>();
                        const auto* S=Weak->GetWorld()->GetGameState<ATriggerLobbyState>();
                        if(P && P->Host && S && !S->Starting) Weak->ServerSetRules(S->MatchMinutes,S->KillLimit,Index,S->Capacity);
                        Weak->ShowPage(2);
                    }
                    return FReply::Handled();
                })[SNew(SOverlay)
                +SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)[Picture(*Arena.Preview,512,288)]]
                +SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(16)[SNew(STextBlock).Text(FText::FromString(Arena.Name)).Font(TriggerMenuStyle::MenuFont(24,true)).ColorAndOpacity(Ivory).ShadowOffset(FVector2D(1,2)).ShadowColorAndOpacity(FLinearColor::Black)]]]];
        }
        Choices->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(275).HeightOverride(157)[SNew(SBorder).BorderImage(Solid)
            .BorderBackgroundColor(FLinearColor(.012f,.015f,.012f,.72f)).Padding(FMargin(18,14))
             .HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,10)[Picture(TEXT("Reticle"),24,24)]
            +SVerticalBox::Slot().AutoHeight()[Label(TEXT("맵 추가 예정"),16,FLinearColor(.64f,.61f,.50f))]]]];
        return;
    }
    if (Page==5)
    {
        TSharedPtr<SVerticalBox> Panel;
        Layers->AddSlot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [SNew(SBox).WidthOverride(1440).HeightOverride(810).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(.018f,.018f,.016f,.95f)).Padding(FMargin(36,26))
                [SNew(SBox).WidthOverride(540)[SAssignNew(Panel,SVerticalBox)]]]]];
        Panel->AddSlot().AutoHeight()[SettingsHeader([Weak=PC]{if(Weak.IsValid()) Weak->ShowPage(0);})];
        Panel->AddSlot().AutoHeight().Padding(0,16)[Line()];
        Panel->AddSlot().AutoHeight()[SensitivityControl(Session)];
        Panel->AddSlot().AutoHeight().Padding(0,16,0,22)[GraphicsQualityControl()];
        Panel->AddSlot().AutoHeight()[Line()];
        Panel->AddSlot().AutoHeight().Padding(0,12)[Label(TEXT("메뉴 최대 60 FPS"),14)];
        Panel->AddSlot().AutoHeight()[Label(TEXT("Signal to Noise (No Piano Melody) · Scott Buckley"),13)];
        Panel->AddSlot().AutoHeight()[Label(TEXT("CC BY 4.0 · www.scottbuckley.com.au"),12)];
        return;
    }
    TSharedRef<SOverlay> Brand = SNew(SOverlay);
    if (Page==6 || Page==3 || Page==8 || Page==1) Layers->AddSlot()[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(FLinearColor(0,0,0,.45f)).Visibility(EVisibility::HitTestInvisible)];
    Brand->AddSlot().VAlign(VAlign_Center)[Title ? Picture(TEXT("Post_Apo"),132,24) :
        Picture(Lobby ? TEXT("Lobby_Wordmark") : TEXT("Menu_Wordmark"),184,30)];
    Layers->AddSlot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SBox).WidthOverride(1440).HeightOverride(810)
        [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder")).Padding(Page==2?FMargin(28,25,28,10):FMargin(64,36))[
            SAssignNew(Root,SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Brand]
            +SVerticalBox::Slot().FillHeight(1).Padding(0,46)[SAssignNew(Body,SVerticalBox)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,10)[SNew(STextBlock).Visibility(Page==1 || Page==8 ? EVisibility::Collapsed : EVisibility::HitTestInvisible).Font(TriggerMenuStyle::MenuFont(14)).ColorAndOpacity(Ivory)
                .Text_Lambda([Weak=PC] { return FText::FromString(Weak.IsValid() ? Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Status : FString()); })]
            +SVerticalBox::Slot().AutoHeight().Padding(0,Page==2?0:12,0,0)[SNew(SBox).MinDesiredHeight(Page==2?72.f:0.f).VAlign(VAlign_Center)[SAssignNew(Footer,SHorizontalBox)]]
        ]]]];
    const auto Weak=PC;
    auto Navigate=[Weak](int32 P) { if(Weak.IsValid()) Weak->ShowPage(P); };
    if (Page==0)
    {
        TSharedPtr<SVerticalBox> Choices;
        Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,64,0,54)[Picture(TEXT("Title_Wordmark"),352,54)];
        Body->AddSlot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(282)[SAssignNew(Choices,SVerticalBox)]];
        static const FButtonStyle TitleStyle=FButtonStyle(TriggerMenuStyle::Button())
            .SetHovered(*Art(TEXT("Title_Focus"))).SetPressed(*Art(TEXT("Selected_Amber")));
        auto AddChoice=[&Choices](const TCHAR* Caption, TFunction<void()> Action)
        {
            Choices->AddSlot().AutoHeight().Padding(0,3)[SNew(SButton).ButtonStyle(&TitleStyle)
                .HAlign(HAlign_Left).ContentPadding(FMargin(24,9))
                .OnClicked_Lambda([Action]{Action();return FReply::Handled();})[Label(Caption,20)]];
        };
        AddChoice(TEXT("멀티플레이"),[Weak]{if(Weak.IsValid())Weak->MenuAction(TEXT("browse"));});
        AddChoice(TEXT("설정"),[Weak]{if(Weak.IsValid()) Weak->MenuAction(TEXT("settings"));});
        AddChoice(TEXT("게임 종료"),[Weak]{if(Weak.IsValid())UKismetSystemLibrary::QuitGame(Weak.Get(),Weak.Get(),EQuitPreference::Quit,false);});
        return;
    }
    if(Page==2) Footer->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(150).HeightOverride(54)[SNew(SButton).ContentPadding(3).Cursor(EMouseCursor::Hand).ButtonStyle(&ConsoleHover()).HAlign(HAlign_Fill).VAlign(VAlign_Center).OnClicked_Lambda([Weak]{if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave();return FReply::Handled();})[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[Picture(TEXT("KeyLeave"),155,53,FSlateColor::UseForeground())]]]];
    else Footer->AddSlot().AutoWidth()[Button(TEXT("뒤로"),[Navigate,Page]{Navigate(Page==6 ? 2 : Page>=3 && Page!=5 ? 1 : 0);},true,16,TEXT("Back"))];
    auto FooterDivider=[]{
        return SNew(SBox).WidthOverride(1).HeightOverride(28)[SNew(SImage)
            .Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(FLinearColor(.58f,.52f,.40f,.65f))];
    };
    if(Page==2) Footer->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6,0)[FooterDivider()];
    Footer->AddSlot().FillWidth(Page==2 ? 1.4f : 1.f)[SNew(SSpacer)];
    if (Page==1)
    {
        TSharedPtr<SVerticalBox> Table;
        Body->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[
            SNew(SBox).WidthOverride(1000).HeightOverride(430)[RadioPanel(SAssignNew(Table,SVerticalBox))]];
        Table->AddSlot().AutoHeight().Padding(0,0,0,20)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,14,0)[Picture(TEXT("BadgeHost"),30,34)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Session->UsesEOS() ? TEXT("인터넷 방 목록") : TEXT("LAN 방 목록"),28)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SButton).ButtonStyle(&ConsoleHover())
                .ContentPadding(FMargin(14,5)).Cursor(EMouseCursor::Hand).ToolTipText(FText::FromString(TEXT("닉네임 변경")))
                .OnClicked_Lambda([Navigate]{Navigate(8);return FReply::Handled();})[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[Picture(TEXT("BadgePlayer"),20,22)]
                +SHorizontalBox::Slot().AutoWidth()[SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()[Label(TEXT("호출부호 변경"),12,Amber)]
                    +SVerticalBox::Slot().AutoHeight()[SNew(SBox).MaxDesiredWidth(210)[SNew(STextBlock)
                        .Font(TriggerMenuStyle::MenuFont(17,true)).ColorAndOpacity(Ivory).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                        .Text(FText::FromString(Session->Nickname))]]]]]
            +SHorizontalBox::Slot().AutoWidth().Padding(12,0,0,0)[Button(TEXT("새로고침"),[Weak]{if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Search();},true,16,TEXT("Refresh"))]];
        Table->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.43f)[Label(TEXT("방 이름"),16)]
            +SHorizontalBox::Slot().FillWidth(.25f)[Label(TEXT("맵"),16)]
            +SHorizontalBox::Slot().FillWidth(.12f)[Label(TEXT("인원"),16)]
            +SHorizontalBox::Slot().FillWidth(.2f)[Label(TEXT("상태"),16)]];
        Table->AddSlot().AutoHeight().Padding(0,14)[Line()];
        Table->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Rows,SVerticalBox)]];
        Table->AddSlot().AutoHeight().Padding(0,10)[Line()];
        TSharedPtr<SHorizontalBox> Actions;
        Table->AddSlot().AutoHeight()[SAssignNew(Actions,SHorizontalBox)];
        if (!Session->UsesEOS()) Actions->AddSlot().AutoWidth()[Button(TEXT("IP 직접 연결"),[Navigate]{Navigate(4);})];
        Actions->AddSlot().FillWidth(1)[SNew(SSpacer)];
        Actions->AddSlot().AutoWidth().Padding(0,0,12,0)[SNew(SButton).ButtonStyle(&ConsoleHover())
            .ContentPadding(FMargin(20,8)).VAlign(VAlign_Center).Cursor(EMouseCursor::Hand)
            .OnClicked_Lambda([Navigate]{Navigate(3);return FReply::Handled();})[Label(TEXT("방 만들기"),17)]];
        Actions->AddSlot().AutoWidth()[RadioKey(TEXT("방 참가"),[this,Weak]{
            if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Join(Selected);
        },TAttribute<bool>::CreateLambda([this,Weak]{
            if(!Weak.IsValid())return false;
            const auto* S=Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>();
            if(S->Busy || !S->Results || !S->Results->SearchResults.IsValidIndex(Selected))return false;
            const auto& Room=S->Results->SearchResults[Selected].Session;
            bool Playing=false;Room.SessionSettings.Get(FName(TEXT("PLAYING")),Playing);
            return !Playing && Room.SessionSettings.NumPublicConnections-Room.NumOpenPublicConnections+
                UTriggerSessions::RoomBotCount(Room.SessionSettings)<UTriggerSessions::RoomCapacity(Room.SessionSettings);
        }))];
    }
    else if (Page==2)
    {
        auto LobbyState=[Weak]{return Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;};
        TSharedPtr<SVerticalBox> Roster;
        TSharedPtr<SVerticalBox> Map;
        Body->AddSlot().FillHeight(1)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[SNew(SBox).WidthOverride(452)
                [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(Art(TEXT("RosterPlate")))]
                +SOverlay::Slot().Padding(28,22)[SAssignNew(Roster,SVerticalBox)]]]
            +SHorizontalBox::Slot().FillWidth(1)[SNew(SSpacer)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[SNew(SBox).WidthOverride(650)[SAssignNew(Map,SVerticalBox)]]];
        Roster->AddSlot().AutoHeight()[Label(TEXT("대기실"),28)];
        Roster->AddSlot().AutoHeight().Padding(0,8,0,12)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(20,true))
                .ColorAndOpacity(Ivory).OverflowPolicy(ETextOverflowPolicy::Ellipsis).Text_Lambda([LobbyState]{
                    const auto* S=LobbyState(); return FText::FromString(S?S->RoomName:TEXT("연결 중..."));})]
            +SHorizontalBox::Slot().AutoWidth().Padding(12,0,0,0)[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(20,true))
                .ColorAndOpacity(Ivory).Text_Lambda([LobbyState]{const auto* S=LobbyState();
                    return FText::FromString(FString::Printf(TEXT("%d / %d"),S?S->PlayerArray.Num()+S->Bots:0,S?S->Capacity:6));})]];
        Roster->AddSlot().AutoHeight()[Line()];
        Roster->AddSlot().AutoHeight()[SAssignNew(Rows,SVerticalBox)];
        Map->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(280)[SNew(SButton)
            .ButtonStyle(&ConsoleHover()).ContentPadding(3).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
            .Cursor(EMouseCursor::Hand).ToolTipText(FText::FromString(TEXT("맵 선택")))
            .OnClicked_Lambda([Navigate]{Navigate(7);return FReply::Handled();})
            [SNew(SOverlay)
            +SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
                [SNew(SBox).WidthOverride(512).HeightOverride(288)[SNew(SImage).Image_Lambda([LobbyState]{
                    const auto* S=LobbyState();return Art(*ATriggerLobbyState::ArenaAt(S?S->ArenaIndex:0).Preview);})]]]
            +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(20,12)[SNew(STextBlock)
                .Font(TriggerMenuStyle::MenuFont(32,true)).ColorAndOpacity(Ivory)
                .ShadowOffset(FVector2D(1,2)).ShadowColorAndOpacity(FLinearColor::Black)
                .Text_Lambda([LobbyState]{const auto* S=LobbyState();return FText::FromString(ATriggerLobbyState::ArenaAt(S?S->ArenaIndex:0).Name);})]]]];
        Footer->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(18,true)).ColorAndOpacity(Ivory)
            .Text_Lambda([LobbyState]{const auto* S=LobbyState();return S?FText::FromString(FString::Printf(TEXT("개인전      ·      %d킬      ·      %d분"),S->KillLimit,S->MatchMinutes)):FText::GetEmpty();})];
        Footer->AddSlot().FillWidth(1)[SNew(SSpacer)];
        Footer->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,20,0)[FooterDivider()];
        Footer->AddSlot().AutoWidth().Padding(12,0,18,0)[SNew(SBox).WidthOverride(142).HeightOverride(54).Visibility_Lambda([Weak]{
            const auto* P=Weak.IsValid()?Weak->GetPlayerState<ATriggerPlayerState>():nullptr;
            const auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;
            return P && P->Host && S && !S->Starting ? EVisibility::Visible : EVisibility::Collapsed;
        })[SNew(SButton).ContentPadding(3).Cursor(EMouseCursor::Hand).ButtonStyle(&ConsoleHover()).HAlign(HAlign_Fill).VAlign(VAlign_Center)
            .OnClicked_Lambda([Navigate]{Navigate(6);return FReply::Handled();})[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[Picture(TEXT("KeySettings"),157,53,FSlateColor::UseForeground())]]]];

        Footer->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(202).HeightOverride(54)[SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center).Cursor(EMouseCursor::Hand).ButtonStyle(&ConsoleHover()).ContentPadding(3)
            .IsEnabled_Lambda([Weak]{auto* P=Weak.IsValid()?Weak->GetPlayerState<ATriggerPlayerState>():nullptr;auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;return P && S && !S->Starting && (!P->Host || S->CanStart());})
            .OnClicked_Lambda([Weak]{if(Weak.IsValid()){auto* P=Weak->GetPlayerState<ATriggerPlayerState>();Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->PlayMenuTone();if(P && P->Host)Weak->ServerStart();else Weak->ServerReady();}return FReply::Handled();})[
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SBox).WidthOverride(227).HeightOverride(55)[SNew(SImage).ColorAndOpacity(FSlateColor::UseForeground()).Image_Lambda([Weak]{
                    const auto* P=Weak.IsValid()?Weak->GetPlayerState<ATriggerPlayerState>():nullptr;
                    return Art(P && P->Host?TEXT("KeyStart"):P && P->Ready?TEXT("KeyUnready"):TEXT("KeyReady"));
                })]]]]];
    }
    else if (Page==6)
    {
        const auto* State=PC->GetWorld()->GetGameState<ATriggerLobbyState>();
        if (!State) return;
        TSharedPtr<SVerticalBox> Form;
        Body->AddSlot().FillHeight(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[
            SNew(SBox).WidthOverride(560)[SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(Art(TEXT("RosterPlate")))]
                +SOverlay::Slot().Padding(38,28)[SAssignNew(Form,SVerticalBox)]]];
        Form->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,14,0)[Picture(TEXT("BadgeHost"),28,32)]
            +SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("방 설정"),28)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(State->RoomName,15,Amber)]];
        Form->AddSlot().AutoHeight().Padding(0,12)[Line()];
        auto RuleField=[&Form](const TCHAR* Caption,int32 Value){
            TSharedPtr<SEditableTextBox> Field;
            Form->AddSlot().AutoHeight().Padding(0,6)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Caption,18)]
                +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(120)[SAssignNew(Field,SEditableTextBox)
                    .Style(&TriggerMenuStyle::Input()).SelectAllTextWhenFocused(true)
                    .Text(FText::AsNumber(Value))]]];
            return Field;
        };
        const auto Minutes=RuleField(TEXT("경기 시간 (1~60분)"),State->MatchMinutes);
        const auto Kills=RuleField(TEXT("목표 킬 수 (1~100)"),State->KillLimit);
        const auto Capacity=RuleField(TEXT("최대 인원 (2~6명)"),State->Capacity);
        auto ReadRule=[](const TSharedPtr<SEditableTextBox>& Field,int32 Max){
            const FString Text=Field->GetText().ToString().TrimStartAndEnd();
            int32 Value=0;
            for(TCHAR C:Text){
                if(C<'0' || C>'9') return 0;
                Value=Value*10+C-'0';
                if(Value>Max) return 0;
            }
            return Value;
        };
        Form->AddSlot().AutoHeight().Padding(0,12)[Line()];
        Form->AddSlot().AutoHeight().HAlign(HAlign_Right)[SNew(SButton).ButtonStyle(&ConsoleHover()).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(20,6))
            .IsEnabled_Lambda([ReadRule,Minutes,Kills,Capacity,Weak]{
                const auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;
                return S && ReadRule(Capacity,6)>=FMath::Max(2,S->PlayerArray.Num()+S->Bots) && ReadRule(Minutes,60)>0 && ReadRule(Kills,100)>0;
            })
            .OnClicked_Lambda([ReadRule,Weak,Minutes,Kills,Capacity]{
            const auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;
            if(!S) return FReply::Handled();
            Weak->ServerSetRules(ReadRule(Minutes,60),ReadRule(Kills,100),S->ArenaIndex,ReadRule(Capacity,6));
            Weak->ShowPage(2);
            return FReply::Handled();
        })[Label(TEXT("설정 적용"),17,Amber)]];
    }
    else if (Page==8)
    {
        TSharedPtr<SVerticalBox> Form;
        Body->AddSlot().FillHeight(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[SNew(SBox).WidthOverride(506)
            [RadioPanel(SAssignNew(Form,SVerticalBox))]];
        Form->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Picture(TEXT("BadgePlayer"),28,30)]
            +SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("호출부호 변경"),27)]];
        Form->AddSlot().AutoHeight().Padding(0,12)[Line()];
        Form->AddSlot().AutoHeight().Padding(0,0,0,7)[Label(TEXT("게임에서 사용할 닉네임 (최대 24자)"),16)];
        auto Save=[Weak](const FText& Text){
            const FString Name=UTriggerSessions::CleanName(Text.ToString(),FString());
            if(!Weak.IsValid() || Name.IsEmpty())return;
            Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Nickname=Name;
            Weak->ShowPage(1);
        };
        Form->AddSlot().AutoHeight()[SAssignNew(Entry,SEditableTextBox).Style(&TriggerMenuStyle::Input())
            .SelectAllTextWhenFocused(true).Text(FText::FromString(Session->Nickname))
            .OnTextCommitted_Lambda([Save](const FText& Text,ETextCommit::Type Kind){if(Kind==ETextCommit::OnEnter)Save(Text);})];
        const auto Field=Entry;
        Form->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0,18,0,0)[RadioKey(TEXT("저장"),[Save,Field]{Save(Field->GetText());},
            TAttribute<bool>::CreateLambda([Field]{return !UTriggerSessions::CleanName(Field->GetText().ToString(),FString()).IsEmpty();}))];
        FSlateApplication::Get().SetKeyboardFocus(Entry,EFocusCause::SetDirectly);
    }
    else if (Page==3)
    {
        TSharedPtr<SVerticalBox> Form;
        Body->AddSlot().FillHeight(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[
            SNew(SBox).WidthOverride(788)[RadioPanel(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,28,0)[SNew(SOverlay)
                +SOverlay::Slot()[Picture(*ATriggerLobbyState::ArenaAt(0).Preview,292,180)]
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(12)[Label(ATriggerLobbyState::ArenaAt(0).Name,23)]]
            +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(Form,SVerticalBox)])]];
        Form->AddSlot().AutoHeight()[Label(TEXT("방 만들기"),28)];
        Form->AddSlot().AutoHeight().Padding(0,8,0,12)[Line()];
        Form->AddSlot().AutoHeight().Padding(0,0,0,6)[Label(TEXT("방 이름"),16)];
        Form->AddSlot().AutoHeight()[SAssignNew(Entry,SEditableTextBox).Style(&TriggerMenuStyle::Input())
            .SelectAllTextWhenFocused(true).Text(FText::FromString(Session->RoomName))];
        Form->AddSlot().AutoHeight().Padding(0,8,0,20)[Label(TEXT("개인전   ·   기본 정원 6명"),15)];
        Form->AddSlot().AutoHeight().HAlign(HAlign_Right)[RadioKey(TEXT("방 생성"),[this,Weak]{
            if(Weak.IsValid() && Entry)Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Host(Entry->GetText().ToString());
        },TAttribute<bool>::CreateLambda([Weak]{return Weak.IsValid() && !Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Busy;}))];
    }
    else if (Page==4)
    {
        TSharedPtr<SVerticalBox> Form;
        Body->AddSlot().FillHeight(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[
            SNew(SBox).WidthOverride(540)[SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0,0,0,.79f))
            .Padding(FMargin(34,28))[SAssignNew(Form,SVerticalBox)]]];
        Form->AddSlot().AutoHeight().Padding(0,0,0,18)[Label(TEXT("IP 직접 연결"),32)];
        Form->AddSlot().AutoHeight().Padding(0,6)[Label(TEXT("방장 IPv4 주소 · 기본 포트 7777"),18)];
        Form->AddSlot().AutoHeight()[SNew(SBox)[SAssignNew(Entry,SEditableTextBox).Style(&TriggerMenuStyle::Input())
            .Font(TriggerMenuStyle::MenuFont(20)).Text(FText::FromString(TEXT("127.0.0.1:7777")))]];
        Form->AddSlot().AutoHeight().Padding(0,28)[Label(TEXT("같은 LAN 또는 가상 LAN에서 방장의 주소로 연결합니다."),16)];
        Form->AddSlot().AutoHeight().HAlign(HAlign_Right)[SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button(true)).ContentPadding(FMargin(28,12)).IsEnabled_Lambda([Weak]{return Weak.IsValid() && !Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Busy;})
            .OnClicked_Lambda([this,Weak]{if(Weak.IsValid()&&Entry){auto* S=Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>();S->Direct(Entry->GetText().ToString());}return FReply::Handled();})[Label(TEXT("연결  →"),18,Amber)]];
    }
    Refresh();
}
void STriggerMenu::Refresh()
{
    if(!PC.IsValid() || !Rows) return;
    auto* Session=PC->GetGameInstance()->GetSubsystem<UTriggerSessions>();
    FString Current;
    if(PC->Page==1)
    {
        Current=(Session->Busy?TEXT("busy"):FString(TEXT("idle")))+Session->Status;
        if(Session->Results) for(const auto& R:Session->Results->SearchResults)
        {
            FString Name; const int32 Bots=UTriggerSessions::RoomBotCount(R.Session.SessionSettings); bool Playing=false;
            R.Session.SessionSettings.Get(FName(TEXT("TRIGGER_ROOM")),Name);
            R.Session.SessionSettings.Get(FName(TEXT("PLAYING")),Playing);
            int32 Arena=0; R.Session.SessionSettings.Get(FName(TEXT("ARENA_INDEX")),Arena);
            Current+=FString::Printf(TEXT("/%d/%d/"),Arena,UTriggerSessions::RoomCapacity(R.Session.SessionSettings));
            Current+=R.GetSessionIdStr()+Name+FString::FromInt(R.Session.NumOpenPublicConnections)+FString::FromInt(Bots)+FString::FromInt(Playing);
        }
        Current+=FString::FromInt(Selected);
        if(Current==Signature)return;
        Signature=Current;
        Rows->ClearChildren();
        const bool Empty=!Session->Results || Session->Results->SearchResults.IsEmpty();
        if(Empty || !Session->Status.IsEmpty())
        {
            const bool Error=!Session->Busy && !Session->Status.IsEmpty();
            const FString Message=!Session->Status.IsEmpty()?Session->Status:TEXT("검색된 방이 없습니다");
            Rows->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,Empty?24:4)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Picture(TEXT("BadgeHost"),22,25)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(Message,16,Error?FLinearColor(1.f,.56f,.4f):Ivory)]];
            if(Empty)return;
        }
        for(int32 I=0;I<Session->Results->SearchResults.Num();++I)
        {
            const auto& R=Session->Results->SearchResults[I];
            FString Name;const int32 Bots=UTriggerSessions::RoomBotCount(R.Session.SessionSettings);bool Playing=false;
            R.Session.SessionSettings.Get(FName(TEXT("TRIGGER_ROOM")),Name);
            R.Session.SessionSettings.Get(FName(TEXT("PLAYING")),Playing);
            int32 Arena=0; R.Session.SessionSettings.Get(FName(TEXT("ARENA_INDEX")),Arena);
            const int32 Capacity=UTriggerSessions::RoomCapacity(R.Session.SessionSettings);
            const int32 Count=R.Session.SessionSettings.NumPublicConnections-R.Session.NumOpenPublicConnections+Bots;
            Rows->AddSlot().AutoHeight().Padding(0,2)[SNew(SButton).ButtonStyle(Selected==I ? &SelectedRoomStyle() : &TriggerMenuStyle::Button()).ContentPadding(FMargin(12,8)).IsEnabled(!Playing && Count<Capacity)

                .OnClicked_Lambda([this,I]{Selected=I;Signature.Empty();return FReply::Handled();})[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(.43f)[Label((Selected==I ? TEXT("▎ ") : TEXT("   "))+Name,18,Selected==I?Amber:Ivory)]
                    +SHorizontalBox::Slot().FillWidth(.25f)[Label(ATriggerLobbyState::ArenaAt(Arena).Name,18)]
                    +SHorizontalBox::Slot().FillWidth(.12f)[Label(FString::Printf(TEXT("%d / %d"),Count,Capacity),18)]
                    +SHorizontalBox::Slot().FillWidth(.2f)[Label(Playing?TEXT("진행 중"):Count>=Capacity?TEXT("정원 마감"):TEXT("대기 중"),18)]
                ]];
            Rows->AddSlot().AutoHeight()[Line()];
        }
    }
    else if(PC->Page==2)
    {
        auto* S=PC->GetWorld()->GetGameState<ATriggerLobbyState>();if(!S)return;
        const auto* Local=PC->GetPlayerState<ATriggerPlayerState>();
        const bool Host=Local && Local->Host;
        Current=FString::Printf(TEXT("%d/%d/%d/%d/"),S->Bots,S->Starting,Host,S->Capacity);
        for(const APlayerState* P:S->PlayerArray) {Current+=P->GetPlayerName(); if(const auto* PS=Cast<ATriggerPlayerState>(P))Current+=FString::FromInt(PS->Ready)+FString::FromInt(PS->Host);}
        if(Current==Signature)return;
        Signature=Current;Rows->ClearChildren();
        int32 Index=0;
        auto AddSlot=[&](const TCHAR* Badge,const FString& Name,TSharedRef<SWidget> Action)
        {
            const auto* Solid=FCoreStyle::Get().GetBrush("WhiteBrush");
            Rows->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(49)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,22,0)[Picture(Badge,30,32)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(STextBlock)
                    .Font(TriggerMenuStyle::MenuFont(18,true)).ColorAndOpacity(Ivory)
                    .OverflowPolicy(ETextOverflowPolicy::Ellipsis).Text(FText::FromString(Name))]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5,0,16,0)[SNew(SBox).WidthOverride(1).HeightOverride(17)
                    [SNew(SImage).Image(Solid).ColorAndOpacity(FLinearColor(.64f,.55f,.40f,.75f))]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(84)[Action]]]];
            Rows->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(1)[SNew(SImage).Image(Solid).ColorAndOpacity(FLinearColor(.45f,.36f,.24f,.55f))]];
            ++Index;
        };
        for(const APlayerState* P:S->PlayerArray)
        {
            const auto* PS=Cast<ATriggerPlayerState>(P);
            const bool IsHost=PS && PS->Host;
            AddSlot(IsHost?TEXT("BadgeHost"):TEXT("BadgePlayer"),P->GetPlayerName(),
                Label(IsHost?TEXT("방장"):PS && PS->Ready?TEXT("준비 완료"):TEXT("대기"),16,IsHost?Amber:Ivory));
        }
        const auto Weak=PC;
        auto BotAction=[Weak,S](bool Add)->TSharedRef<SWidget>
        {
            return SNew(SButton).ButtonStyle(&ConsoleHover()).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(3,2)).HAlign(HAlign_Left)
                .IsEnabled(!S->Starting).ToolTipText(FText::FromString(Add?TEXT("봇 추가"):TEXT("봇 제거")))
                .OnClicked_Lambda([Weak,Add]{if(Weak.IsValid()) Weak->ServerBots(Add?1:-1);return FReply::Handled();})
                [Picture(Add?TEXT("BotAddKey"):TEXT("BotRemoveKey"),72,33,FSlateColor::UseForeground())];
        };
        for(int32 I=0;I<S->Bots;++I)
            AddSlot(TEXT("BadgeBot"),FString::Printf(TEXT("BOT_%02d"),I+1),Host?BotAction(false):StaticCastSharedRef<SWidget>(Label(TEXT("봇"),16)));
        while(Index<S->Capacity)
            AddSlot(TEXT("BadgeEmpty"),TEXT("–"),Host?BotAction(true):SNullWidget::NullWidget);

    }
}

class SCombatLoadingOverlay : public SOverlay
{
public:
    SCombatLoadingOverlay()
    {
        SetRenderOpacity(0.f);
        SetCanTick(true);
    }

    virtual void Tick(const FGeometry&, double, float DeltaSeconds) override
    {
        // A blocked travel frame should not consume the entire visible fade.
        FadeTime = FMath::Min(FadeTime + FMath::Min(DeltaSeconds, .05f), FadeDuration);
        SetRenderOpacity(FMath::SmoothStep(0.f, FadeDuration, FadeTime));
        if (FadeTime >= FadeDuration) SetCanTick(false);
    }

private:
    static constexpr float FadeDuration = .65f;
    float FadeTime = 0.f;
};

void UTriggerSessions::ShowCombatLoading(FIntPoint Players, int32 MapIndex)
{
    if (Players.Y > 0) LoadingPlayers = Players;
    auto* Viewport = GetGameInstance()->GetGameViewportClient();
    if (CombatLoading || !Viewport) return;

    const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(239, 177, 81));
    const FLinearColor Cream = FLinearColor::FromSRGBColor(FColor(240, 230, 207));
    const FSlateBrush* Solid = FCoreStyle::Get().GetBrush("WhiteBrush");
    TSharedRef<SHorizontalBox> Signal = SNew(SHorizontalBox);
    for (int32 Bar = 1; Bar <= 4; ++Bar)
        Signal->AddSlot().AutoWidth().VAlign(VAlign_Bottom).Padding(0,0,3,0)
        [SNew(SBox).WidthOverride(5).HeightOverride(6 * Bar)[SNew(SImage).Image(Solid).ColorAndOpacity(Gold)]];

    CombatLoading = SNew(SCombatLoadingOverlay).Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot()
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
            [Picture(*ATriggerLobbyState::ArenaAt(MapIndex).Preview,1672,941)]]
        + SOverlay::Slot()
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [SNew(SBox).WidthOverride(1672).HeightOverride(941)
                [SNew(SOverlay)
                    + SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(64,0,0,80)
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()[Label(TEXT("개인전"),19,Gold)]
                        + SVerticalBox::Slot().AutoHeight()[Label(ATriggerLobbyState::ArenaAt(MapIndex).Name,48,Cream)]]
                    + SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Right).Padding(0,0,64,76)
                    [SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,14,0)[Signal]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(TEXT("플레이어 로딩 중"),16,Cream)]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(24,0,0,0)
                        [SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(16,true)).ColorAndOpacity(Cream)
                            .Text_Lambda([this] { return LoadingPlayers.Y > 0
                                ? FText::FromString(FString::Printf(TEXT("%d / %d"),LoadingPlayers.X,LoadingPlayers.Y)) : FText::GetEmpty(); })]]
                    + SOverlay::Slot().VAlign(VAlign_Bottom).Padding(64,0,64,67)
                    [SNew(SBox).HeightOverride(1.6f)[SNew(SImage).Image(Solid).ColorAndOpacity(Gold.CopyWithNewOpacity(.72f))]]]]];
    Viewport->AddViewportWidgetContent(CombatLoading.ToSharedRef(), 200);
}

void UTriggerSessions::HideCombatLoading()
{
    if (!CombatLoading) return;
    if (auto* Viewport = GetGameInstance()->GetGameViewportClient())
        Viewport->RemoveViewportWidgetContent(CombatLoading.ToSharedRef());
    CombatLoading.Reset();
    LoadingPlayers = FIntPoint::ZeroValue;
}

void ATriggerCombatController::ShowResults()
{
    const auto* State=GetWorld()->GetGameState<ATriggerMatchState>();
    if(!State)return;
    if(ExitMenu)ToggleMenu();

    const auto& Arena=ATriggerLobbyState::ArenaAt(FCString::Atoi(GetWorld()->URL.GetOption(TEXT("Arena="),TEXT("0"))));
    TSharedPtr<SVerticalBox> Report, Scores;
    TSharedPtr<SHorizontalBox> Summary;
    ResultsMenu=SNew(SOverlay)
        +SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SBox).WidthOverride(1440).HeightOverride(810)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(1080)[RadioPanel(SAssignNew(Report,SVerticalBox))]]]];
    Report->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,14,0)[Picture(TEXT("BadgeHost"),34,38)]
        +SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("전투 결과 보고서"),32)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(FString::Printf(TEXT("%s   /   개인전"),*Arena.Name),17)]];
    Report->AddSlot().AutoHeight().Padding(0,12,0,18)[Line()];
    Report->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,28,0)[SNew(SBox).WidthOverride(328).HeightOverride(306)[SNew(SOverlay)
            +SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)[Picture(*Arena.Preview,512,288)]]
            +SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(.012f,.013f,.009f,.55f)).Padding(FMargin(12,4))[SAssignNew(Summary,SHorizontalBox)]]]]
        +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(Scores,SVerticalBox)]];
    auto ScoreLine=[](TSharedRef<SWidget> Rank,TSharedRef<SWidget> Name,TSharedRef<SWidget> Kills,TSharedRef<SWidget> Deaths){
        return SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.15f).VAlign(VAlign_Center)[Rank]
            +SHorizontalBox::Slot().FillWidth(.53f).VAlign(VAlign_Center)[Name]
            +SHorizontalBox::Slot().FillWidth(.16f).HAlign(HAlign_Right).VAlign(VAlign_Center)[Kills]
            +SHorizontalBox::Slot().FillWidth(.16f).HAlign(HAlign_Right).VAlign(VAlign_Center)[Deaths];
    };
    Scores->AddSlot().AutoHeight().Padding(10,4)[ScoreLine(Label(TEXT("순위"),15),Label(TEXT("플레이어"),15),Label(TEXT("킬"),15),Label(TEXT("데스"),15))];
    Scores->AddSlot().AutoHeight()[Line()];
    int32 Rank=1;
    for(int32 I=0;I<State->Results.Num();++I)
    {
        const auto& Row=State->Results[I];
        if(I && Row.Kills!=State->Results[I-1].Kills)Rank=I+1;
        const bool Mine=PlayerState && PlayerState->GetPlayerId()==Row.PlayerId;
        const auto Color=Mine?Amber:Ivory;
        if(Mine){
            Summary->AddSlot().AutoWidth().VAlign(VAlign_Center)[Label(FString::Printf(TEXT("%d위"),Rank),25,Amber,true)];
            Summary->AddSlot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[Label(FString::Printf(TEXT("%d 킬  /  %d 데스"),Row.Kills,Row.Deaths),16)];
        }
        Scores->AddSlot().AutoHeight()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(Mine?FLinearColor(.35f,.21f,.06f,.42f):FLinearColor::Transparent).Padding(FMargin(10,5))
            [ScoreLine(Label(FString::FromInt(Rank),19,Color,true),
                SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(19,Mine)).Text(FText::FromString(Row.Name))
                    .ColorAndOpacity(Color).OverflowPolicy(ETextOverflowPolicy::Ellipsis),
                Label(FString::FromInt(Row.Kills),19,Color),Label(FString::FromInt(Row.Deaths),19,Color))]];
        Scores->AddSlot().AutoHeight()[Line()];
    }
    Report->AddSlot().AutoHeight().Padding(0,18,0,12)[Line()];
    TWeakObjectPtr<const ATriggerMatchState> WeakState(State);
    Report->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(17,true)).ColorAndOpacity(Ivory)
            .Text_Lambda([WeakState]{return FText::FromString(FString::Printf(TEXT("대기실 자동 복귀   %02d초"),WeakState.IsValid()?WeakState->SecondsLeft():0));})]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Button(TEXT("로비로 나가기"),[this]{GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave();})]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(216).HeightOverride(48)[SNew(SButton).ButtonStyle(&ConsoleHover())
            .Cursor(EMouseCursor::Hand).ContentPadding(2).VAlign(VAlign_Fill).HAlign(HAlign_Fill)
            .IsEnabled_Lambda([this]{return !bReturnRequested;})
            .OnClicked_Lambda([this]{bReturnRequested=true;ServerRequestLobbyReturn();return FReply::Handled();})
            [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(Art(TEXT("ConsoleKey")))]
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(17,true))
                .ColorAndOpacity(FLinearColor(.025f,.018f,.01f)).Text_Lambda([this]{return FText::FromString(bReturnRequested?TEXT("다른 플레이어 대기 중"):TEXT("대기실로 돌아가기"));})]]]]];
    if(GetNetMode()==NM_ListenServer)
        Report->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0,6,0,0)[Label(TEXT("방장이 로비로 나가면 방이 종료됩니다."),13)];
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(ResultsMenu.ToSharedRef(),110);
    UGameplayStatics::SpawnSound2D(this,ResultsMusic,.55f);
    SetInputMode(FInputModeUIOnly());
    bShowMouseCursor=true;
}
// [AI] 끝
