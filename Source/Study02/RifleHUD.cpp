#include "RifleHUD.h"
#include "RifleViewCharacter.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

void ARifleHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* Character = PlayerOwner ? Cast<ARifleViewCharacter>(PlayerOwner->GetPawn()) : nullptr;
    if (!Canvas || !bShowHUD || !Character || Character->bAiming) return;
    const float X = Canvas->ClipX * .5f;
    const float Y = Canvas->ClipY * .5f;
    const float Scale = FMath::Clamp(Canvas->ClipY / 1080.f, .75f, 2.f);
    const FVector4 Bars[] = {
        FVector4(-12, -1, 7, 2), FVector4(5, -1, 7, 2),
        FVector4(-1, -12, 2, 7), FVector4(-1, 5, 2, 7)
    };
    for (const FVector4& Bar : Bars)
    {
        DrawRect(FLinearColor(0, 0, 0, .8f), X + (Bar.X - 1) * Scale, Y + (Bar.Y - 1) * Scale,
            (Bar.Z + 2) * Scale, (Bar.W + 2) * Scale);
        DrawRect(FLinearColor::White, X + Bar.X * Scale, Y + Bar.Y * Scale, Bar.Z * Scale, Bar.W * Scale);
    }
}
