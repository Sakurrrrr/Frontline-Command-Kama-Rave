#include "FCLocalSession.h"
#include "FCReserveArt.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"
#include "Styling/CoreStyle.h"
#include "FCMatchLaunch.h"
#include "FCFullPortUnits.h"
#include "FCOverviewMap.h"
#include "FCAuthoredMap.h"
#include "FCShilnaLanHudLayout.h"
#include "FCOverview.h"
#include "FCWingHUD.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "FCRustRosterLabels.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Framework/Application/SlateApplication.h"
#include "InputKeyEventArgs.h"
#include "FCRevisionTestPointer.h"
#include "Containers/StringConv.h"
#include "Engine/GameInstance.h"
#include "UObject/Package.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "InputCoreTypes.h"
#include "HAL/PlatformTime.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif
#include "Components/InputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Brushes/SlateColorBrush.h"
#include "UObject/Package.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FrontlineLocalSession"

namespace
{
    FString UnrealString(std::string_view V)
    {
        const FUTF8ToTCHAR S(V.data(),static_cast<int32>(V.size()));
        return FString(S.Length(),S.Get());
    }
    bool IsLocalMatch(APlayerController* PC)
    {
        return PC && PC->IsLocalController() && PC->GetWorld() && PC->GetWorld()->GetNetMode()==NM_Standalone;
    }

    bool NormalizeLocalOptions(const FString& Raw,FString& Canonical)
    {
        // The engine may prepend a local player Name to an otherwise absolute travel URL.
        // Strip that one engine-owned cosmetic field; the strict four-field contract still
        // rejects duplicate, missing, or unknown match fields.
        if(Raw.IsEmpty()||Raw.Len()>310)return false;
        const FString Source=Raw.StartsWith(TEXT("?"))?Raw.RightChop(1):Raw;
        TArray<FString> Parts;
        Source.ParseIntoArray(Parts,TEXT("?"),false);
        bool bSeenName=false;
        Canonical.Reset();
        for(const FString& Part:Parts)
        {
            if(Part.IsEmpty())return false;
            if(Part.StartsWith(TEXT("Name="),ESearchCase::CaseSensitive))
            {
                const FString Name=Part.RightChop(5);
                if(bSeenName||Name.IsEmpty()||Name.Len()>32)return false;
                for(TCHAR Char:Name)
                    if(!((Char>=TEXT('a')&&Char<=TEXT('z'))||(Char>=TEXT('A')&&Char<=TEXT('Z'))||
                         (Char>=TEXT('0')&&Char<=TEXT('9'))||Char==TEXT('_')||Char==TEXT('-')))return false;
                bSeenName=true;
                continue;
            }
            if(!Canonical.IsEmpty())Canonical+=TEXT("?");
            Canonical+=Part;
        }
        return !Canonical.IsEmpty()&&Canonical.Len()<=256;
    }


    int32 SoloQuickSlot(const FKey& Key)
    {
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
        for(int32 I=0;I<UE_ARRAY_COUNT(Keys);++I)if(Key==Keys[I])return I;
        return INDEX_NONE;
    }
    FText SoloCardAvailability(const FCSoloShop::Tile& Tile)
    {
        using Block=FCSoloShop::Block;
        switch(Tile.Reason)
        {
            case Block::None:return LOCTEXT("ReserveCanBuy","Доступно к покупке.");
            case Block::SoldOut:return LOCTEXT("ReserveSoldOut","Лимит этой карточки исчерпан.");
            case Block::Insufficient:return FText::Format(LOCTEXT("ReserveNeedMore","Не хватает очков: {0}."),FText::AsNumber(Tile.Shortfall));
            case Block::NotNow:return LOCTEXT("ReserveNotNow","Сейчас покупка невозможна.");
            default:return LOCTEXT("ReserveNoCardData","Карточка недоступна.");
        }
    }
    // Stock takes priority: waiting for income cannot replenish a sold-out card.
    bool SoloNeedsFunds(const FCSoloShop::Tile& Tile)
    {
        return Tile.Reason==FCSoloShop::Block::Insufficient && Tile.Shortfall>0;
    }
    FSlateColor SoloReserveInk(const std::optional<FCSoloShop::Tile>& Live)
    {
        if(!Live)return FSlateColor::UseForeground();
        const FColor Ink=SoloNeedsFunds(*Live)?FColor(255,132,108):FColor(223,233,221);
        return FSlateColor(FLinearColor::FromSRGBColor(Ink));
    }
    FText SoloReserveCaption(const FString& Label,const FCSoloShop::Tile& Live)
    {
        const FText Counts=FText::Format(LOCTEXT("ReserveTileLiveCounts","{0}\nЦена: {1} | запас: {2}/{3}"),
            FText::FromString(Label),FText::AsNumber(Live.Price),FText::AsNumber(Live.Stock),FText::AsNumber(Live.InitialStock));
        if(!SoloNeedsFunds(Live))return Counts;
        return FText::Format(LOCTEXT("ReserveTileWithShortfall","{0}\n{1}"),Counts,SoloCardAvailability(Live));
    }

    // Mouse and keyboard use the same three buttons. Selection belongs to the match,
    // never to this short-lived widget (the shop is reconstructed on each open).
    DECLARE_DELEGATE_OneParam(FFCReserveEntryPick,int32);

