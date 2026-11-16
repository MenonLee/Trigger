#include "RifleHUD.h"
#include "RifleViewCharacter.h"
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
    const FLinearColor White(.82f, .79f, .71f, .95f);
    const FLinearColor Amber(.76f, .56f, .31f, .95f);
    auto Rect = [&](float PX, float PY, float Width, float Height, FLinearColor Color)
    {
        DrawRect(Color, PX * Scale, PY * Scale, Width * Scale, Height * Scale);
    };
    auto Text = [&](const FString& Value, float PX, float PY, float Size, FLinearColor Color, bool Center = false, bool Right = false)
    {
        FSlateFontInfo Font = GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.TypefaceFontName = TEXT("Light");
        // Rasterize glyphs at the final size instead of magnifying the small font atlas.
        Font.Size = FMath::Max(1, FMath::RoundToInt(Font.Size * Size * 2.f * Scale));
        FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(PX * Scale), FMath::RoundToFloat(PY * Scale)),
            FText::FromString(Value), Font, Color);
        Item.bCentreX = Center;
        if (Right) Item.Position.X -= FMath::RoundToFloat(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font).X);
        Item.EnableShadow(FLinearColor(0, 0, 0, .55f), FVector2D(1, 1));
        Canvas->DrawItem(Item);
    };
    auto Icon = [&](float PX, float PY, float Width)
    {
        if (RifleIcon) DrawMaterialSimple(RifleIcon, PX * Scale, PY * Scale, Width * Scale, Width / 3.f * Scale);
    };

    // shortcut: layout preview values; replace with replicated match/health data when those systems exist.
    Text(TEXT("07:42"), W * .5f, 28, 1.9f, White, true);
    Text(TEXT("2nd   /   12 KILLS"), W * .5f, 84, .95f, White, true);

    Rect(40, 32, 220, 220, FLinearColor(0, 0, 0, .12f));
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

    Text(TEXT("PLAYER_03"), W - 213, 40, .85f, White, false, true);
    Text(TEXT("BOT_02"), W - 40, 40, .85f, White, false, true);
    Icon(W - 200, 43, 60);
    Text(TEXT("TRIGGER"), W - 213, 75, .85f, Amber, false, true);
    Text(TEXT("PLAYER_05"), W - 40, 75, .85f, White, false, true);
    Icon(W - 200, 78, 60);

    Text(TEXT("TRIGGER"), 44, H - 126, .9f, White);
    Text(TEXT("100"), 44, H - 96, 1.8f, White);
    Text(TEXT("HP"), 124, H - 76, .75f, Amber);
    Rect(44, H - 44, 240, 2, White);

    const auto* AmmoProperty = FindFProperty<FIntProperty>(Character->GetClass(), TEXT("Ammo"));
    const FString Ammo = AmmoProperty ? FString::FromInt(AmmoProperty->GetPropertyValue_InContainer(Character)) : TEXT("--");
    Icon(W - 212, H - 218, 180);
    Text(TEXT("AK-47"), W - 40, H - 133, .85f, White, false, true);
    Text(Ammo, W - 112, H - 103, 1.8f, White, false, true);
    Text(TEXT("/ --"), W - 40, H - 92, 1.1f, Amber, false, true);
    Text(TEXT("AUTO"), W - 40, H - 53, .7f, White, false, true);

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
