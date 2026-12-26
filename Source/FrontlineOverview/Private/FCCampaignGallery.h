#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

struct FSlateDynamicImageBrush;
class SComboButton;
class SBox;
class SFCImageInspect;

class SFCCampaignGallery final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFCCampaignGallery) {}
        SLATE_EVENT(FSimpleDelegate, OnReturnHome)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    // Constructing HQ never decodes campaign images. The active sheet is loaded on demand.
    void SetPageActive(bool bActive);
    bool HandleBack();
    virtual void Tick(const FGeometry& Geometry, double Now, float Delta) override;
private:
    FSimpleDelegate ReturnHome;
    int32 Current=0,Unlocked=0;
    FText ReadingNotice;
    bool bOpen=false, bExpanded=false, bLocationExpanded=false, bSiteExpanded=false, bNarrow=false;
    TSharedPtr<FSlateDynamicImageBrush> Sheet, LocationShot, SiteShot;
    TSharedPtr<SBox> Body;
    TSharedPtr<SComboButton> Jump;
    TSharedPtr<SFCImageInspect> Inspector;
    void LoadSheet();
    void Select(int32 Index);
    FReply ContinueStory();
    void DrawPage();
    TSharedRef<SWidget> MakeJumpMenu();
    TSharedRef<SWidget> MakePlate(bool bLocation=false,bool bSite=false);
    TSharedRef<SWidget> MakeExpanded();
    TSharedRef<SWidget> MakeRecord();
};