    class SFCReserveEntryPicker final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFCReserveEntryPicker){}
            SLATE_ATTRIBUTE(bool,CanChoose)
            SLATE_ATTRIBUTE(int32,SelectedEntry)
            SLATE_ATTRIBUTE(int32,EntryCount)
            SLATE_ARGUMENT(TFunction<FText(int32)>,EntryCaption)
            SLATE_ARGUMENT(TFunction<bool(int32)>,EntryOpen)
            SLATE_EVENT(FFCReserveEntryPick,OnPick)
        SLATE_END_ARGS()

        void Construct(const FArguments& P)
        {
            CanChoose=P._CanChoose;
            SelectedEntry=P._SelectedEntry;
            OnPick=P._OnPick;
            EntryCount=P._EntryCount;
            EntryCaption=P._EntryCaption;
            EntryOpen=P._EntryOpen;
            const auto Buttons=SNew(SHorizontalBox);
            for(int32 I=0;I<4;++I)
            {
                Buttons->AddSlot().FillWidth(1.f).Padding(2)
                [
                    SNew(SButton).HAlign(HAlign_Center)
                    .Visibility_Lambda([this,I](){return I<EntryCount.Get(3)?EVisibility::Visible:EVisibility::Collapsed;})
                    .IsEnabled_Lambda([this,I](){return Open(I);})
                    .ToolTipText_Lambda([this,I](){return Caption(I);})
                    .OnClicked_Lambda([this,I](){Choose(I);return FReply::Handled();})
                    [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this,I](){return Caption(I);})]
                ];
            }
            ChildSlot
            [SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(2,0)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return Hint();})]
                +SVerticalBox::Slot().AutoHeight()[Buttons]];
        }

        bool CanNavigate() const { return CanChoose.Get(false)&&OnPick.IsBound(); }
        bool Open(int32 I) const
        {return CanNavigate()&&I>=0&&I<EntryCount.Get(3)&&(!EntryOpen||EntryOpen(I));}
        FText Caption(int32 I) const
        {
            if(EntryCaption&&I>=0&&I<EntryCount.Get(3))
                if(const auto Custom=EntryCaption(I);!Custom.IsEmpty())
                    return SelectedEntry.Get(INDEX_NONE)==I?FText::Format(LOCTEXT("CapturedEntrySelected","{0} (выбрано)"),Custom):Custom;
            const FText Names[]={LOCTEXT("ReserveEntryLeft","Слева"),LOCTEXT("ReserveEntryCenter","По центру"),LOCTEXT("ReserveEntryRight","Справа")};
            if(I<0||I>=UE_ARRAY_COUNT(Names))return FText::GetEmpty();
            return SelectedEntry.Get(INDEX_NONE)==I
                ?FText::Format(LOCTEXT("ReserveEntrySelected","{0} (выбрано)"),Names[I]):Names[I];
        }
        FText Hint() const
        {
            if(EntryCount.Get(3)==4)
            {
                bool Available=false;for(int32 I=0;I<4;++I)Available|=Open(I);
                return Available?LOCTEXT("CapturedEntryExplain","Выбери захваченный въезд для резерва. Спорные въезды закрыты."):
                    LOCTEXT("CapturedEntryUnavailable","Резерв закрыт: захвати въезд штабом и удерживай его.");
            }
            return CanNavigate()
                ?LOCTEXT("ReserveEntryExplanation","Где появится следующая фигура? Выбор точки не покупает карточку.")
                :LOCTEXT("ReserveEntryUnavailable","Сейчас нельзя изменить точку появления.");
        }
        void Choose(int32 I)
        {
            if(Open(I)&&SelectedEntry.Get(INDEX_NONE)!=I)OnPick.ExecuteIfBound(I);
        }
    private:
        TAttribute<bool> CanChoose;
        TAttribute<int32> SelectedEntry,EntryCount;
        TFunction<FText(int32)> EntryCaption;
        TFunction<bool(int32)> EntryOpen;
        FFCReserveEntryPick OnPick;
    };

    class SFCSoloShop final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFCSoloShop){}
            SLATE_ARGUMENT(AFCLocalNavigationController*,Controller)
        SLATE_END_ARGS()
        bool SupportsKeyboardFocus() const override { return true; }
        // Keep UI-only focus and the purchase/order barrier intact. Feed only camera
        // controls from Slate into the same local camera integrator as normal play.
        using CameraButton=FCReserveCamera::Key;
        struct Binding {const FKey* Native;CameraButton Camera;};
        inline static constexpr Binding CameraBindings[]={
            {&EKeys::W,CameraButton::Forward},
            {&EKeys::Up,CameraButton::Up},
            {&EKeys::S,CameraButton::Back},
            {&EKeys::Down,CameraButton::Down},
            {&EKeys::A,CameraButton::Left},
            {&EKeys::Left,CameraButton::ArrowLeft},
            {&EKeys::D,CameraButton::Right},
            {&EKeys::Right,CameraButton::ArrowRight},
            {&EKeys::Q,CameraButton::YawLeft},
            {&EKeys::E,CameraButton::YawRight},
            {&EKeys::PageUp,CameraButton::PitchUp},
            {&EKeys::R,CameraButton::PitchUpAlt},
            {&EKeys::PageDown,CameraButton::PitchDown},
            {&EKeys::F,CameraButton::PitchDownAlt},
            {&EKeys::LeftShift,CameraButton::ShiftL},
            {&EKeys::RightShift,CameraButton::ShiftR},
            {&EKeys::LeftControl,CameraButton::CtrlL},
            {&EKeys::RightControl,CameraButton::CtrlR},
            {&EKeys::Equals,CameraButton::ZoomIn},
            {&EKeys::Hyphen,CameraButton::ZoomOut}
        };
        static CameraButton CameraKey(const FKey& K)
        {for(const auto& B:CameraBindings)if(K==*B.Native)return B.Camera;return CameraButton::None;}
        FCReserveCamera::Frame ConsumeCamera()
        {
            // Alt-Tab or any other transfer of focus must not leave movement latched.
            if(!FSlateApplication::IsInitialized()||!FSlateApplication::Get().IsActive()||!HasAnyUserFocusOrFocusedDescendants())Input={};
            const auto Out=Input; Input.FinishFrame();return Out;
        }
        bool OverPanel(const FPointerEvent& E) const
        {
            return !Panel.IsValid()||Panel->GetCachedGeometry().IsUnderLocation(E.GetScreenSpacePosition());
        }
        FReply OnKeyUp(const FGeometry&,const FKeyEvent& Event) override
        {
            const auto K=CameraKey(Event.GetKey());if(K==FCReserveCamera::Key::None)return FReply::Unhandled();
            Input.Set(K,false);return FReply::Handled();
        }
        FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent& E) override
        {
            if(E.GetEffectingButton()==EKeys::MiddleMouseButton&&!OverPanel(E)){
                Input.Orbit=true;return FReply::Handled().SetUserFocus(SharedThis(this)).CaptureMouse(SharedThis(this));
            }
            // Outside the panel the shop still owns the click; never select a unit.
            return FReply::Handled().SetUserFocus(SharedThis(this));
        }
        FReply OnMouseMove(const FGeometry&,const FPointerEvent& E) override
        {
            if(!Input.Orbit||!HasMouseCapture())return FReply::Unhandled();
            const auto D=E.GetCursorDelta();Input.DX+=D.X;Input.DY-=D.Y;return FReply::Handled();
        }
        FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E) override
        {
            if(E.GetEffectingButton()==EKeys::MiddleMouseButton&&HasMouseCapture()){
                Input.Orbit=false;return FReply::Handled().ReleaseMouseCapture();
            }
            return FReply::Handled();
        }
        void OnMouseCaptureLost(const FCaptureLostEvent& E) override
        {Input.Orbit=false;Input.DX=Input.DY=0.;SCompoundWidget::OnMouseCaptureLost(E);}
        FReply OnMouseWheel(const FGeometry&,const FPointerEvent& E) override
        {
            if(!OverPanel(E)&&!Input.Orbit)Input.Wheel+=E.GetWheelDelta();
            // The scroll-box children above got first refusal; never zoom under the panel.
            return FReply::Handled();
        }

        FReply OnPreviewKeyDown(const FGeometry&,const FKeyEvent& Event) override
        {
            if(Event.GetKey()==EKeys::V||Event.GetKey()==EKeys::B||Event.GetKey()==EKeys::Escape){if(!Event.IsRepeat())return Close();return FReply::Handled();}
            const auto K=CameraKey(Event.GetKey());
            if(K!=FCReserveCamera::Key::None){Input.Set(K,true,Event.IsRepeat());return FReply::Handled();}
            const int32 Slot=SoloQuickSlot(Event.GetKey());
            if(Slot!=INDEX_NONE&&!Event.IsRepeat()&&!Event.IsControlDown()&&!Event.IsAltDown()&&!Event.IsShiftDown())
            {
                if(auto* Game=Mode()){Game->PurchaseSoloQuickSlot(Slot);if(Hangar)Rebuild();}
                return FReply::Handled();
            }
            return FReply::Unhandled();
        }
        void Construct(const FArguments& P)
        {
            Owner=P._Controller;
            Atlas.Reset(FCReserveArt::Load());
            if(Atlas.IsValid()){
                Brushes.SetNum(FCWorkshopFacts::TileCount);
                for(int32 I=0;I<Brushes.Num();++I){
                    auto& B=Brushes[I];B.DrawAs=ESlateBrushDrawType::Image;B.SetResourceObject(Atlas.Get());
                    B.ImageSize=FVector2D(112,64);B.SetUVRegion(FCReserveArt::Region(I));
                }
            }
            // Preserve a pan or modifier that was already held before opening the shop.
            if(Owner.IsValid())for(const auto& B:CameraBindings)if(Owner->IsInputKeyDown(*B.Native))Input.Set(B.Camera,true,true);
            if(const auto* Game=Mode())if(const auto Shop=Game->GetSoloShopView())
            {
                for(int32 I=0;I<FCSoloShop::Tabs;++I)Counts[I]=static_cast<int32>(Shop->Categories[I].size());
                Category=FCSoloShop::StartingCategory(*Shop,Owner.IsValid()?Owner->GetPreferredShopTab():INDEX_NONE);
            }
            const auto Tabs=SNew(SHorizontalBox);
            const FText Labels[]={
                LOCTEXT("TabRecon","РЗВ"),LOCTEXT("TabInfantry","ПЕХ"),LOCTEXT("TabHeavy","ТНК"),LOCTEXT("TabSupport","ПДР"),
                LOCTEXT("TabRepair","РЕМ"),LOCTEXT("TabTransport","ТРН"),LOCTEXT("TabRotor","ВРТ"),LOCTEXT("TabAircraft","СМЛ")};
            for(int32 I=0;I<FCSoloShop::Tabs;++I)
                Tabs->AddSlot().FillWidth(1.f).Padding(2)
                [
                    SNew(SButton).HAlign(HAlign_Center)
                    .Text(FText::Format(LOCTEXT("ReserveCategoryCount","{0} {1}"),Labels[I],FText::AsNumber(Counts[I])))
                    .IsEnabled(Counts[I]>0)
                    .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(!Hangar&&I==Category?FLinearColor(.60f,.84f,.37f):FLinearColor(.22f,.33f,.30f));})
                    .OnClicked_Lambda([this,I](){ClearCarrierChoice();Hangar=false;Notice=FText::GetEmpty();Category=I;if(Owner.IsValid())Owner->SetPreferredShopTab(I);Rebuild();return FReply::Handled();})
                ];
            const auto Entries=SNew(SFCReserveEntryPicker)
                .CanChoose_Lambda([this](){const auto* Game=Mode();return Game&&Game->IsSoloShopAvailable();})
                .SelectedEntry_Lambda([this](){const auto* Game=Mode();return Game?Game->GetSoloReserveEntry():INDEX_NONE;})
                .EntryCount_Lambda([this](){const auto* Game=Mode();return Game?Game->GetSoloReserveEntryCount():3;})
                .EntryCaption([this](int32 I){const auto* Game=Mode();return Game?Game->GetSoloReserveEntryLabel(I):FText::GetEmpty();})
                .EntryOpen([this](int32 I){const auto* Game=Mode();return Game&&Game->CanSetSoloReserveEntry(I);})
                .OnPick_Lambda([this](int32 Entry){if(auto* Game=Mode())Game->SetSoloReserveEntry(Entry);});
            ChildSlot.HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(16)
            [SAssignNew(Panel,SBox).WidthOverride(760.f)
              [SNew(SBorder).Padding(12).BorderBackgroundColor(FLinearColor(.025f,.039f,.046f,.96f))
                [SNew(SVerticalBox)
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                  [SNew(STextBlock).Text_Lambda([this]()
                    {
                        const auto* Game=Mode();
                        return FText::Format(LOCTEXT("ReserveHeader","Резерв колоды. Очки: {0} (+{1}/с)"),
                            FText::AsNumber(Game?Game->GetSoloShopBalance():0),FText::AsNumber(Game?Game->GetSoloShopIncome():0));
                    })]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                  [SNew(SButton).HAlign(HAlign_Center)
                    .ButtonColorAndOpacity_Lambda([this](){return FSlateColor(Hangar?FLinearColor(.70f,.89f,.44f):FLinearColor(.25f,.48f,.50f));})
                    .Text_Lambda([this](){
                        const auto* G=Mode();
                        return FText::FromString(FString::Printf(TEXT("АЭРОДРОМ   /   готово %d     %s"),G?G->ReadyAircraftTotal():0,
                            Hangar?TEXT("•   вернуться в резерв"):TEXT("•   открыть панель вылета")));})
                    .OnClicked_Lambda([this](){ClearCarrierChoice();Hangar=!Hangar;Notice=FText::GetEmpty();Rebuild();return FReply::Handled();})]
                  +SVerticalBox::Slot().AutoHeight()[Tabs]
                  +SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility_Lambda([this](){return Hangar?EVisibility::Collapsed:EVisibility::Visible;})[Entries]]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                  [
                    SNew(SButton).HAlign(HAlign_Left).Visibility_Lambda([this](){return Hangar?EVisibility::Collapsed:EVisibility::Visible;})
                    .Text_Lambda([this]()
                    {
                        const auto HQ=Current(48);
                        return HQ?FText::Format(LOCTEXT("ReserveHqLiveCounts","КШМ    •    {0} очков | в наличии: {1}/{2}"),
                            FText::AsNumber(HQ->Price),FText::AsNumber(HQ->Stock),FText::AsNumber(HQ->InitialStock)):LOCTEXT("ReserveHqUnavailable","Штабная фигура недоступна.");
                    })
                    .ToolTipText_Lambda([this](){const auto HQ=Current(48);return HQ?SoloCardAvailability(*HQ):FText::GetEmpty();})
                    .IsEnabled_Lambda([this](){const auto HQ=Current(48);return HQ&&HQ->BuyEnabled;})
                    .OnClicked_Lambda([this]()
                    {
                        auto* GameMode=Mode();
                        Notice=GameMode&&GameMode->PurchaseSoloShopCard(48)
                            ?LOCTEXT("ReserveHqBought","КШМ прибыла.")
                            :LOCTEXT("ReserveHqFailed","Место недоступно. Очки не списаны.");
                        return FReply::Handled();
                    })
                  ]
                  +SVerticalBox::Slot().AutoHeight()
                  [SNew(SBox).MaxDesiredHeight_Lambda([this](){return FOptionalSize(PendingInfantry==INDEX_NONE?283.f:139.f);})
                    [SNew(SScrollBox)+SScrollBox::Slot()
                      [SAssignNew(Grid,SUniformGridPanel).SlotPadding(FMargin(3.f))]]]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                  [
                    SNew(SBorder).Padding(6).Visibility_Lambda([this](){return CarrierVisibility();})
                    [
                        SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight().Padding(2)
                        [SNew(STextBlock).WrapTextAt(590.f).Text_Lambda([this](){return CarrierBrief();})]
                        +SVerticalBox::Slot().AutoHeight().Padding(2)
                        [SNew(SBox).MaxDesiredHeight(130.f)
                            [SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(CarrierRows,SVerticalBox)]]]
                        +SVerticalBox::Slot().AutoHeight().Padding(2)
                        [
                            SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1.f).Padding(2)
                            [
                                SNew(SButton).HAlign(HAlign_Center)
                                .Text_Lambda([this](){return CarrierConfirmCaption();})
                                .IsEnabled_Lambda([this](){return CanSelectCarrier(SelectedCarrier);})
                                .OnClicked(this,&SFCSoloShop::ConfirmCarrierChoice)
                            ]
                            +SHorizontalBox::Slot().AutoWidth().Padding(2)
                            [
                                SNew(SButton).Text(LOCTEXT("BundleCancel","Отмена"))
                                .OnClicked_Lambda([this](){ClearCarrierChoice();return FReply::Handled();})
                            ]
                        ]
                    ]
                  ]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)[SNew(STextBlock).Text_Lambda([this](){return Notice;})]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                  [SNew(SButton).Text(LOCTEXT("CloseReserve","Закрыть (V / Esc)"))
                    .OnClicked(this,&SFCSoloShop::Close)]]]];
            Rebuild();
        }
    private:
        TWeakObjectPtr<AFCLocalNavigationController> Owner;
        FCReserveCamera::Frame Input;
        TSharedPtr<SBox> Panel;
        TSharedPtr<SUniformGridPanel> Grid;
        int32 Category=0;
        bool Hangar=false;
        TStrongObjectPtr<UTexture2D> Atlas;
        TArray<FSlateBrush> Brushes;
        int32 Counts[FCSoloShop::Tabs]={};
        FText Notice;
        FReply Close(){if(Owner.IsValid())Owner->CloseSoloShop();return FReply::Handled();}
        AFCOverviewGameMode* Mode() const
        {
            const auto* PC=Owner.Get();
            return PC&&PC->GetWorld()?Cast<AFCOverviewGameMode>(PC->GetWorld()->GetAuthGameMode()):nullptr;
        }
        std::optional<FCSoloShop::Tile> Current(int32 Id) const
        {
            const auto* Game=Mode();
            return Game?Game->GetSoloShopTile(Id):std::nullopt;
        }
        TSharedPtr<SVerticalBox> CarrierRows;
        int32 PendingInfantry=INDEX_NONE;
        int32 SelectedCarrier=INDEX_NONE;
        int32 DefaultCarrier=INDEX_NONE;
        TArray<int32> ListedCarriers;
        mutable TArray<int32> CurrentAllowedCarriers;
        mutable std::optional<FCSoloShop::Tile> CurrentInfantryQuote;
        mutable double NextCarrierRefresh=0.;
        bool WantsCarrierChoice(int32 Rider) const
        {
            const auto* Game=Mode();
            return Game&&Game->GetSoloIncludedTransportLocal(Rider)!=INDEX_NONE;
        }
        EVisibility CarrierVisibility() const
        {return PendingInfantry==INDEX_NONE?EVisibility::Collapsed:EVisibility::Visible;}
        void RefreshCarrierQuote(bool bForce=false) const
        {
            const double Now=FPlatformTime::Seconds();
            if(!bForce&&Now<NextCarrierRefresh)return;
            NextCarrierRefresh=Now+.20;
            CurrentAllowedCarriers.Reset();
            CurrentInfantryQuote.reset();
            const auto* Game=Mode();
            if(!Game||PendingInfantry==INDEX_NONE)return;
            CurrentInfantryQuote=Game->GetSoloShopTile(PendingInfantry);
            CurrentAllowedCarriers=Game->GetSoloInfantryTransportChoices(PendingInfantry);
        }
        bool CanSelectCarrier(int32 Carrier) const
        {
            RefreshCarrierQuote();
            return Carrier!=INDEX_NONE&&CurrentAllowedCarriers.Contains(Carrier)&&
                CurrentInfantryQuote&&CurrentInfantryQuote->BuyEnabled;
        }
        FText CarrierAvailability(int32 Carrier) const
        {
            RefreshCarrierQuote();
            if(!CurrentInfantryQuote)return LOCTEXT("BundleNotAvailable","Вызов сейчас недоступен.");
            if(!CurrentAllowedCarriers.Contains(Carrier))
                return LOCTEXT("BundleCarrierStale","Этот вариант больше недоступен.");
            return SoloCardAvailability(*CurrentInfantryQuote);
        }
        FText CarrierRowCaption(int32 Carrier) const
        {
            RefreshCarrierQuote();
            const auto* Game=Mode();
            const FText Name=Game?FText::FromString(Game->GetSoloShopCardLabel(Carrier)):FText::GetEmpty();
            const FText Tagged=Carrier==DefaultCarrier?
                FText::Format(LOCTEXT("BundleDefaultCarrier","{0} (по умолчанию)"),Name):Name;
            const FText Selected=Carrier==SelectedCarrier?
                FText::Format(LOCTEXT("BundleSelectedCarrier","Выбран: {0}"),Tagged):Tagged;
            const FText Cost=CurrentInfantryQuote?FText::AsNumber(CurrentInfantryQuote->Price):
                LOCTEXT("BundlePriceUnknown","—");
            const FText Summary=FText::Format(LOCTEXT("BundleCarrierSummary",
                "{0}\nМесто для 1 отряда | Итого: {1} очк."),Selected,Cost);
            return CanSelectCarrier(Carrier)?Summary:FText::Format(LOCTEXT("BundleCarrierBlocked",
                "{0}\n{1}"),Summary,CarrierAvailability(Carrier));
        }
        FText CarrierBrief() const
        {
            const auto* Game=Mode();
            if(!Game||PendingInfantry==INDEX_NONE)return FText::GetEmpty();
            const FText Rider=FText::FromString(Game->GetSoloShopCardLabel(PendingInfantry));
            if(ListedCarriers.IsEmpty())return FText::Format(LOCTEXT("BundleNoAllowedCarrier",
                "{0}: сейчас нет разрешённого транспорта. Очки не списаны."),Rider);
            return FText::Format(ListedCarriers.Num()==1?
                LOCTEXT("BundleOneAllowedCarrier","{0}: доступен один вариант транспорта."):
                LOCTEXT("BundleChooseCarrier","{0}: выберите транспорт. Отряд прибудет внутри."),Rider);
        }
        FText CarrierConfirmCaption() const
        {
            RefreshCarrierQuote();
            return SelectedCarrier!=INDEX_NONE&&CurrentInfantryQuote?
                FText::Format(LOCTEXT("BundleConfirmPrice","Вызвать — {0} очк."),
                    FText::AsNumber(CurrentInfantryQuote->Price)):
                LOCTEXT("BundleConfirm","Вызвать отряд с транспортом");
        }
        void ClearCarrierChoice()
        {
            PendingInfantry=SelectedCarrier=DefaultCarrier=INDEX_NONE;
            ListedCarriers.Reset();
            CurrentAllowedCarriers.Reset();
            CurrentInfantryQuote.reset();
            NextCarrierRefresh=0.;
            if(CarrierRows)CarrierRows->ClearChildren();
        }
        FReply BeginCarrierChoice(int32 Rider)
        {
            auto* Game=Mode();
            if(!Game)return FReply::Handled();
            const int32 Included=Game->GetSoloIncludedTransportLocal(Rider);
            if(Included==INDEX_NONE)return FReply::Handled();
            ClearCarrierChoice();
            Notice=FText::GetEmpty();
            PendingInfantry=Rider;
            DefaultCarrier=Included;
            RefreshCarrierQuote(true);
            for(const int32 Carrier:CurrentAllowedCarriers)
                if(Carrier!=INDEX_NONE)ListedCarriers.AddUnique(Carrier);
            // Never fabricate a default row or silently substitute another option.
            SelectedCarrier=ListedCarriers.Contains(DefaultCarrier)?DefaultCarrier:INDEX_NONE;
            if(CarrierRows)for(const int32 Carrier:ListedCarriers)
                CarrierRows->AddSlot().AutoHeight().Padding(2)
                [
                    SNew(SButton).HAlign(HAlign_Left)
                    .IsEnabled_Lambda([this,Carrier](){return CanSelectCarrier(Carrier);})
                    .ToolTipText_Lambda([this,Carrier](){return CarrierAvailability(Carrier);})
                    .ButtonColorAndOpacity_Lambda([this,Carrier]()
                    {return FSlateColor(Carrier==SelectedCarrier?FLinearColor(.35f,.86f,.67f,1.f):FLinearColor::White);})
                    .OnClicked_Lambda([this,Carrier]()
                    {
                        RefreshCarrierQuote(true);
                        if(CanSelectCarrier(Carrier))SelectedCarrier=Carrier;
                        return FReply::Handled();
                    })
                    [SNew(STextBlock).WrapTextAt(570.f).Text_Lambda([this,Carrier](){return CarrierRowCaption(Carrier);})]
                ];
            return FReply::Handled();
        }
        FReply ConfirmCarrierChoice()
        {
            const int32 Rider=PendingInfantry,Carrier=SelectedCarrier;
            RefreshCarrierQuote(true);
            auto* Game=Mode();
            if(Rider==INDEX_NONE||!Game||!CanSelectCarrier(Carrier)||
                !Game->PurchaseSoloInfantryBundle(Rider,Carrier))
            {
                Notice=LOCTEXT("BundleOrderRejected","Вызов недоступен. Очки не списаны; проверьте транспорт и въезд.");
                RefreshCarrierQuote(true);
                return FReply::Handled();
            }
            ClearCarrierChoice();
            Notice=LOCTEXT("BundleOrderPurchased","Отряд прибыл внутри выбранного транспорта.");
            return FReply::Handled();
        }
        TSharedRef<SWidget> Face(int32 Id,FString Title,bool Flight)
        {
            const int32 Cell=FCWorkshopFacts::ThumbnailTile(Mode()->ReserveGroup(),Id);
            const auto Picture=SNew(SBox).WidthOverride(154.f).HeightOverride(84.f);
            if(Brushes.IsValidIndex(Cell))Picture->SetContent(SNew(SImage).Image(&Brushes[Cell]));
            else Picture->SetContent(SNew(STextBlock).Text(FText::FromString(TEXT("Нет миниатюры"))));
            return SNew(SBox).WidthOverride(160.f).HeightOverride(126.f)
            [SNew(SVerticalBox)
              +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Picture]
              +SVerticalBox::Slot().AutoHeight().Padding(3,2)
              [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",10)).ColorAndOpacity(FLinearColor(.93f,.96f,.86f))
                .Text(FText::FromString(Title)).OverflowPolicy(ETextOverflowPolicy::Ellipsis)]
              +SVerticalBox::Slot().AutoHeight().Padding(3,0)
              [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",9))
                .ColorAndOpacity(FLinearColor(.97f,.78f,.36f))
                .Text_Lambda([this,Id,Flight](){
                    auto* G=Mode();if(!G)return FText::GetEmpty();
                    if(Flight)return FText::FromString(FString::Printf(TEXT("%s   ×%d"),G->IsSoloDeploymentPhase()?TEXT("После старта"):TEXT("ВЫЛЕТ"),G->ReadyAircraft(Id)));
                    const auto T=Current(Id);if(!T)return FText::GetEmpty();
                    return FText::FromString(FString::Printf(TEXT("%d очк.    ×%d  %s"),T->Price,T->Stock,
                        WantsCarrierChoice(Id)?TEXT("+ тр-т"):FCFieldOrders::Plane(Id)?TEXT("в ангар"):TEXT("")));
                })]];
        }
        void Rebuild()
        {
            if(!Grid)return;
            Grid->ClearChildren();
            const auto* Game=Mode();
            const auto Shop=Game?Game->GetSoloShopView():std::nullopt;
            if(Hangar&&Shop){
                int32 Slot=0;
                for(const auto& Tile:Shop->Categories[7]){
                    const int32 Id=Tile.Card;
                    if(!Game->ReadyAircraft(Id))continue;
                    Grid->AddSlot(Slot%4,Slot/4).HAlign(HAlign_Left)
                    [SNew(SButton).ContentPadding(3)
                    .ButtonColorAndOpacity(FLinearColor(.12f,.25f,.24f))
                    .IsEnabled_Lambda([this,Id](){const auto* G=Mode();return G&&!G->IsSoloDeploymentPhase()&&G->ReadyAircraft(Id)>0;})
                    .OnClicked_Lambda([this,Id](){
                        auto* G=Mode();const bool Ok=G&&G->LaunchAircraft(Id);
                        Notice=FText::FromString(Ok?TEXT("Самолёт вылетел с тыловой площадки."):TEXT("Вылет пока невозможен. Самолёт остаётся в резерве."));
                        if(Ok)Rebuild();return FReply::Handled();})
                    [Face(Id,Game->GetSoloShopCardLabel(Id),true)]];
                    ++Slot;
                }
                if(!Slot)Grid->AddSlot(0,0)[SNew(STextBlock).Text(FText::FromString(TEXT("Нет готовых самолётов. Для покупки откройте СМЛ.")))];
                return;
            }
            if(!Shop||Shop->Categories[Category].empty())
            {
                Grid->AddSlot(0,0)[SNew(STextBlock).Text(LOCTEXT("EmptyReserveTab","В этой категории нет карточек колоды."))];
                return;
            }
            int32 Slot=0;
            for(const auto& Tile:Shop->Categories[Category])
            {
                const int32 Id=Tile.Card;
                const FString Label=Game->GetSoloShopCardLabel(Id);
                Grid->AddSlot(Slot%4,Slot/4).HAlign(HAlign_Left)
                [
                    SNew(SButton).ContentPadding(3).ButtonColorAndOpacity(FLinearColor(.095f,.18f,.17f))
                    .ToolTipText_Lambda([this,Id](){
                        if(WantsCarrierChoice(Id))return LOCTEXT("BundleInspectTile","Выбрать транспорт для этого отряда.");
                        const auto Live=Current(Id);return Live?SoloCardAvailability(*Live):FText::GetEmpty();
                    })
                    .IsEnabled_Lambda([this,Id](){
                        const auto Live=Current(Id);return Live&&(Live->BuyEnabled||WantsCarrierChoice(Id));
                    })
                    .OnClicked_Lambda([this,Id]()
                    {
                        if(WantsCarrierChoice(Id))return BeginCarrierChoice(Id);
                        ClearCarrierChoice();
                        auto* GameMode=Mode();
                        Notice=GameMode&&GameMode->PurchaseSoloShopCard(Id)
                            ?(FCFieldOrders::Plane(Id)?FText::FromString(TEXT("Самолёт куплен. Для запуска откройте АЭРОДРОМ.")):LOCTEXT("ReserveBought","Подкрепление прибыло."))
                            :LOCTEXT("ReserveNotBought","Место недоступно. Очки не списаны.");
                        return FReply::Handled();
                    })
                    [Face(Id,Label,false)]
                ];
                ++Slot;
            }
        }
    };

    enum class EOverlayAction { None,Consume,Resume,ReturnToHQ };
    EOverlayAction OverlayAction(bool bFinished,const FKey& Key,bool bRepeat,bool bModified)
    {
        if(bModified||(Key!=EKeys::Enter&&Key!=EKeys::SpaceBar&&Key!=EKeys::Escape))return EOverlayAction::None;
        if(bRepeat)return EOverlayAction::Consume;
        if(!bFinished)return EOverlayAction::Resume;
        return Key==EKeys::Enter?EOverlayAction::ReturnToHQ:EOverlayAction::Consume;
    }
    FText DebriefMapTitle(FCMatch::World Map)
    {
        // Reuse the canonical HQ localization identities, not a second set of translations.
        // Valid() checks the registered Worlds; the assertion keeps this array in lockstep as the registry grows.
        static const FText Maps[]={
            NSLOCTEXT("FrontlineMainMenu","alder_quay_Title","Ольховая пристань"),
            NSLOCTEXT("FrontlineMainMenu","orchard_rise_Title","Садовые холмы"),
            NSLOCTEXT("FrontlineMainMenu","kiln_fields_Title","Гончарные поля"),
            NSLOCTEXT("FrontlineMainMenu","Village","Тестовый посёлок"),
            NSLOCTEXT("FrontlineMainMenu","shilna_Title","Шильна")
            ,NSLOCTEXT("FrontlineMainMenu","atnya_Title","\u0410\u0442\u043d\u044f")
        };
        static_assert(UE_ARRAY_COUNT(Maps)==FCMatch::Worlds.size(), "Every registered world needs a debrief title");
        return Maps[FCMatch::Index(Map)];
    }

    FText MatchDebriefContext(const FCMatch::Config& C)
    {
        if(!FCMatch::Valid(C))return FText::GetEmpty();
        return FText::Format(LOCTEXT("FinalBoardContext","{0}   /   {1}   /   Колода {2}"),
            DebriefMapTitle(C.Map),C.Rule==FCMatch::Mode::Capture?LOCTEXT("DebriefCapture","Захват"):LOCTEXT("DebriefDestruction","Уничтожение"),
            FText::AsNumber(C.DeckSlot+1));
    }

