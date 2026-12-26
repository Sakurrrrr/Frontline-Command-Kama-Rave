#include "FCCampaignGallery.h"
#include "FCCampaignStory.h"
#include "FCCampaignProgress.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif
#include "Brushes/SlateDynamicImageBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/DrawElements.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Widgets/SLeafWidget.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr int32 PageCount=UE_ARRAY_COUNT(FCCampaignStory::Stages);
    static_assert(PageCount==FCCampaignProgress::StageCount,"Campaign map/text count mismatch");
    FString ReadingProgressPath()
    {
        return FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Campaign/ReadingProgressV2.txt"));
    }
    int32 LoadReadingProgress()
    {
        const FString Path=ReadingProgressPath();
        if(IFileManager::Get().FileSize(*Path)!=int64(FCCampaignProgress::Prefix.size()+3))return 0;
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()!=int32(FCCampaignProgress::Prefix.size()+3))return 0;
        return FCCampaignProgress::Parse(std::string_view(reinterpret_cast<const char*>(Bytes.GetData()),Bytes.Num()));
    }
    bool SaveReadingProgress(int32 Highest)
    {
        if(!FCCampaignProgress::Valid(Highest))return false;
        // Never replace a complete record with older progress.
        const int32 Disk=LoadReadingProgress();
        if(Disk>=Highest)return true;
        const FString Final=FPaths::ConvertRelativePathToFull(ReadingProgressPath());
        const FString Root=FPaths::GetPath(Final);
        IFileManager& Files=IFileManager::Get();
        if(!Files.DirectoryExists(*Root)&&!Files.MakeDirectory(*Root,true))return false;
        const FString Temp=Final+TEXT(".")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT(".tmp");
        const auto Record=FCCampaignProgress::Encode(Highest);
#if PLATFORM_WINDOWS
        const HANDLE F=::CreateFileW(*Temp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(F==INVALID_HANDLE_VALUE)return false;
        DWORD Written=0;
        const bool bWrote=::WriteFile(F,Record.data(),DWORD(Record.size()),&Written,nullptr)!=0&&Written==Record.size();
        const bool bFlushed=bWrote&&::FlushFileBuffers(F)!=0;
        const bool bClosed=::CloseHandle(F)!=0;
        if(bFlushed&&bClosed&&::MoveFileExW(*Temp,*Final,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0)return true;
        Files.Delete(*Temp,false,false,true);
        return false;
#else
        TArray<uint8> Bytes;
        Bytes.Append(reinterpret_cast<const uint8*>(Record.data()),int32(Record.size()));
        if(FFileHelper::SaveArrayToFile(Bytes,*Temp)&&Files.Move(*Final,*Temp,true,false,false,true))return true;
        Files.Delete(*Temp,false,false,true);
        return false;
#endif
    }
    // Existing in-game map views only, separate from the authored story atlas.
    const TCHAR* LocationFile(int32 I)
    {
        return (I==1||I==2)?TEXT("Location_Shilna.png"):I==11?TEXT("Location_Atnya.png"):nullptr;
    }
    const TCHAR* LocationTitle(int32 I)
    {
        return (I==1||I==2)?TEXT("\u0418\u0433\u0440\u043e\u0432\u0430\u044f \u043a\u0430\u0440\u0442\u0430: \u0428\u0438\u043b\u044c\u043d\u0430"):
                    TEXT("\u0418\u0433\u0440\u043e\u0432\u0430\u044f \u043a\u0430\u0440\u0442\u0430: \u0410\u0442\u043d\u044f");
    }
    const FLinearColor Paper(.90f,.93f,.86f), Green(.67f,.85f,.48f), Sand(.99f,.73f,.36f);
    const FLinearColor Panel(.036f,.06f,.058f), Mat(.018f,.033f,.034f);
    FText Str(const TCHAR* T){ return FText::FromString(T); }
    TSharedRef<STextBlock> Type(const TCHAR* Text,int32 Size,const FLinearColor& Color,bool Bold=false)
    {
        return SNew(STextBlock).Text(Str(Text)).AutoWrapText(true).ColorAndOpacity(Color)
               .Font(FCoreStyle::GetDefaultFontStyle(Bold?TEXT("Bold"):TEXT("Regular"),Size));
    }
    TSharedRef<SBorder> Matte(const TSharedRef<SWidget>& Contents,const FLinearColor& Color,FMargin Pad)
    {
        return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
               .BorderBackgroundColor(Color).Padding(Pad)[Contents];
    }
}


// Inspect authored raster art at larger scale. Only the displayed image is transformed.
class SFCImageInspect final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFCImageInspect){}
        SLATE_ARGUMENT(TSharedPtr<FSlateDynamicImageBrush>, Art)
    SLATE_END_ARGS()
    void Construct(const FArguments& A)
    {
        Source=A._Art;
        SetClipping(EWidgetClipping::ClipToBounds);
    }
    virtual FVector2D ComputeDesiredSize(float) const override{return FVector2D(640,380);}
    int32 Percent()const{return FMath::RoundToInt(Zoom*100.0);}
    void ResetView(){Zoom=1.;Pan=FVector2D::ZeroVector;Invalidate(EInvalidateWidgetReason::Paint);}
    void StepZoom(bool bIn)
    {
        const auto Size=GetCachedGeometry().GetLocalSize();
        ZoomAt(Size,Size*.5,bIn?1.25:.8);
    }
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,
        FSlateWindowElementList& Draw,int32 Z,const FWidgetStyle&,bool) const override
    {
        const auto View=G.GetLocalSize();
        FSlateDrawElement::MakeBox(Draw,Z,G.ToPaintGeometry(),FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,Mat);
        if(!Source||View.X<=1.||View.Y<=1.)return Z;
        const FVector2D Size=Fit(View)*Zoom;
        const FVector2D A=(View-Size)*.5+ClampPan(View,Pan);
        FSlateDrawElement::MakeBox(Draw,Z+1,
            G.ToPaintGeometry(FVector2f(Size.X,Size.Y),FSlateLayoutTransform(FVector2f(A.X,A.Y))),
            Source.Get(),ESlateDrawEffect::None,FLinearColor::White);
        return Z+1;
    }
    virtual FReply OnMouseWheel(const FGeometry& G,const FPointerEvent& E) override
    {
        ZoomAt(G.GetLocalSize(),G.AbsoluteToLocal(E.GetScreenSpacePosition()),FMath::Pow(1.25,double(E.GetWheelDelta())));
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent& E) override
    {
        const auto K=E.GetEffectingButton();
        if(K!=EKeys::LeftMouseButton&&K!=EKeys::RightMouseButton)return FReply::Unhandled();
        DragKey=K;
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override
    {
        if(!HasMouseCapture()||DragKey==EKeys::Invalid)return FReply::Unhandled();
        const auto D=G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.AbsoluteToLocal(E.GetLastScreenSpacePosition());
        Pan=ClampPan(G.GetLocalSize(),Pan+D);
        Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E) override
    {
        if(E.GetEffectingButton()!=DragKey)return FReply::Unhandled();
        DragKey=EKeys::Invalid;
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& E) override
    {
        DragKey=EKeys::Invalid;
        SLeafWidget::OnMouseCaptureLost(E);
    }
private:
    TSharedPtr<FSlateDynamicImageBrush> Source;
    double Zoom=1.;
    FVector2D Pan=FVector2D::ZeroVector;
    FKey DragKey=EKeys::Invalid;
    FVector2D Fit(FVector2D View)const
    {
        if(!Source||View.X<=1.||View.Y<=1.)return FVector2D::ZeroVector;
        const auto B=Source->ImageSize;
        if(B.X<=0||B.Y<=0)return FVector2D::ZeroVector;
        const double Scale=FMath::Min(View.X/B.X,View.Y/B.Y);
        return FVector2D(B.X*Scale,B.Y*Scale);
    }
    FVector2D ClampPan(FVector2D View,FVector2D Desired)const
    {
        const auto Size=Fit(View)*Zoom;
        const FVector2D Limit(FMath::Max(0.,(Size.X-View.X)*.5),FMath::Max(0.,(Size.Y-View.Y)*.5));
        return FVector2D(FMath::Clamp(Desired.X,-Limit.X,Limit.X),FMath::Clamp(Desired.Y,-Limit.Y,Limit.Y));
    }
    void ZoomAt(FVector2D View,FVector2D Point,double Factor)
    {
        if(!Source||View.X<=1.||View.Y<=1.||!FMath::IsFinite(Factor)||Factor<=0.)return;
        const auto Old=ClampPan(View,Pan);
        const auto Next=FMath::Clamp(Zoom*Factor,1.,4.);
        const auto FromCenter=Point-View*.5;
        Pan=FromCenter-(FromCenter-Old)*(Next/Zoom);
        Zoom=Next;
        Pan=ClampPan(View,Pan);
        Invalidate(EInvalidateWidgetReason::Paint);
    }
};

