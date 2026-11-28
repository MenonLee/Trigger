#include "RifleHUD.h"
#include "RifleViewCharacter.h"
#include "RifleKillFeed.h"
#include "TriggerMatch.h"
#include "TriggerMenu.h"
#include "TriggerMenuStyle.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "InputCoreTypes.h"

namespace
{
using FMapPolygon = TArray<FVector2D, TInlineAllocator<8>>;

// Clip the sampled footprint to the baked map so the opposite edge never wraps into view.
void ClipMapEdge(FMapPolygon& Polygon, int32 Axis, double Edge, double Sign)
{
    if (Polygon.IsEmpty()) return;
    FMapPolygon Result;
    FVector2D Previous = Polygon.Last();
    double PreviousDistance = (Previous[Axis] - Edge) * Sign;
    for (const FVector2D& Current : Polygon)
    {
        const double Distance = (Current[Axis] - Edge) * Sign;
        if ((PreviousDistance < 0) != (Distance < 0))
            Result.Add(FMath::Lerp(Previous, Current, PreviousDistance / (PreviousDistance - Distance)));
        if (Distance >= 0) Result.Add(Current);
        Previous = Current;
        PreviousDistance = Distance;
    }
    Polygon = MoveTemp(Result);
}
}
ARifleHUD::ARifleHUD()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Icon(TEXT("/Game/Game/UI/M_AK47_Icon"));
    RifleIcon = Icon.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> ArenaMapAsset(TEXT("/Game/Game/UI/CombatHUD/T_ArenaMap"));
    ArenaMap = ArenaMapAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> PlayerArrowAsset(TEXT("/Game/Game/UI/CombatHUD/T_PlayerArrow"));
    PlayerArrow = PlayerArrowAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> HealthTicksAsset(TEXT("/Game/Game/UI/CombatHUD/T_HealthTicks"));
    HealthTicks = HealthTicksAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> DialMarksAsset(TEXT("/Game/Game/UI/CombatHUD/T_DialMarks"));
    DialMarks = DialMarksAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> ReticleAsset(TEXT("/Game/Game/UI/CombatHUD/T_Reticle"));
    Reticle = ReticleAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> TextShadeAsset(TEXT("/Game/Game/UI/CombatHUD/T_TextShade"));
    TextShade = TextShadeAsset.Object;

}

