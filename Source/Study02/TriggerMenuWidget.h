#pragma once
#include "Widgets/SCompoundWidget.h"
class ATriggerMenuController;
class SVerticalBox;
class SEditableTextBox;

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