void SFCCampaignGallery::Construct(const FArguments& Args)
{
    ReturnHome=Args._OnReturnHome;
    Current=Unlocked=LoadReadingProgress();
    SetTag(FName(TEXT("FCCampaignGallery")));
    ChildSlot[
        SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(2,0,2,6)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [Type(TEXT("\u0410\u0420\u0425\u0418\u0412 \u041a\u0410\u041c\u041f\u0410\u041d\u0418\u0418  /  2046\u20132047"),12,Green,true)]
            +SHorizontalBox::Slot().AutoWidth()
            [SNew(SButton).Tag(FName(TEXT("FCCampaignHome"))).Text(Str(TEXT("\u0412 \u0448\u0442\u0430\u0431")))
              .OnClicked_Lambda([this](){ReturnHome.ExecuteIfBound();return FReply::Handled();})]]
        +SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(Body,SBox)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,7,0,0)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(1)
            [SNew(SButton).Tag(FName(TEXT("FCCampaignPrevious"))).Text(Str(TEXT("\u2039 \u041d\u0430\u0437\u0430\u0434")))
                .IsEnabled_Lambda([this](){return Current>0;})
                .ToolTipText(Str(TEXT("\u041f\u0440\u0435\u0434\u044b\u0434\u0443\u0449\u0430\u044f \u0438\u043b\u043b\u044e\u0441\u0442\u0440\u0430\u0446\u0438\u044f")))
                .OnClicked_Lambda([this](){Select(Current-1);return FReply::Handled();})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(3,1)
            [SAssignNew(Jump,SComboButton).Tag(FName(TEXT("FCCampaignJump")))
                .OnGetMenuContent(this,&SFCCampaignGallery::MakeJumpMenu)
                .ButtonContent()[SNew(STextBlock).Justification(ETextJustify::Center)
                   .Text_Lambda([this](){return FText::FromString(FString::Printf(TEXT("\u0425\u0440\u043e\u043d\u043e\u043b\u043e\u0433\u0438\u044f   %02d / %02d"),Current+1,PageCount));})]]
            +SHorizontalBox::Slot().AutoWidth().Padding(1)
            [SNew(SButton).Tag(FName(TEXT("FCCampaignExpand"))).IsEnabled_Lambda([this](){return bExpanded||Sheet.IsValid();})
                .Text_Lambda([this](){return Str(bExpanded?TEXT("\u041a \u043e\u043f\u0438\u0441\u0430\u043d\u0438\u044e"):TEXT("\u0412\u0441\u044f \u043a\u0430\u0440\u0442\u0430"));})
                .OnClicked_Lambda([this](){bExpanded=!bExpanded;bLocationExpanded=false;bSiteExpanded=false;DrawPage();return FReply::Handled();})]
            +SHorizontalBox::Slot().AutoWidth().Padding(1)
            [SNew(SButton).Tag(FName(TEXT("FCCampaignNext"))).Text(Str(TEXT("\u0414\u0430\u043b\u0435\u0435 \u203a")))
                .IsEnabled_Lambda([this](){return FCCampaignProgress::CanView(Current+1,Unlocked);})
                .ToolTipText(Str(TEXT("\u0421\u043b\u0435\u0434\u0443\u044e\u0449\u0430\u044f \u0438\u043b\u043b\u044e\u0441\u0442\u0440\u0430\u0446\u0438\u044f")))
                .OnClicked_Lambda([this](){Select(Current+1);return FReply::Handled();})]]
    ];
}