void ARifleHUD::DrawHUD()
{
    Super::DrawHUD();
    if (Canvas && bShowHUD && IsScoreboardVisible()) { DrawScoreboard(); return; }
    const auto* Character = PlayerOwner ? Cast<ARifleViewCharacter>(PlayerOwner->GetPawn()) : nullptr;
    if (!Canvas || !bShowHUD || !Character) return;
    const float X = Canvas->ClipX * .5f;
    const float Y = Canvas->ClipY * .5f;
    const float Scale = FMath::Min(Canvas->ClipX / 1920.f, Canvas->ClipY / 1080.f);
    const float W = Canvas->ClipX / Scale;
    const float H = Canvas->ClipY / Scale;
    const FLinearColor White(.92f, .87f, .75f, .98f);
    const FLinearColor Amber(.95f, .57f, .12f, .98f);
    auto Rect = [&](float PX, float PY, float Width, float Height, FLinearColor Color)
    {
        DrawRect(Color, PX * Scale, PY * Scale, Width * Scale, Height * Scale);
    };
    auto Text = [&](const FString& Value, float PX, float PY, float Size, FLinearColor Color, bool Center = false, bool Right = false)
    {
        const FSlateFontInfo Font=TriggerMenuStyle::MenuFont(FMath::Max(1,FMath::RoundToInt(Size*18.f*Scale)),Size>=1.8f);
        FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(PX * Scale), FMath::RoundToFloat(PY * Scale)),
            FText::FromString(Value), Font, Color);
        Item.Font=GEngine->GetMediumFont();
        const float Width = FMath::RoundToFloat(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font).X);
        Item.bCentreX = Center;
        if (Right) Item.Position.X -= Width;
        Item.EnableShadow(FLinearColor(0, 0, 0, .55f), FVector2D(1, 1));
        Canvas->DrawItem(Item);
        return Width / Scale;
    };
    auto Icon = [&](float PX, float PY, float Width)
    {
        if (RifleIcon) DrawMaterialSimple(RifleIcon, PX * Scale, PY * Scale, Width * Scale, Width / 3.f * Scale);
    };

    auto Sprite = [&](UTexture2D* Texture, float Left, float Top, float Width, float Height,
                      FLinearColor Tint=FLinearColor::White, float Fraction=1.f, float Angle=0.f)
    {
        if (Texture && Fraction>0)
            DrawTexture(Texture,Left*Scale,Top*Scale,Width*Fraction*Scale,Height*Scale,
                0,0,Fraction,1,Tint,BLEND_Translucent,1,false,Angle,FVector2D(.5f,.5f));
    };
    const APlayerState* Player = PlayerOwner->PlayerState;
    const AGameStateBase* Match = GetWorld()->GetGameState();
    const int32 Kills = Player ? FMath::RoundToInt(Player->GetScore()) : 0;
    int32 Rank = 1;
    if (Player && Match)
        for (const APlayerState* Other : Match->PlayerArray)
            if (IsValid(Other) && !Other->IsOnlyASpectator() && Other->GetScore() > Player->GetScore()) ++Rank;
    const auto* MatchState = Cast<ATriggerMatchState>(Match);
    if (MatchState && MatchState->Phase == ETriggerMatchPhase::Results) return;
    const int32 Remaining = MatchState ? MatchState->SecondsLeft() : 0;
    Sprite(TextShade,W*.5f-154,0,308,134);
    Sprite(DialMarks,W*.5f-120,46,30,18,Amber);
    Sprite(DialMarks,W*.5f+90,46,30,18,Amber,1,180);
    Text(MatchState ? FString::Printf(TEXT("%02d:%02d"),Remaining/60,Remaining%60) : TEXT("--:--"), W * .5f, 24, 2.1f, White, true);
    if (MatchState && MatchState->Phase == ETriggerMatchPhase::Countdown)
    {
        Text(FString::Printf(TEXT("STARTING IN %d"),Remaining),W*.5f,H*.5f,1.8f,Amber,true);
        return;
    }
    Text(FString::Printf(TEXT("%d위  ·  %d킬"),Rank,Kills),W*.5f,84,1.1f,White,true);
    if (Character->Health>0 && Character->OutOfBoundsDeadline>0 && Match)
    {
        const FLinearColor Warning(1.f,.3f,.16f);
        Rect(W*.5f-300,H*.29f-10,600,112,FLinearColor(0,0,0,.55f));
        FSlateFontInfo Font=TriggerMenuStyle::Font(FMath::Max(1,FMath::RoundToInt(22*Scale)),true);
        FCanvasTextItem Message(FVector2D(X,H*.29f*Scale),FText::FromString(TEXT("전투 구역으로 복귀하세요")),Font,Warning);
        // Canvas needs a runtime UFont even when glyphs come from the Slate composite font.
        Message.Font=GEngine->GetMediumFont();
        Message.bCentreX=true;
        Message.EnableShadow(FLinearColor::Black,FVector2D(1,1));
        Canvas->DrawItem(Message);
        const int32 Seconds=FMath::Clamp(FMath::CeilToInt(Character->OutOfBoundsDeadline-Match->GetServerWorldTimeSeconds()),0,4);
        Text(FString::FromInt(Seconds),W*.5f,H*.29f+44,1.8f,Warning,true);
    }

    if (GetWorld()->GetMapName().EndsWith(TEXT("PostApo_Rifle_Test")))
    {
        constexpr float Side=202, Left=48, Top=36;
        constexpr double MapWidthCm=28000, ViewWidthCm=7000;
        constexpr double UVSpan=ViewWidthCm/MapWidthCm;
        const FVector Location=Character->GetActorLocation();
        const FVector2D MapCenter((Location.Y+11500.)/MapWidthCm,(14000.-Location.X)/MapWidthCm);
        const FVector2D ScreenCenter(Left+Side*.5,Top+Side*.5);
        const double Yaw=PlayerOwner->GetControlRotation().Yaw;
        const FVector2D Right=FVector2D(1,0).GetRotated(Yaw);
        const FVector2D Down(-Right.Y,Right.X);
        const FVector2D HalfRight=Right*(UVSpan*.5), HalfDown=Down*(UVSpan*.5);
        FMapPolygon UVs={MapCenter-HalfRight-HalfDown,MapCenter+HalfRight-HalfDown,
                         MapCenter+HalfRight+HalfDown,MapCenter-HalfRight+HalfDown};
        for (int32 Axis=0; Axis<2; ++Axis)
        {
            ClipMapEdge(UVs,Axis,0,1);
            ClipMapEdge(UVs,Axis,1,-1);
        }
        auto ToScreen=[&](const FVector2D& UV)
        {
            const FVector2D Delta=UV-MapCenter;
            return (ScreenCenter+FVector2D(Delta.Dot(Right),Delta.Dot(Down))*(Side/UVSpan))*Scale;
        };
        Rect(Left,Top,Side,Side,FLinearColor(0,0,0,.35f));
        if (ArenaMap && ArenaMap->GetResource())
            for (int32 Index=1; Index+1<UVs.Num(); ++Index)
            {
                FCanvasTriangleItem Triangle(ToScreen(UVs[0]),ToScreen(UVs[Index]),ToScreen(UVs[Index+1]),
                    UVs[0],UVs[Index],UVs[Index+1],ArenaMap->GetResource());
                Triangle.BlendMode=SE_BLEND_Translucent;
                Canvas->DrawItem(Triangle);
            }
        Sprite(PlayerArrow,ScreenCenter.X-10,ScreenCenter.Y-10,20,20,White);
    }

    auto KillRow = [&](const FString& Killer, const FString& Victim, float Top, FLinearColor KillerColor)
    {
        const auto Font=TriggerMenuStyle::MenuFont(FMath::Max(1,FMath::RoundToInt(.85f*18*Scale)));
        const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const float RowWidth=(Measure->Measure(Killer,Font).X+Measure->Measure(Victim,Font).X)/Scale+92;
        Sprite(TextShade,W-66-RowWidth,Top-17,RowWidth+54,60);
        const float VictimWidth = Text(Victim, W - 40, Top, .85f, White, false, true);
        const float IconLeft = W - 40 - VictimWidth - 16 - 60;
        Icon(IconLeft, Top + 3, 60);
        Text(Killer, IconLeft - 16, Top, .85f, KillerColor, false, true);
    };
    if (const ARifleKillFeed* Feed = ARifleKillFeed::Find(GetWorld()))
    {
        const float Now = Match ? Match->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
        float Top = 40;
        for (const FRifleKillEntry& Entry : Feed->Entries)
        {
            if (Now - Entry.ServerTime >= ARifleKillFeed::DisplaySeconds) continue;
            KillRow(Entry.KillerName, Entry.VictimName, Top, Player && Player->GetPlayerId() == Entry.KillerId ? Amber : White);
            Top += 35;
        }
    }

    Sprite(TextShade,0,H-169,465,166);
    Rect(62,H-132,4,18,Amber);
    Text(Player ? Player->GetPlayerName() : TEXT("PLAYER"),76,H-141,.92f,White);
    const float HealthWidth=Text(FString::FromInt(FMath::CeilToInt(Character->Health)),60,H-111,2.4f,White);
    Text(TEXT("HP"),70+HealthWidth,H-84,.9f,White);
    const float GaugeX=116+HealthWidth;
    const float Fraction=FMath::Clamp(Character->Health/FMath::Max(Character->MaxHealth,1.f),0.f,1.f);
    Sprite(HealthTicks,GaugeX,H-75,152,20,FLinearColor(.23f,.22f,.19f,.85f));
    Sprite(HealthTicks,GaugeX,H-75,152,20,Amber,Fraction);

    const float AmmoX=W-153;
    Sprite(TextShade,W-475,H-160,475,170);
    Icon(W-454,H-99,132);
    Text(TEXT("AK-47"),W-302,H-100,1.f,White);
    Rect(AmmoX-25,H-108,1,65,White);
    Text(FString::FromInt(Character->MagazineAmmo),AmmoX,H-130,2.4f,White);
    Text(Character->bReloading ? TEXT("재장전") : TEXT("AUTO"),AmmoX,H-65,.85f,White);
    Sprite(DialMarks,W-82,H-55,30,16,Amber);

    if (Character->Health <= 0)
    {
        Text(TEXT("RESPAWNING..."), W * .5f, H * .5f + 45, 1.2f, Amber, true);
        return;
    }
    if (Character->bAiming) return;
    Sprite(Reticle,W*.5f-20,H*.5f-20,40,40,White);
}