#include "FCMatchDebrief.inl"

    class SFCMatchOverlay : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFCMatchOverlay){}
            SLATE_ARGUMENT(FText,Title)
            SLATE_ARGUMENT(FText,Caption)
            SLATE_ARGUMENT(bool,Finished)
            SLATE_ARGUMENT(FLocalDebrief,Debrief)
            SLATE_ARGUMENT(AFCLocalNavigationController*,Controller)
        SLATE_END_ARGS()
        void Construct(const FArguments& P)
        {
            Owner=P._Controller;
bResult=P._Finished;
            if(bResult)
            {
                ChildSlot[MakeLocalDebrief(P._Debrief,
                    FOnClicked::CreateLambda([this](){
                        if(Owner.IsValid()&&!Owner->ReplaySoloMatch())Notice=LOCTEXT("ReplaySoloFailed","Не удалось повторить матч.");
                        return FReply::Handled();
                    }),
                    FOnClicked::CreateLambda([this](){
                        if(Owner.IsValid()&&!Owner->ReturnToFrontlineHQ())Notice=LOCTEXT("ResultReturnFailed","Не удалось вернуться в штаб.");
                        return FReply::Handled();
                    }),
                    SNew(STextBlock).Text_Lambda([this](){return Notice;}).AutoWrapText(true))];
                return;
            }
            ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
              SNew(SBox).WidthOverride(560.f)
              [
                SNew(SBorder).Padding(18).BorderBackgroundColor(FLinearColor(0.028f,0.038f,0.037f,0.98f))
                [
                  SNew(SVerticalBox)
                  +SVerticalBox::Slot().AutoHeight().Padding(2,2,2,10)
                    [SNew(STextBlock).Text(P._Title).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),24)).ColorAndOpacity(FLinearColor(0.67f,0.85f,0.48f))]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                    [SNew(STextBlock).Text(P._Caption).AutoWrapText(true)]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                    [SNew(SButton)
                        .Visibility_Lambda([this](){
                            const auto* Game=SpeedMode();
                            return Game&&Game->CanCycleSoloSpeed()?EVisibility::Visible:EVisibility::Collapsed;
                        })
                        .Text_Lambda([this](){
                            const auto* Game=SpeedMode();
                            return Game?FText::Format(LOCTEXT("SoloPauseSpeed","Скорость {0}"),FText::FromString(Game->SoloSpeedLabel())):FText::GetEmpty();
                        })
                        .OnClicked_Lambda([this](){
                            if(auto* Game=SpeedMode())Game->CycleSoloSpeed();
                            return FReply::Handled();
                        })]
                  +SVerticalBox::Slot().AutoHeight().Padding(2,8)
                    [SNew(SButton).Text(LOCTEXT("Resume","Продолжить")).Visibility(bResult?EVisibility::Collapsed:EVisibility::Visible)
                           .OnClicked_Lambda([this](){if(Owner.IsValid())Owner->ToggleLocalPause();return FReply::Handled();})]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                    [SNew(SButton).Text(LOCTEXT("PauseReturnHQ","Вернуться в штаб"))
                           .OnClicked_Lambda([this]()
                           {
                               if(Owner.IsValid()&&!Owner->ReturnToFrontlineHQ()) Notice=LOCTEXT("Missing","Пакет штаба не установлен.");
                               return FReply::Handled();
                           })]
                  +SVerticalBox::Slot().AutoHeight().Padding(2)
                    [SNew(STextBlock).Text_Lambda([this](){return Notice;}).AutoWrapText(true)]
                ]
              ]
            ];
        }
        virtual bool SupportsKeyboardFocus() const override { return true; }
        virtual FReply OnPreviewKeyDown(const FGeometry& G,const FKeyEvent& K) override
        {
            const auto Action=OverlayAction(bResult,K.GetKey(),K.IsRepeat(),
                K.IsControlDown()||K.IsAltDown()||K.IsShiftDown()||K.IsCommandDown());
            if(Action==EOverlayAction::None)return SCompoundWidget::OnPreviewKeyDown(G,K);
            if(Action==EOverlayAction::Resume&&Owner.IsValid())Owner->ToggleLocalPause();
            if(Action==EOverlayAction::ReturnToHQ&&Owner.IsValid()&&!Owner->ReturnToFrontlineHQ())
                Notice=LOCTEXT("ResultReturnFailed","Не удалось вернуться в штаб.");
            return FReply::Handled();
        }
    private:
        TWeakObjectPtr<AFCLocalNavigationController> Owner;
        AFCOverviewGameMode* SpeedMode() const
        {
            if(bResult||!IsLocalMatch(Owner.Get()))return nullptr;
            return Owner->GetWorld()->GetAuthGameMode<AFCOverviewGameMode>();
        }
        bool bResult=false;
        FText Notice;
    };
}