void SFCCampaignGallery::Tick(const FGeometry& G,double Now,float Delta)
{
    SCompoundWidget::Tick(G,Now,Delta);
    if(!bOpen)return;
    const bool Narrow=G.GetLocalSize().X<790.f;
    if(Narrow!=bNarrow){bNarrow=Narrow;DrawPage();}
}

void SFCCampaignGallery::LoadSheet()
{
    if(!FApp::CanEverRender() || FParse::Param(FCommandLine::Get(),TEXT("nullrhi")) ||
       !FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())return;
    const FString Name=FString::Printf(TEXT("%02d_Map.png"),Current+1);
    const FString Path=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CampaignAtlas"),Name);
    const FName Key(*Path);
    const FIntPoint Size=FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(Key);
    if(Size.X>0 && Size.Y>0)
        Sheet=MakeShared<FSlateDynamicImageBrush>(Key,FVector2D(Size.X,Size.Y));
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_CAMPAIGN_PLATE stage=%02d width=%d height=%d"),Current+1,Size.X,Size.Y);
    // Winter reuses the already-authored November snapshot. Every other stage has its own existing export.
    const int32 SiteNumber=Current<=8?Current+1:Current==9?9:Current;
    const FString SiteName=FString::Printf(TEXT("Site_%02d.png"),SiteNumber);
    const FName SiteKey(*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CampaignAtlas"),SiteName));
    const FIntPoint SiteSize=FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(SiteKey);
    if(SiteSize.X>0&&SiteSize.Y>0)
        SiteShot=MakeShared<FSlateDynamicImageBrush>(SiteKey,FVector2D(SiteSize.X,SiteSize.Y));
    if(const TCHAR* LocalName=LocationFile(Current)){
        const FName LocalKey(*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CampaignAtlas"),LocalName));
        const FIntPoint LocalSize=FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(LocalKey);
        if(LocalSize.X>0&&LocalSize.Y>0)
            LocationShot=MakeShared<FSlateDynamicImageBrush>(LocalKey,FVector2D(LocalSize.X,LocalSize.Y));
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_CAMPAIGN_LOCAL stage=%02d width=%d height=%d"),Current+1,LocalSize.X,LocalSize.Y);
    }
}

void SFCCampaignGallery::SetPageActive(bool Active)
{
    if(Active==bOpen)return;
    bOpen=Active;
    Body->SetContent(SNullWidget::NullWidget);
    if(!bOpen){if(Jump&&Jump->IsOpen())Jump->SetIsOpen(false);bExpanded=false;bLocationExpanded=false;bSiteExpanded=false; Inspector.Reset(); Sheet.Reset();LocationShot.Reset();SiteShot.Reset();return;}
    Unlocked=FMath::Max(Unlocked,LoadReadingProgress());
    LoadSheet();
    DrawPage();
}

bool SFCCampaignGallery::HandleBack()
{
    if(!bOpen)return false;
    if(Jump&&Jump->IsOpen()){Jump->SetIsOpen(false);return true;}
    if(bExpanded){bExpanded=false;bLocationExpanded=false;bSiteExpanded=false;DrawPage();return true;}
    ReturnHome.ExecuteIfBound();
    return true;
}

void SFCCampaignGallery::Select(int32 Index)
{
    if(!bOpen||!FCCampaignProgress::CanView(Index,Unlocked))return;
    if(Jump&&Jump->IsOpen())Jump->SetIsOpen(false);
    if(Index==Current)return;
    Body->SetContent(SNullWidget::NullWidget);
    Inspector.Reset();Sheet.Reset();LocationShot.Reset();SiteShot.Reset();
    if(bLocationExpanded||bSiteExpanded)bExpanded=false;
    bLocationExpanded=false;bSiteExpanded=false;
    Current=Index;
    ReadingNotice=FText::GetEmpty();
    LoadSheet();
    DrawPage();
}

FReply SFCCampaignGallery::ContinueStory()
{
    if(!bOpen||bExpanded||Current+1>=PageCount)return FReply::Handled();
    const int32 NewHighest=FCCampaignProgress::Advance(Current,Unlocked);
    if(NewHighest>Unlocked){
        if(!SaveReadingProgress(NewHighest)){
            ReadingNotice=Str(TEXT("\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c \u0447\u0442\u0435\u043d\u0438\u0435. \u041f\u043e\u043f\u0440\u043e\u0431\u0443\u0439 \u0435\u0449\u0451 \u0440\u0430\u0437."));
            return FReply::Handled();
        }
        Unlocked=NewHighest;
    }
    Select(Current+1);
    // Focus a persistent control; the story body was replaced.
    return Jump?FReply::Handled().SetUserFocus(Jump.ToSharedRef(),EFocusCause::Navigation):FReply::Handled();
}

TSharedRef<SWidget> SFCCampaignGallery::MakeJumpMenu()
{
    auto List=SNew(SVerticalBox);
    for(int32 I=0;I<=Unlocked;++I){
        const auto& R=FCCampaignStory::Stages[I];
        List->AddSlot().AutoHeight().Padding(1)[SNew(SButton).HAlign(HAlign_Left)
            .ButtonColorAndOpacity(I==Current?Green:Paper)
            .Text(FText::FromString(FString::Printf(TEXT("%02d   %s   /   %s"),I+1,R.Chapter,R.Title)))
            .OnClicked_Lambda([this,I](){Select(I);return FReply::Handled();})];
    }
    if(Unlocked+1<PageCount)
        List->AddSlot().AutoHeight().Padding(5)[Type(TEXT("\u0414\u0430\u043b\u044c\u0448\u0435 \u2014 \u043f\u043e \u043c\u0435\u0440\u0435 \u0447\u0442\u0435\u043d\u0438\u044f."),11,Sand)];
    return SNew(SBox).MaxDesiredHeight(310.f)[SNew(SScrollBox).ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)+SScrollBox::Slot()[List]];
}

TSharedRef<SWidget> SFCCampaignGallery::MakePlate(bool bLocation,bool bSite)
{
    const auto& Art=bSite?SiteShot:bLocation?LocationShot:Sheet;
    if(!Art)return Matte(Type(TEXT("\u0418\u043b\u043b\u044e\u0441\u0442\u0440\u0430\u0446\u0438\u044f \u043d\u0435\u0434\u043e\u0441\u0442\u0443\u043f\u043d\u0430. \u0425\u0440\u043e\u043d\u0438\u043a\u0443 \u044d\u0442\u043e\u0439 \u0433\u043b\u0430\u0432\u044b \u043c\u043e\u0436\u043d\u043e \u043f\u0440\u043e\u0447\u0438\u0442\u0430\u0442\u044c \u0432 \u043e\u043f\u0438\u0441\u0430\u043d\u0438\u0438."),15,Sand),Mat,FMargin(16));
    return Matte(SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SImage).Tag(FName(bSite?TEXT("FCCampaignAuthorSnapshot"):bLocation?TEXT("FCCampaignLocation"):TEXT("FCCampaignMap"))).Image_Lambda([Art](){return Art.Get();})
             .ToolTipText(Str(bSite?TEXT("\u0410\u0432\u0442\u043e\u0440\u0441\u043a\u0438\u0439 \u0441\u043d\u0438\u043c\u043e\u043a"):bLocation?LocationTitle(Current):FCCampaignStory::Stages[Current].Caption))],Mat,FMargin(5));
}

