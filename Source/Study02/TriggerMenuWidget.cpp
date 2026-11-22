#include "TriggerMenuWidget.h"
#include "TriggerMenu.h"
#include "Engine/GameInstance.h"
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
#include "Widgets/Input/SEditableTextBox.h"
#include "Styling/CoreStyle.h"
#include "Kismet/KismetSystemLibrary.h"

static const FLinearColor Ivory(.9f,.86f,.77f), Amber(.9f,.53f,.17f);
static TSharedRef<STextBlock> Label(const FString& Text, int32 Size=18, FLinearColor Color=Ivory)
{
    return SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle("Regular",Size)).ColorAndOpacity(Color);
}
static TSharedRef<SWidget> Button(const FString& Text, TFunction<void()> Action, bool Enabled=true)
{
    return SNew(SButton).ContentPadding(FMargin(18,10)).IsEnabled(Enabled)
        .ButtonColorAndOpacity(FLinearColor(.045f,.043f,.038f,.9f))
        .OnClicked_Lambda([Action] { Action(); return FReply::Handled(); })[Label(Text)];
}
static TSharedRef<SWidget> Line()
{
    return SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.55f,.52f,.46f,.4f))];
}
void STriggerMenu::Construct(const FArguments&, ATriggerMenuController* Owner) { PC=Owner; Build(); }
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
    ChildSlot[
        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(0,0,0,Page==0 || Page==2 ? .18f : .5f)).Padding(FMargin(48,30))[
            SAssignNew(Root,SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[Label(Page==0 ? TEXT("TRIGGER") : Page==2 ? TEXT("TRIGGER   |   플레이 대기실") : TEXT("TRIGGER   |   멀티플레이"),22)]
                +SHorizontalBox::Slot().AutoWidth()[Label(TEXT("LAN   /   PROTOTYPE"),14)]
            ]
            +SVerticalBox::Slot().FillHeight(1).Padding(0,32)[SAssignNew(Body,SVerticalBox)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,10)[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",14)).ColorAndOpacity(Amber)
                .Text_Lambda([Weak=PC] { return FText::FromString(Weak.IsValid() ? Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Status : FString()); })]
            +SVerticalBox::Slot().AutoHeight()[Line()]
            +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)[SAssignNew(Footer,SHorizontalBox)]
        ]
    ];
    const auto Weak=PC;
    auto Navigate=[Weak](int32 P) { if(Weak.IsValid()) Weak->ShowPage(P); };
    if (Page==0)
    {
        TSharedPtr<SVerticalBox> Choices;
        Body->AddSlot().FillHeight(1).VAlign(VAlign_Center)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.42f)[SAssignNew(Choices,SVerticalBox)]
            +SHorizontalBox::Slot().FillWidth(.58f)[SNew(SSpacer)]];
        Choices->AddSlot().AutoHeight().Padding(0,0,0,8)[Label(TEXT("TRIGGER"),60)];
        Choices->AddSlot().AutoHeight().Padding(0,0,0,48)[Label(TEXT("P O S T   A P O"),16)];
        Choices->AddSlot().AutoHeight().Padding(0,6)[Button(TEXT("멀티플레이    →"),[Weak]{ if(Weak.IsValid()) Weak->MenuAction(TEXT("browse")); })];
        Choices->AddSlot().AutoHeight().Padding(0,6)[Button(TEXT("설정"),[Navigate]{Navigate(5);})];
        Choices->AddSlot().AutoHeight().Padding(0,6)[Button(TEXT("게임 종료"),[Weak]{if(Weak.IsValid()) UKismetSystemLibrary::QuitGame(Weak.Get(),Weak.Get(),EQuitPreference::Quit,false);})];
        Footer->AddSlot().FillWidth(1)[Label(TEXT("개인전 · LAN 멀티플레이"),14)];
        Footer->AddSlot().AutoWidth()[Label(TEXT("v0.1"),14)];
        return;
    }
    Footer->AddSlot().AutoWidth()[Button(Page==2 ? TEXT("방 나가기") : TEXT("뒤로"),[Weak,Navigate,Page]
    {if(Page==2 && Weak.IsValid()) Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Leave(); else Navigate(Page>=3 && Page!=5 ? 1 : 0);})];
    Footer->AddSlot().FillWidth(1)[SNew(SSpacer)];
    if (Page==1)
    {
        Body->AddSlot().AutoHeight().Padding(0,0,0,20)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("방 목록"),32)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Label(TEXT("닉네임"),16)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(200)[SNew(SEditableTextBox).Text(FText::FromString(Session->Nickname))
                .OnTextCommitted_Lambda([Weak](const FText& T,ETextCommit::Type){if(Weak.IsValid()) { auto* S=Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>(); S->Nickname=UTriggerSessions::CleanName(T.ToString(),TEXT("PLAYER")); }})]]
            +SHorizontalBox::Slot().AutoWidth().Padding(12,0,0,0)[Button(TEXT("새로고침"),[Weak]{if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Search();})]];
        Body->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.43f)[Label(TEXT("방 이름"),16)]
            +SHorizontalBox::Slot().FillWidth(.25f)[Label(TEXT("맵"),16)]
            +SHorizontalBox::Slot().FillWidth(.12f)[Label(TEXT("인원"),16)]
            +SHorizontalBox::Slot().FillWidth(.2f)[Label(TEXT("상태"),16)]];
        Body->AddSlot().AutoHeight().Padding(0,14)[Line()];
        Body->AddSlot().FillHeight(1)[SAssignNew(Rows,SVerticalBox)];
        Body->AddSlot().AutoHeight()[Label(TEXT("POST APO   /   개인전"),16)];
        Footer->AddSlot().AutoWidth().Padding(8,0)[Button(TEXT("IP 직접 연결"),[Navigate]{Navigate(4);})];
        Footer->AddSlot().AutoWidth().Padding(8,0)[Button(TEXT("방 만들기"),[Navigate]{Navigate(3);})];
        Footer->AddSlot().AutoWidth()[SNew(SButton).ContentPadding(FMargin(22,10))
            .IsEnabled_Lambda([this,Weak]{return Weak.IsValid() && Selected>=0 && !Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Busy;})
            .OnClicked_Lambda([this,Weak]{if(Weak.IsValid())Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Join(Selected);return FReply::Handled();})[Label(TEXT("참가  →"),18,Amber)]];
    }
    else if (Page==2)
    {
        TSharedPtr<SVerticalBox> Panel;
        Body->AddSlot().FillHeight(1)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.47f)[SNew(SSpacer)]
            +SHorizontalBox::Slot().FillWidth(.53f)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(0,0,0,.35f)).Padding(24)[SAssignNew(Panel,SVerticalBox)]]];
        Panel->AddSlot().AutoHeight().Padding(0,0,0,18)[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",26)).ColorAndOpacity(Ivory)
            .Text_Lambda([Weak]{auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;return FText::FromString(S?S->RoomName:TEXT("연결 중..."));})];
        Panel->AddSlot().AutoHeight()[Line()];
        Panel->AddSlot().FillHeight(1).Padding(0,12)[SAssignNew(Rows,SVerticalBox)];
        Panel->AddSlot().AutoHeight()[Label(TEXT("POST APO   /   개인전"),16)];
        Panel->AddSlot().AutoHeight().Padding(0,12,0,0)[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",14)).ColorAndOpacity(Amber)
            .Text_Lambda([Weak]{auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;
                return FText::FromString(S && S->Starting ? TEXT("전장으로 이동 중...") : S && S->CanStart() ? TEXT("모든 플레이어 준비 완료") : TEXT("2명 이상 참가하고 모두 준비하면 시작할 수 있습니다."));})];
        Footer->AddSlot().AutoWidth()[SNew(SButton).ContentPadding(FMargin(22,10))
            .IsEnabled_Lambda([Weak]{auto* P=Weak.IsValid()?Weak->GetPlayerState<ATriggerPlayerState>():nullptr;auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<ATriggerLobbyState>():nullptr;return P && S && !S->Starting && (!P->Host || S->CanStart());})
            .OnClicked_Lambda([Weak]{if(Weak.IsValid()){auto* P=Weak->GetPlayerState<ATriggerPlayerState>();if(P && P->Host)Weak->ServerStart();else Weak->ServerReady();}return FReply::Handled();})[
                SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",18)).ColorAndOpacity(Amber)
                .Text_Lambda([Weak]{auto* P=Weak.IsValid()?Weak->GetPlayerState<ATriggerPlayerState>():nullptr;return FText::FromString(P && P->Host?TEXT("게임 시작  →"):P && P->Ready?TEXT("준비 취소"):TEXT("준비"));})]];
    }
    else if (Page==3 || Page==4)
    {
        Body->AddSlot().AutoHeight().Padding(0,30)[Label(Page==3?TEXT("방 만들기"):TEXT("IP 직접 연결"),32)];
        Body->AddSlot().AutoHeight().Padding(0,12)[Label(Page==3?TEXT("방 이름"):TEXT("방장 IPv4 주소 · 기본 포트 7777"),18)];
        Body->AddSlot().AutoHeight()[SNew(SBox).WidthOverride(480).HAlign(HAlign_Left)[SAssignNew(Entry,SEditableTextBox)
            .MinDesiredWidth(460).Font(FCoreStyle::GetDefaultFontStyle("Regular",20)).Text(FText::FromString(Page==3?Session->RoomName:TEXT("127.0.0.1:7777")))]];
        Body->AddSlot().AutoHeight().Padding(0,28)[Label(Page==3?TEXT("POST APO · 개인전 · 최대 6명\n봇은 방에 입장한 후 빈자리에 추가할 수 있습니다."):TEXT("같은 LAN 또는 가상 LAN에서 방장의 주소로 연결합니다."),16)];
        Footer->AddSlot().AutoWidth()[SNew(SButton).ContentPadding(FMargin(22,10)).IsEnabled_Lambda([Weak]{return Weak.IsValid() && !Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>()->Busy;})
            .OnClicked_Lambda([this,Weak,Page]{if(Weak.IsValid()&&Entry){auto* S=Weak->GetGameInstance()->GetSubsystem<UTriggerSessions>();if(Page==3)S->Host(Entry->GetText().ToString());else S->Direct(Entry->GetText().ToString());}return FReply::Handled();})[Label(Page==3?TEXT("방 생성  →"):TEXT("연결  →"),18,Amber)]];
    }
    else if (Page==5)
    {
        Body->AddSlot().AutoHeight().Padding(0,24)[Label(TEXT("화면 설정"),32)];
        Body->AddSlot().AutoHeight().Padding(0,12)[Label(TEXT("그래픽 품질 · 즉시 적용"),18)];
        for(int32 Level=0;Level<4;++Level)
            Body->AddSlot().AutoHeight().Padding(0,5)[Button(TArray<FString>{TEXT("낮음"),TEXT("보통"),TEXT("높음"),TEXT("매우 높음")}[Level],
                [Level]{auto* Settings=GEngine->GetGameUserSettings();Settings->SetOverallScalabilityLevel(Level);Settings->ApplyNonResolutionSettings();Settings->SaveSettings();})];
        Body->AddSlot().AutoHeight().Padding(0,20)[Label(TEXT("메뉴에서는 최대 60 FPS로 제한됩니다."),16)];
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
            FString Name; int32 Bots=0; bool Playing=false;
            R.Session.SessionSettings.Get(FName(TEXT("TRIGGER_ROOM")),Name);
            R.Session.SessionSettings.Get(FName(TEXT("BOTS")),Bots);
            R.Session.SessionSettings.Get(FName(TEXT("PLAYING")),Playing);
            Current+=R.GetSessionIdStr()+Name+FString::FromInt(R.Session.NumOpenPublicConnections)+FString::FromInt(Bots)+FString::FromInt(Playing);
        }
        Current+=FString::FromInt(Selected);
        if(Current==Signature)return;
        Signature=Current;
        Rows->ClearChildren();
        if(!Session->Results || Session->Results->SearchResults.IsEmpty())
        { Rows->AddSlot().AutoHeight().Padding(0,28)[Label(Session->Busy?TEXT("방을 찾고 있습니다..."):TEXT("검색된 방이 없습니다. 새 방을 만들거나 IP로 연결하세요."),16)];return; }
        for(int32 I=0;I<Session->Results->SearchResults.Num();++I)
        {
            const auto& R=Session->Results->SearchResults[I];
            FString Name;int32 Bots=0;bool Playing=false;
            R.Session.SessionSettings.Get(FName(TEXT("TRIGGER_ROOM")),Name);
            R.Session.SessionSettings.Get(FName(TEXT("BOTS")),Bots);
            R.Session.SessionSettings.Get(FName(TEXT("PLAYING")),Playing);
            const int32 Count=6-R.Session.NumOpenPublicConnections+Bots;
            Rows->AddSlot().AutoHeight().Padding(0,2)[SNew(SButton).ContentPadding(FMargin(12,16)).IsEnabled(!Playing && Count<6)
                .ButtonColorAndOpacity(Selected==I?FLinearColor(.24f,.17f,.08f,.9f):FLinearColor(.03f,.03f,.03f,.65f))
                .OnClicked_Lambda([this,I]{Selected=I;Signature.Empty();return FReply::Handled();})[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(.43f)[Label(Name,18)]
                    +SHorizontalBox::Slot().FillWidth(.25f)[Label(TEXT("POST APO"),18)]
                    +SHorizontalBox::Slot().FillWidth(.12f)[Label(FString::Printf(TEXT("%d / 6"),Count),18)]
                    +SHorizontalBox::Slot().FillWidth(.2f)[Label(Playing?TEXT("진행 중"):Count>=6?TEXT("정원 마감"):TEXT("대기 중"),18)]
                ]];
        }
    }
    else if(PC->Page==2)
    {
        auto* S=PC->GetWorld()->GetGameState<ATriggerLobbyState>();if(!S)return;
        Current=FString::FromInt(S->Bots);
        for(const APlayerState* P:S->PlayerArray) {Current+=P->GetPlayerName(); if(const auto* PS=Cast<ATriggerPlayerState>(P))Current+=FString::FromInt(PS->Ready)+FString::FromInt(PS->Host);}
        if(Current==Signature)return;
        Signature=Current;Rows->ClearChildren();
        const auto* Local=PC->GetPlayerState<ATriggerPlayerState>();
        bool Host=Local && Local->Host;
        int32 Index=1;
        for(const APlayerState* P:S->PlayerArray)
        {
            const auto* PS=Cast<ATriggerPlayerState>(P);
            Rows->AddSlot().AutoHeight().Padding(0,9)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[Label(FString::Printf(TEXT("%02d   %s%s"),Index++,*P->GetPlayerName(),PS&&PS->Host?TEXT("  [방장]"):TEXT("")),17,PS&&PS->Host?Amber:Ivory)]
                +SHorizontalBox::Slot().AutoWidth()[Label(PS&&PS->Ready?TEXT("준비 완료"):TEXT("대기"),16)]];
            Rows->AddSlot().AutoHeight()[Line()];
        }
        const auto Weak=PC;
        for(int32 I=0;I<S->Bots;++I)
            Rows->AddSlot().AutoHeight().Padding(0,5)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(FString::Printf(TEXT("%02d   BOT_%02d"),Index++,I+1),17)]
                +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("제거"),[Weak]{if(Weak.IsValid())Weak->ServerBots(-1);},Host)]];
        for(;Index<=6;++Index)
            Rows->AddSlot().AutoHeight().Padding(0,5)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(FString::Printf(TEXT("%02d   빈 슬롯"),Index),17,FLinearColor(.5f,.5f,.48f))]
                +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("+ 봇 추가"),[Weak]{if(Weak.IsValid())Weak->ServerBots(1);},Host)]];
    }
}