UFCMatchSession* UFCMatchSession::Find(const UObject* Context)
{
    UGameInstance* Game=Context?UGameplayStatics::GetGameInstance(Context):nullptr;
    return Game?Game->GetSubsystem<UFCMatchSession>():nullptr;
}

bool UFCMatchSession::StartLocal(APlayerController* PC,const FCMatch::Config& C,const FCMatch::DeckSnapshot& Deck)
{
    if(!IsLocalMatch(PC))return false;
    const auto Launch=FCMatchLaunch::Prepare(C,Deck);
    if(!Launch)return false;
    const FString Map=UnrealString(Launch->Environment.Package);
    const std::string& Wire=Launch->Options;
    if(Wire.empty()||!FPackageName::DoesPackageExist(Map)||!State.Queue(C,Deck))return false;
    PC->SetInputMode(FInputModeGameOnly());
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HQ_ROUTE_ACCEPTED %s"),*UnrealString(FCMatch::OptionFieldsJson(C)));
    UGameplayStatics::OpenLevel(PC,FName(*Map),true,UnrealString(Wire));
    return true;
}

bool UFCMatchSession::EnterWorld(UWorld* World,const FString& LocalOptions)
{
    if(!World||World->GetNetMode()!=NM_Standalone||!World->GetOutermost()){State.Clear();return false;}
    const FString Map=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
    FString Canonical;
    if(!NormalizeLocalOptions(LocalOptions,Canonical)){State.Clear();return false;}
    const FTCHARToUTF8 Opt(*Canonical), M(*Map);
    if(State.Enter(std::string_view(Opt.Get(),Opt.Length()),std::string_view(M.Get(),M.Length())))
    {
        const auto& C=State.Active()->Options;
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_MATCH_OPTIONS_VALIDATED %s"),*UnrealString(FCMatch::OptionFieldsJson(C)));
        return true;
    }
    if(LocalOptions.Contains(TEXT("FCWorldId="),ESearchCase::CaseSensitive))
        UE_LOG(LogTemp,Warning,TEXT("FRONTLINE_MATCH_OPTIONS_REJECTED; no payload reuse, direct-map defaults remain"));
    return false;
}