TSharedRef<SWidget> SFCCampaignGallery::MakeRecord()
{
    const auto& R=FCCampaignStory::Stages[Current];
    auto V=SNew(SVerticalBox);
    auto Line=[&](const TCHAR* T,int32 S,const FLinearColor& C,bool B,float Gap){
        V->AddSlot().AutoHeight().Padding(0,Gap,0,0)[Type(T,S,C,B)];
    };
    Line(R.Chapter,12,Green,true,0);
    Line(R.Title,bNarrow?21:25,Paper,true,4);
    Line(R.Dates,14,Sand,false,4);
    Line(TEXT("\u041d\u0430 \u0438\u043b\u043b\u044e\u0441\u0442\u0440\u0430\u0446\u0438\u0438"),12,Green,true,17);
    Line(R.Caption,14,Paper,false,4);
    if(SiteShot){
        V->AddSlot().AutoHeight().Padding(0,10,0,3)
        [SNew(SButton).Tag(FName(TEXT("FCCampaignAuthorSnapshotOpen")))
            .ContentPadding(FMargin(8,7)).HAlign(HAlign_Fill).ButtonColorAndOpacity(Sand)
            .Text(Str(TEXT("\u0410\u0432\u0442\u043e\u0440\u0441\u043a\u0438\u0439 \u0441\u043d\u0438\u043c\u043e\u043a  >")))
            .OnClicked_Lambda([this](){
                bExpanded=true;bSiteExpanded=true;bLocationExpanded=false;DrawPage();
                return Jump?FReply::Handled().SetUserFocus(Jump.ToSharedRef(),EFocusCause::Navigation):FReply::Handled();
            })];
        Line(TEXT("\u041e\u0440\u0438\u0433\u0438\u043d\u0430\u043b\u044c\u043d\u044b\u0439 \u043a\u0430\u0434\u0440 \u0430\u0442\u043b\u0430\u0441\u0430 \u0441 \u0430\u0432\u0442\u043e\u0440\u0441\u043a\u0438\u043c\u0438 \u043f\u043e\u043c\u0435\u0442\u043a\u0430\u043c\u0438."),12,Green,false,2);
    }
    if(LocationShot){
        Line(LocationTitle(Current),13,Sand,true,14);
        V->AddSlot().AutoHeight().Padding(0,5,0,3)
        [SNew(SButton).Tag(FName(TEXT("FCCampaignLocationExpand")))
            .ButtonStyle(FCoreStyle::Get(),"NoBorder").ContentPadding(0)
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill)
            .OnClicked_Lambda([this](){
                bExpanded=true;bLocationExpanded=true;bSiteExpanded=false;DrawPage();
                return Jump?FReply::Handled().SetUserFocus(Jump.ToSharedRef(),EFocusCause::Navigation):FReply::Handled();
            })
            [SNew(SBox).HeightOverride(215.f)[MakePlate(true)]]];
        Line(TEXT("\u041a\u0430\u0434\u0440 \u0438\u0433\u0440\u044b. \u041d\u0430\u0436\u043c\u0438, \u0447\u0442\u043e\u0431\u044b \u0440\u0430\u0441\u0441\u043c\u043e\u0442\u0440\u0435\u0442\u044c \u043a\u0430\u0440\u0442\u0443."),12,Green,false,3);
    }
    Line(TEXT("\u0425\u0440\u043e\u043d\u0438\u043a\u0430"),12,Green,true,17);
    Line(R.Story,15,Paper,false,4);
    if(R.People&&*R.People){
        Line(TEXT("\u0414\u0435\u0439\u0441\u0442\u0432\u0443\u044e\u0449\u0438\u0435 \u043b\u0438\u0446\u0430"),12,Green,true,17);
        Line(R.People,14,Paper,false,4);
    }
    if(R.Outcome&&*R.Outcome){
        Line(TEXT("\u041d\u0430 \u043a\u043e\u043d\u0443"),12,Green,true,17);
        Line(R.Outcome,14,Paper,false,4);
    }
    Line(TEXT("\u0412\u044b\u043c\u044b\u0448\u043b\u0435\u043d\u043d\u0430\u044f \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u044f Frontline Command: Kama Rave."),10,Green,false,20);
    Line(TEXT("\u041e\u0441\u043d\u043e\u0432\u0430: \u00a9 OpenStreetMap contributors \u00b7 Natural Earth."),10,Green,false,4);
    if(Current+1<PageCount){
        // Unlocking is only an explicit reading action at the bottom of the current narrative.
        V->AddSlot().AutoHeight().Padding(0,18,0,4)
        [SNew(SButton).Tag(FName(TEXT("FCCampaignContinue"))).ButtonColorAndOpacity(Green)
            .HAlign(HAlign_Center).ContentPadding(FMargin(8,10))
            .Text(Str(TEXT("\u041f\u0440\u043e\u0434\u043e\u043b\u0436\u0438\u0442\u044c \u0441\u044e\u0436\u0435\u0442   \u203a")))
            .OnClicked(this,&SFCCampaignGallery::ContinueStory)];
        V->AddSlot().AutoHeight()
        [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Sand)
            .Text_Lambda([this](){return ReadingNotice;})
            .Visibility_Lambda([this](){return ReadingNotice.IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})];
    }else{
        Line(TEXT("\u041f\u0440\u043e\u0434\u043e\u043b\u0436\u0435\u043d\u0438\u0435 \u0441\u043b\u0435\u0434\u0443\u0435\u0442."),13,Sand,true,15);
    }
    return Matte(V,Panel,FMargin(bNarrow?12:19,14));
}

