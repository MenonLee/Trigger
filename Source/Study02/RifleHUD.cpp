#include "RifleHUD.h"
#include "RifleViewCharacter.h"
#include "RifleKillFeed.h"
#include "TriggerMatch.h"
#include "TriggerMenuStyle.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ARifleHUD::ARifleHUD()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Icon(TEXT("/Game/Game/UI/M_AK47_Icon"));
    RifleIcon = Icon.Object;
}

void ARifleHUD::DrawHUD()
{
    Super::DrawHUD();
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
        FSlateFontInfo Font = GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.TypefaceFontName = Size >= 1.5f ? TEXT("Medium") : TEXT("Regular");
        // Rasterize glyphs at the final size instead of magnifying the small font atlas.
        Font.Size = FMath::Max(1, FMath::RoundToInt(Font.Size * Size * 2.f * Scale));
        FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(PX * Scale), FMath::RoundToFloat(PY * Scale)),
            FText::FromString(Value), Font, Color);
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
    Text(MatchState ? FString::Printf(TEXT("%02d:%02d"),Remaining/60,Remaining%60) : TEXT("--:--"), W * .5f, 24, 2.1f, White, true);
    if (MatchState && MatchState->Phase == ETriggerMatchPhase::Countdown)
    {
        Text(FString::Printf(TEXT("STARTING IN %d"),Remaining),W*.5f,H*.5f,1.8f,Amber,true);
        return;
    }
    float ScoreX = W * .5f - 112;
    ScoreX += Text(FString::Printf(TEXT("#%d   /   "), Rank), ScoreX, 90, 1.f, White);
    ScoreX += Text(FString::FromInt(Kills), ScoreX, 90, 1.f, Amber);
    Text(TEXT("KILLS"), ScoreX + 8, 90, 1.f, White);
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

    Rect(40, 32, 220, 220, FLinearColor(0, 0, 0, .22f));
    for (float CornerX : {40.f, 248.f})
    {
        Rect(CornerX, 32, 12, 1, White);
        Rect(CornerX, 252, 12, 1, White);
    }
    for (float CornerY : {32.f, 240.f})
    {
        Rect(40, CornerY, 1, 12, White);
        Rect(259, CornerY, 1, 12, White);
    }
    DrawLine(150 * Scale, 133 * Scale, 144 * Scale, 148 * Scale, White, 2 * Scale);
    DrawLine(150 * Scale, 133 * Scale, 156 * Scale, 148 * Scale, White, 2 * Scale);

    auto KillRow = [&](const FString& Killer, const FString& Victim, float Top, FLinearColor KillerColor)
    {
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

    Text(Player ? Player->GetPlayerName() : TEXT("PLAYER"), 60, H - 196, .95f, Amber);
    const float HealthWidth = Text(FString::FromInt(FMath::CeilToInt(Character->Health)), 60, H - 159, 2.4f, White);
    Text(TEXT("HP"), 60 + HealthWidth + 12, H - 132, .9f, White);
    Rect(60, H - 86, 320, 6, FLinearColor(0, 0, 0, .35f));
    Rect(60, H - 86, 320 * FMath::Clamp(Character->Health / FMath::Max(Character->MaxHealth, 1.f), 0.f, 1.f), 6, White);

    const FString Ammo = FString::FromInt(Character->MagazineAmmo);
    const float WeaponX = W - 224;
    Icon(WeaponX, H - 238, 180);
    Text(TEXT("AK-47"), WeaponX, H - 180, .85f, White);
    const float AmmoWidth = Text(Ammo, WeaponX, H - 149, 2.4f, White);
    Text(TEXT("/ --"), WeaponX + AmmoWidth + 12, H - 128, 1.2f, White);
    Text(Character->bReloading ? TEXT("RELOADING") : TEXT("AUTO"), WeaponX, H - 78, .85f, White);

    if (Character->Health <= 0)
    {
        Text(TEXT("RESPAWNING..."), W * .5f, H * .5f + 45, 1.2f, Amber, true);
        return;
    }
    if (Character->bAiming) return;
    const FVector4 Bars[] = {
        FVector4(-13, 0, 7, 1), FVector4(6, 0, 7, 1),
        FVector4(0, -13, 1, 7), FVector4(0, 6, 1, 7)
    };
    for (const FVector4& Bar : Bars)
    {
        DrawRect(FLinearColor(0, 0, 0, .3f), X + (Bar.X - 1) * Scale, Y + (Bar.Y - 1) * Scale,
            (Bar.Z + 2) * Scale, (Bar.W + 2) * Scale);
        DrawRect(White, X + Bar.X * Scale, Y + Bar.Y * Scale, Bar.Z * Scale, Bar.W * Scale);
    }
}