void UFCMatchSession::ApplyActiveObjectivePreset(UFCObjectiveLoopComponent* O) const
{
    const auto* Options=GetActive();
    if(!Options||!O||O->IsMatchRunning())return;
    const auto P=FCMatch::Rules(*Options);
    O->CaptureSeconds=P.ClaimSeconds;
    O->ScoreGoal=P.ScoreTarget;
    O->TimeLimit=P.TimeLimit;
    // The existing tracker cannot score removal-only modes. ScoringParity owns these matches.
    if(!P.PassiveZoneScore)O->bAutoStart=false;
}
bool UFCMatchSession::ConfirmMatchApplied(const FCMatch::Config& ObservedOptions,const FCMatch::DeckSnapshot& ObservedDeck) const
{
    if(!State.RuntimeMatches(ObservedOptions,ObservedDeck))
    {
        UE_LOG(LogTemp,Warning,TEXT("FRONTLINE_MATCH_OPTIONS_MISMATCH; runtime did not use all selected options/deck"));
        return false;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_MATCH_OPTIONS_APPLIED %s"),*UnrealString(FCMatch::OptionFieldsJson(ObservedOptions)));
    return true;
}

bool UFCMatchSession::ReplayLocal(APlayerController* PC)
{
    if(!IsLocalMatch(PC))return false;
    const auto Current=State.CopyForReplay();
    if(!Current||Current->Options.Map==FCMatch::World::PortVillage)return false;
    const bool bWasPaused=UGameplayStatics::IsGamePaused(PC);
    if(bWasPaused)PC->SetPause(false);
    if(UGameplayStatics::IsGamePaused(PC))return false;
    if(StartLocal(PC,Current->Options,Current->Deck))return true;
    if(bWasPaused)PC->SetPause(true);
    return false;
}

bool UFCMatchSession::ReturnToHQ(APlayerController* PC)
{
    const FString Hub=UnrealString(FCMatch::HQ);
    if(!IsLocalMatch(PC)||!FPackageName::DoesPackageExist(Hub))return false;
    if(UGameplayStatics::IsGamePaused(PC))PC->SetPause(false);
    if(UGameplayStatics::IsGamePaused(PC))return false;
    PC->SetInputMode(FInputModeGameOnly());
    State.Clear(); // Preferred survives; no receipt or deck survives a returned match.
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HQ_RETURN_REQUESTED map=%s"),*Hub);
    UGameplayStatics::OpenLevel(PC,FName(*Hub),true);
    return true;
}

void AFCLocalNavigationController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if(!InputComponent)return;
    for(const FKey Shortcut:{EKeys::Escape,EKeys::SpaceBar})
    {
        FInputKeyBinding Key(FInputChord(Shortcut),IE_Pressed);
        Key.bExecuteWhenPaused=true;
        Key.bConsumeInput=true;
        Key.KeyDelegate.GetDelegateForManualSet().BindUObject(this,&AFCLocalNavigationController::ToggleLocalPause);
        InputComponent->KeyBindings.Add(MoveTemp(Key));
    }

}
bool AFCLocalNavigationController::InputKey(const FInputKeyEventArgs& Args)
{
    if(IsLocalMatch(this)&&!Overlay.IsValid()&&!ShopOverlay.IsValid()&&!bFinished&&Args.Event==IE_Pressed)
    {
        if(Args.Key==EKeys::F8)
        {
            ToggleSoloDetail();
            return true;
        }
        if(Args.Key==EKeys::F9)
        {
            bShowSoloFps=!bShowSoloFps;
            return true;
        }
        if(Args.Key==EKeys::F11)
        {
            // Use the existing engine toggle; don't persist a settings draft from inside a match.
            ConsoleCommand(TEXT("fullscreen"),false);
            return true;
        }
    }
    if(ShopOverlay.IsValid())return Super::InputKey(Args);
    if(IsLocalMatch(this)&&!Overlay.IsValid()&&!bFinished&&Args.Event==IE_Pressed&&(Args.Key==EKeys::V||Args.Key==EKeys::B))
    {
        OpenSoloShop();
        if(ShopOverlay.IsValid())return true;
    }
    if(IsLocalMatch(this) && !Overlay.IsValid() && !bFinished)
    {
        auto* GM=GetWorld()->GetAuthGameMode();
        const int32 Quick=SoloQuickSlot(Args.Key);
        if(Args.Event==IE_Pressed&&Quick!=INDEX_NONE)
        {
            const auto Cmd=FSlateApplication::IsInitialized()?FSlateApplication::Get().GetModifierKeys():FModifierKeysState();
            if(!Cmd.IsControlDown()&&!Cmd.IsAltDown()&&!Cmd.IsShiftDown())
            {
                if(auto* Game=Cast<AFCOverviewGameMode>(GM);Game&&Game->IsSoloShopAvailable())
                {
                    Game->PurchaseSoloQuickSlot(Quick);
                    return true;
                }
            }
        }
        auto* Roster=GM?GM->FindComponentByClass<UFCFullPortRosterComponent>():nullptr;
        if(Roster&&Roster->CanAcceptLocalOrders())
        {
            // The modifier belongs to the actual viewport key event, not to the subsequent frame.
            bool bCtrl=FSlateApplication::IsInitialized()&&FSlateApplication::Get().GetModifierKeys().IsControlDown();
#if !UE_BUILD_SHIPPING
            bCtrl=FCRevisionSelectionQA::ReadDeploymentCtrl(Args,bCtrl);
#endif
            if(WingHUD&&Args.Key==EKeys::RightMouseButton&&Args.Event==IE_Pressed){
                float SX=0,SY=0;int32 SW=0,SH=0;GetViewportSize(SW,SH);
                const auto* Camera=Cast<AFCOverviewPawn>(GetPawn());
                if(Camera&&!Camera->IsHelpVisible()&&GetMousePosition(SX,SY)&&
                    WingHUD->Strip.Pick(SW,SH,SX,SY,false,false).What!=FCWing::Action::None)return true;
            }
            if(Args.Key==EKeys::LeftMouseButton)
            {
                float X=0,Y=0;
                const bool bHasPointer=
#if !UE_BUILD_SHIPPING
                    FCRevisionSelectionQA::ReadClick(Args,X,Y) ||
#endif
                    GetMousePosition(X,Y);
                if((Args.Event==IE_Pressed||Args.Event==IE_DoubleClick) && bHasPointer && !IsInputKeyDown(EKeys::MiddleMouseButton))
                {
                    int32 W=0,H=0; GetViewportSize(W,H);
                    auto* ViewPawn=Cast<AFCOverviewPawn>(GetPawn());
                    if(auto* Game=Cast<AFCOverviewGameMode>(GM);Game&&ViewPawn)
                    {
                        const bool bInspected=!ViewPawn->GetInspection().IsEmpty();
                        const bool Shared=Game->UsesSelectedParity()&&FCAuthoredMap::IsAuthored(Game->GetSoloMap());
                        if(Shared&&WingHUD&&!ViewPawn->IsHelpVisible()&&Game->IsSoloShopAvailable()){
                            const auto Picked=WingHUD->Strip.Pick(W,H,X,Y,Args.Event==IE_Pressed,!Game->IsSoloDeploymentPhase());
                            if(Picked.What==FCWing::Action::Launch){
                                const bool Sent=Game->LaunchAircraft(Picked.Key);
                                WingHUD->Feedback(Game->GetSoloShopCardLabel(Picked.Key)+(Sent?TEXT("   /   Вылет выполнен"):TEXT("   /   Вылет недоступен")),GetWorld()->GetTimeSeconds());
                            }
                            if(Picked.What==FCWing::Action::Filter){
                                const bool Subtract=FSlateApplication::IsInitialized()&&FSlateApplication::Get().GetModifierKeys().IsShiftDown();
                                Roster->FilterSelection(Picked.Key,Picked.Low,Subtract,bCtrl);
                            }
                            if(Picked.What!=FCWing::Action::None)return true;
                        }
                        const auto Ready=Shared?FCShilnaLanHudLayout::ReadyButton(W,H):FCOverviewMap::ReadyHud(W,bInspected);
                        const auto Reserve=Shared?FCShilnaLanHudLayout::ShopButton(W,H):FCOverviewMap::ReserveHud(W,bInspected);
                        if(Shared&&FCOverviewMap::Contains(FCShilnaLanHudLayout::HelpButton(W,H),X,Y)){ViewPawn->ToggleMatchHelp();return true;}
                        // This rectangle belongs to Ready during deployment and speed in play.
                        if(Game->CanCycleSoloSpeed()&&FCOverviewMap::Contains(Ready,X,Y))
                        {
                            Game->CycleSoloSpeed();
                            return true;
                        }
                        if(Game->CanConfirmSoloReady()&&FCOverviewMap::Contains(Ready,X,Y))
                        {
                            Game->ConfirmSelectedReady();
                            return true;
                        }
                        if(Game->IsSoloShopAvailable()&&FCOverviewMap::Contains(Reserve,X,Y))
                        {
                            OpenSoloShop();
                            if(ShopOverlay.IsValid())return true;
                        }
                        if(Shared&&(Y<40||Y>=H-53))return true;
                    }
                    double WX=0,WY=0;
                    const auto* MiniMode=Cast<AFCOverviewGameMode>(GM);
                    const auto& D=FCAuthoredMap::Desc(FCAuthoredMap::ForWorld(MiniMode?MiniMode->GetSoloMap():FCMatch::World::Shilna));
                    const auto Board=MiniMode&&MiniMode->IsShilnaCompact()?FCOverviewMap::Extents{D.X,D.Y}:FCOverviewMap::Standard;
                    const auto Mini=MiniMode&&MiniMode->UsesSelectedParity()?FCOverviewMap::Layout(W,H,Board):FCOverviewMap::Rect{};
                    if(FCOverviewMap::PickCamera(Mini,X,Y)==FCOverviewMap::CameraPick::None&&!FCOverviewMap::ToWorld(Mini,X,Y,WX,WY,Board))
                    {
                        if(bCtrl&&MiniMode&&MiniMode->IsSoloDeploymentPhase())
                        {
                            Roster->PlaceSelectedDeployment(this,{X,Y});
                            return true;
                        }
                        Roster->BeginViewportSelection({X,Y});
                    }
                }
                else if(Args.Event==IE_Released)
                {
                    const bool bShift=FSlateApplication::IsInitialized()&&FSlateApplication::Get().GetModifierKeys().IsShiftDown();
                    Roster->EndViewportSelection(this,{X,Y},bHasPointer,bShift);
                }
                return Super::InputKey(Args); // Preserve world viewport and minimap handling.
            }
            if(Args.Event!=IE_Pressed) return Super::InputKey(Args);
            const FKey GroupKeys[]={EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5};
            for(int32 Slot=0;Slot<UE_ARRAY_COUNT(GroupKeys);++Slot)
            {
                if(Args.Key!=GroupKeys[Slot])continue;
                if(bCtrl)Roster->StoreControlGroup(Slot);else Roster->RecallControlGroup(Slot);
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_GROUP slot=%d store=%d selected=%d"),Slot+1,bCtrl?1:0,Roster->GetSelectedCount());
                return true;
            }
            if(bCtrl&&Args.Key==EKeys::A)
            {
                Roster->SelectAllPlayerUnits();
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_SELECT_ALL selected=%d"),Roster->GetSelectedCount());
                return true;
            }
        }
    }
    return Super::InputKey(Args);
}
namespace
{
    using TerrainSlots=TArray<TPair<TWeakObjectPtr<UStaticMeshComponent>,FSoftObjectPath>>;
    const TCHAR* SoloTerrainFallback(const FString& Original)
    {
        if(Original==TEXT("/Game/Frontline/ReserveArt/RustFieldDetail/MI_RustField_Shore.MI_RustField_Shore"))
            return TEXT("/Game/Frontline/Art/SM_AlderMarket/SM_AlderMarket/Materials/SM_AlderMarket_rgb_b99568.SM_AlderMarket_rgb_b99568");
        if(Original==TEXT("/Game/Frontline/ReserveArt/RustFieldDetail/MI_RustField_Orchard.MI_RustField_Orchard"))
            return TEXT("/Game/Frontline/Art/SM_AlderMarket/SM_AlderMarket/Materials/SM_AlderMarket_rgb_507175.SM_AlderMarket_rgb_507175");
        if(Original==TEXT("/Game/Frontline/ReserveArt/RustFieldDetail/MI_RustField_Dry.MI_RustField_Dry"))
            return TEXT("/Game/Frontline/Art/SM_AlderMarket/SM_AlderMarket/Materials/SM_AlderMarket_rgb_a2594c.SM_AlderMarket_rgb_a2594c");
        return nullptr;
    }
    void ApplySoloSimpleTerrain(UWorld* W,TerrainSlots& Swapped)
    {
        if(!W||!Swapped.IsEmpty())return;
        static const FName TerrainTag(TEXT("Frontline.Environment.terrain"));
        for(TActorIterator<AStaticMeshActor> It(W);It;++It)
        {
            if(!It->ActorHasTag(TerrainTag))continue;
            auto* Component=It->GetStaticMeshComponent();
            const auto* Original=Component?Component->GetMaterial(0):nullptr;
            if(!IsValid(Original))continue;
            const TCHAR* Path=SoloTerrainFallback(Original->GetPathName());
            if(!Path)continue;
            if(auto* Replacement=LoadObject<UMaterialInterface>(nullptr,Path))
            {
                Swapped.Emplace(Component,FSoftObjectPath(Original));
                Component->SetMaterial(0,Replacement);
            }
        }
    }
    void RestoreSoloDetailedTerrain(TerrainSlots& Swapped)
    {
        for(const auto& Slot:Swapped)
        {
            auto* Component=Slot.Key.Get();
            if(!Component)continue;
            const auto* Current=Component->GetMaterial(0);
            const TCHAR* Expected=SoloTerrainFallback(Slot.Value.ToString());
            if(!Expected||!Current||Current->GetPathName()!=Expected)continue;
            if(auto* Original=Cast<UMaterialInterface>(Slot.Value.TryLoad()))Component->SetMaterial(0,Original);
        }
        Swapped.Reset();
    }