TSharedRef<SWidget> SFCCampaignGallery::MakeExpanded()
{
    const auto Art=bSiteExpanded?SiteShot:bLocationExpanded?LocationShot:Sheet;
    if(!Art)return MakePlate(bLocationExpanded,bSiteExpanded);
    return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(2,0,2,5)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(2,0)
            [SNew(SButton).Tag(FName(TEXT("FCCampaignZoomOut"))).Text(Str(TEXT("\u2212")))
                .IsEnabled_Lambda([this](){return Inspector&&Inspector->Percent()>100;})
                .OnClicked_Lambda([this](){if(Inspector)Inspector->StepZoom(false);return FReply::Handled();})]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5,0)
            [SNew(STextBlock).ColorAndOpacity(Sand)
                .Text_Lambda([this](){return FText::FromString(FString::Printf(TEXT("%d%%"),Inspector?Inspector->Percent():100));})]
            +SHorizontalBox::Slot().AutoWidth().Padding(2,0)
            [SNew(SButton).Tag(FName(TEXT("FCCampaignZoomIn"))).Text(Str(TEXT("+")))
                .IsEnabled_Lambda([this](){return Inspector&&Inspector->Percent()<400;})
                .OnClicked_Lambda([this](){if(Inspector)Inspector->StepZoom(true);return FReply::Handled();})]
            +SHorizontalBox::Slot().AutoWidth().Padding(4,0)
            [SNew(SButton).Tag(FName(TEXT("FCCampaignZoomFit"))).Text(Str(TEXT("\u0412\u043f\u0438\u0441\u0430\u0442\u044c")))
                .OnClicked_Lambda([this](){if(Inspector)Inspector->ResetView();return FReply::Handled();})]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(6,0)
            [Type(TEXT("\u041a\u043e\u043b\u0435\u0441\u043e \u2014 \u043c\u0430\u0441\u0448\u0442\u0430\u0431, \u041b\u041a\u041c \u2014 \u0441\u0434\u0432\u0438\u0433"),10,Green)]]
        +SVerticalBox::Slot().FillHeight(1.f)
        [SAssignNew(Inspector,SFCImageInspect).Tag(FName(bSiteExpanded?TEXT("FCCampaignAuthorSnapshot"):bLocationExpanded?TEXT("FCCampaignLocation"):TEXT("FCCampaignMap"))).Art(Art)];
}

void SFCCampaignGallery::DrawPage()
{
    if(!Body||!bOpen)return;
    Inspector.Reset();
    if(bExpanded){
        Body->SetContent(MakeExpanded());
    }else if(bNarrow){
        Body->SetContent(SNew(SScrollBox).ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)
            +SScrollBox::Slot()[SNew(SBox).HeightOverride_Lambda([this](){
                return FOptionalSize(FMath::Clamp(float(GetCachedGeometry().GetLocalSize().X)*.53f,135.f,285.f));})[MakePlate()]]
            +SScrollBox::Slot().Padding(0,6,0,0)[MakeRecord()]);
    }else{
        Body->SetContent(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1.43f).Padding(0,0,6,0)[MakePlate()]
            +SHorizontalBox::Slot().FillWidth(1.f)[SNew(SScrollBox).ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)+SScrollBox::Slot()[MakeRecord()]]);
    }
}
