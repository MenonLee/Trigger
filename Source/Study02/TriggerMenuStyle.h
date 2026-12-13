// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/CompositeFont.h"
#include "Styling/SlateTypes.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Misc/Paths.h"

namespace TriggerMenuStyle
{
inline FSlateFontInfo MenuFont(int32 Size, bool Bold=false)
{
    // Bundle Korean glyphs instead of depending on the engine's fallback font.
    static const TSharedPtr<const FCompositeFont> Regular=MakeShared<FCompositeFont>(TEXT("Regular"),
        FPaths::ProjectContentDir()/TEXT("Slate/Fonts/NotoSansKR-Regular.otf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    static const TSharedPtr<const FCompositeFont> Heavy=MakeShared<FCompositeFont>(TEXT("Bold"),
        FPaths::ProjectContentDir()/TEXT("Slate/Fonts/NotoSansKR-Bold.otf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    return FSlateFontInfo(Bold || Size>=26 ? Heavy : Regular, Size);
}
inline FSlateFontInfo Font(int32 Size, bool Bold=false)
{
    FSlateFontInfo Info=MenuFont(Size,Bold);
    Info.Size=FMath::RoundToInt(Size*1.25f);
    return Info;
}
inline const FButtonStyle& Button(bool Outlined=false)
{
    static const FButtonStyle Plain=FButtonStyle()
        .SetNormal(FSlateNoResource())
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(1,1,1,.055f),0.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.9f,.53f,.17f,.12f),0.f))
        .SetDisabled(FSlateNoResource())
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    static const FButtonStyle Outline=FButtonStyle(Plain)
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor::Transparent,0.f,FLinearColor(.7f,.66f,.58f,.7f),1.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(1,1,1,.06f),0.f,FLinearColor(.9f,.53f,.17f),1.f))
        .SetDisabled(FSlateRoundedBoxBrush(FLinearColor::Transparent,0.f,FLinearColor(.5f,.48f,.44f,.3f),1.f));
    return Outlined ? Outline : Plain;
}
inline const FEditableTextBoxStyle& Input()
{
    static const FEditableTextBoxStyle Style=FEditableTextBoxStyle()
        .SetFont(MenuFont(18))
        .SetForegroundColor(FLinearColor(.9f,.86f,.77f))
        .SetBackgroundImageNormal(FSlateRoundedBoxBrush(FLinearColor(0,0,0,.1f),0.f,FLinearColor(.6f,.57f,.5f,.5f),1.f))
        .SetBackgroundImageHovered(FSlateRoundedBoxBrush(FLinearColor(0,0,0,.1f),0.f,FLinearColor(.8f,.75f,.65f),1.f))
        .SetBackgroundImageFocused(FSlateRoundedBoxBrush(FLinearColor(0,0,0,.1f),0.f,FLinearColor(.9f,.53f,.17f),1.f))
        .SetPadding(FMargin(12,6));
    return Style;
}
}
// [AI] 끝