    void RestoreSoloDecor(TArray<TWeakObjectPtr<AActor>>& Hidden)
    {
        for(const auto& Actor:Hidden)if(Actor.IsValid())Actor->SetActorHiddenInGame(false);
        Hidden.Reset();
    }

    void ToggleSoloDecor(UWorld* World,TArray<TWeakObjectPtr<AActor>>& Hidden)
    {
        if(!Hidden.IsEmpty()){RestoreSoloDecor(Hidden);return;}
        if(!World)return;
        static const FName Imported(TEXT("Frontline.CivilianImported"));
        static const FName Ambient(TEXT("Frontline.CivilianAmbientWave2"));
        static const FName Catalog(TEXT("Frontline.CivilianAmbientWave3"));
        static const FName Optional(TEXT("Frontline.CivilianAmbientOptional"));
        static const FName Point(TEXT("Frontline.Objective"));
        static const FName Spawn(TEXT("Frontline.Spawn"));
        static const FName Route(TEXT("Frontline.Route"));
        for(TActorIterator<AActor> It(World);It;++It)
        {
            AActor* Actor=*It;
            if(!IsValid(Actor)||Actor->IsHidden()||Actor->ActorHasTag(Point)||Actor->ActorHasTag(Spawn)||Actor->ActorHasTag(Route))
                continue;
            if(!(Actor->ActorHasTag(Imported)||Actor->ActorHasTag(Ambient)||Actor->ActorHasTag(Catalog)||Actor->ActorHasTag(Optional)))continue;
            Actor->SetActorHiddenInGame(true);
            Hidden.Add(Actor);
        }
    }
}

