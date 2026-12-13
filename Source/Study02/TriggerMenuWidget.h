// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once
#include "Widgets/SCompoundWidget.h"
class ATriggerMenuController;
class ATriggerCombatController;
class SVerticalBox;
class SEditableTextBox;

class STriggerCombatMenu : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STriggerCombatMenu) {} SLATE_END_ARGS()
    void Construct(const FArguments&, ATriggerCombatController* Owner);
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override;
private:
    void ShowPage(bool Settings);
    TWeakObjectPtr<ATriggerCombatController> PC;
    bool bSettings = false;
};

class STriggerMenu : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STriggerMenu) {} SLATE_END_ARGS()
    void Construct(const FArguments&, ATriggerMenuController* Owner);
    void Build();
    void Refresh();
    virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
private:
    TWeakObjectPtr<ATriggerMenuController> PC;
    TSharedPtr<SVerticalBox> Rows;
    TSharedPtr<SEditableTextBox> Entry;
    int32 Selected = INDEX_NONE;
    FString Signature;
};
// [AI] 끝
