#include "TriggerMenuWidget.h"
#include "TriggerMenuStyle.h"
#include "TriggerMenu.h"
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
        for (const TCHAR* Key : {TEXT("BG_Wasteland"), TEXT("BG_Title"), TEXT("BG_Rooms"), TEXT("BG_Lobby"), TEXT("Title_Wordmark"),
             TEXT("Menu_Wordmark"), TEXT("Lobby_Wordmark"), TEXT("Reticle"), TEXT("Post_Apo"), TEXT("Player"),
             TEXT("Bot_Remove"), TEXT("Add"), TEXT("Back"), TEXT("Refresh"), TEXT("Leave"), TEXT("Play"),
             TEXT("Title_Focus"), TEXT("Neutral"), TEXT("Selected_Amber"), TEXT("Selected_Blue"), TEXT("Divider")})
        {
            const FString Path = Root / (FString(Key) + TEXT(".png"));
            Set->Set(Key, new FSlateImageBrush(Path, FVector2D(64,64)));
        }
        FSlateApplication::Get().GetRenderer()->LoadStyleResources(*Set);
        return Set;
    }();
    return Style->GetBrush(Name);
}
static const FButtonStyle& SelectedRoomStyle()
{
    static const FButtonStyle Style=FButtonStyle(TriggerMenuStyle::Button())
        .SetNormal(*Art(TEXT("Selected_Blue"))).SetHovered(*Art(TEXT("Selected_Blue")));
    return Style;
}
static TSharedRef<SWidget> Picture(const TCHAR* Name, float Width, float Height)
{
    return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
        [SNew(SImage).Image(Art(Name)).Visibility(EVisibility::HitTestInvisible)];
}
static const FLinearColor Ivory(.95f,.95f,.94f), Amber(.9f,.53f,.17f);
static TSharedRef<STextBlock> Label(const FString& Text, int32 Size=18, FLinearColor Color=Ivory)
{
    return SNew(STextBlock).Text(FText::FromString(Text)).Font(TriggerMenuStyle::MenuFont(Size)).ColorAndOpacity(Color)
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
        else PC->ShowPage(PC->Page>=3 ? 1 : 0);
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
    const bool Lobby = Page==2;
    const TCHAR* Background = Title || Page==5 ? TEXT("BG_Title") : Lobby ? TEXT("BG_Lobby") : TEXT("BG_Rooms");
    TSharedRef<SOverlay> Layers = SNew(SOverlay).Clipping(EWidgetClipping::ClipToBounds);
    ChildSlot[Layers];
    Layers->AddSlot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
        [Picture(Background,1440,810)]];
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
    if (Lobby) Brand->AddSlot().HAlign(HAlign_Center)[Picture(TEXT("Reticle"),78,78)];
    Brand->AddSlot().VAlign(VAlign_Center)[Title ? Picture(TEXT("Post_Apo"),132,24) :
        Picture(Lobby ? TEXT("Lobby_Wordmark") : TEXT("Menu_Wordmark"),184,30)];
    Layers->AddSlot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SBox).WidthOverride(1440).HeightOverride(810)
        [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder")).Padding(FMargin(64,36))[
            SAssignNew(Root,SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Brand]
            +SVerticalBox::Slot().FillHeight(1).Padding(0,46)[SAssignNew(Body,SVerticalBox)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,10)[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(14)).ColorAndOpacity(Amber)
                .Text_Lambda([Weak=PC] { return FText::FromString(Weak.IsValid() ? Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Status : FString()); })]
            +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)[SAssignNew(Footer,SHorizontalBox)]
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
    Footer->AddSlot().AutoWidth()[Button(Page==2 ? TEXT("방 나가기") : TEXT("뒤로"),[Weak,Navigate,Page]
    {if(Page==2 && Weak.IsValid()) Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave(); else Navigate(Page>=3 && Page!=5 ? 1 : 0);},true,16,Page==2 ? TEXT("Leave") : TEXT("Back"))];
    Footer->AddSlot().FillWidth(1)[SNew(SSpacer)];
    if (Page==1)
    {
        TSharedPtr<SVerticalBox> Table;
        Body->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[
            SNew(SBox).WidthOverride(1040).HeightOverride(360)[SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0,0,0,.68f))
            .Padding(FMargin(32,24))[SAssignNew(Table,SVerticalBox)]]];
        Table->AddSlot().AutoHeight().Padding(0,0,0,20)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Label(Session->UsesEOS() ? TEXT("인터넷 방 목록") : TEXT("방 목록"),32)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Label(TEXT("닉네임"),16)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(200)[SNew(SEditableTextBox).Style(&TriggerMenuStyle::Input()).Text(FText::FromString(Session->Nickname))
                .OnTextCommitted_Lambda([Weak](const FText& T,ETextCommit::Type){if(Weak.IsValid()) { auto* S=Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>(); S->Nickname=UTriggerSessions::CleanName(T.ToString(),TEXT("PLAYER")); }})]]
            +SHorizontalBox::Slot().AutoWidth().Padding(12,0,0,0)[Button(TEXT("새로고침"),[Weak]{if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Search();},true,16,TEXT("Refresh"))]];
        Table->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.43f)[Label(TEXT("방 이름"),16)]
            +SHorizontalBox::Slot().FillWidth(.25f)[Label(TEXT("맵"),16)]
            +SHorizontalBox::Slot().FillWidth(.12f)[Label(TEXT("인원"),16)]
            +SHorizontalBox::Slot().FillWidth(.2f)[Label(TEXT("상태"),16)]];
        Table->AddSlot().AutoHeight().Padding(0,14)[Line()];
        Table->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Rows,SVerticalBox)]];
        if (!Session->UsesEOS()) Footer->AddSlot().AutoWidth().Padding(8,0)[Button(TEXT("IP 직접 연결"),[Navigate]{Navigate(4);})];
        Footer->AddSlot().AutoWidth().Padding(8,0)[Button(TEXT("방 만들기"),[Navigate]{Navigate(3);})];
        Footer->AddSlot().AutoWidth()[SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button(true)).ContentPadding(FMargin(28,12))
            .IsEnabled_Lambda([this,Weak]{return Weak.IsValid() && Selected>=0 && !Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Busy;})
            .OnClicked_Lambda([this,Weak]{if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Join(Selected);return FReply::Handled();})[Label(TEXT("참가  →"),18,Amber)]];
    }
    else if (Page==2)
    {
        TSharedPtr<SVerticalBox> Panel;
        Body->AddSlot().FillHeight(1)[SAssignNew(Panel,SVerticalBox)];
        Panel->AddSlot().AutoHeight()[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(30)).ColorAndOpacity(Ivory)
            .Text_Lambda([Weak]{auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;return FText::FromString(S?S->RoomName:TEXT("연결 중..."));})];
        Panel->AddSlot().AutoHeight()[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(17)).ColorAndOpacity(Ivory)
            .Text_Lambda([Weak]{auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;
                return FText::FromString(FString::Printf(TEXT("대기실    %d / 6"),S?S->PlayerArray.Num()+S->Bots:0));})];
        Panel->AddSlot().FillHeight(1).VAlign(VAlign_Center).Padding(65,0)[SAssignNew(Rows,SVerticalBox)];
        Panel->AddSlot().AutoHeight().Padding(0,12,0,0)[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(14)).ColorAndOpacity(Amber)
            .Text_Lambda([Weak]{auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;
                return FText::FromString(S && S->Starting ? TEXT("전장으로 이동 중...") : S && S->CanStart() ? TEXT("모든 플레이어 준비 완료") : TEXT("2명 이상 참가하고 모두 준비하면 시작할 수 있습니다."));})];
        Footer->AddSlot().AutoWidth().VAlign(VAlign_Center)[Label(TEXT("개인전  ·  30킬 / 10분"),16)];
        Footer->AddSlot().FillWidth(1)[SNew(SSpacer)];
        Footer->AddSlot().AutoWidth()[SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button(true)).ContentPadding(FMargin(28,12))
            .IsEnabled_Lambda([Weak]{auto* P=Weak.IsValid()?Weak->GetPlayerState<ATriggerPlayerState>():nullptr;auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;return P && S && !S->Starting && (!P->Host || S->CanStart());})
            .OnClicked_Lambda([Weak]{if(Weak.IsValid()){auto* P=Weak->GetPlayerState<ATriggerPlayerState>();Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->PlayMenuTone();if(P && P->Host)Weak->ServerStart();else Weak->ServerReady();}return FReply::Handled();})[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().Padding(0,0,9,0).VAlign(VAlign_Center)[Picture(TEXT("Play"),16,16)]
                +SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Font(TriggerMenuStyle::MenuFont(18)).ColorAndOpacity(Amber)
                .Text_Lambda([Weak]{auto* P=Weak.IsValid()?Weak->GetPlayerState<ATriggerPlayerState>():nullptr;return FText::FromString(P && P->Host?TEXT("게임 시작"):P && P->Ready?TEXT("준비 취소"):TEXT("준비"));})]]];
    }
    else if (Page==3 || Page==4)
    {
        TSharedPtr<SVerticalBox> Form;
        Body->AddSlot().FillHeight(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[
            SNew(SBox).WidthOverride(540)[SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0,0,0,.79f))
            .Padding(FMargin(34,28))[SAssignNew(Form,SVerticalBox)]]];
        Form->AddSlot().AutoHeight().Padding(0,0,0,18)[Label(Page==3?TEXT("방 만들기"):TEXT("IP 직접 연결"),32)];
        Form->AddSlot().AutoHeight().Padding(0,6)[Label(Page==3?TEXT("방 이름"):TEXT("방장 IPv4 주소 · 기본 포트 7777"),18)];
        Form->AddSlot().AutoHeight()[SNew(SBox)[SAssignNew(Entry,SEditableTextBox).Style(&TriggerMenuStyle::Input())
            .Font(TriggerMenuStyle::MenuFont(20)).Text(FText::FromString(Page==3?Session->RoomName:TEXT("127.0.0.1:7777")))]];
        Form->AddSlot().AutoHeight().Padding(0,28)[Label(Page==3?TEXT("POST APO   /   개인전   /   최대 6명"):TEXT("같은 LAN 또는 가상 LAN에서 방장의 주소로 연결합니다."),16)];
        Form->AddSlot().AutoHeight().HAlign(HAlign_Right)[SNew(SButton).ButtonStyle(&TriggerMenuStyle::Button(true)).ContentPadding(FMargin(28,12)).IsEnabled_Lambda([Weak]{return Weak.IsValid() && !Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Busy;})
            .OnClicked_Lambda([this,Weak,Page]{if(Weak.IsValid()&&Entry){auto* S=Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>();if(Page==3)S->Host(Entry->GetText().ToString());else S->Direct(Entry->GetText().ToString());}return FReply::Handled();})[Label(Page==3?TEXT("방 생성  →"):TEXT("연결  →"),18,Amber)]];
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
        Current=Session->Busy?TEXT("busy"):TEXT("idle");
        if(Session->Results) for(const auto& R:Session->Results->SearchResults)
        {
            FString Name; const int32 Bots=UTriggerSessions::RoomBotCount(R.Session.SessionSettings); bool Playing=false;
            R.Session.SessionSettings.Get(FName(TEXT("TRIGGER_ROOM")),Name);
            R.Session.SessionSettings.Get(FName(TEXT("PLAYING")),Playing);
            Current+=R.GetSessionIdStr()+Name+FString::FromInt(R.Session.NumOpenPublicConnections)+FString::FromInt(Bots)+FString::FromInt(Playing);
        }
        Current+=FString::FromInt(Selected);
        if(Current==Signature)return;
        Signature=Current;
        Rows->ClearChildren();
        if(!Session->Results || Session->Results->SearchResults.IsEmpty())
        { Rows->AddSlot().AutoHeight().Padding(0,28)[Label(Session->Busy?TEXT("방을 찾고 있습니다..."):TEXT("검색된 방이 없습니다. 새 방을 만들거나 새로고침하세요."),16)];return; }
        for(int32 I=0;I<Session->Results->SearchResults.Num();++I)
        {
            const auto& R=Session->Results->SearchResults[I];
            FString Name;const int32 Bots=UTriggerSessions::RoomBotCount(R.Session.SessionSettings);bool Playing=false;
            R.Session.SessionSettings.Get(FName(TEXT("TRIGGER_ROOM")),Name);
            R.Session.SessionSettings.Get(FName(TEXT("PLAYING")),Playing);
            const int32 Count=6-R.Session.NumOpenPublicConnections+Bots;
            Rows->AddSlot().AutoHeight().Padding(0,2)[SNew(SButton).ButtonStyle(Selected==I ? &SelectedRoomStyle() : &TriggerMenuStyle::Button()).ContentPadding(FMargin(12,8)).IsEnabled(!Playing && Count<6)

                .OnClicked_Lambda([this,I]{Selected=I;Signature.Empty();return FReply::Handled();})[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(.43f)[Label((Selected==I ? TEXT("▎ ") : TEXT("   "))+Name,18,Selected==I?Amber:Ivory)]
                    +SHorizontalBox::Slot().FillWidth(.25f)[Label(TEXT("POST APO"),18)]
                    +SHorizontalBox::Slot().FillWidth(.12f)[Label(FString::Printf(TEXT("%d / 6"),Count),18)]
                    +SHorizontalBox::Slot().FillWidth(.2f)[Label(Playing?TEXT("진행 중"):Count>=6?TEXT("정원 마감"):TEXT("대기 중"),18)]
                ]];
            Rows->AddSlot().AutoHeight()[Line()];
        }
    }
    else if(PC->Page==2)
    {
        auto* S=PC->GetWorld()->GetGameState<ATriggerLobbyState>();if(!S)return;
        const auto* Local=PC->GetPlayerState<ATriggerPlayerState>();
        const bool Host=Local && Local->Host;
        Current=FString::Printf(TEXT("%d/%d/%d/"),S->Bots,S->Starting,Host);
        for(const APlayerState* P:S->PlayerArray) {Current+=P->GetPlayerName(); if(const auto* PS=Cast<ATriggerPlayerState>(P))Current+=FString::FromInt(PS->Ready)+FString::FromInt(PS->Host);}
        if(Current==Signature)return;
        Signature=Current;Rows->ClearChildren();
        int32 Index=0;
        TSharedPtr<SHorizontalBox> Strip;
        auto AddSlot = [&](const TCHAR* Frame, TSharedRef<SWidget> Content)
        {
            if (Index%3==0) Rows->AddSlot().AutoHeight().Padding(0,10)[SAssignNew(Strip,SHorizontalBox)];
            Strip->AddSlot().FillWidth(1).Padding(10,0)[SNew(SBox).HeightOverride(52)
                [SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(Art(Frame)).Visibility(EVisibility::HitTestInvisible)]
                +SOverlay::Slot().VAlign(VAlign_Center).Padding(12,0)[Content]]];
            ++Index;
        };
        for(const APlayerState* P:S->PlayerArray)
        {
            const auto* PS=Cast<ATriggerPlayerState>(P);
            const bool IsHost=PS && PS->Host;
            const bool Ready=PS && PS->Ready;
            AddSlot(IsHost?TEXT("Selected_Amber"):TEXT("Neutral"), SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5,0,9,0)[Picture(TEXT("Player"),20,20)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(STextBlock)
                    .Font(TriggerMenuStyle::MenuFont(17)).ColorAndOpacity(Ivory).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                    .Text(FText::FromString(P->GetPlayerName()))]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(IsHost?TEXT("방장"):Ready?TEXT("준비 완료"):TEXT("대기"),
                    16,IsHost?Amber:Ready?FLinearColor(.4f,.9f,.36f):Ivory)]);
        }
        const auto Weak=PC;
        for(int32 I=0;I<S->Bots;++I)
            AddSlot(TEXT("Neutral"),Button(FString::Printf(TEXT("BOT_%02d  ·  제거"),I+1),
                [Weak]{if(Weak.IsValid())Weak->ServerBots(-1);},Host && !S->Starting,16,TEXT("Bot_Remove")));
        while(Index<6)
            AddSlot(TEXT("Neutral"),Button(TEXT("봇 추가"),[Weak]{if(Weak.IsValid())Weak->ServerBots(1);},Host && !S->Starting,16,TEXT("Add")));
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

void UTriggerSessions::ShowCombatLoading(FIntPoint Players)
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
            [Picture(TEXT("BG_Wasteland"),1672,941)]]
        + SOverlay::Slot()
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [SNew(SBox).WidthOverride(1672).HeightOverride(941)
                [SNew(SOverlay)
                    + SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(64,0,0,80)
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()[Label(TEXT("개인전"),19,Gold)]
                        + SVerticalBox::Slot().AutoHeight()[Label(TEXT("황무지"),48,Cream)]]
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