void AFCLocalNavigationController::ToggleSoloDetail()
{
    if(!IsLocalMatch(this))return;
    bSoloDetailLow=!bSoloDetailLow;
    if(bSoloDetailLow){
        ToggleSoloDecor(GetWorld(),DetailHiddenActors);
        ApplySoloSimpleTerrain(GetWorld(),DetailOriginalTerrain);
    }else{
        RestoreSoloDecor(DetailHiddenActors);
        RestoreSoloDetailedTerrain(DetailOriginalTerrain);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCOptionalCiviliansVisibility, "Frontline.Solo.OptionalSceneryVisibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCOptionalCiviliansVisibility::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCSoloDecorVisibilityAudit")));
    if(!TestNotNull(TEXT("Transient scenery fixture"),World))return false;
    auto* First=World->SpawnActor<AActor>();
    auto* Second=World->SpawnActor<AActor>();
    auto* Third=World->SpawnActor<AActor>();
    auto* Optional=World->SpawnActor<AActor>();
    auto* PreviouslyHidden=World->SpawnActor<AActor>();
    auto* Objective=World->SpawnActor<AActor>();
    auto* Unrelated=World->SpawnActor<AActor>();
    if(!First||!Second||!Third||!Optional||!PreviouslyHidden||!Objective||!Unrelated)
    {
        AddError(TEXT("Unable to create fixture actors"));
        World->DestroyWorld(false);
        return false;
    }
    First->Tags={FName(TEXT("Frontline.CivilianImported"))};
    Second->Tags={FName(TEXT("Frontline.CivilianAmbientWave2"))};
    Third->Tags={FName(TEXT("Frontline.CivilianAmbientWave3"))};
    Optional->Tags={FName(TEXT("Frontline.CivilianAmbientOptional"))};
    PreviouslyHidden->Tags=Third->Tags;
    PreviouslyHidden->SetActorHiddenInGame(true);
    Objective->Tags={FName(TEXT("Frontline.Objective")),Third->Tags[0]};

    TArray<TWeakObjectPtr<AActor>> Hidden;
    ToggleSoloDecor(World,Hidden);
    TestEqual(TEXT("Only four visible decorative groups affected"),Hidden.Num(),4);
    TestTrue(TEXT("All decorative groups hidden"),First->IsHidden()&&Second->IsHidden()&&Third->IsHidden()&&Optional->IsHidden());
    TestFalse(TEXT("Protected marker never hidden even if mistagged"),Objective->IsHidden());
    TestFalse(TEXT("Unrelated object stays visible"),Unrelated->IsHidden());
    ToggleSoloDecor(World,Hidden);
    TestTrue(TEXT("Only objects touched by the control restored"),!First->IsHidden()&&!Second->IsHidden()&&!Third->IsHidden()&&!Optional->IsHidden());
    TestTrue(TEXT("Already-hidden object never restored by this control"),PreviouslyHidden->IsHidden());
    TestTrue(TEXT("Visibility bookkeeping drained"),Hidden.IsEmpty());
    auto* Ground=World->SpawnActor<AStaticMeshActor>();
    auto* NonGround=World->SpawnActor<AStaticMeshActor>();
    const TCHAR* DetailPath=TEXT("/Game/Frontline/ReserveArt/RustFieldDetail/MI_RustField_Orchard.MI_RustField_Orchard");
    auto* High=LoadObject<UMaterialInterface>(nullptr,DetailPath);
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(TestNotNull(TEXT("Texture terrain fixture"),Ground)&&TestNotNull(TEXT("Unmarked fixture"),NonGround)&&
       TestNotNull(TEXT("Actual Unreal detail material"),High)&&TestNotNull(TEXT("Simple fixture mesh"),Cube))
    {
        for(auto* Actor:{Ground,NonGround}){
            Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);Actor->GetStaticMeshComponent()->SetMaterial(0,High);
        }
        Ground->Tags={FName(TEXT("Frontline.Environment.terrain"))};
        TerrainSlots Swap;
        ApplySoloSimpleTerrain(World,Swap);
        TestEqual(TEXT("Only named terrain material changes"),Swap.Num(),1);
        const auto* Low=Ground->GetStaticMeshComponent()->GetMaterial(0);
        TestTrue(TEXT("Original flat terrain material was applied"),Low&&Low->GetPathName()==SoloTerrainFallback(DetailPath));
        TestTrue(TEXT("Unmarked actor unchanged, even if it shares a material"),NonGround->GetStaticMeshComponent()->GetMaterial(0)==High);
        RestoreSoloDetailedTerrain(Swap);
        TestTrue(TEXT("Native terrain material restored, no asset write"),Ground->GetStaticMeshComponent()->GetMaterial(0)==High&&Swap.IsEmpty());
    }

    const bool bOk=!HasAnyErrors();
    World->DestroyWorld(false);
    return bOk;
}
#endif

void AFCLocalNavigationController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalMatch(this))return;
    if(AGameModeBase* GM=GetWorld()->GetAuthGameMode())
    {
        Rules=GM->FindComponentByClass<UFCObjectiveLoopComponent>();
        const auto* Session=UFCMatchSession::Find(this);
        if(Rules.IsValid()&&(!Session||!Session->GetActive()||Rules->GetParityOptions()))
            Rules->OnMatchFinished.AddUniqueDynamic(this,&AFCLocalNavigationController::ShowLocalResult);
        // Selected matches bind only once the authoritative parity scorer was configured.
    }
}
void AFCLocalNavigationController::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Rules.IsValid())Rules->OnMatchFinished.RemoveDynamic(this,&AFCLocalNavigationController::ShowLocalResult);
    CloseSoloShop(false);
    CloseOverlay();
    RestoreSoloDecor(DetailHiddenActors);
    RestoreSoloDetailedTerrain(DetailOriginalTerrain);
    bSoloDetailLow=false;
    Super::EndPlay(Reason);
}
void AFCLocalNavigationController::OpenSoloShop()
{
    if(!IsLocalMatch(this)||ShopOverlay.IsValid()||Overlay.IsValid()||bFinished)return;
    auto* View=GetWorld()->GetGameViewport();
    const auto* Game=Cast<AFCOverviewGameMode>(GetWorld()->GetAuthGameMode());
    if(!View||!Game||!Game->IsSoloShopAvailable())return;
    if(auto* Roster=Game->GetFullPortRoster())
    {
        Roster->EndViewportSelection(this,FVector2D::ZeroVector,false,false);
        Roster->SetOrdersInputSuppressed(true);
    }
    ShopOverlay=SNew(SFCSoloShop).Controller(this);
    View->AddViewportWidgetContent(ShopOverlay.ToSharedRef(),60);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(ShopOverlay);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    bShowMouseCursor=true;
}
bool AFCLocalNavigationController::ReadSoloShopCamera(FCReserveCamera::Frame& Out)
{
    if(!ShopOverlay.IsValid()||Overlay.IsValid()||bFinished)return false;
    Out=StaticCastSharedPtr<SFCSoloShop>(ShopOverlay)->ConsumeCamera();return true;
}
void AFCLocalNavigationController::CloseSoloShop(bool bRestoreInput)
{
    if(!ShopOverlay.IsValid())return;
    if(GetWorld())
    {
        if(auto* View=GetWorld()->GetGameViewport())View->RemoveViewportWidgetContent(ShopOverlay.ToSharedRef());
        if(const auto* Game=Cast<AFCOverviewGameMode>(GetWorld()->GetAuthGameMode()))
            if(auto* Roster=Game->GetFullPortRoster())Roster->SetOrdersInputSuppressed(false);
    }
    ShopOverlay.Reset();
    if(bRestoreInput&&IsLocalMatch(this)&&!Overlay.IsValid()&&!bFinished)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(Mode);
        bShowMouseCursor=true;
    }
}
void AFCLocalNavigationController::OpenOverlay(TSharedRef<SWidget> Panel)
{
    if(!IsLocalMatch(this))return;
    UGameViewportClient* View=GetWorld()->GetGameViewport();
    if(!View)return;
    CloseSoloShop(false);
    CloseOverlay();
    Overlay=Panel;
    View->AddViewportWidgetContent(Overlay.ToSharedRef(),80);
    FInputModeUIOnly UI;
    UI.SetWidgetToFocus(Overlay);
    UI.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(UI);
    bShowMouseCursor=true;
}
void AFCLocalNavigationController::CloseOverlay()
{
    if(Overlay && GetWorld())
        if(UGameViewportClient* View=GetWorld()->GetGameViewport())
            View->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay.Reset();
}
void AFCLocalNavigationController::ToggleLocalPause()
{
    if(!IsLocalMatch(this)||bFinished||!GetWorld()->GetGameViewport())return;
    if(Overlay)
    {
        if(SetPause(false))
        {
            CloseOverlay();
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            SetInputMode(Mode);
            bShowMouseCursor=true;
        }
    }
    else if(SetPause(true))
    {
        OpenOverlay(SNew(SFCMatchOverlay).Controller(this).Finished(false).Title(LOCTEXT("Pause","Пауза")).Caption(LOCTEXT("Break","Матч приостановлен. Можно продолжить или вернуться в штаб.")));
    }
}
void AFCLocalNavigationController::ShowLocalResult(EFCObjectiveSide Winner,EFCObjectiveFinish Reason)
{
    if(!IsLocalMatch(this)||!GetWorld()->GetGameViewport())return;
    if(bFinished)return; // A finished match owns one result screen.
    if(!Rules.IsValid() || Rules->FinishedSeconds()<=0)return; // Ignore premature or stale notifications.
    bFinished=true;
    SetPause(true); // A result still appears if a mode declines pausing a finished match.
    const FLocalDebrief Final=CaptureDebrief(this,Rules.Get(),Winner,Reason);
    OpenOverlay(SNew(SFCMatchOverlay).Controller(this).Finished(true).Debrief(Final));
    if(Overlay.IsValid())
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_RESULT_OVERLAY_ADDED winner=%d reason=%d"),int32(Winner),int32(Reason));
}
bool AFCLocalNavigationController::ReplaySoloMatch()
{
    if(!bFinished||!IsLocalMatch(this))return false;
    if(UFCMatchSession* Session=UFCMatchSession::Find(this))
        if(Session->ReplayLocal(this)){CloseOverlay();return true;}
    return false;
}