bool ARifleHUD::IsScoreboardVisible() const
{
    const auto* Match = GetWorld()->GetGameState<ATriggerMatchState>();
    return PlayerOwner && !PlayerOwner->bShowMouseCursor && PlayerOwner->IsInputKeyDown(EKeys::Tab)
        && Match && Match->Phase != ETriggerMatchPhase::Results;
}

TArray<APlayerState*> ARifleHUD::GetScoreboardPlayers() const
{
    TArray<APlayerState*> Players;
    if (const auto* Match = GetWorld()->GetGameState())
        for (APlayerState* P : Match->PlayerArray)
            if (IsValid(P) && !P->IsOnlyASpectator() && !P->IsInactive()) Players.Add(P);
    // Match the existing result screen: equal kills share a rank, with a stable ID order.
    Players.Sort([](const APlayerState& A, const APlayerState& B)
    {
        return A.GetScore() != B.GetScore() ? A.GetScore() > B.GetScore() : A.GetPlayerId() < B.GetPlayerId();
    });
    return Players;
}

void ARifleHUD::DrawScoreboard()
{
    const auto Players = GetScoreboardPlayers();
    const auto* Match = GetWorld()->GetGameState<ATriggerMatchState>();
    const float Scale = FMath::Min(Canvas->ClipX / 1920.f, Canvas->ClipY / 1080.f);
    if (Scale <= 0) return;
    const float W = Canvas->ClipX / Scale, H = Canvas->ClipY / Scale;
    const float Left = (W - 1160) * .5f, Top = (H - 640) * .5f;
    const FLinearColor White(.92f,.87f,.75f), Muted(.62f,.63f,.6f), Amber(.95f,.57f,.12f);
    auto Rect = [&](float X,float Y,float Width,float Height,FLinearColor Color)
    { DrawRect(Color,X*Scale,Y*Scale,Width*Scale,Height*Scale); };
    auto Label = [&](FString Value,float X,float Y,int32 Size,FLinearColor Color,float MaxWidth=0.f)
    {
        const FSlateFontInfo Font = TriggerMenuStyle::Font(FMath::Max(1,FMath::RoundToInt(Size*Scale)),Size>=26);
        const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        if (MaxWidth>0 && Measure->Measure(Value,Font).X>MaxWidth*Scale)
        {
            while (!Value.IsEmpty() && Measure->Measure(Value+TEXT("…"),Font).X>MaxWidth*Scale) Value.LeftChopInline(1);
            Value+=TEXT("…");
        }
        FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(X*Scale),FMath::RoundToFloat(Y*Scale)),FText::FromString(Value),Font,Color);
        Item.Font=GEngine->GetMediumFont();
        Canvas->DrawItem(Item);
    };
    Rect(0,0,W,H,FLinearColor(0,0,0,.32f));
    Rect(Left,Top,1160,640,FLinearColor(.025f,.03f,.03f,.92f));
    Rect(Left,Top,1160,2,Amber);
    Label(TEXT("점수판"),Left+36,Top+26,32,White);
    const int32 Seconds=Match->SecondsLeft();
    Label(FString::Printf(TEXT("개인전  ·  %d명"),Players.Num()),Left+36,Top+84,16,Muted);
    Label(FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60),Left+970,Top+36,28,White);
    const float Columns[]={Left+36,Left+140,Left+710,Left+860,Left+1010};
    const TCHAR* Titles[]={TEXT("순위"),TEXT("플레이어"),TEXT("킬"),TEXT("데스"),TEXT("핑")};
    for (int32 I=0;I<5;++I) Label(Titles[I],Columns[I],Top+140,16,Muted);
    Rect(Left+36,Top+183,1088,1,FLinearColor(1,1,1,.16f));
    int32 Rank=1;
    // Rooms are capped at six participants by TriggerCombatMode::PreLogin.
    for (int32 I=0;I<FMath::Min(Players.Num(),6);++I)
    {
        const APlayerState* P=Players[I];
        if (I && P->GetScore()!=Players[I-1]->GetScore()) Rank=I+1;
        const bool Local=P==PlayerOwner->PlayerState;
        const float Y=Top+192+I*58;
        const FLinearColor Color=Local?Amber:White;
        if (Local) { Rect(Left+20,Y,1120,56,FLinearColor(.95f,.57f,.12f,.09f)); Rect(Left+20,Y,3,56,Amber); }
        Label(FString::Printf(TEXT("%02d"),Rank),Columns[0],Y+12,20,Color);
        Label(P->GetPlayerName()+(Local?TEXT("  · 나"):TEXT("")),Columns[1],Y+12,20,Color,520);
        Label(FString::FromInt(FMath::RoundToInt(P->GetScore())),Columns[2],Y+12,20,Color);
        const auto* State=Cast<ATriggerPlayerState>(P);
        Label(FString::FromInt(State?State->Deaths:0),Columns[3],Y+12,20,Color);
        Label(P->IsABot()?TEXT("BOT"):FString::Printf(TEXT("%d ms"),FMath::RoundToInt(P->GetPingInMilliseconds())),Columns[4],Y+15,16,Muted);
    }
    Label(TEXT("TAB  놓아서 닫기  ·  게임은 계속 진행됩니다"),Left+36,Top+590,15,Muted);
    if (const auto* Pawn=Cast<ARifleViewCharacter>(PlayerOwner->GetPawn()); Pawn && Pawn->Health>0 && Pawn->OutOfBoundsDeadline>0)
        Label(FString::Printf(TEXT("전투 구역으로 복귀하세요  %d"),FMath::Clamp(FMath::CeilToInt(Pawn->OutOfBoundsDeadline-Match->GetServerWorldTimeSeconds()),0,4)),Left+36,Top+550,18,FLinearColor(1,.3f,.16f));
}
