// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "RifleHUD.h"
#include "PilotDrone.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/GameStateBase.h"
#include "RifleViewCharacter.h"
#include "RifleKillFeed.h"
#include "TriggerMatch.h"
#include "TriggerCombatArea.h"
#include "Components/SplineComponent.h"
#include "TriggerMenu.h"
#include "TriggerMenuStyle.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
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
    static ConstructorHelpers::FObjectFinder<UTexture2D> RadioAsset(TEXT("/Game/Game/UI/CombatHUD/T_ReconRadio"));
    RadioIcon = RadioAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> DroneAsset(TEXT("/Game/Game/UI/CombatHUD/T_DroneIcon"));
    DroneIcon = DroneAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> BezelAsset(TEXT("/Game/Game/UI/DronePad/AerisBezel"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> MarkAsset(TEXT("/Game/Game/UI/DronePad/AerisMark"));
    DroneBezel = BezelAsset.Object;
    DroneMark = MarkAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> KeyAsset(TEXT("/Game/Game/UI/CombatHUD/T_ReconKey3"));
    RadioKey = KeyAsset.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> DroneKeyAsset(TEXT("/Game/Game/UI/CombatHUD/T_DroneKey4"));
    DroneKey = DroneKeyAsset.Object;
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
    DrawCombatHUD();
    const auto* Pilot = Cast<ATriggerCombatController>(PlayerOwner);
    if (!Canvas || !bShowHUD || !Pilot) return;
    const float X = Canvas->ClipX * .5f;
    const float Scale = FMath::Min(Canvas->ClipX / 1920.f, Canvas->ClipY / 1080.f);
    if (GEngine->bSubtitlesEnabled && !GEngine->bSubtitlesForcedOff &&
        GetWorld()->GetAudioTimeSeconds() < Pilot->RadioSubtitleEndsAt && !Pilot->RadioSubtitle.IsEmpty())
    {
        const FString Line = Pilot->RadioSubtitle.ToString();
        FSlateFontInfo Font = TriggerMenuStyle::MenuFont(FMath::Max(1, FMath::RoundToInt(16.f * Scale)), true);
        const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const float Width = Measure->Measure(Line, Font).X;
        const FVector2D Origin(FMath::RoundToFloat(X - Width * .5f), FMath::RoundToFloat(Canvas->ClipY * .74f));
        const FLinearColor AllyBlue(.24f, .65f, 1.f);
        auto DrawPart = [&](const FString& Part, float Offset, FLinearColor Color)
        {
            FCanvasTextItem Item(Origin + FVector2D(Offset, 0), FText::FromString(Part), Font, Color);
            Item.Font = GEngine->GetMediumFont();
            Item.EnableShadow(FLinearColor::Black, FVector2D(1.5f, 1.5f));
            Canvas->DrawItem(Item);
        };
        int32 Colon;
        if (Line.FindChar(TEXT(':'), Colon))
        {
            const FString Speaker = Line.Left(Colon + 1);
            DrawPart(Speaker, 0, AllyBlue);
            DrawPart(Line.Mid(Colon + 1), Measure->Measure(Speaker, Font).X, FLinearColor::White);
        }
        else DrawPart(Line, 0, FLinearColor::White);
    }
}

void ARifleHUD::DrawCombatHUD()
{
    const bool bScoreboard = Canvas && bShowHUD && IsScoreboardVisible();
    if (bScoreboard) DrawScoreboard();
    const auto* Character = PlayerOwner ? Cast<ARifleViewCharacter>(PlayerOwner->GetPawn()) : nullptr;
    if (!Canvas || !bShowHUD || !Character) return;
    const float X = Canvas->ClipX * .5f;
    const float Y = Canvas->ClipY * .5f;
    const float Scale = FMath::Min(Canvas->ClipX / 1920.f, Canvas->ClipY / 1080.f);
    const float W = Canvas->ClipX / Scale;
    const float H = Canvas->ClipY / Scale;
    const FLinearColor White(.92f, .87f, .75f, .98f);
    const FLinearColor Amber(.95f, .57f, .12f, .98f);
    if (bScoreboard) return;
    auto Rect = [&](float PX, float PY, float Width, float Height, FLinearColor Color)
    {
        DrawRect(Color, PX * Scale, PY * Scale, Width * Scale, Height * Scale);
    };
    auto DrawLabel = [&](const FString& Value, float PX, float PY, const FSlateFontInfo& Font, FLinearColor Color, bool Center, bool Right)
    {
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
    auto Text = [&](const FString& Value, float PX, float PY, float Size, FLinearColor Color, bool Center=false, bool Right=false)
    {
        const auto Font=TriggerMenuStyle::MenuFont(FMath::Max(1,FMath::RoundToInt(Size*18.f*Scale)),Size>=1.8f);
        return DrawLabel(Value,PX,PY,Font,Color,Center,Right);
    };
    auto DrawCompass = [&](float Heading, float LabelY, float TickY, FLinearColor Ink)
    {
        const float Yaw = FRotator::ClampAxis(Heading);
        const int32 Base = FMath::FloorToInt(Yaw / 10.f);
        const float Center = W * .5f;
        for (int32 Step = Base - 4; Step <= Base + 5; ++Step)
        {
            const float Offset = (Step * 10.f - Yaw) * 5.5f;
            if (FMath::Abs(Offset) > 220.f) continue;
            const float Tick = Center + Offset;
            const bool Major = Step % 2 == 0;
            Rect(Tick, TickY, 2, Major ? 11 : 6, Ink);
            if (Major) Text(FString::Printf(TEXT("%03d"), (Step * 10 + 360) % 360), Tick, LabelY, .9f, Ink, true);
        }
        Rect(Center-1, TickY+9, 2, 10, Amber);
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
    auto DrawKillFeed = [&]()
    {
        auto KillRow = [&](const FString& Killer, const FString& Victim, float Top, FLinearColor KillerColor, bool bDroneKill)
        {
            const auto Font=TriggerMenuStyle::MenuFont(FMath::Max(1,FMath::RoundToInt(.85f*18*Scale)));
            const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const float RowWidth=(Measure->Measure(Killer,Font).X+Measure->Measure(Victim,Font).X)/Scale+92;
            Sprite(TextShade,W-66-RowWidth,Top-17,RowWidth+54,60);
            const float VictimWidth = Text(Victim, W - 40, Top, .85f, White, false, true);
            const float IconLeft = W - 40 - VictimWidth - 16 - 60;
            if (bDroneKill) Sprite(DroneIcon, IconLeft+8, Top-2, 44, 29, White);
            else Icon(IconLeft, Top + 3, 60);
            Text(Killer, IconLeft - 16, Top, .85f, KillerColor, false, true);
        };
        if (const ARifleKillFeed* Feed = ARifleKillFeed::Find(GetWorld()))
        {
            const float Now = Match ? Match->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
            float Top = Character->PilotDrone ? H*.105f : 40.f;
            for (const FRifleKillEntry& Entry : Feed->Entries)
            {
                if (Now - Entry.ServerTime >= ARifleKillFeed::DisplaySeconds) continue;
                KillRow(Entry.KillerName, Entry.VictimName, Top, Player && Player->GetPlayerId() == Entry.KillerId ? Amber : White, Entry.bDroneKill);
                Top += 35;
            }
        }
    };
    if (auto* Drone=Character->PilotDrone.Get())
    {
        const double Age=GetWorld()->GetTimeSeconds()-Character->PadRaisedAt;
        const auto Mint=FLinearColor(.71f,.79f,.56f);
        if (Age < .85 && Character->LinkFrame && Character->Health>0)
        {
            const FTransform Pad=Character->DataPad->GetComponentTransform();
            auto Corner=[&](float Vertical,float Horizontal)
            {
                const FVector Pixel=Project(Pad.TransformPosition(FVector(Vertical,8,Horizontal)));
                return FVector2D(Pixel.X,Pixel.Y);
            };
            const auto TL=Corner(-42,-59),TR=Corner(-42,65),BL=Corner(27,-59),BR=Corner(27,65);
            FCanvasUVTri A,B;
            A.V0_Pos=TL; A.V1_Pos=TR; A.V2_Pos=BL;
            A.V0_UV={0,0}; A.V1_UV={1,0}; A.V2_UV={0,1};
            B.V0_Pos=BL; B.V1_Pos=TR; B.V2_Pos=BR;
            B.V0_UV={0,1}; B.V1_UV={1,0}; B.V2_UV={1,1};
            A.V0_Color=A.V1_Color=A.V2_Color=B.V0_Color=B.V1_Color=B.V2_Color=FLinearColor(.60f,.82f,.66f);
            Canvas->K2_DrawTriangle(Character->LinkFrame,{A,B});
        }
        if (Age>=.48 && Age<1.03)
        {
            const float Noise=FMath::Clamp(1.f-FMath::Abs(float(Age)-.83f)/.35f,0.f,1.f);
            FRandomStream Frame(FMath::FloorToInt(Age*55));
            Rect(0,0,W,H,FLinearColor(.06f,.12f,.10f,.58f*Noise));
            for (float Row=0;Row<H;Row+=5)
            {
                const float V=Frame.FRand();
                Rect(Frame.FRandRange(-W*.3f,W*.4f),Row,Frame.FRandRange(W*.15f,W),Frame.FRandRange(1,4),FLinearColor(V,V,V,Noise*.65f));
            }
        }
        if (Age<.85) return;
        const auto* State=GetWorld()->GetGameState();
        const float Left=FMath::Max(0.,Drone->EndsAt-(State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds()));
        const float CX=W*.5f,CY=H*.5f;
        const float Yaw=FRotator::ClampAxis(Drone->GetDisplayRotation().Yaw);
        const float Lum=GetWorld()->GetTimeSeconds()-Drone->LastFlash<.08 ? 1.f : .72f;
        const FLinearColor Sight(Lum,Lum,Lum);
        Sprite(DroneBezel,0,0,W,H);
        const float HeaderY=H*.058f;
        Sprite(DroneMark,W*.038f,HeaderY-19,59,39);
        Rect(W*.079f,HeaderY-14,1,30,Mint);
        static const TSharedPtr<const FCompositeFont> InstrumentFace=MakeShared<FCompositeFont>(TEXT("SemiBold"),
            FPaths::ProjectContentDir()/TEXT("Slate/Fonts/Rajdhani-SemiBold.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        auto PadText = [&](const FString& Value, float PX, float PY, float Size, FLinearColor Color, bool Center=false, bool Right=false)
        {
            FSlateFontInfo Font(InstrumentFace,FMath::Max(1,FMath::RoundToInt(Size*20.f*Scale)));
            Font.LetterSpacing = Size>=1.5f ? 65 : 24;
            return DrawLabel(Value,PX,PY,Font,Color,Center,Right);
        };
        PadText(TEXT("AERIS"),W*.09f,HeaderY-23,1.65f,White);
        PadText(TEXT("EO-01"),W*.153f,HeaderY-16,1.2f,Mint);
        const int32 CenterBearing=FMath::RoundToInt(Yaw/5.f)*5;
        for (int32 Bearing=CenterBearing-30; Bearing<=CenterBearing+30; Bearing+=5)
        {
            const float Offset=(Bearing-Yaw)*11.f;
            if (FMath::Abs(Offset)>315.f) continue;
            const bool Major=Bearing%10==0;
            Rect(CX+Offset,HeaderY+16,1.5f,Major?12:6,Mint);
            if (Major) PadText(FString::Printf(TEXT("%03d"),(Bearing+360)%360),CX+Offset,HeaderY-24,1.1f,
                FMath::Abs(Bearing-Yaw)<5.f?Amber:White,true);
        }
        Rect(CX-1.5f,HeaderY+9,3,22,Amber);
        Rect(W*.817f,HeaderY-3,8,8,Amber);
        PadText(TEXT("LIVE"),W*.828f,HeaderY-16,1.2f,Amber);
        Rect(W*.878f,HeaderY-12,1,26,Mint);
        PadText(TEXT("VECTOR 2"),W*.96f,HeaderY-16,1.2f,Mint,false,true);
        Rect(CX-29,CY,19,2,Sight); Rect(CX+10,CY,19,2,Sight);
        Rect(CX,CY-29,2,19,Sight); Rect(CX,CY+10,2,19,Sight);
        Rect(CX-1,CY-1,3,3,Mint);
        const float Pitch=FRotator::NormalizeAxis(Drone->GetDisplayRotation().Pitch);
        for (int32 Mark=-60;Mark<=60;Mark+=15)
        {
            const float Row=CY+(Pitch-Mark)*7.5f;
            if (FMath::Abs(Row-CY)>125.f) continue;
            const float Span=Mark==0?64.f:40.f;
            Rect(CX-95-Span,Row,Span,1.5f,Mint);
            Rect(CX+95,Row,Span,1.5f,Mint);
            PadText(FString::Printf(TEXT("%+d"),Mark),CX+104+Span,Row-9,.78f,Mint);
        }
        const FLinearColor Glass(.025f,.032f,.021f,.82f);
        const float Alt=(Drone->GetActorLocation().Z-Drone->LaunchHeight)/100.f;
        const float AltX=W*.018f;
        Rect(AltX,CY-228,102,476,Glass);
        PadText(TEXT("REL ALT"),AltX+12,CY-220,1.f,White);
        Rect(AltX+12,CY-173,1,384,Mint);
        const int32 AltBand=FMath::RoundToInt(Alt/2.5f);
        for (int32 Band=AltBand-5; Band<=AltBand+5; ++Band)
        {
            const float Meters=Band*2.5f;
            const float Offset=(Meters-Alt)*19.f;
            if (Offset>173 || Offset< -211) continue;
            Rect(AltX+12,CY-Offset,16,1.5f,Mint);
            if (FMath::Abs(Offset)>20) PadText(FString::Printf(TEXT("%+.1f"),Meters),AltX+33,CY-Offset-11,.83f,Mint);
        }
        Rect(AltX+18,CY-17,102,34,Amber);
        Rect(AltX+20,CY-15,98,30,FLinearColor(.035f,.028f,.012f));
        PadText(FString::Printf(TEXT("%+.1f m"),Alt),AltX+68,CY-15,1.05f,Amber,true);

        const float Integrity=FMath::Clamp(Drone->Hull/APilotDrone::MaxHull,0.f,1.f);
        const float HullX=W*.982f-84;
        Rect(HullX,CY-212,84,432,Glass);
        PadText(TEXT("HULL"),HullX+42,CY-204,1.f,White,true);
        for (int32 I=0; I<16; ++I)
            Rect(HullX+18,CY+154-I*21,48,16,I<FMath::CeilToInt(Integrity*16)?Mint:FLinearColor(.12f,.14f,.10f));
        PadText(FString::Printf(TEXT("%d%%"),FMath::CeilToInt(Integrity*100)),HullX+42,CY+175,1.1f,Amber,true);

        const float FooterY=H*.934f;
        PadText(TEXT("LINK TIME"),W*.039f,FooterY-14,1.05f,White);
        PadText(FString::Printf(TEXT("00:%02d"),FMath::CeilToInt(Left)),W*.114f,FooterY-22,1.55f,Amber);
        const float BarW=W*.23f;
        Rect(W*.182f,FooterY-4,BarW,10,Mint);
        Rect(W*.182f+1,FooterY-3,BarW-2,8,Glass);
        Rect(W*.182f+1,FooterY-3,(BarW-2)*FMath::Clamp(Left/APilotDrone::FlightSeconds,0.f,1.f),8,Left<5?Amber:Mint);
        if (Character->Health<=0) Text(TEXT("본체 신호 끊김"),W*.42f,FooterY-14,.95f,Amber);
        PadText(TEXT("WASD  MOVE     |     SPACE / CTRL  ALT     |     LMB  FIRE     |     [4]  RETURN"),W*.965f,FooterY-14,1.0f,White,false,true);
        DrawKillFeed();
        return;
    }
    const float HitOpacity = Character->HitFeedbackOpacity();
    if (HitOpacity > 0.f)
    {
        // Fade inward from the edges, leaving the sight picture clear.
        constexpr int32 Bands = 16;
        const float Band = H * .055f / Bands;
        for (int32 I=0; I<Bands; ++I)
        {
            const float Inset=I*Band;
            const float Falloff=1.f-static_cast<float>(I)/Bands;
            const FLinearColor Color(.58f,.027f,.012f,.55f*HitOpacity*Falloff*Falloff);
            Rect(Inset,Inset,W-2*Inset,Band,Color);
            Rect(Inset,H-Inset-Band,W-2*Inset,Band,Color);
            Rect(Inset,Inset+Band,Band,H-2*(Inset+Band),Color);
            Rect(W-Inset-Band,Inset+Band,Band,H-2*(Inset+Band),Color);
        }
        const FVector Source=Character->HitSourceDirection();
        if (!Source.IsNearlyZero())
        {
            const double Bearing=Source.Rotation().Yaw-PlayerOwner->GetControlRotation().Yaw;
            const FVector2D Center(X,Y);
            const FVector2D Radius(0,-86*Scale);
            FVector2D Previous=Center+Radius.GetRotated(Bearing-24);
            for (int32 Degree=-18; Degree<=24; Degree+=6)
            {
                const FVector2D Next=Center+Radius.GetRotated(Bearing+Degree);
                DrawLine(Previous.X,Previous.Y,Next.X,Next.Y,FLinearColor(.94f,.09f,.035f,HitOpacity),4*Scale);
                Previous=Next;
            }
        }
    }
    const int32 Kills = Player ? FMath::RoundToInt(Player->GetScore()) : 0;
    int32 Rank = 1;
    if (Player && Match)
        for (const APlayerState* Other : Match->PlayerArray)
            if (IsValid(Other) && !Other->IsOnlyASpectator() && Other->GetScore() > Player->GetScore()) ++Rank;
    const auto* MatchState = Cast<ATriggerMatchState>(Match);
    if (MatchState && MatchState->Phase == ETriggerMatchPhase::Results) return;
    const int32 Remaining = MatchState ? MatchState->SecondsLeft() : 0;
    if (MatchState && MatchState->Phase == ETriggerMatchPhase::WaitingForPlayers)
    {
        Text(TEXT("다른 플레이어의 로딩을 기다리는 중"),W*.5f,H*.5f,1.5f,White,true);
        return;
    }
    Sprite(TextShade,W*.5f-154,0,308,134);
    FVector ViewLocation;
    FRotator ViewRotation;
    PlayerOwner->GetPlayerViewPoint(ViewLocation,ViewRotation);
    DrawCompass(ViewRotation.Yaw,3,26,White);
    Sprite(DialMarks,W*.5f-120,60,30,18,Amber);
    Sprite(DialMarks,W*.5f+90,60,30,18,Amber,1,180);
    Text(MatchState ? FString::Printf(TEXT("%02d:%02d"),Remaining/60,Remaining%60) : TEXT("--:--"), W * .5f, 43, 2.1f, White, true);
    if (MatchState && MatchState->Phase == ETriggerMatchPhase::Countdown)
    {
        Text(FString::Printf(TEXT("STARTING IN %d"),Remaining),W*.5f,H*.5f,1.8f,Amber,true);
        return;
    }
    Text(FString::Printf(TEXT("%d위  ·  %d킬"),Rank,Kills),W*.5f,94,1.1f,White,true);
    if (Character->Health > 0 && Match && Character->ProtectionEndsAt > Match->GetServerWorldTimeSeconds())
    {
        const int32 Seconds = FMath::CeilToInt(Character->ProtectionEndsAt - Match->GetServerWorldTimeSeconds());
        Text(FString::Printf(TEXT("리스폰 보호  %d초"), Seconds), W*.5f, 122, 1.f, Amber, true);
    }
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

    const FReconScan& Scan = Character->ReconScan;
    const double ServerNow = Match ? Match->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const bool DroneNotice = Character->DroneNoticeStart > Character->RadioNoticeStart;
    const double NoticeStart = DroneNotice ? Character->DroneNoticeStart : Character->RadioNoticeStart;
    const double NoticeAge = GetWorld()->GetTimeSeconds() - NoticeStart;
    if (NoticeStart >= 0. && (DroneNotice ? Character->bDroneReady : Character->bRadioReady) && Character->Health > 0 && NoticeAge >= 0. && NoticeAge < 3.)
    {
        const float Opacity = 1.f - FMath::SmoothStep(2.4, 3., NoticeAge);
        const float Center = W * .5f;
        constexpr double ImpactTime = .24;
        const float Travel = FMath::Min(NoticeAge / ImpactTime, 1.);
        const float AfterImpact = FMath::Max(0., NoticeAge - ImpactTime);
        const float Flash = NoticeAge >= ImpactTime ? 1.f - FMath::SmoothStep(0.f, .14f, AfterImpact) : 0.f;
        const float Zoom = 1.f / (.08f + 1.08f * Travel * Travel)
            + .23f * FMath::SmoothStep(0.f, .065f, AfterImpact)
            - (.23f + 1.f / 1.16f - 1.f) * FMath::SmoothStep(.065f, .15f, AfterImpact);
        const float Top = H * .15f;
        const float Wing = 68.f + 32.f * Flash;
        const FLinearColor Signal(Amber.R, Amber.G, Amber.B, Opacity);
        Sprite(TextShade,Center-205,Top-12,410,108,FLinearColor(1,1,1,Opacity*Travel));
        if (Flash > 0.f)
        {
            const float Spread = 18.f * (1.f - Flash);
            for (float Side : {-1.f, 1.f})
                for (float Rise : {-1.f, 1.f})
                {
                    const float StartX = Center + Side * (168.f + Spread);
                    const float StartY = Top + 50.f + Rise * (6.f + Spread*.4f);
                    DrawLine(StartX*Scale, StartY*Scale, (StartX+Side*24.f*Flash)*Scale,
                        (StartY+Rise*10.f*Flash)*Scale, FLinearColor(1.f,.67f,.23f,Flash), 2.f*Scale);
                }
        }
        const FVector Pivot(Center * Scale, (Top + 53.f) * Scale, 0.);
        Canvas->Canvas->PushRelativeTransform(FTranslationMatrix(-Pivot) * FScaleMatrix(FVector(Zoom,Zoom,1.)) * FTranslationMatrix(Pivot));
        Rect(Center-22-Wing,Top+15,Wing,2,Signal);
        Rect(Center+22,Top+15,Wing,2,Signal);
        if (DroneNotice) Sprite(DroneIcon,Center-22,Top,44,30,Signal);
        else Sprite(RadioIcon,Center-15,Top,30,30,Signal);
        Text(DroneNotice ? TEXT("드론 호출 사용 가능") : TEXT("무전 요청 사용 가능"),Center,Top+29,1.8f,FLinearColor(White.R,White.G,White.B,Opacity),true);
        Canvas->Canvas->PopTransform();
    }
    const bool bScanning = Character->Health > 0 && Scan.PulseTime >= 0 && ServerNow < Scan.EndsAt;
    const float SlotX = W - 120.f;
    auto DrawStreak = [&](UTexture2D* IconTexture, UTexture2D* Key, float MidY,
                          float Width, float Height, float LeftInset, bool Ready)
    {
        const float Left = SlotX + 50.f - LeftInset;
        const float Top = MidY - Height * .5f;
        const FLinearColor Tint = Ready ? Amber : FLinearColor(.50f,.50f,.50f,.60f);
        Sprite(IconTexture,Left+1,Top+2,Width,Height,FLinearColor(0,0,0,.70f));
        Sprite(IconTexture,Left,Top,Width,Height,Tint);
        if (Ready)
            Sprite(Key,SlotX-50,MidY-20,40,40);
    };
    const bool Alive = Character->Health > 0;
    // Align the visible silhouettes despite transparent padding in the source art.
    DrawStreak(DroneIcon,DroneKey,H*.57f-54.f,104,69,52,Alive && Character->bDroneReady);
    DrawStreak(RadioIcon,RadioKey,H*.57f+38.f,92,92,43,Alive && Character->bRadioReady);

    if (GetWorld()->GetMapName().EndsWith(TEXT("PostApo_Rifle_Test")))
    {
        const auto* Controller = Cast<ATriggerCombatController>(PlayerOwner);
        const bool Expanded = Controller && Controller->IsTacticalMapOpen();
        const float Side=Expanded ? 808.f : 202.f;
        const float Left=Expanded ? (W-Side)*.5f : 48.f, Top=Expanded ? (H-Side)*.5f : 36.f;
        constexpr double MapWidthCm=28000, ViewWidthCm=7000;
        double UVSpan=Expanded ? 1. : ViewWidthCm/MapWidthCm;
        const FVector Location=Character->GetActorLocation();
        auto MapUV = [=](const FVector& Position)
        {
            return FVector2D((Position.Y+11500.)/MapWidthCm,(14000.-Position.X)/MapWidthCm);
        };
        FVector2D MapCenter = Expanded ? FVector2D(.5,.5) : MapUV(Location);
        if (!MapArea.IsValid()) MapArea = ATriggerCombatArea::Find(GetWorld());
        if (Expanded && MapArea.IsValid())
        {
            const auto* Boundary = MapArea->Boundary.Get();
            FBox2D Bounds(ForceInit);
            for (int32 I=0; I<Boundary->GetNumberOfSplinePoints(); ++I)
                Bounds += MapUV(Boundary->GetLocationAtSplinePoint(I,ESplineCoordinateSpace::World));
            if (Bounds.bIsValid && Bounds.GetSize().GetMax() > KINDA_SMALL_NUMBER)
            {
                MapCenter = Bounds.GetCenter();
                UVSpan = Bounds.GetSize().GetMax() / .92;
            }
        }
        const FVector2D ScreenCenter(Left+Side*.5,Top+Side*.5);
        const double Yaw=PlayerOwner->GetControlRotation().Yaw;
        const FVector2D Right=FVector2D(1,0).GetRotated(Expanded ? 0. : Yaw);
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
        if (Expanded)
        {
            Rect(0,0,W,H,FLinearColor(.012f,.014f,.013f,.94f));
            Text(TEXT("전술 지도"),Left,Top-66,2.f,White);
            Text(TEXT("M  닫기"),Left+Side,Top-51,1.15f,White,false,true);
            Rect(Left,Top-6,Side,2,Amber);
        }
        Rect(Left,Top,Side,Side,FLinearColor(0,0,0,.35f));
        if (ArenaMap && ArenaMap->GetResource())
            for (int32 Index=1; Index+1<UVs.Num(); ++Index)
            {
                FCanvasTriangleItem Triangle(ToScreen(UVs[0]),ToScreen(UVs[Index]),ToScreen(UVs[Index+1]),
                    UVs[0],UVs[Index],UVs[Index+1],ArenaMap->GetResource());
                Triangle.BlendMode=SE_BLEND_Translucent;
                Canvas->DrawItem(Triangle);
            }
        if (MapArea.IsValid())
        {
            const auto* Boundary = MapArea->Boundary.Get();
            const int32 Count = Boundary->GetNumberOfSplinePoints();
            const FVector2D Min(Left*Scale, Top*Scale), Max((Left+Side)*Scale, (Top+Side)*Scale);
            for (int32 I=0; I<Count; ++I)
            {
                FVector2D A = ToScreen(MapUV(Boundary->GetLocationAtSplinePoint(I,ESplineCoordinateSpace::World)));
                FVector2D B = ToScreen(MapUV(Boundary->GetLocationAtSplinePoint((I+1)%Count,ESplineCoordinateSpace::World)));
                bool Visible = true;
                for (int32 Axis=0; Axis<2; ++Axis)
                {
                    if (A[Axis]>B[Axis]) Swap(A,B);
                    if (B[Axis]<Min[Axis] || A[Axis]>Max[Axis]) { Visible=false; break; }
                    if (A[Axis]<Min[Axis]) A=FMath::Lerp(A,B,(Min[Axis]-A[Axis])/(B[Axis]-A[Axis]));
                    if (B[Axis]>Max[Axis]) B=FMath::Lerp(A,B,(Max[Axis]-A[Axis])/(B[Axis]-A[Axis]));
                }
                if (Visible) DrawLine(A.X,A.Y,B.X,B.Y,Amber,2.f*Scale);
            }
        }
        if (Match)
        {
            const double Now = Match->GetServerWorldTimeSeconds();
            for (TActorIterator<ARifleViewCharacter> It(GetWorld()); It; ++It)
            {
                const FRifleShotPing& Shot = It->LastShotPing;
                const double Age = Now - Shot.ServerTime;
                if (*It == Character || Shot.ServerTime < 0. || Age >= 1.2) continue;
                const FVector2D Point = ToScreen(MapUV(Shot.Location));
                constexpr float Radius = 4.f;
                if (Point.X < (Left+Radius)*Scale || Point.X > (Left+Side-Radius)*Scale ||
                    Point.Y < (Top+Radius)*Scale || Point.Y > (Top+Side-Radius)*Scale) continue;
                const float Alpha = FMath::Clamp((1.2-Age)/.35, 0., 1.);
                FCanvasNGonItem Dot(Point,FVector2D(Radius*Scale),12,FLinearColor(.95f,.025f,.015f,Alpha));
                Dot.BlendMode = SE_BLEND_Translucent;
                Canvas->DrawItem(Dot);
            }
        }
        if (bScanning)
        {
            const float Age = FMath::Max(0., ServerNow - Scan.PulseTime);
            constexpr float SweepSeconds = 1.f;
            const float Progress = FMath::Clamp(Age / SweepSeconds, 0.f, 1.f);
            if (Progress < 1.f)
            {
                const float Offset = (Side-2)*Progress;
                const float Trail = FMath::Min(Offset, 12.f);
                Rect(Left,Top+Offset-Trail,Side,Trail,FLinearColor(.5f,.75f,.4f,.15f));
                Rect(Left,Top+Offset,Side,2,FLinearColor(.72f,.9f,.55f,.9f));
            }
            for (const FVector& Contact : Scan.Contacts)
            {
                constexpr float R = 4.f;
                const FVector2D Offset = ToScreen(MapUV(Contact)) / Scale - ScreenCenter;
                const double Edge = Side * .5 - R;
                const double Extent = FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y));
                const FVector2D Pos = ScreenCenter + Offset * (Edge / FMath::Max(Edge, Extent));
                if (Pos.Y > Top+Side*Progress) continue;
                const float Alpha = FMath::Clamp((ARifleViewCharacter::ReconInterval-Age)/.65f,0.f,1.f);
                FCanvasNGonItem Dot(Pos*Scale,FVector2D(R*Scale),12,FLinearColor(1.f,.08f,.035f,Alpha));
                Dot.BlendMode = SE_BLEND_Translucent;
                Canvas->DrawItem(Dot);
            }
        }
        if (Expanded)
        {
            const FVector2D Point = ToScreen(MapUV(Location))/Scale;
            const float MarkerX = FMath::Clamp(float(Point.X),Left+14,Left+Side-14);
            const float MarkerY = FMath::Clamp(float(Point.Y),Top+14,Top+Side-14);
            Sprite(PlayerArrow,MarkerX-14,MarkerY-14,28,28,White,1.f,Yaw);
            Sprite(PlayerArrow,Left,Top+Side+19,20,20,White);
            Text(TEXT("내 위치"),Left+30,Top+Side+13,1.05f,White);
            Rect(Left+148,Top+Side+28,30,3,Amber);
            Text(TEXT("전투 경계"),Left+188,Top+Side+13,1.05f,White);
            if (Character->Health>0 && Character->OutOfBoundsDeadline>0)
                Text(FString::Printf(TEXT("전투 구역으로 복귀하세요  %d"),FMath::Clamp(FMath::CeilToInt(Character->OutOfBoundsDeadline-ServerNow),0,4)),
                    Left+Side,Top+Side+13,1.05f,Amber,false,true);
            return;
        }
        Sprite(PlayerArrow,ScreenCenter.X-10,ScreenCenter.Y-10,20,20,White);
    }

    DrawKillFeed();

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
    if (Character->bSprinting || (Character->bAiming && !Character->bThirdPerson)) return;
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
    constexpr float Width=1160, Height=548, Inset=22, RowHeight=61;
    const float Left=(W-Width)*.5f, Top=(H-Height)*.5f;
    const FLinearColor White(.95f,.86f,.69f), Amber(1.f,.46f,.025f);
    auto Rect = [&](float X,float Y,float WidthPx,float HeightPx,FLinearColor Color)
    { DrawRect(Color,X*Scale,Y*Scale,FMath::Max(1.f,WidthPx*Scale),FMath::Max(1.f,HeightPx*Scale)); };
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    auto Label = [&](FString Value,float X,float Y,int32 Size,FLinearColor Color,float MaxWidth=0.f,bool Center=false)
    {
        const FSlateFontInfo Font=TriggerMenuStyle::MenuFont(FMath::Max(1,FMath::RoundToInt(Size*Scale)),Size>=30);
        if (MaxWidth>0 && Measure->Measure(Value,Font).X>MaxWidth*Scale)
        {
            while (!Value.IsEmpty() && Measure->Measure(Value+TEXT("…"),Font).X>MaxWidth*Scale) Value.LeftChopInline(1);
            Value+=TEXT("…");
        }
        FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(X*Scale),FMath::RoundToFloat(Y*Scale)),FText::FromString(Value),Font,Color);
        Item.bCentreX=Center;
        Item.bCentreY=true;
        Item.Font=GEngine->GetMediumFont();
        Canvas->DrawItem(Item);
    };
    Rect(0,0,W,H,FLinearColor(0,0,0,.18f));
    Rect(Left,Top,Width,Height,FLinearColor(.012f,.010f,.007f,.78f));
    const FLinearColor Frame(.93f,.82f,.62f,.75f), Rule(.88f,.81f,.69f,.38f);
    Rect(Left,Top,Width,1.5f,Frame);
    Rect(Left,Top+Height,Width,1.5f,Frame);
    Rect(Left,Top,1.5f,Height,Frame);
    Rect(Left+Width,Top,1.5f,Height,Frame);
    Label(Match->ModeDisplayName.ToString(),Left+38,Top+39,34,White,151);
    for (int32 I=-5;I<=5;++I)
    {
        const float TickHeight=I%5==0 ? 16.f : 10.f;
        Rect(W*.5f+I*13,Top+39-TickHeight*.5f,2,TickHeight,Amber);
    }
    const int32 Seconds=Match->SecondsLeft();
    Label(FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60),Left+1080,Top+39,26,White,0,true);
    Rect(Left+Inset,Top+78,Width-2*Inset,2,Frame);
    const float Columns[]={Left+86,Left+193,Left+739,Left+883,Left+1058};
    const TCHAR* Titles[]={TEXT("순위"),TEXT("플레이어"),TEXT("킬"),TEXT("데스"),TEXT("핑")};
    for (int32 I=0;I<5;++I) Label(Titles[I],Columns[I],Top+113,23,White,0,I!=1);
    Rect(Left+Inset,Top+148,Width-2*Inset,1,Rule);
    int32 Rank=1;
    for (int32 I=0;I<FMath::Min(Players.Num(),6);++I)
    {
        const APlayerState* P=Players[I];
        if (I && P->GetScore()!=Players[I-1]->GetScore()) Rank=I+1;
        const bool Local=P==PlayerOwner->PlayerState;
        const float Y=Top+148+I*RowHeight, Mid=Y+RowHeight*.5f;
        const int32 Kills=FMath::RoundToInt(P->GetScore());
        if (Local)
        {
            Label(FString::Printf(TEXT("%d위  ·  %d킬"),Rank,Kills),Left+202,Top+39,23,Amber);
            Rect(Left+Inset,Y,Width-2*Inset,RowHeight,FLinearColor(.6f,.30f,.035f,.21f));
            Rect(Left+Inset,Y,4,RowHeight,Amber);
            Label(TEXT("▶"),Left+48,Mid,15,Amber,0,true);
        }
        Label(FString::FromInt(Rank),Columns[0],Mid,24,White,0,true);
        Label(P->GetPlayerName(),Columns[1],Mid,24,Local?Amber:White,470);
        Label(FString::FromInt(Kills),Columns[2],Mid,24,White,0,true);
        const auto* State=Cast<ATriggerPlayerState>(P);
        Label(FString::FromInt(State?State->Deaths:0),Columns[3],Mid,24,White,0,true);
        Label(P->IsABot()?TEXT("—"):FString::Printf(TEXT("%dms"),FMath::RoundToInt(P->GetPingInMilliseconds())),Columns[4],Mid,24,White,0,true);
        Rect(Left+Inset,Y+RowHeight,Width-2*Inset,1,Rule);
    }
    if (const auto* Pawn=Cast<ARifleViewCharacter>(PlayerOwner->GetPawn()); Pawn && Pawn->Health>0 && Pawn->OutOfBoundsDeadline>0)
        Label(FString::Printf(TEXT("전투 구역으로 복귀하세요  %d"),FMath::Clamp(FMath::CeilToInt(Pawn->OutOfBoundsDeadline-Match->GetServerWorldTimeSeconds()),0,4)),Left+36,Top+550,18,FLinearColor(1,.3f,.16f));
}
// [AI] 끝