bool AFCLocalNavigationController::ReturnToFrontlineHQ()
{
    if(UFCMatchSession* Session=UFCMatchSession::Find(this))
        if(Session->ReturnToHQ(this)){CloseOverlay();return true;}
    return false;
}
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloReserveFeedbackAudit,"Frontline.Solo.ReserveFeedback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCSoloReserveFeedbackAudit::RunTest(const FString&)
{
    using namespace FCSoloTreasury;
    const std::vector<Card> Cards{{0,453,1},{1,45,3},{2,50,5},{3,65,6},{4,70,7},{5,75,8}};
    State Wallet;
    if(!TestTrue(TEXT("Setup"),Wallet.SetUp(450,Cards,Cards)))return false;
    const auto Read=[&Wallet](){return FCSoloShop::Observe(Wallet,Side::First,0);};
    const auto Short=Read();
    TestTrue(TEXT("Below price"),SoloNeedsFunds(Short)&&!Short.BuyEnabled&&Short.Shortfall==3);
    TestTrue(TEXT("Warning ink"),SoloReserveInk(Short).GetSpecifiedColor()==FLinearColor::FromSRGBColor(FColor(255,132,108)));
    const FString Label=TEXT("Example");
    TestTrue(TEXT("Inline amount matches tooltip"),SoloReserveCaption(Label,Short).ToString().Contains(SoloCardAvailability(Short).ToString()));
    TestTrue(TEXT("Start"),Wallet.Begin());
    TestTrue(TEXT("Fractional tick"),Wallet.Advance(999,{}));
    TestEqual(TEXT("One point short at 452.997"),Read().Shortfall,1);
    TestTrue(TEXT("Pause freezes shortfall"),Wallet.Pause()&&!Wallet.Advance(1,{})&&SoloNeedsFunds(Read()));
    TestTrue(TEXT("Exact price"),Wallet.Resume()&&Wallet.Advance(1,{}));
    const auto Ready=Read();
    TestTrue(TEXT("Enabled without warning"),Ready.BuyEnabled&&!SoloNeedsFunds(Ready));
    TestTrue(TEXT("Normal ink"),SoloReserveInk(Ready).GetSpecifiedColor()==FLinearColor::FromSRGBColor(FColor(223,233,221)));
    TestFalse(TEXT("Warning removed"),SoloReserveCaption(Label,Ready).ToString().Contains(SoloCardAvailability(Short).ToString()));
    TestFalse(TEXT("Blocked placement"),Wallet.Purchase(Side::First,0,[]{return false;}));
    TestTrue(TEXT("Still available"),Read().BuyEnabled&&Read().Stock==1);
    TestTrue(TEXT("Purchase"),Wallet.Purchase(Side::First,0,[]{return true;}));
    const auto Empty=Read();
    TestTrue(TEXT("Stock exhausted even with empty wallet"),Empty.Stock==0&&Empty.Reason==FCSoloShop::Block::SoldOut&&!SoloNeedsFunds(Empty));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCReserveEntryNavigationAudit,"Frontline.Solo.ReserveEntryNavigation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCReserveEntryNavigationAudit::RunTest(const FString&)
{
    int32 MatchSelection=1;
    int32 HandledPicks=0;
    bool bAvailable=true;
    const auto Open=[&]()
    {
        return SNew(SFCReserveEntryPicker)
            .CanChoose_Lambda([&bAvailable](){return bAvailable;})
            .SelectedEntry_Lambda([&MatchSelection](){return MatchSelection;})
            .OnPick_Lambda([&](int32 I){MatchSelection=I;++HandledPicks;});
    };
    const auto Names=SNew(SFCReserveEntryPicker);
    TSharedPtr<SFCReserveEntryPicker> First=Open();
    const auto PlainHint=First->Hint();
    TestTrue(TEXT("Initial centre has an explicit, non-colour selected label"),
        !First->Caption(1).EqualTo(Names->Caption(1))&&First->Caption(0).EqualTo(Names->Caption(0)));
    for(int32 I=0;I<3;++I)
    {
        First->Choose(I);
        TestEqual(TEXT("Each of the three buttons updates match-owned selection"),MatchSelection,I);
        TestTrue(TEXT("Changed label reflects the live match"),!First->Caption(I).EqualTo(Names->Caption(I)));
    }
    First->Choose(2);First->Choose(-1);First->Choose(3);
    TestEqual(TEXT("Current and invalid picks are no-ops"),HandledPicks,3);
    const FText LastCaption=First->Caption(2);
    First.Reset();
    const auto Reopened=Open();
    TestTrue(TEXT("Reopened picker reads the previous choice"),
        Reopened->Caption(2).EqualTo(LastCaption)&&!Reopened->Caption(2).EqualTo(Names->Caption(2)));
    bAvailable=false;
    TestFalse(TEXT("Navigation locks while shop is unavailable"),Reopened->CanNavigate());
    TestFalse(TEXT("Unavailable shop explains why choices are locked"),PlainHint.EqualTo(Reopened->Hint()));
    Reopened->Choose(0);
    TestEqual(TEXT("Unavailable choice does not modify match state"),MatchSelection,2);
    TestEqual(TEXT("Reopening or blocking does not call the selection handler"),HandledPicks,3);
    bAvailable=true;Reopened->Choose(0);
    TestTrue(TEXT("Navigation resumes with a live binding"),Reopened->CanNavigate()&&MatchSelection==0);
    TestFalse(TEXT("Picker with no owner or handler is inert"),Names->CanNavigate());
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCResultEveryWorldAudit,"Frontline.Solo.ResultsEveryWorld",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCResultEveryWorldAudit::RunTest(const FString&)
{
    FCMatch::Config C;
    for(const auto& Spec: FCMatch::Worlds)
    {
        const auto W=FCMatch::WorldFromId(Spec.Id);
        if(!TestTrue(TEXT("Registered world round-trips"),W.has_value()))return false;
        C.Map=*W;
        const FString Id=UnrealString(Spec.Id);
        for(const auto Mode: {FCMatch::Mode::Capture,FCMatch::Mode::Destruction})
        {
            C.Rule=Mode;
            const auto Context=MatchDebriefContext(C);
            if(*W==FCMatch::World::Atnya)
                TestTrue(TEXT("Atnya result uses its canonical localized HQ title"),Context.ToString().Contains(NSLOCTEXT("FrontlineMainMenu","atnya_Title","\u0410\u0442\u043d\u044f").ToString()));
            TestFalse(FString::Printf(TEXT("Final result contains context for %s / %d"),*Id,FCMatch::Index(Mode)),Context.IsEmpty());
            if(*W==FCMatch::World::Shilna)
                TestTrue(TEXT("Shilna result uses its canonical localized HQ title"),Context.ToString().Contains(NSLOCTEXT("FrontlineMainMenu","shilna_Title","Шильна").ToString()));
        }
    }
    for(const int32 Invalid: {-1,static_cast<int32>(FCMatch::Worlds.size()),1000})
    {
        C.Map=static_cast<FCMatch::World>(Invalid);
        TestTrue(TEXT("Invalid world cannot index the debrief map table"),MatchDebriefContext(C).IsEmpty());
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCResultNavigationAudit,"Frontline.Solo.ResultsNavigationKeys",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCResultNavigationAudit::RunTest(const FString&)
{
    TestTrue(TEXT("Enter in final result returns to HQ"),OverlayAction(true,EKeys::Enter,false,false)==EOverlayAction::ReturnToHQ);
    TestTrue(TEXT("Escape never discards a final result"),OverlayAction(true,EKeys::Escape,false,false)==EOverlayAction::Consume);
    TestTrue(TEXT("Space in pause resumes"),OverlayAction(false,EKeys::SpaceBar,false,false)==EOverlayAction::Resume);
    TestTrue(TEXT("Held Space cannot immediately open and close pause"),OverlayAction(false,EKeys::SpaceBar,true,false)==EOverlayAction::Consume);
    TestTrue(TEXT("Held Enter cannot accidentally leave final result"),OverlayAction(true,EKeys::Enter,true,false)==EOverlayAction::Consume);
    TestTrue(TEXT("Modified Enter left to the widget"),OverlayAction(true,EKeys::Enter,false,true)==EOverlayAction::None);
    FCMatch::Config C;C.Map=FCMatch::World::KilnFields;C.Rule=FCMatch::Mode::Destruction;C.DeckSlot=2;
    TestTrue(TEXT("Debrief context built from selected map, mode and slot"),!MatchDebriefContext(C).IsEmpty());
    C.DeckSlot=42;
    TestTrue(TEXT("Invalid result context produces no label"),MatchDebriefContext(C).IsEmpty());
    return !HasAnyErrors();
}
#endif

#undef LOCTEXT_NAMESPACE
