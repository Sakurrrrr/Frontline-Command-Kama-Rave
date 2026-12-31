#include "FCMenuNative.h"
#include "FCCampaignGallery.h"
#include "FCMapLibrary.h"
#include "Widgets/Layout/SWrapBox.h"
#include "FCShilnaLanMenu.h"
#include "FCDeckWorkshop.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Rendering/SlateRenderer.h"
#include "Misc/App.h"
#include "FCAtomicProfileWrite.h"
#include "FCHQMapSketch.h"
#include "FCShilnaAtlasUnreal.h"
#include "UObject/StrongObjectPtr.h"
#include "FCMatchSetupChoices.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "HAL/PlatformTime.h"
#include "FCMenuShortcuts.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "FCCatalogPreview.h"
#include "FCMenuModel.h"
#include "FCRustDeckFile.h"
#include "FCRustDeckImport.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "Widgets/SWindow.h"
#include "FCSettingsOptions.h"
#include "FCShilnaShadowProfile.h"
#include "FCProfileRecovery.h"
#include "FCScenarioPreview.h"
#include "Misc/Guid.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "FCLocalSession.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "FCRustSoloDefaults.h"
#include "FCRustRosterLabels.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "ShilnaAudio.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

#define LOCTEXT_NAMESPACE "FrontlineMainMenu"

namespace
{
    constexpr auto ProfileSlot = TEXT("FC_UE5_SyntheticUi_v1");
    const FLinearColor Ink(0.018f,0.029f,0.037f,0.98f), Mint(0.67f,0.85f,0.48f), Pale(0.89f,0.93f,0.88f);
    const FLinearColor Gold(0.99f,0.73f,0.36f);

    struct FRoute { FText Label, Description; };
    const TArray<FRoute>& Routes()
    {
        static const TArray<FRoute> Values{
            {LOCTEXT("alder_quay_Title","Ольховая пристань"), LOCTEXT("alder_quay_Desc","Две переправы и плоские набережные")},
            {LOCTEXT("orchard_rise_Title","Садовые холмы"), LOCTEXT("orchard_rise_Desc","Кольцевые дорожки, сады и центральная поляна")},
            {LOCTEXT("kiln_fields_Title","Гончарные поля"), LOCTEXT("kiln_fields_Desc","Открытая площадь, четыре подхода и боковые дворики")},
            {LOCTEXT("Village","Тестовый посёлок"), LOCTEXT("VillageDesc","Отдельная площадка для знакомства с управлением.")},
            {LOCTEXT("shilna_Title","Шильна"), LOCTEXT("shilna_Desc","Парк Шильна. Локальный сценарий против ИИ.")}
            ,{LOCTEXT("atnya_Title","\u0410\u0442\u043d\u044f"), LOCTEXT("atnya_Desc","\u041f\u0440\u043e\u0441\u0442\u043e\u0440\u043d\u0430\u044f \u043a\u0430\u0440\u0442\u0430 \u0441 \u0434\u0435\u0440\u0435\u0432\u043d\u044f\u043c\u0438, \u043f\u043e\u043b\u044f\u043c\u0438 \u0438 \u043b\u0435\u0441\u0430\u043c\u0438.")}
        };
        return Values;
    }
    struct FHQScenarioSketch { FCFictionalMinimap::Sketch Geometry; FCOverviewMap::Extents Bounds; };
    FHQScenarioSketch ScenarioSketchFor(const FCMatch::WorldSpec& Route)
    {
        if(Route.Id=="atnya")return {{},{11800.,5900.}};
        const bool bCompactShilna=Route.Id=="shilna"&&(
            Route.Package=="/Game/Frontline/Maps/FullPort/ShilnaMatchScaled"||
            Route.Package=="/Game/Frontline/Maps/FullPort/ShilnaMatchRev2"||
            Route.Package=="/Game/Frontline/Maps/FullPort/ShilnaMatchPlus");
        const bool bAuthored=Route.Id=="shilna"&&Route.Package=="/Game/Frontline/Maps/FullPort/ShilnaMatchPlus";
        return {FCFictionalMinimap::For(Route.Id,bCompactShilna,bAuthored),bCompactShilna?FCOverviewMap::Compact:FCOverviewMap::Standard};
    }

    bool RoutePackagePresent(int32 I)
    {
        if(!FCScenarioPreview::ValidIndex(I)||!FCMatch::Playable(static_cast<FCMatch::World>(I)))return false;
        const auto Path=FCMatch::Worlds[I].Package;
        const FUTF8ToTCHAR UEPath(Path.data(),static_cast<int32>(Path.size()));
        return FPackageName::DoesPackageExist(FString(UEPath.Length(),UEPath.Get()));
    }

    std::optional<FCProfile::DiskRecord> ReadProfileRecord(const UFCMenuSyntheticSave* Save)
    {
        if(!Save||Save->FormatVersion!=FCMenu::Version||Save->Rows.Num()!=21||Save->Active.Num()!=7||
            Save->ObservationProfileId.Len()>32)return std::nullopt;
        FCProfile::DiskRecord R;
        R.Version=Save->FormatVersion;
        R.LastGroup=Save->LastDeckGroup;
        const FTCHARToUTF8 G(*Save->ObservationProfileId);
        R.ProfileId.assign(G.Get(),G.Length());
        for(const int32 A:Save->Active)R.Selected.push_back(A);
        for(const FFCMenuSavedSlot& Slot:Save->Rows)
        {
            if(Slot.ItemIds.Num()<6||Slot.ItemIds.Num()>40)return std::nullopt;
            FCMenu::Items Items;
            for(const int32 Id:Slot.ItemIds)Items.push_back(Id);
            R.Rows.push_back(MoveTemp(Items));
        }
        return R;
    }
    void EncodeSave(UFCMenuSyntheticSave& Save,const FCMenu::Profile& P)
    {
        Save.FormatVersion=FCMenu::Version;
        Save.Active.Reset(FCMenu::Groups);
        Save.Rows.Empty(FCMenu::Groups*FCMenu::Slots);
        for(int32 G=0;G<FCMenu::Groups;++G)
        {
            Save.Active.Add(P.Selected[G]);
            for(const FCMenu::Items& I:P.Rows[G])
            {
                FFCMenuSavedSlot& S=Save.Rows.AddDefaulted_GetRef();
                for(int Id:I)S.ItemIds.Add(Id);
            }
        }
    }
    FText InvalidDraft(FCMenu::Reject R)
    {
        switch(R)
        {
            case FCMenu::Reject::Count: return LOCTEXT("Count","Нужно от 6 до 40 карточек.");
            case FCMenu::Reject::UnknownID: return LOCTEXT("ID","Неизвестный ID карточки.");
            case FCMenu::Reject::Duplicate: return LOCTEXT("Duplicate","Повторяющийся ID карточки.");
            case FCMenu::Reject::Composition: return LOCTEXT("Composition","Этот состав не проходит проверку.");
            case FCMenu::Reject::Budget: return LOCTEXT("Budget","Превышен лимит 60 очков.");
            default:return FText::GetEmpty();
        }
    }

    FText RustDeckError(const FCRustDeckImport::Failure& Problem)
    {
        using E=FCRustDeckImport::Error;
        FText Reason;
        switch(Problem.Code)
        {
            case E::None: return FText::GetEmpty();
            case E::Oversize: Reason=LOCTEXT("RustLarge","Файл больше 64 КиБ."); break;
            case E::InvalidUtf8: Reason=LOCTEXT("RustUtf8","Файл не в UTF-8."); break;
            case E::InvalidNumber: Reason=LOCTEXT("RustNumber","Неверное целое число."); break;
            case E::CardCount: Reason=LOCTEXT("RustCount","В каждой колоде нужно от 6 до 40 карточек."); break;
            case E::GroupRange: Reason=LOCTEXT("RustGroup","Номер группы вне диапазона 0–6."); break;
            case E::SlotRange: Reason=LOCTEXT("RustSlot","Номер слота вне диапазона 0–2."); break;
            case E::ActiveFlag: Reason=LOCTEXT("RustFlag","Метка активного слота должна быть 0 или 1."); break;
            case E::RepeatedSlot: Reason=LOCTEXT("RustRepeatSlot","Слот указан повторно."); break;
            case E::MultipleActiveSlots: Reason=LOCTEXT("RustMultiple","В группе больше одного активного слота."); break;
            case E::HeadquartersCard: Reason=LOCTEXT("RustHQ","Штаб (ID 48) нельзя включить в колоду."); break;
            case E::UnknownCard: Reason=LOCTEXT("RustUnknown","Неизвестный ID карточки."); break;
            case E::DuplicateCard: Reason=LOCTEXT("RustDuplicate","В одном слоте есть повтор карточки."); break;
            case E::Composition: Reason=LOCTEXT("RustComposition","Состав колоды не проходит проверку."); break;
            case E::Budget: Reason=LOCTEXT("RustBudget","Колода превышает 60 очков."); break;
            case E::MissingSlot: Reason=LOCTEXT("RustMissingSlot","В файле нет обязательного слота."); break;
            case E::MissingActiveSlot: Reason=LOCTEXT("RustMissingActive","В группе не выбран активный слот."); break;
            case E::UnsupportedVersion: Reason=LOCTEXT("DeckUnsupportedVersion","Версия файла колод UE5 не поддерживается."); break;
            case E::ExpandedNeedsHeader: Reason=LOCTEXT("DeckExpandedNeedsHeader","Новые карточки требуют файла экспорта UE5, а не формата Rust."); break;
        }
        if(Problem.Line != 0 && Problem.Field != 0)
            return FText::Format(LOCTEXT("RustLineField","Строка {0}, поле {1}: {2}"),
                FText::AsNumber(static_cast<int32>(Problem.Line)),FText::AsNumber(static_cast<int32>(Problem.Field)),Reason);
        if(Problem.Line != 0)
            return FText::Format(LOCTEXT("RustLine","Строка {0}: {1}"),
                FText::AsNumber(static_cast<int32>(Problem.Line)),Reason);
        if(Problem.Group >= 0 && Problem.Slot >= 0)
            return FText::Format(LOCTEXT("RustGroupSlot","Группа {0}, слот {1}: {2}"),
                FText::AsNumber(Problem.Group+1),FText::AsNumber(Problem.Slot+1),Reason);
        if(Problem.Group >= 0)
            return FText::Format(LOCTEXT("RustGroupError","Группа {0}: {1}"),FText::AsNumber(Problem.Group+1),Reason);
        return Reason;
    }

    int32 ModeIndex(EWindowMode::Type V)
    {
        switch(V){case EWindowMode::Windowed:return 0; case EWindowMode::WindowedFullscreen:return 1; default:return 2;}
    }
    EWindowMode::Type WindowMode(int32 V){return V==0?EWindowMode::Windowed:V==1?EWindowMode::WindowedFullscreen:EWindowMode::Fullscreen;}
    FText ModeLabel(int32 V)
    {
        return V==0?LOCTEXT("Window","Оконный"):V==1?LOCTEXT("Borderless","Без рамки"):LOCTEXT("Fullscreen","Полный экран");
    }
}

class SFCHQMapSketch final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFCHQMapSketch) {}
        SLATE_ATTRIBUTE(int32,WorldIndex)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args){
        Index=Args._WorldIndex;
        if(FApp::CanEverRender()&&!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))){
            if(FSlateApplication::IsInitialized()&&FSlateApplication::Get().GetRenderer()){
                const FString Path=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("Slate/FrontlineHQ/AtnyaOverview.png"));
                const FName Resource(*Path);
                const FIntPoint Size=FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(Resource);
                if(Size.X>0&&Size.Y>0)AtnyaPhoto=MakeShared<FSlateDynamicImageBrush>(Resource,FVector2D(Size.X,Size.Y));
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_ATNYA_PREVIEW width=%d height=%d"),Size.X,Size.Y);
            }
            for(int32 I=0;I<2;++I){
                const auto Id=I==0?FCAuthoredMap::Id::Shilna:FCAuthoredMap::Id::Atnya;
                Atlases[I].Reset(FCShilnaAtlas::MakeTexture(Id));
                if(auto* T=Atlases[I].Get()){
                    AtlasBrushes[I].SetResourceObject(T);
                    AtlasBrushes[I].ImageSize=FVector2D(T->GetSizeX(),T->GetSizeY());
                    AtlasBrushes[I].DrawAs=ESlateBrushDrawType::Image;
                }
            }
        }
    }
    FVector2D ComputeDesiredSize(float) const override{return FVector2D(210.,136.);}
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Draw,
        int32 Z,const FWidgetStyle&,bool) const override
    {
        const int32 RouteIndex=Index.Get(INDEX_NONE);
        if(!FCScenarioPreview::ValidIndex(RouteIndex))return Z;
        const auto Preview=ScenarioSketchFor(FCMatch::Worlds[RouteIndex]);
        const auto& Sketch=Preview.Geometry;
        const auto Bounds=Preview.Bounds;
        const auto Size=G.GetLocalSize();
        const auto R=FCHQMapSketch::Board(Size.X,Size.Y,Bounds);
        if(R.w<=0.)return Z;
        const int32 AtlasIndex=RouteIndex==FCMatch::Index(FCMatch::World::Shilna)?0:
            RouteIndex==FCMatch::Index(FCMatch::World::Atnya)?1:INDEX_NONE;
        if(AtlasIndex!=INDEX_NONE&&(Atlases[AtlasIndex].IsValid()||(AtlasIndex==1&&AtnyaPhoto.IsValid()))){
            const FSlateBrush* Brush=AtlasIndex==1&&AtnyaPhoto.IsValid()?AtnyaPhoto.Get():&AtlasBrushes[AtlasIndex];
            FSlateDrawElement::MakeBox(Draw,Z,G.ToPaintGeometry(FVector2f(R.w+2.,R.h+2.),FSlateLayoutTransform(FVector2f(R.x-1.,R.y-1.))),
                FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,FLinearColor(.46f,.58f,.39f,1.f));
            FSlateDrawElement::MakeBox(Draw,Z+1,G.ToPaintGeometry(FVector2f(R.w,R.h),FSlateLayoutTransform(FVector2f(R.x,R.y))),
                Brush,ESlateDrawEffect::None,FLinearColor::White);
            return Z+1;
        }
        if(Sketch.MarkCount==0)return Z;
        const auto At=[R,Bounds](double X,double Y){
            const auto P=FCOverviewMap::ToPanel(R,X,Y,Bounds);return FVector2f(P.x,P.y);
        };
        const auto Fill=[&](FVector2f A,FVector2f B,FLinearColor Color,int32 Layer){
            const FVector2f Extent(B.X-A.X,B.Y-A.Y);
            if(Extent.X<=0.f||Extent.Y<=0.f)return;
            FSlateDrawElement::MakeBox(Draw,Layer,G.ToPaintGeometry(Extent,FSlateLayoutTransform(A)),
                FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,Color);
        };
        Fill({float(R.x-1.),float(R.y-1.)},{float(R.x+R.w+1.),float(R.y+R.h+1.)},FLinearColor(.35f,.48f,.44f,1.f),Z);
        Fill({float(R.x),float(R.y)},{float(R.x+R.w),float(R.y+R.h)},FLinearColor(.071f,.143f,.125f,1.f),Z+1);
        for(std::size_t I=0;I<Sketch.WaterCount;++I){
            const auto& A=Sketch.Water[I];
            Fill(At(A.x-A.width*.5,A.y-A.height*.5),At(A.x+A.width*.5,A.y+A.height*.5),FLinearColor(.06f,.24f,.37f,1.f),Z+2);
        }
        for(std::size_t I=0;I<Sketch.EdgeCount;++I){
            const auto& E=Sketch.Edges[I];
            TArray<FVector2f> Segment={At(E.ax,E.ay),At(E.bx,E.by)};
            FSlateDrawElement::MakeLines(Draw,Z+3,G.ToPaintGeometry(),MoveTemp(Segment),ESlateDrawEffect::None,
                FLinearColor(.64f,.57f,.38f,1.f),true,1.3f);
        }
        for(std::size_t I=0;I<Sketch.MarkCount;++I){
            const auto& M=Sketch.Marks[I]; const auto P=At(M.x,M.y);
            Fill(P-FVector2f(3.,3.),P+FVector2f(3.,3.),FLinearColor(.93f,.81f,.46f,1.f),Z+4);
        }
        return Z+4;
    }
private:
    TAttribute<int32> Index;
    TStrongObjectPtr<UTexture2D> Atlases[2];
    FSlateBrush AtlasBrushes[2];
    TSharedPtr<FSlateDynamicImageBrush> AtnyaPhoto;
};

namespace {
    bool PickSoloRoster(FCMatch::Config& C,const FCMenu::Profile& D,bool bRival,int32 Which)
    {
        if(bRival){
            if(Which!=-1&&!FCMenu::Index(Which,FCMenu::Groups))return false;
            C.Rival=Which;return true;
        }
        if(Which==C.DeckGroup)return FCProfile::PickValid({C.DeckGroup,C.DeckSlot});
        FCProfile::DeckPick P{C.DeckGroup,C.DeckSlot};
        if(!FCProfile::SelectGroup(D,Which,P))return false;
        C.DeckGroup=P.Group;C.DeckSlot=P.Slot;
        return true;
    }
}

namespace {
    enum class EDisplayPreviewDecision { Wait,Commit,Revert };
    EDisplayPreviewDecision DecideDisplayPreview(double Now,double Deadline,double Window)
    {
        if(!FMath::IsFinite(Now)||!FMath::IsFinite(Deadline)||!FMath::IsFinite(Window)||Window<=.6||Now>=Deadline)
            return EDisplayPreviewDecision::Revert;
        return Now<Deadline-Window+.6?EDisplayPreviewDecision::Wait:EDisplayPreviewDecision::Commit;
    }
}

class SFCMainMenu : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFCMainMenu) {}
        SLATE_ARGUMENT(AFCMainMenuController*, Controller)
    SLATE_END_ARGS()

    void Construct(const FArguments& A)
    {
        Owner=A._Controller;
        const auto* MatchSession=UFCMatchSession::Find(A._Controller);
        if(MatchSession) LocalConfig=MatchSession->GetPreferred();
        Source=FCRustSoloDefaults::Make();
        ProfileNotice=LOCTEXT("RustStartingDecks","Стартовые колоды из Rust-версии.");
        const bool bSlotExists=UGameplayStatics::DoesSaveGameExist(ProfileSlot,0);
        const auto* Saved=bSlotExists?Cast<UFCMenuSyntheticSave>(UGameplayStatics::LoadGameFromSlot(ProfileSlot,0)):nullptr;
        const auto Record=ReadProfileRecord(Saved);
        const auto Recovery=FCProfile::Recover(bSlotExists,Record?&*Record:nullptr,Source);
        bProfileSaveBlocked=!Recovery.CanWrite();
        if(Recovery.CanObserve())
        {
            PersistedMenuGroup=Recovery.LastGroup;
            LoadedProfileId=UTF8_TO_TCHAR(Recovery.ProfileId.c_str());
        }
        if(Recovery.Status==FCProfile::Kind::Current)
            ProfileNotice=LOCTEXT("Restored","Профиль UE восстановлен.");
        else if(Recovery.Status==FCProfile::Kind::Legacy)
            ProfileNotice=LOCTEXT("LegacyProfile","Старый синтетический профиль восстановлен. Новая запись добавит идентификатор.");
        else if(Recovery.Status==FCProfile::Kind::Corrupt)
            ProfileNotice=LOCTEXT("Unreadable","Профиль UE несовместим или повреждён. Используется встроенный набор; файл не перезаписывается.");
        std::optional<FCProfile::DeckPick> LastLaunch;
        if(MatchSession&&MatchSession->HasPreferredFromLaunch())
            LastLaunch=FCProfile::DeckPick{LocalConfig.DeckGroup,LocalConfig.DeckSlot};
        const auto Chosen=FCProfile::ResolveHQ(Recovery,LastLaunch);
        LocalConfig.DeckGroup=Chosen.Group;
        LocalConfig.DeckSlot=Chosen.Slot;
        Active.Replace(Recovery.Data);
        Active.Focus(Chosen.Group,Chosen.Slot);
        ReadSettings();
        static bool bObservedInitialMenu=false;
        if(!bObservedInitialMenu)
        {
            bObservedInitialMenu=true;
            ObserveNativeSettings(TEXT("FRONTLINE_SETTINGS_LOADED"));
        }
        FCScenarioPreview::InstalledSet Installed{};
        for(int32 I=0;I<static_cast<int32>(Installed.size());++I)Installed[I]=RoutePackagePresent(I);
        if(!FCMatch::Playable(LocalConfig.Map))LocalConfig.Map=FCMatch::World::Shilna;
        RoutePicker.Begin(FCMatch::Index(LocalConfig.Map),Installed);
        SetCanTick(true);
        LoadHQShots();
        ChildSlot
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink).Padding(FMargin(18,12))
            [
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(2,0,2,8)
                [
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                    [SNew(STextBlock).Text(LOCTEXT("Brand","FRONTLINE COMMAND  /  KAMA RAVE"))
                        .ColorAndOpacity(Pale).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),18))]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [SNew(STextBlock).Text(LOCTEXT("HQBadge","КОМАНДНЫЙ ПУНКТ")).ColorAndOpacity(Mint)]
                ]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[BuildTabs()]
                +SVerticalBox::Slot().AutoHeight()
                [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Gold)
                 .Text_Lambda([this](){return MapLibraryError;})
                 .Visibility_Lambda([this](){return MapLibraryError.IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})]
                +SVerticalBox::Slot().FillHeight(1.f)
                [
                    SAssignNew(Pages,SWidgetSwitcher)
                    +SWidgetSwitcher::Slot()[BuildPlayHub()]
                    +SWidgetSwitcher::Slot()[BuildProfile()]
                    +SWidgetSwitcher::Slot()[SNew(SScrollBox)+SScrollBox::Slot()[BuildSettings()]]
                    +SWidgetSwitcher::Slot()[SAssignNew(CatalogPreview,FCCatalogPreview::SPreview)]
                ]
            ]
        ];
        const TWeakPtr<SFCMainMenu> WeakThis=SharedThis(this);
        if(CatalogPreview) CatalogPreview->SetDeckActions(
            [WeakThis](){
                if(const auto Menu=WeakThis.Pin())
                    return FText::Format(LOCTEXT("CatalogDraftTarget","Черновик: {0}, слот {1}, карточек {2}"),
                        FCRustRosterLabels::Name(Menu->Active.Group),FText::AsNumber(Menu->Active.Slot+1),
                        FText::AsNumber(Menu->Active.Draft.size()));
                return FText::GetEmpty();
            },
            [WeakThis]()->int32{if(const auto Menu=WeakThis.Pin())return Menu->Active.Group;return INDEX_NONE;},
            [WeakThis](int32 Global,int32 Local){
                if(const auto Menu=WeakThis.Pin();Menu&&!Menu->BeforeRustImport&&!Menu->RustPreview&&!Menu->bProfileSaveBlocked)
                    return FCCatalogPreview::CheckDraft(Menu->Active,Global,Local);
                return FCCatalogPreview::DraftAction::Hidden;
            },
            [WeakThis](int32 Global,int32 Local){
                if(const auto Menu=WeakThis.Pin();Menu&&!Menu->BeforeRustImport&&!Menu->RustPreview&&!Menu->bProfileSaveBlocked&&
                    FCCatalogPreview::AddDraftCard(Menu->Active,Global,Local))
                {
                    Menu->ProfileNotice=LOCTEXT("CatalogDraftAdded","Карточка добавлена в черновик. Профиль пока не изменился.");
                    Menu->ResetProfileSearch();
                }
            },
            [WeakThis](){if(const auto Menu=WeakThis.Pin())Menu->SwitchHQTab(1);});
        RefreshProfileItems();
        if(Owner.IsValid()&&Owner->GetWorld()&&Owner->GetWorld()->URL.HasOption(TEXT("FCMapLibraryReturn"))){
            OpenPlayView(EPlayView::World);
            HeroFocusPending=EntryButtons[1];
        }
    }
    virtual bool SupportsKeyboardFocus() const override{return true;}
    virtual FReply OnPreviewKeyDown(const FGeometry& G,const FKeyEvent& E) override
    {
        if(DisplayPreview.IsSet()&&E.GetKey()==EKeys::Escape){if(!E.IsRepeat())RevertDisplayPreview();return FReply::Handled();}
        if(RustPreview && Pages && Pages->GetActiveWidgetIndex()==1 && E.GetKey()==EKeys::Escape)return CancelRustPreview();
        if(!Pages)return SCompoundWidget::OnPreviewKeyDown(G,E);
        if(E.GetKey()==EKeys::Escape&&!E.IsRepeat()&&Pages->GetActiveWidgetIndex()==0&&PlayView!=EPlayView::Home)
        {
            if(PlayView==EPlayView::Campaign&&CampaignGallery&&CampaignGallery->HandleBack())
                return FReply::Handled();
            return GoBackInHQ();
        }
        using namespace FCMenuShortcuts;
        const FKey Physical=E.GetKey();
        const Key K=Physical==EKeys::Tab?Key::Tab:Physical==EKeys::F?Key::F:
            Physical==EKeys::One?Key::One:Physical==EKeys::Two?Key::Two:
            Physical==EKeys::Three?Key::Three:Physical==EKeys::Four?Key::Four:Key::Other;
        const auto B=Resolve({K,E.IsControlDown(),E.IsShiftDown(),E.IsAltDown(),E.IsCommandDown(),E.IsRepeat()},
                             static_cast<FCMenuShortcuts::Tab>(Pages->GetActiveWidgetIndex()));
        if(B.Act==Action::None)return SCompoundWidget::OnPreviewKeyDown(G,E);
        if(B.Act==Action::Consume)return FReply::Handled();
        const bool bWorkshopSearch=B.Act==Action::FocusSearch && Pages->GetActiveWidgetIndex()!=N(FCMenuShortcuts::Tab::Catalog);
        const int32 Target=bWorkshopSearch?N(FCMenuShortcuts::Tab::Profiles):N(B.Target);
        if(!SwitchHQTab(Target))return FReply::Handled();
        TSharedPtr<SWidget> Focus;
        if(B.Act==Action::FocusSearch)
        {
            if(bWorkshopSearch || B.Target==FCMenuShortcuts::Tab::Profiles){if(!RustPreview)Focus=ProfileSearch;}
            else if(CatalogPreview)Focus=CatalogPreview->SearchFocusTarget();
        }
        if(!Focus)Focus=ShortcutTabs[Target];
        return Focus?FReply::Handled().SetUserFocus(Focus.ToSharedRef(),EFocusCause::Navigation):FReply::Handled();
    }
    void RunHQSmoke()
    {
        FString SmokeMap;
        bool bShilnaSmoke=false;
        if(FParse::Value(FCommandLine::Get(),TEXT("FrontlineHQSmokeMap="),SmokeMap))
        {
            const FTCHARToUTF8 WorldId(*SmokeMap);
            const auto World=FCMatch::WorldFromId(std::string_view(WorldId.Get(),WorldId.Length()));
            if(!World||!FCMatch::Playable(*World))
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTLINE_HQ_SMOKE_INVALID_ROUTE map=%s"),*SmokeMap);
                return;
            }
            SelectScenarioRoute(FCMatch::Index(*World));
            bShilnaSmoke=*World==FCMatch::World::Shilna;
        }
        if(!RoutePicker.Choice())
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTLINE_HQ_SMOKE_NO_ROUTE"));
            return;
        }
        if(!SmokeMap.IsEmpty())
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HQ_SMOKE_ROUTE_SELECTED map=%s"),*SmokeMap);
        LocalConfig.Human=FCMatch::Side::Teal;
#if !UE_BUILD_SHIPPING
        FString AuditSide,AuditProfile;
        const bool bDeploymentFixture=FParse::Param(FCommandLine::Get(),TEXT("FCDeploymentRuntimeQA"));
        const bool bReserveFixture=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaReserveLiveQA")) &&
            FParse::Param(FCommandLine::Get(),TEXT("SaveToUserDir"));
        const TCHAR* AuditSideOption=bReserveFixture?TEXT("FCShilnaReserveAuditSide="):TEXT("FCDeploymentAuditSide=");
        if(bShilnaSmoke&&(bDeploymentFixture!=bReserveFixture)
            &&FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen"))
            &&FParse::Value(FCommandLine::Get(),TEXT("UserDir="),AuditProfile)&&!AuditProfile.IsEmpty()
            &&FParse::Value(FCommandLine::Get(),AuditSideOption,AuditSide)
            &&AuditSide.Equals(TEXT("amber"),ESearchCase::IgnoreCase))LocalConfig.Human=FCMatch::Side::Amber;
#endif
        LocalConfig.AI=FCMatch::Difficulty::Hard;
        LocalConfig.Rule=bShilnaSmoke?FCMatch::Mode::Capture:FCMatch::Mode::Destruction;
#if !UE_BUILD_SHIPPING
        // Explicit disposable combat QA alone uses normal Destruction dispatch through the same HQ Start delegate.
        FString CombatProfile;
        if(bShilnaSmoke&&FParse::Param(FCommandLine::Get(),TEXT("FCShilnaCombatAudit"))&&
           FParse::Param(FCommandLine::Get(),TEXT("FCBoardCombatAudit"))&&
           FParse::Param(FCommandLine::Get(),TEXT("unattended"))&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen"))&&
           FParse::Param(FCommandLine::Get(),TEXT("SaveToUserDir"))&&
           FParse::Value(FCommandLine::Get(),TEXT("UserDir="),CombatProfile)&&!CombatProfile.IsEmpty()&&!FPaths::IsRelative(CombatProfile))
            LocalConfig.Rule=FCMatch::Mode::Destruction;
#endif
        LocalConfig.Minutes=30;
        LocalConfig.Limit=3000;
        StartSelectedMatch(); // Identical delegate target to the Start button.
    }

private:
    TWeakObjectPtr<AFCMainMenuController> Owner;
    TSharedPtr<SWidgetSwitcher> Pages;
    TSharedPtr<SScrollBox> ProfileItems, RustPreviewRows;
    TSharedPtr<SEditableTextBox> ProfileSearch;
    TSharedPtr<SButton> ShortcutTabs[FCMenuShortcuts::TabCount];
    TSharedPtr<FCCatalogPreview::SPreview> CatalogPreview;
    TSharedPtr<SFCCampaignGallery> CampaignGallery;
    FText MapLibraryError;
    FCScenarioPreview::Picker RoutePicker;
    int32 Preset=-1, Mode=0, Quality=2, PersistedMenuGroup=0;
    float FpsDraft=0.f;
    bool bFpsChanged=false;
    bool bShilnaPerformanceShadows=false,bShilnaShadowPreferenceChanged=false;
    FString LoadedProfileId,LastDeckExportPath;
    FIntPoint DefaultResolution=FIntPoint(1440,810);
    bool bVSync=true,bProfileSaveBlocked=false;
    FString Filter, AddField;
    FText ProfileNotice, SettingsNotice, StartNotice;
    struct FDisplayDraft
    {
        FIntPoint BeforeSize;
        EWindowMode::Type BeforeMode;
        double EndsAt;
    };
    TOptional<FDisplayDraft> DisplayPreview;
    uint32 DisplayPreviewGeneration=0;
    static constexpr double DisplayConfirmSeconds=12.0;
    FCMenu::Profile Source;
    FCMenu::Editor Active;
    std::optional<FCMenu::Profile> RustPreview;
    bool bPreviewUE5=false;
    std::optional<FCMenu::Editor> BeforeRustImport;
    FCMatch::Config LocalConfig;

    bool HasPendingProfileEdits() const { return Active.Dirty() || BeforeRustImport.has_value(); }

    FReply ExportSavedDecks()
    {
        if(HasPendingProfileEdits()||bProfileSaveBlocked)return FReply::Handled();
        LastDeckExportPath.Reset();
        const bool bExpanded=FCRustDeckImport::UsesExpandedCards(Active.Data);
        const auto Data=FCRustDeckImport::Encode(Active.Data);
        if(!Data){ProfileNotice=LOCTEXT("DeckExportInvalid","Сохранённые колоды не прошли проверку.");return FReply::Handled();}
        const FString Root=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("DeckExports")));
        IFileManager& Files=IFileManager::Get();
        if(!Files.DirectoryExists(*Root)&&!Files.MakeDirectory(*Root,true))
        {ProfileNotice=LOCTEXT("DeckExportFailed","Не удалось создать файл экспорта.");return FReply::Handled();}
        const FString Out=FPaths::Combine(Root,FString(bExpanded?TEXT("decks-ue5-v2-"):TEXT("decks-ue-"))+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT(".txt"));
        const FString AsText=FString(UTF8_TO_TCHAR(Data->c_str()));
        if(!FFileHelper::SaveStringToFile(AsText,*Out,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&Files,FILEWRITE_NoReplaceExisting))
        {ProfileNotice=LOCTEXT("DeckExportFailed","Не удалось создать файл экспорта.");return FReply::Handled();}
        LastDeckExportPath=Out;
        ProfileNotice=bExpanded?LOCTEXT("DeckExportUE5Written","Копия колод сохранена в формате UE5 v2: новые карточки не поддерживаются Rust-версией. Сохранения игры не изменились."):
            LOCTEXT("DeckExportWritten","Создана отдельная копия колод в формате Rust. Сохранения игры не изменились.");
        return FReply::Handled();
    }

    FReply PickRustDeckFile()
    {
        if(bProfileSaveBlocked || HasPendingProfileEdits() || RustPreview) return FReply::Handled();
        const TSharedPtr<SWindow> Window=FSlateApplication::IsInitialized()
            ? FSlateApplication::Get().FindWidgetWindow(SharedThis(this)) : TSharedPtr<SWindow>{};
        const TSharedPtr<FGenericWindow> Native=Window?Window->GetNativeWindow():TSharedPtr<FGenericWindow>{};
        TArray<uint8> Bytes;
        using E=FCRustDeckFile::EResult;
        switch(FCRustDeckFile::PickAndRead(Native?Native->GetOSWindowHandle():nullptr,Bytes))
        {
            case E::Cancelled: return FReply::Handled();
            case E::Read: break;
            case E::Unavailable:
                ProfileNotice=LOCTEXT("RustUnavailable","Выбор локального файла доступен в окне игры для Windows.");
                return FReply::Handled();
            case E::NotLocalText:
                ProfileNotice=LOCTEXT("RustLocalOnly","Выбери обычный локальный файл .txt, не ярлык, сетевую папку или облачную ссылку.");
                return FReply::Handled();
            case E::TooLarge:
                ProfileNotice=LOCTEXT("RustTooLarge","Файл слишком большой. Лимит: 64 КиБ.");
                return FReply::Handled();
            case E::DialogError:
            case E::ReadError:
                ProfileNotice=LOCTEXT("RustReadFailed","Не удалось открыть выбранный файл. Сохранённые колоды не изменились.");
                return FReply::Handled();
        }
        const std::string_view Data=Bytes.IsEmpty()?std::string_view{}:
            std::string_view(reinterpret_cast<const char*>(Bytes.GetData()),static_cast<size_t>(Bytes.Num()));
        auto Parsed=FCRustDeckImport::Parse(Data);
        if(!Parsed.Profile)
        {
            ProfileNotice=RustDeckError(Parsed.Problem);
            return FReply::Handled();
        }
        bPreviewUE5=Parsed.SourceFormat==FCRustDeckImport::Format::UE5V2;
        RustPreview.emplace(std::move(*Parsed.Profile));
        RefreshRustDeckPreview();
        return FReply::Handled();
    }

    FReply CancelRustPreview()
    {
        RustPreview.reset();bPreviewUE5=false;
        if(RustPreviewRows) RustPreviewRows->ClearChildren();
        return FReply::Handled();
    }

    FReply ApplyRustImportInMemory()
    {
        if(!RustPreview || bProfileSaveBlocked || HasPendingProfileEdits()) return FReply::Handled();
        const int32 Group=Active.Group;
        BeforeRustImport.emplace(Active);
        Active.Replace(std::move(*RustPreview));
        Active.FocusGroup(Group);
        CancelRustPreview();
        RebindWorkshopAfterImport();
        ProfileNotice=LOCTEXT("RustInMemory","Импорт показан в редакторе. На диске пока ничего не изменилось.");
        ResetProfileSearch();
        return FReply::Handled();
    }

    FReply UndoProfileDraft()
    {
        if(BeforeRustImport)
        {
            Active=std::move(*BeforeRustImport);
            BeforeRustImport.reset();
            RebindWorkshopAfterImport();
            ProfileNotice=LOCTEXT("RustUndone","Импорт отменён. Сохранённые колоды не менялись.");
            ResetProfileSearch();
        }
        else
        {
            Active.UndoSlot();
            ProfileNotice=FText::GetEmpty();
            RefreshProfileItems();
        }
        return FReply::Handled();
    }

    void RefreshRustDeckPreview()
    {
        if(!RustPreviewRows || !RustPreview) return;
        RustPreviewRows->ClearChildren();
        for(int32 G=0;G<FCMenu::Groups;++G) for(int32 S=0;S<FCMenu::Slots;++S)
        {
            const bool bActive=RustPreview->Selected[G]==S;
            const auto& Cards=RustPreview->Rows[G][S];
            FString IDs;
            for(const int Id:Cards)
            {
                if(!IDs.IsEmpty()) IDs+=TEXT(", ");
                IDs+=FString::FromInt(Id);
            }
            RustPreviewRows->AddSlot().Padding(2,3)
            [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(bActive?Mint:Pale).Text(
                FText::Format(LOCTEXT("RustPreviewRow","Группа {0}, слот {1}{2} • {3} карточек\n{4}"),
                    FText::AsNumber(G+1),FText::AsNumber(S+1),
                    bActive?LOCTEXT("RustPreviewActive"," (активный)"):FText::GetEmpty(),
                    FText::AsNumber(static_cast<int32>(Cards.size())),FText::FromString(IDs)))];
        }
        RustPreviewRows->ScrollToStart();
    }

    TSharedRef<SWidget> BuildRustDeckPreview()
    {
        return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(2,5)
        [SNew(STextBlock).ColorAndOpacity(Mint).Text_Lambda([this](){return bPreviewUE5?
            LOCTEXT("UE5PreviewTitle","Импорт UE5 v2: 7 групп, 21 слот"):LOCTEXT("RustPreviewTitle","Импорт Rust: 7 групп, 21 слот");})]
        +SVerticalBox::Slot().AutoHeight().Padding(2,5)
        [SNew(STextBlock).ColorAndOpacity(Pale).AutoWrapText(true).Text(LOCTEXT("RustPreviewHint",
            "Активный слот отмечен в каждой группе. Применение заменит все 21 слот в редакторе, но ничего не сохранит на диск."))]
        +SVerticalBox::Slot().FillHeight(1).Padding(2)
        [SAssignNew(RustPreviewRows,SScrollBox)]
        +SVerticalBox::Slot().AutoHeight().Padding(2,5)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(2)
            [SNew(SButton).HAlign(HAlign_Center).Text(LOCTEXT("RustCancelPreview","Отмена"))
              .OnClicked(this,&SFCMainMenu::CancelRustPreview)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(2)
            [SNew(SButton).HAlign(HAlign_Center).Text(LOCTEXT("RustApplyPreview","Применить только в редакторе"))
              .OnClicked(this,&SFCMainMenu::ApplyRustImportInMemory)]
        ];
    }


    // A front door shared by both match types. Selecting a mode opens its setup, not a match.
    enum class EPlayView : uint8 { Home, Solo, Lan, Exit, Campaign, World };
    EPlayView PlayView=EPlayView::Home;
    TSharedPtr<SBox> WorkshopHost;
    bool WorkshopMounted=false;
    void OpenPlayView(EPlayView View)
    {
        if(SwitchHQTab(0)){
            PlayView=View;
            if(View==EPlayView::Campaign&&CampaignGallery)CampaignGallery->SetPageActive(true);
        }
    }
    TSharedRef<SWidget> SectionTitle(const FText& Eyebrow,const FText& Title,const FText& Hint)
    {
        return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Eyebrow).ColorAndOpacity(Mint)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,4)
        [SNew(STextBlock).Text(Title).ColorAndOpacity(Pale).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),25))]
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Hint).ColorAndOpacity(Pale).AutoWrapText(true)];
    }
    TSharedPtr<FSlateDynamicImageBrush> HQShots[7];
    TSharedPtr<SButton> ModeButtons[2],EntryButtons[2];

    void LoadHQShots()
    {
        if(!FApp::CanEverRender()||FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||!FSlateApplication::IsInitialized()||!FSlateApplication::Get().GetRenderer())return;
        const TCHAR* Names[]={TEXT("Slate/FrontlineHQ/ShilnaOverview.png"),TEXT("Slate/FrontlineHQ/ShilnaVillage.png"),
                              TEXT("Slate/FrontlineHQ/ShilnaForest.png"),TEXT("CampaignAtlas/HQ_Preview.png"),TEXT("Slate/FrontlineHQ/AtnyaOverview.png"),
                              TEXT("Slate/FrontlineHQ/AtnyaDetail.png"),TEXT("Slate/FrontlineHQ/AtnyaDetail2.png")};
        static_assert(UE_ARRAY_COUNT(Names)==UE_ARRAY_COUNT(HQShots));
        for(int32 I=0;I<UE_ARRAY_COUNT(Names);++I){
            const FString Path=FPaths::Combine(FPaths::ProjectContentDir(),Names[I]);
            if(!IFileManager::Get().FileExists(*Path))continue;
            const FName Resource(*Path);
            const FIntPoint Size=FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(Resource);
            if(Size.X>0 && Size.Y>0)
                HQShots[I]=MakeShared<FSlateDynamicImageBrush>(Resource,FVector2D(Size.X,Size.Y));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HQ_PHOTO id=%d width=%d height=%d"),I,Size.X,Size.Y);
        }
    }

    TSharedRef<SWidget> Photo(int32 I)
    {
        if(!HQShots[I])return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.025f,.064f,.056f));
        return SNew(SScaleBox).Stretch(EStretch::ScaleToFill).StretchDirection(EStretchDirection::Both)
            .Clipping(EWidgetClipping::ClipToBounds).Visibility(EVisibility::HitTestInvisible)
            [SNew(SImage).Tag(I==0?FName(TEXT("FCHeadquartersMapPhoto")):NAME_None).Image(HQShots[I].Get()).Visibility(EVisibility::HitTestInvisible)];
    }
    TSharedRef<SWidget> FlagLabel(const FText& Label,FLinearColor Accent)
    {
        return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.012f,.026f,.024f,.90f)).Padding(FMargin(9,4))
            [SNew(STextBlock).Text(Label).ColorAndOpacity(Accent).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),10))];
    }
    TSharedRef<SWidget> ModeCard(EPlayView View,const FText& Code,const FText& Label,const FText& Hint)
    {
        const int32 Id=View==EPlayView::Solo?0:1;
        const FLinearColor Signal=Id==0?Mint:Gold;
        return SAssignNew(ModeButtons[Id],SButton)
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill).ContentPadding(0)
            .ButtonStyle(FCoreStyle::Get(),"NoBorder")
            .OnClicked_Lambda([this,View](){OpenPlayView(View);return FReply::Handled();})
            [
                SNew(SOverlay).Clipping(EWidgetClipping::ClipToBounds).Visibility(EVisibility::HitTestInvisible)
                +SOverlay::Slot()[Photo(Id+1)]
                +SOverlay::Slot().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(4.f)
                    [SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Signal)]]
                +SOverlay::Slot().VAlign(VAlign_Center).Padding(24,8)
                [
                    SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[FlagLabel(Code,Signal)]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,7,0,3)[SNew(STextBlock).Text(Label)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),24)).ColorAndOpacity(Pale)
                        .ShadowOffset(FVector2D(1,1))]
                    +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Hint).AutoWrapText(true)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),12)).ColorAndOpacity(Pale).ShadowOffset(FVector2D(1,1))]
                ]
                +SOverlay::Slot().VAlign(VAlign_Bottom)
                [SNew(SBox).HeightOverride(4.f)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(0)
                    .BorderBackgroundColor_Lambda([this,Id,Signal](){
                        const bool Hot=ModeButtons[Id]&&(ModeButtons[Id]->IsHovered()||ModeButtons[Id]->HasKeyboardFocus());
                        return Hot?Signal:FLinearColor(.07f,.13f,.10f);
                    })]]
            ];
    }

    // Nested world entries; do not expose these as main-menu tiles or extra top tabs.
    TSharedRef<SWidget> EntryCard(int32 Id)
    {
        const bool bStory=Id==0;
        const FLinearColor Signal=bStory?Gold:Mint;
        const FText Code=bStory?LOCTEXT("HQArchiveCode","2046 \u2014 2047   /   \u0410\u0422\u041b\u0410\u0421"):LOCTEXT("HQ3DCode","3D   /   2 \u041a\u0410\u0420\u0422\u042b");
        const FText Title=bStory?LOCTEXT("HQArchiveTitle","\u0421\u044e\u0436\u0435\u0442 \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u0438"):LOCTEXT("HQ3DTitle","\u041e\u0431\u0437\u043e\u0440 \u043a\u0430\u0440\u0442");
        const FText Hint=bStory?LOCTEXT("HQArchiveInfo","\u0425\u0440\u043e\u043d\u0438\u043a\u0430, \u043a\u0430\u0440\u0442\u044b \u0438 \u043b\u0438\u0446\u0430 \u0441\u043e\u0431\u044b\u0442\u0438\u0439"):LOCTEXT("HQ3DInfo","\u0428\u0438\u043b\u044c\u043d\u0430 \u0438 \u0410\u0442\u043d\u044f \u0432 3D");
        const FText OpenCaption=bStory?LOCTEXT("HQArchiveOpen","\u0427\u0438\u0442\u0430\u0442\u044c  >"):LOCTEXT("HQ3DOpen","\u0421\u043c\u043e\u0442\u0440\u0435\u0442\u044c  >");
        return SAssignNew(EntryButtons[Id],SButton)
            .Tag(FName(bStory?TEXT("FCCampaignCard"):TEXT("FCMapLibraryCard")))
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill).ContentPadding(0)
            .ButtonStyle(FCoreStyle::Get(),"NoBorder")
            .ToolTipText_Lambda([this,bStory](){return bStory?FText::GetEmpty():MapLibraryNotice();})
            .IsEnabled_Lambda([this,bStory](){return bStory||(Owner.IsValid()&&!HasPendingProfileEdits()&&!RustPreview&&!DisplayPreview.IsSet());})
            .OnClicked_Lambda([this,bStory](){
                if(bStory){
                    OpenPlayView(EPlayView::Campaign);
                    return FReply::Handled().SetUserFocus(SharedThis(this),EFocusCause::Navigation);
                }
                if(auto* P=Owner.Get();P&&!HasPendingProfileEdits()&&!RustPreview&&!DisplayPreview.IsSet()){
                    MapLibraryError=FText::GetEmpty();
                    if(!FCMapLibrary::Open(P->GetWorld()))
                        MapLibraryError=FText::FromString(TEXT("\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u043e\u0442\u043a\u0440\u044b\u0442\u044c 3D-\u043a\u0430\u0440\u0442\u0443. \u041f\u0440\u043e\u0432\u0435\u0440\u044c, \u0447\u0442\u043e \u043f\u0430\u043f\u043a\u0430 \u0438\u0433\u0440\u044b \u0440\u0430\u0441\u043f\u0430\u043a\u043e\u0432\u0430\u043d\u0430 \u0446\u0435\u043b\u0438\u043a\u043e\u043c."));
                }
                return FReply::Handled();
            })
            [
                SNew(SOverlay).Clipping(EWidgetClipping::ClipToBounds).Visibility(EVisibility::HitTestInvisible)
                +SOverlay::Slot()[Photo(bStory&&HQShots[3]?3:2)]
                +SOverlay::Slot()
                [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(0)
                    .BorderBackgroundColor(FLinearColor(.01f,.024f,.026f,.80f))]
                +SOverlay::Slot().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(4.f)
                    [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(0).BorderBackgroundColor(Signal)]]
                +SOverlay::Slot().VAlign(VAlign_Center).Padding(15,9)
                [SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[FlagLabel(Code,Signal)]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,4)
                    [SNew(STextBlock).Text(Title).ColorAndOpacity(Pale).AutoWrapText(true)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),21)).ShadowOffset(FVector2D(1,1))]
                    +SVerticalBox::Slot().AutoHeight()
                    [SNew(STextBlock).Text(Hint).ColorAndOpacity(Pale).AutoWrapText(true)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),12))]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)
                    [SNew(STextBlock).Text(OpenCaption).ColorAndOpacity(Signal)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),11))]]
                +SOverlay::Slot().VAlign(VAlign_Bottom)
                [SNew(SBox).HeightOverride(3.f)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(0)
                    .BorderBackgroundColor_Lambda([this,Id,Signal](){
                        return EntryButtons[Id]&&(EntryButtons[Id]->IsHovered()||EntryButtons[Id]->HasKeyboardFocus())?
                            Signal:FLinearColor(.075f,.125f,.10f);
                    })]]
            ];
    }

    FOptionalSize HomeHeight(float Fraction,float Minimum,float Maximum) const
    {
        // Use the visible page's height, not the scroll content's desired size.
        // On small displays the main vertical content can always scroll.
        const float Height=Pages?float(Pages->GetCachedGeometry().GetLocalSize().Y):0.f;
        return FOptionalSize(FMath::Clamp((Height>1.f?Height:720.f)*Fraction,Minimum,Maximum));
    }
    // Only the two attached slides move; the HQ chrome and match controls never animate.
    struct FHeroFrame { int32 PhotoId; const TCHAR* MapTitle; const TCHAR* Place; };
    static const TArray<FHeroFrame>& HeroFrames()
    {
        static const TArray<FHeroFrame> Frames{
            {0,TEXT("ШИЛЬНА"),TEXT("Общий план")}, {4,TEXT("АТНЯ"),TEXT("Общий план")},
            {1,TEXT("ШИЛЬНА"),TEXT("Посёлок")}, {5,TEXT("АТНЯ"),TEXT("Деревенская улица")},
            {2,TEXT("ШИЛЬНА"),TEXT("Лесной массив")}, {6,TEXT("АТНЯ"),TEXT("Река и мост")}
        };
        return Frames;
    }
    TSharedPtr<SButton> HeroButton;
    TSharedPtr<SWidget> HeroFocusPending;
    TArray<int32> HeroOrder;
    TArray<TSharedPtr<SBox>> HeroSlides;
    int32 HeroCurrent=0,HeroTarget=INDEX_NONE;
    float HeroClock=0.f;
    static constexpr float HeroStill=6.5f,HeroSlide=.72f;

    void ShowHeroSlide(int32 Slide,float Shift)
    {
        const auto& Box=HeroSlides[Slide];
        Box->SetRenderTransform(TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(Shift,0.f))));
        Box->SetVisibility(EVisibility::HitTestInvisible);
    }
    void RequestHeroSlide(int32 Dest)
    {
        if(HeroSlides.Num()<2||!HeroSlides.IsValidIndex(Dest)||HeroTarget!=INDEX_NONE)return;
        HeroClock=0.f;
        if(Dest!=HeroCurrent)HeroTarget=Dest;
    }
    virtual void Tick(const FGeometry& G,double Now,float Delta) override
    {
        SCompoundWidget::Tick(G,Now,Delta);
        if(HeroFocusPending.IsValid()){
            const auto ToFocus=MoveTemp(HeroFocusPending);
            FSlateApplication::Get().SetKeyboardFocus(ToFocus,EFocusCause::Navigation);
        }
        if(!Pages||Pages->GetActiveWidgetIndex()!=0||PlayView!=EPlayView::Home||HeroSlides.Num()<2||!HeroButton||
           !FSlateApplication::Get().IsActive())return;
        const float W=HeroButton->GetCachedGeometry().GetLocalSize().X;
        if(W<1.f)return;
        HeroClock+=FMath::Clamp(Delta,0.f,.1f);
        if(HeroTarget==INDEX_NONE){
            if(HeroClock<HeroStill)return;
            RequestHeroSlide((HeroCurrent+1)%HeroSlides.Num());
        }
        const float T=FMath::Clamp(HeroClock/HeroSlide,0.f,1.f);
        const float Ease=T*T*(3.f-2.f*T);
        ShowHeroSlide(HeroCurrent,-Ease*W);
        ShowHeroSlide(HeroTarget,(1.f-Ease)*W);
        if(T>=1.f){
            HeroSlides[HeroCurrent]->SetVisibility(EVisibility::Collapsed);
            HeroCurrent=HeroTarget;HeroTarget=INDEX_NONE;HeroClock=0.f;
        }
    }
    FReply GoBackInHQ()
    {
        const bool Story=PlayView==EPlayView::Campaign,World=PlayView==EPlayView::World;
        OpenPlayView(Story?EPlayView::World:EPlayView::Home);
        if(Story)HeroFocusPending=EntryButtons[0];
        else if(World)HeroFocusPending=HeroButton;
        return FReply::Handled();
    }
    TSharedRef<SWidget> BuildHero()
    {
        auto Deck=SNew(SOverlay).Clipping(EWidgetClipping::ClipToBoundsAlways);
        auto Dots=SNew(SHorizontalBox);
        const auto& Frames=HeroFrames();
        for(int32 I=0;I<Frames.Num();++I)if(HQShots[Frames[I].PhotoId].IsValid())HeroOrder.Add(I);
        if(HeroOrder.IsEmpty())HeroOrder.Add(0); // Keep the entry accessible even if all photos are missing.
        for(int32 I=0;I<HeroOrder.Num();++I){
            const auto& Frame=Frames[HeroOrder[I]];
            auto Slide=SNew(SBox)
                .Visibility(I==0?EVisibility::HitTestInvisible:EVisibility::Collapsed)
                [SNew(SOverlay).Clipping(EWidgetClipping::ClipToBoundsAlways)
                 +SOverlay::Slot()[Photo(Frame.PhotoId)]
                 +SOverlay::Slot().VAlign(VAlign_Bottom)
                 [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .BorderBackgroundColor(FLinearColor(.014f,.026f,.030f,.79f)).Padding(FMargin(18,9,16,13))
                    [SNew(SVerticalBox)
                     +SVerticalBox::Slot().AutoHeight()
                     [SNew(STextBlock).Text(FText::FromString(Frame.MapTitle)).ColorAndOpacity(Pale)
                         .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),36))]
                     +SVerticalBox::Slot().AutoHeight()
                     [SNew(STextBlock).Text(FText::FromString(Frame.Place)).ColorAndOpacity(Mint)
                         .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),12))]]]];
            HeroSlides.Add(Slide);Deck->AddSlot()[Slide];
            Dots->AddSlot().AutoWidth().VAlign(VAlign_Center)
             [SNew(SButton).ButtonStyle(FCoreStyle::Get(),"NoBorder").ContentPadding(FMargin(4,6))
                .ToolTipText(FText::Format(LOCTEXT("HQFrameTooltip","{0}: {1}"),FText::FromString(Frame.MapTitle),FText::FromString(Frame.Place)))
                .OnClicked_Lambda([this,I](){RequestHeroSlide(I);return FReply::Handled();})
                [SNew(SBox).WidthOverride(13.f).HeightOverride(5.f)
                 [SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                  .BorderBackgroundColor_Lambda([this,I](){return (HeroTarget!=INDEX_NONE?HeroTarget:HeroCurrent)==I?Mint:FLinearColor(.35f,.42f,.41f,1.f);})]]];
        }
        return SNew(SOverlay).Clipping(EWidgetClipping::ClipToBoundsAlways)
            +SOverlay::Slot()
            [SAssignNew(HeroButton,SButton).Tag(FName(TEXT("FCHQWorldBanner"))).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
              .ButtonStyle(FCoreStyle::Get(),"NoBorder").ContentPadding(0)
              .ToolTipText(LOCTEXT("HQBannerTip","Открыть сюжет кампании и обзор карт"))
              .OnClicked_Lambda([this](){OpenPlayView(EPlayView::World);HeroFocusPending=EntryButtons[0];return FReply::Handled();})
              [SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
               +SOverlay::Slot()[Deck]
               +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(16,12)
               [FlagLabel(LOCTEXT("HQWorldBadge","КАМА   /   ИГРОВЫЕ ЛОКАЦИИ"),Mint)]
               +SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Right).Padding(12,10,14,13)
               [FlagLabel(LOCTEXT("HQWorldCTA","СЮЖЕТ И КАРТЫ   ›"),Pale)]
               +SOverlay::Slot().VAlign(VAlign_Bottom)
               [SNew(SBox).HeightOverride(3.f)[SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                  .BorderBackgroundColor_Lambda([this](){return HeroButton&&(HeroButton->IsHovered()||HeroButton->HasKeyboardFocus())?Mint:FLinearColor(.12f,.18f,.15f,1.f);})]]]]
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,9)[Dots];
    }
    TSharedRef<SWidget> BuildWorldHub()
    {
        return SNew(SScrollBox).Tag(FName(TEXT("FCHQWorldHub")))
        +SScrollBox::Slot()[SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(2,8,2,18)
            [SectionTitle(LOCTEXT("HQWorldSection","ШТАБ   /   МИР ИГРЫ"),
                 LOCTEXT("HQWorldTitle","Сюжет и карты"),LOCTEXT("HQWorldHint","Читай хронику кампании или осмотри игровые карты в 3D."))]
            +SVerticalBox::Slot().AutoHeight()
            [SNew(SBox).HeightOverride_Lambda([this](){return HomeHeight(.45f,165.f,420.f);})
             [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[EntryCard(0)]
                +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)[EntryCard(1)]]]];
    }
    TSharedRef<SWidget> BuildWelcome()
    {
        return SNew(SScrollBox).Tag(FName(TEXT("FCMainHeadquartersRoot")))
        +SScrollBox::Slot()
        [SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
        [SNew(SBox).HeightOverride_Lambda([this](){return HomeHeight(.59f,205.f,660.f);})[BuildHero()]]
        +SVerticalBox::Slot().AutoHeight().Padding(1,0,0,5)
        [SNew(STextBlock).Text(LOCTEXT("HQSelect","НОВЫЙ МАТЧ")).ColorAndOpacity(Mint)
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),12))]
        +SVerticalBox::Slot().AutoHeight()
        [SNew(SBox).HeightOverride_Lambda([this](){return HomeHeight(.24f,128.f,245.f);})
         [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)
            [ModeCard(EPlayView::Solo,LOCTEXT("HQSoloCode2","01   /   ПРОТИВ ИИ"),LOCTEXT("HQSoloTitle","Одиночная игра"),
                LOCTEXT("HQSoloDesc","Карта, колода и соперник под управлением ИИ."))]
            +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)
            [ModeCard(EPlayView::Lan,LOCTEXT("HQLanCode2","02   /   LAN"),LOCTEXT("HQLanTitle","Сетевая игра"),
                LOCTEXT("HQLanDesc","Создай лобби или подключись к другу по адресу."))]
        ]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
        [
            SNew(SButton).HAlign(HAlign_Fill).ContentPadding(FMargin(15,9)).ButtonColorAndOpacity(FLinearColor(.15f,.23f,.16f))
            .OnClicked_Lambda([this](){SwitchHQTab(1);return FReply::Handled();})
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [SNew(STextBlock).Text(LOCTEXT("HQWorkshopEntryTitle","АРСЕНАЛ И КОЛОДЫ")).ColorAndOpacity(Mint)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),14))]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14,0)
                [SNew(STextBlock).Text(LOCTEXT("HQWorkshopEntryInfo","Страны, модели техники и состав боевого набора."))
                    .ColorAndOpacity(Pale).AutoWrapText(true)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [SNew(STextBlock).Text(LOCTEXT("HQWorkshopOpen","ОТКРЫТЬ  ›")).ColorAndOpacity(Mint)]
            ]
        ]];
    }
    TSharedRef<SWidget> BuildLanSetup()
    {
        return SNew(SScrollBox)+SScrollBox::Slot()
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(3,5)
            [SectionTitle(LOCTEXT("HQLanMap","02  /  СЕТЬ  /  ВЫБОР КАРТЫ"),LOCTEXT("HQLanSetup","Сетевой матч"),
                LOCTEXT("HQLanDetails","Выбери свою колоду. Карту и условия матча задаёт создатель лобби."))]
            +SVerticalBox::Slot().AutoHeight().Padding(2,5)
            [
                SNew(SUniformGridPanel).SlotPadding(FMargin(2))
                +SUniformGridPanel::Slot(0,0)[BuildRosterPicker(false)]
                +SUniformGridPanel::Slot(1,0)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Rule)]
                +SUniformGridPanel::Slot(0,1)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Minutes)]
                +SUniformGridPanel::Slot(1,1)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Limit)]
                +SUniformGridPanel::Slot(0,2)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Reserve)]
            ]
            +SVerticalBox::Slot().AutoHeight().Padding(3,4)[BuildScenarioRouteSelector()]
            +SVerticalBox::Slot().AutoHeight().Padding(2,3)[BuildMapCard()]
            +SVerticalBox::Slot().AutoHeight().Padding(2,3)[BuildMatchDeckSlots()]
            +SVerticalBox::Slot().AutoHeight().Padding(3,6)
            [SNew(STextBlock).ColorAndOpacity(Gold).AutoWrapText(true)
                .Visibility_Lambda([this](){return HasPendingProfileEdits()?EVisibility::Visible:EVisibility::Collapsed;})
                .Text(LOCTEXT("HQUnsavedLAN","В арсенале остались изменения. Сохрани или отмени их перед входом в лобби."))]
            +SVerticalBox::Slot().AutoHeight().Padding(2,8)
            [
                SNew(SBox).IsEnabled_Lambda([this](){return !HasPendingProfileEdits();})
                [MakeShilnaLanMenu(Owner.Get(),
                    [this](){auto C=LocalConfig;const auto Map=RoutePicker.Choice();C.Map=Map&&RoutePackagePresent(RoutePicker.Selected)?*Map:FCMatch::World::PortVillage;return C;},
                    [this]()->FCMatch::DeckSnapshot{
                        const FCProfile::DeckPick P{LocalConfig.DeckGroup,LocalConfig.DeckSlot};
                        if(const auto* Items=FCProfile::SelectedItems(Active.Data,P))return {P.Group,P.Slot,*Items};
                        return {};
                    })]
            ]
        ];
    }
    TSharedRef<SWidget> BuildExitPage()
    {
        return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(3,10)
        [SectionTitle(LOCTEXT("HQExitSection","ШТАБ  /  ВЫХОД"),LOCTEXT("HQExitTitle","Выйти из игры?"),
            LOCTEXT("HQExitHint","Несохранённые изменения колоды не попадут в профиль."))]
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(2)
            [SNew(SButton).Text(LOCTEXT("HQKeepPlaying","Остаться")).OnClicked_Lambda([this](){OpenPlayView(EPlayView::Home);return FReply::Handled();})]
            +SHorizontalBox::Slot().AutoWidth().Padding(2)
            [SNew(SButton).Text(LOCTEXT("HQExitYes","Выйти на рабочий стол")).OnClicked_Lambda([this](){
                if(auto* PC=Owner.Get())UKismetSystemLibrary::QuitGame(PC,PC,EQuitPreference::Quit,false);
                return FReply::Handled();})]];
    }
    TSharedRef<SWidget> BuildPlayHub()
    {
        return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(2,0,2,5)
        [SNew(SButton).HAlign(HAlign_Left).Text(LOCTEXT("HQHomeBack","‹  Назад в штаб"))
            .Visibility_Lambda([this](){return PlayView==EPlayView::Home||PlayView==EPlayView::Campaign?EVisibility::Collapsed:EVisibility::Visible;})
            .OnClicked(this,&SFCMainMenu::GoBackInHQ)]
        +SVerticalBox::Slot().FillHeight(1)
        [SNew(SWidgetSwitcher).WidgetIndex_Lambda([this](){return static_cast<int32>(PlayView);})
            +SWidgetSwitcher::Slot()[BuildWelcome()]
            +SWidgetSwitcher::Slot()[BuildStart()]
            +SWidgetSwitcher::Slot()[BuildLanSetup()]
            +SWidgetSwitcher::Slot()[BuildExitPage()]
            +SWidgetSwitcher::Slot()[SAssignNew(CampaignGallery,SFCCampaignGallery)
                .OnReturnHome_Lambda([this](){
                    GoBackInHQ();
                })]
            +SWidgetSwitcher::Slot()[BuildWorldHub()]];
    }

    void RebindWorkshopAfterImport()
    {
        if(!WorkshopMounted||!WorkshopHost||!Pages||Pages->GetActiveWidgetIndex()!=1)return;
        ProfileSearch.Reset();
        WorkshopHost->SetContent(SNullWidget::NullWidget); WorkshopMounted=false;
        SwitchHQTab(1);
    }
    TSharedRef<SWidget> BuildTabs()
    {
        return SNew(SWrapBox).UseAllottedSize(true).HAlign(HAlign_Fill).InnerSlotPadding(FVector2D(3,3))
        +SWrapBox::Slot()[Tab(0,LOCTEXT("HQTabHome","ШТАБ"))]
        +SWrapBox::Slot()[Tab(1,LOCTEXT("HQTabArmory","АРСЕНАЛ И КОЛОДЫ"))]
        +SWrapBox::Slot()[Tab(3,LOCTEXT("HQTabData","СПРАВОЧНИК"))]
        +SWrapBox::Slot()[Tab(2,LOCTEXT("HQTabSettings","НАСТРОЙКИ"))]
        +SWrapBox::Slot()[SNew(SButton).ContentPadding(FMargin(12,5))
            .Text(LOCTEXT("HQTabExit","ВЫХОД")).OnClicked_Lambda([this](){OpenPlayView(EPlayView::Exit);return FReply::Handled();})];
    }
    FText MapLibraryNotice() const
    {
        if(HasPendingProfileEdits()||RustPreview)
            return FText::FromString(TEXT("\u0421\u043d\u0430\u0447\u0430\u043b\u0430 \u0441\u043e\u0445\u0440\u0430\u043d\u0438 \u0438\u043b\u0438 \u043e\u0442\u043c\u0435\u043d\u0438 \u0447\u0435\u0440\u043d\u043e\u0432\u0438\u043a \u043a\u043e\u043b\u043e\u0434\u044b."));
        if(DisplayPreview.IsSet())
            return FText::FromString(TEXT("\u041f\u043e\u0434\u0442\u0432\u0435\u0440\u0434\u0438 \u0438\u043b\u0438 \u043e\u0442\u043c\u0435\u043d\u0438 \u0440\u0435\u0436\u0438\u043c \u044d\u043a\u0440\u0430\u043d\u0430."));
        return FText::FromString(TEXT("\u0411\u0438\u0431\u043b\u0438\u043e\u0442\u0435\u043a\u0430 \u0438\u0433\u0440\u043e\u0432\u044b\u0445 3D-\u043a\u0430\u0440\u0442"));
    }
    bool SwitchHQTab(int32 I)
    {
        if(!Pages||!FCMenuShortcuts::Valid(static_cast<FCMenuShortcuts::Tab>(I)))return false;
        if(DisplayPreview.IsSet()&&I!=FCMenuShortcuts::N(FCMenuShortcuts::Tab::Settings))RevertDisplayPreview();
        const bool bProfiles=I==FCMenuShortcuts::N(FCMenuShortcuts::Tab::Profiles);
        if(bProfiles&&WorkshopHost&&!WorkshopMounted){
            WorkshopHost->SetContent(MakeFCDeckWorkshop(Active,
                [this](int32 G){ChangeGroup(G);},[this](int32 S){ChangeSlot(S);},
                [this](){SaveProfile();},[this](){UndoProfileDraft();},
                [this](){return !bProfileSaveBlocked&&!RustPreview&&!BeforeRustImport;},
                [this](){return ProfileNotice;},&ProfileSearch));
            WorkshopMounted=true;
        }
        if(!bProfiles&&WorkshopMounted&&WorkshopHost){
            ProfileSearch.Reset();
            WorkshopHost->SetContent(SNullWidget::NullWidget);
            WorkshopMounted=false;
        }
        if(CatalogPreview && I==FCMenuShortcuts::N(FCMenuShortcuts::Tab::Catalog)){
            CatalogPreview->EnsureLoaded();CatalogPreview->RefreshDeckGroup();
        }
        HeroFocusPending.Reset();
        if(I==0)PlayView=EPlayView::Home;
        MapLibraryError=FText::GetEmpty();
        if(CampaignGallery)CampaignGallery->SetPageActive(false);
        Pages->SetActiveWidgetIndex(I);
        return true;
    }
    TSharedRef<SWidget> Tab(int32 I,const FText& Label)
    {
        TSharedRef<SButton> Button=SNew(SButton).Text(Label).HAlign(HAlign_Center).ContentPadding(FMargin(9,7))
        .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(Pages&&Pages->GetActiveWidgetIndex()==I?Mint:Pale);})
        .OnClicked_Lambda([this,I](){SwitchHQTab(I);return FReply::Handled();});
        if(FCMenuShortcuts::Valid(static_cast<FCMenuShortcuts::Tab>(I)))ShortcutTabs[I]=Button;
        return Button;
    }
    FReply StartSelectedMatch()
    {
        if(AFCMainMenuController* P=Owner.Get())
        {
            if(HasPendingProfileEdits())
            {
                StartNotice=LOCTEXT("SaveBeforeStart","Сохрани или отмени правки набора перед стартом.");
                return FReply::Handled();
            }
            const auto World=RoutePicker.CheckedLaunch(RoutePackagePresent(RoutePicker.Selected));
            if(!World)
            {
                StartNotice=LOCTEXT("RouteUnconfirmed","Выбери установленную карту перед запуском.");
                return FReply::Handled();
            }
            LocalConfig.Map=*World;
            const FCProfile::DeckPick Choice{LocalConfig.DeckGroup,LocalConfig.DeckSlot};
            const auto* Items=FCProfile::SelectedItems(Active.Data,Choice);
            if(!Items)
            {
                StartNotice=LOCTEXT("InvalidLaunchDeck","Выбранный набор недоступен. Выбери другой слот.");
                return FReply::Handled();
            }
            FCMatch::DeckSnapshot Selected{Choice.Group,Choice.Slot,*Items};
            if(LocalConfig.Map!=FCMatch::World::PortVillage&&Selected.Items.empty())
            {
                StartNotice=LOCTEXT("DeckEmpty","Выбранный набор пуст. Сохрани хотя бы один жетон.");
                return FReply::Handled();
            }
            if(DisplayPreview.IsSet())RevertDisplayPreview();
            auto* Session=UFCMatchSession::Find(P);
            if(!Session||!Session->StartLocal(P,LocalConfig,Selected))
                StartNotice=LOCTEXT("MissingMap","Не удалось начать локальный сценарий.");
        }
        return FReply::Handled();
    }
    FText MapStatus() const
    {
        switch(RoutePicker.SelectedStatus())
        {
            case FCScenarioPreview::Status::Missing:
                return LOCTEXT("MapMissing","Карта недоступна в этой сборке. Описание можно посмотреть.");
            case FCScenarioPreview::Status::ConfirmReplacement:
                return LOCTEXT("MapConfirm","Предыдущая карта недоступна. Нажми на название, чтобы выбрать показанный вариант.");
            default:return FText::GetEmpty();
        }
    }
    FText MapMetrics() const
    {
        if(RoutePicker.Selected==FCMatch::Index(FCMatch::World::Atnya))
            return LOCTEXT("AtnyaMapMetrics","236 \u00d7 118 \u043c");
        const auto& R=FCScenarioPreview::Stats[RoutePicker.Selected];
        if(!R.HasMetrics)return LOCTEXT("TrainingMetrics","Отдельная учебная карта");
        return FText::Format(LOCTEXT("MapMetrics","{0} × {1} м • Игровых зон: {2}"),
            FText::AsNumber(R.WidthMetres),FText::AsNumber(R.HeightMetres),FText::AsNumber(R.Objectives));
    }
    TSharedRef<SWidget> BuildMapCard()
    {
        return SNew(SBorder).Padding(8).BorderBackgroundColor(FLinearColor(0.083f,0.12f,0.112f,0.94f))
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(1)
            [SNew(STextBlock).ColorAndOpacity(Mint).Text_Lambda([this](){return Routes()[RoutePicker.Selected].Label;})]
            +SVerticalBox::Slot().AutoHeight().Padding(1)
            [SNew(STextBlock).ColorAndOpacity(Pale).AutoWrapText(true).Text_Lambda([this](){return Routes()[RoutePicker.Selected].Description;})]
            +SVerticalBox::Slot().AutoHeight().Padding(1)
            [SNew(STextBlock).ColorAndOpacity(Pale).Text_Lambda([this](){return MapMetrics();})]
            +SVerticalBox::Slot().AutoHeight().Padding(1)
            [SNew(STextBlock).ColorAndOpacity(Gold).AutoWrapText(true).Text_Lambda([this](){return MapStatus();})
                .Visibility_Lambda([this](){return RoutePicker.Choice()?EVisibility::Collapsed:EVisibility::Visible;})]
            ]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,0,0)
            [SNew(SFCHQMapSketch).Visibility(EVisibility::HitTestInvisible)
                .WorldIndex_Lambda([this](){return RoutePicker.Selected;})]
        ];
    }
    TSharedRef<SWidget> BuildMatchDeckSlots()
    {
        auto Buttons=SNew(SHorizontalBox);
        for(int32 I=0;I<FCMenu::Slots;++I)
        {
            Buttons->AddSlot().FillWidth(1.f).Padding(2)
            [SNew(SButton).HAlign(HAlign_Center)
                .Text_Lambda([this,I](){
                    const auto* Cards=FCProfile::SelectedItems(Active.Data,{LocalConfig.DeckGroup,I});
                    if(!Cards||Cards->empty())return FText::Format(LOCTEXT("MatchDeckSlotEmpty","Слот {0}: пусто"),FText::AsNumber(I+1));
                    return FText::Format(LOCTEXT("MatchDeckSlotCards","Слот {0} ({1})"),FText::AsNumber(I+1),FText::AsNumber(Cards->size()));
                })
                .IsEnabled_Lambda([this,I](){
                    FCProfile::DeckPick P{LocalConfig.DeckGroup,LocalConfig.DeckSlot};
                    return !HasPendingProfileEdits()&&FCProfile::SelectMatchSlot(Active.Data,I,P);
                })
                .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(LocalConfig.DeckSlot==I?Mint:Pale);})
                .ToolTipText(LOCTEXT("MatchDeckSlotTip","Выбор колоды для матча. Профиль не изменится."))
                .OnClicked_Lambda([this,I](){
                    FCProfile::DeckPick P{LocalConfig.DeckGroup,LocalConfig.DeckSlot};
                    if(!HasPendingProfileEdits()&&FCProfile::SelectMatchSlot(Active.Data,I,P))
                    {
                        LocalConfig.DeckSlot=P.Slot;
                        Active.Focus(P.Group,P.Slot);
                        ResetProfileSearch();
                        StartNotice=FText::GetEmpty();
                    }
                    return FReply::Handled();
                })];
        }
        return Buttons;
    }
    TSharedRef<SWidget> BuildRosterPicker(bool bRival)
    {
        const TWeakPtr<SFCMainMenu> WeakThis=SharedThis(this);
        return SNew(SComboButton).HAlign(HAlign_Center)
            .IsEnabled_Lambda([this,bRival](){return bRival||!HasPendingProfileEdits();})
            .ToolTipText(bRival?LOCTEXT("RivalChooseTip","Выбрать группу соперника или оставить автовыбор.")
                :LOCTEXT("PlayerChooseTip","Выбрать группу и её сохранённый слот. Черновик сначала нужно сохранить или отменить."))
            .OnGetMenuContent_Lambda([WeakThis,bRival]()->TSharedRef<SWidget>{
                auto Options=SNew(SVerticalBox);
                for(int32 I=bRival?-1:0;I<FCMenu::Groups;++I)
                {
                    const FText Name=I<0?LOCTEXT("RivalAutoSelect","Автовыбор"):FCRustRosterLabels::Name(I);
                    Options->AddSlot().AutoHeight().Padding(2)
                    [SNew(SButton).HAlign(HAlign_Left).Text(Name).OnClicked_Lambda([WeakThis,bRival,I](){
                        if(const auto Menu=WeakThis.Pin();Menu&&(bRival||!Menu->HasPendingProfileEdits())&&
                            PickSoloRoster(Menu->LocalConfig,Menu->Active.Data,bRival,I))
                        {
                            if(!bRival){Menu->Active.Focus(Menu->LocalConfig.DeckGroup,Menu->LocalConfig.DeckSlot);Menu->ResetProfileSearch();}
                            Menu->StartNotice=FText::GetEmpty();
                        }
                        FSlateApplication::Get().DismissAllMenus();
                        return FReply::Handled();
                    })];
                }
                return Options;
            })
            .ButtonContent()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this,bRival](){
                if(bRival)return LocalConfig.Rival<0?
                    FText::Format(LOCTEXT("RivalAutoName","ИИ (авто): {0}"),FCRustRosterLabels::Name(FCMatch::RivalGroup(LocalConfig))):
                    FText::Format(LOCTEXT("RivalGroupName","Группа ИИ: {0}"),FCRustRosterLabels::Name(LocalConfig.Rival));
                return FText::Format(LOCTEXT("PlayerGroupSlotName","Колода: {0}, слот {1}"),
                    FCRustRosterLabels::Name(LocalConfig.DeckGroup),FText::AsNumber(LocalConfig.DeckSlot+1));
            })];
    }

    static FText MatchFieldName(FCMatchSetupChoices::Field Field)
    {
        using E=FCMatchSetupChoices::Field;
        switch(Field){
            case E::Side:return LOCTEXT("MatchFieldSide","Сторона");
            case E::Difficulty:return LOCTEXT("MatchFieldDifficulty","Сложность ИИ");
            case E::Rule:return LOCTEXT("MatchFieldRule","Режим");
            case E::Minutes:return LOCTEXT("MatchFieldMinutes","Время");
            case E::Limit:return LOCTEXT("MatchFieldLimit","Лимит очков");
            case E::Reserve:return LOCTEXT("MatchFieldReserve","Стартовые очки");
        }
        return FText::GetEmpty();
    }
    static FText MatchChoiceName(FCMatchSetupChoices::Field Field,int32 I)
    {
        using E=FCMatchSetupChoices::Field;
        if(!FCMenu::Index(I,FCMatchSetupChoices::Count(Field)))return FText::GetEmpty();
        switch(Field){
            case E::Side:return I==0?LOCTEXT("PickerAmber","Янтарь"):LOCTEXT("PickerTeal","Бирюза");
            case E::Difficulty:return I==0?LOCTEXT("PickerEasy","Лёгкая"):I==1?LOCTEXT("PickerNormal","Норма"):LOCTEXT("PickerHard","Сложная");
            case E::Rule:return I==0?LOCTEXT("PickerCapture","Захват"):LOCTEXT("PickerDestruction","Уничтожение");
            case E::Minutes:return FText::Format(LOCTEXT("PickerMinutes","{0} мин"),FText::AsNumber(FCMatch::MinutesChoices[I]));
            case E::Limit:return FText::AsNumber(FCMatch::LimitChoices[I]);
            case E::Reserve:return FText::AsNumber(FCMatch::ReserveChoices[I]);
        }
        return FText::GetEmpty();
    }
    TSharedRef<SWidget> BuildMatchOptionPicker(FCMatchSetupChoices::Field Field)
    {
        const TWeakPtr<SFCMainMenu> WeakThis=SharedThis(this);
        return SNew(SComboButton).HAlign(HAlign_Center)
            .OnGetMenuContent_Lambda([WeakThis,Field]()->TSharedRef<SWidget>{
                auto Options=SNew(SVerticalBox);
                for(int32 I=0;I<FCMatchSetupChoices::Count(Field);++I)
                    Options->AddSlot().AutoHeight().Padding(2)
                    [SNew(SButton).HAlign(HAlign_Left).Text(MatchChoiceName(Field,I)).OnClicked_Lambda([WeakThis,Field,I](){
                        if(const auto Menu=WeakThis.Pin();Menu&&FCMatchSetupChoices::Select(Menu->LocalConfig,Field,I))
                            Menu->StartNotice=FText::GetEmpty();
                        FSlateApplication::Get().DismissAllMenus();
                        return FReply::Handled();
                    })];
                return Options;
            })
            .ButtonContent()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this,Field](){
                return FText::Format(LOCTEXT("DirectMatchOptionLabel","{0}: {1}"),MatchFieldName(Field),
                    MatchChoiceName(Field,FCMatchSetupChoices::Selected(LocalConfig,Field)));
            })];
    }

    void SelectScenarioRoute(int32 I)
    {
        if(!FCMatch::Playable(static_cast<FCMatch::World>(I)))return;
        RoutePicker.SetPresent(I,RoutePackagePresent(I));
        RoutePicker.Show(I);
        if(const auto Pick=RoutePicker.Choice())LocalConfig.Map=*Pick;
        StartNotice=FText::GetEmpty();
    }

    TSharedRef<SWidget> BuildScenarioRouteSelector()
    {
        TSharedRef<SUniformGridPanel> Selector=SNew(SUniformGridPanel).SlotPadding(FMargin(2));
        int32 VisibleRoute=0;
        for(const auto Map:FCMatch::SelectableWorlds)
        {
            const int32 I=FCMatch::Index(Map);
            const int32 Slot=VisibleRoute++;
            Selector->AddSlot(Slot%2,Slot/2)
            [
                SNew(SButton).Text_Lambda([this,I](){return RoutePicker.Present(I)?Routes()[I].Label:
                    FText::Format(LOCTEXT("Unavailable","{0} (нет в сборке)"),Routes()[I].Label);})
                .HAlign(HAlign_Center)
                .ToolTipText(LOCTEXT("RouteTip","Показать карточку карты. Установленная карта будет выбрана для локального запуска."))
                .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(RoutePicker.Selected==I?
                    (RoutePicker.Choice()?Mint:Gold):Pale);})
                .OnClicked_Lambda([this,I](){SelectScenarioRoute(I);return FReply::Handled();})
            ];
        }
        return Selector;
    }

    TSharedRef<SWidget> BuildStart()
    {
        return SNew(SScrollBox)+SScrollBox::Slot()
        [
        SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(2,10)[SNew(STextBlock).Text(LOCTEXT("Scenario","ВЫБОР СЦЕНАРИЯ")).ColorAndOpacity(Mint)]
        +SVerticalBox::Slot().AutoHeight()[BuildScenarioRouteSelector()]
        +SVerticalBox::Slot().AutoHeight().Padding(2,3)[BuildMapCard()]
        +SVerticalBox::Slot().AutoHeight().Padding(2,7)
        [
            SNew(SUniformGridPanel).SlotPadding(FMargin(2))
            +SUniformGridPanel::Slot(0,0)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Side)]
            +SUniformGridPanel::Slot(1,0)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Difficulty)]
            +SUniformGridPanel::Slot(2,0)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Rule)]
            +SUniformGridPanel::Slot(0,1)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Minutes)]
            +SUniformGridPanel::Slot(1,1)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Limit)]
            +SUniformGridPanel::Slot(2,1)[BuildRosterPicker(false)]
            +SUniformGridPanel::Slot(0,2)[BuildMatchOptionPicker(FCMatchSetupChoices::Field::Reserve)]
            +SUniformGridPanel::Slot(1,2)[BuildRosterPicker(true)]
        ]
        +SVerticalBox::Slot().AutoHeight().Padding(2,3)[BuildMatchDeckSlots()]
        +SVerticalBox::Slot().AutoHeight().Padding(2,10)[SNew(SButton).Text_Lambda([this](){
            return RoutePicker.Choice()?FText::Format(LOCTEXT("PlayMap","НАЧАТЬ ПРОТИВ ИИ: {0}"),Routes()[RoutePicker.Selected].Label)
                                       :LOCTEXT("PlayUnavailable","ВЫБЕРИ УСТАНОВЛЕННУЮ КАРТУ");})
            .HAlign(HAlign_Center).IsEnabled_Lambda([this](){return RoutePicker.Choice().has_value();})
            .OnClicked(this,&SFCMainMenu::StartSelectedMatch)]
        +SVerticalBox::Slot().AutoHeight().Padding(2,6)[SNew(STextBlock).Text_Lambda([this](){return StartNotice;}).ColorAndOpacity(Gold)]
        ];
    }

    void ResetProfileSearch()
    {
        Filter.Reset();
        if(ProfileSearch&&!ProfileSearch->GetText().IsEmpty())ProfileSearch->SetText(FText::GetEmpty());
        RefreshProfileItems();
    }
    void ChangeGroup(int32 G)
    {
        if(G==Active.Group)return;
        if(Active.Dirty()){ProfileNotice=LOCTEXT("KeepDraft","Сохрани или отмени правки перед переключением.");return;}
        Active.FocusGroup(G);ProfileNotice=FText::GetEmpty();ResetProfileSearch();
    }
    void ChangeSlot(int32 S)
    {
        if(S==Active.Slot)return;
        if(Active.Dirty()){ProfileNotice=LOCTEXT("KeepDraft","Сохрани или отмени правки перед переключением.");return;}
        Active.Focus(Active.Group,S);ProfileNotice=FText::GetEmpty();ResetProfileSearch();
    }
    FReply SaveProfile()
    {
        if(bProfileSaveBlocked) return FReply::Handled();
        FCMenu::Profile P;
        const bool bImport=BeforeRustImport.has_value();
        const int32 SavedGroup=bImport?PersistedMenuGroup:Active.Group;
        const int32 SavedSlot=bImport?Active.Data.Selected[SavedGroup]:Active.Slot;
        if(bImport)
        {
            if(!FCMenu::Validate(Active.Data)) return FReply::Handled();
            P=Active.Data; // In-memory import is read-only until this explicit save.
        }
        else if(const FCMenu::Reject R=Active.Commit(P); R!=FCMenu::Reject::None)
        {
            ProfileNotice=InvalidDraft(R);return FReply::Handled();
        }
        auto* Save=Cast<UFCMenuSyntheticSave>(UGameplayStatics::CreateSaveGameObject(UFCMenuSyntheticSave::StaticClass()));
        if(!Save){ProfileNotice=LOCTEXT("SaveFail","Не удалось создать файл профиля UE.");return FReply::Handled();}
        EncodeSave(*Save,P);
        Save->LastDeckGroup=SavedGroup;
        Save->ObservationProfileId=LoadedProfileId.IsEmpty()?FGuid::NewGuid().ToString(EGuidFormats::Digits):LoadedProfileId;
        if(!FCAtomicProfileWrite::Save(Save,ProfileSlot))
        {ProfileNotice=LOCTEXT("SaveFail","Не удалось создать файл профиля UE.");return FReply::Handled();}
        Active.Data=MoveTemp(P);
        PersistedMenuGroup=SavedGroup;
        LoadedProfileId=Save->ObservationProfileId;
        LocalConfig.DeckGroup=SavedGroup;
        LocalConfig.DeckSlot=SavedSlot;
        if(bImport)
        {
            BeforeRustImport.reset();
            Active.Focus(SavedGroup,SavedSlot);
            ResetProfileSearch();
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_RUST_DECK_IMPORT_SAVED groups=7 slots=21"));
        }
        const FString DeckName(UTF8_TO_TCHAR(FCMatch::DeckId(LocalConfig).c_str()));
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_DECK_SAVED %s"),*DeckName);
        ProfileNotice=bImport?LOCTEXT("RustSaved","Все 21 слот сохранены в профиле UE. Исходный файл Rust не менялся.")
            :LOCTEXT("Saved","Слот выбран и сохранён в отдельном профиле UE.");
        return FReply::Handled();
    }
    void RefreshProfileItems()
    {
        if(!ProfileItems)return;
        ProfileItems->ClearChildren();
        for(int32 I=0;I<static_cast<int32>(Active.Draft.size());++I)
        {
            const auto Facts=FCMenu::DescribeDraftRow(Active.Draft,I);
            const int32 Local=Facts.LocalId;
            const FString ID=FString::FromInt(Local);
            const auto* Info=CatalogPreview?CatalogPreview->FindDeckCard(Active.Group,Local):nullptr;
            if(!Filter.IsEmpty()&&!ID.Contains(Filter) &&
                (!Info || Filter.IsNumeric() || !Info->Label.Contains(Filter,ESearchCase::IgnoreCase)))continue;
            const FText Card=Info
                ? FText::Format(LOCTEXT("DeckNamedCardId","{0} · ID {1}"),FText::FromString(Info->Label),FText::AsNumber(Local))
                : FText::Format(LOCTEXT("DeckUnnamedCardId","Карточка {0}"),FText::AsNumber(Local));
            const FText Row=FText::Format(Facts.InStandardOpening
                ? LOCTEXT("DeckOpeningRow","{0}. Быстро · {1} · {2} очк.")
                : LOCTEXT("DeckLaterRow","{0}. {1} · {2} очк."),
                FText::AsNumber(Facts.Number),Card,FText::AsNumber(Facts.Points));
            const FText Hint=Facts.InStandardOpening
                ? FText::Format(LOCTEXT("DeckOpeningRowHelp","{0}\nПервые {1} карт доступны для быстрой покупки."),
                    Row,FText::AsNumber(FCMenu::StandardOpeningSize))
                : Row;
            ProfileItems->AddSlot().Padding(2,1)
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [SNew(STextBlock).Text(Row).ToolTipText(Hint).AutoWrapText(true).ColorAndOpacity(Pale)]
                +SHorizontalBox::Slot().AutoWidth().Padding(1)
                [SNew(SButton).Text(LOCTEXT("DeckSeeVariants","Варианты")).Visibility(Info?EVisibility::Visible:EVisibility::Collapsed)
                    .ToolTipText(LOCTEXT("DeckSeeVariantsHelp","Показать варианты этой карточки в каталоге, не меняя набор."))
                    .OnClicked_Lambda([this,Local]()
                    {
                        if(CatalogPreview && SwitchHQTab(FCMenuShortcuts::N(FCMenuShortcuts::Tab::Catalog)))
                        {
                            CatalogPreview->ShowLocal(Local);
                            const auto Focus=CatalogPreview->SearchFocusTarget();
                            if(Focus)return FReply::Handled().SetUserFocus(Focus.ToSharedRef(),EFocusCause::Navigation);
                        }
                        return FReply::Handled();
                    })]
                +SHorizontalBox::Slot().AutoWidth().Padding(1)
                [SNew(SButton).Text(LOCTEXT("Up","Вверх")).IsEnabled_Lambda([this,I](){return !BeforeRustImport && I>0;})
                    .OnClicked_Lambda([this,I](){if(Active.Move(I,-1))RefreshProfileItems();return FReply::Handled();})]
                +SHorizontalBox::Slot().AutoWidth().Padding(1)
                [SNew(SButton).Text(LOCTEXT("Down","Вниз")).IsEnabled_Lambda([this,I](){return !BeforeRustImport && I+1<static_cast<int32>(Active.Draft.size());})
                    .OnClicked_Lambda([this,I](){if(Active.Move(I,1))RefreshProfileItems();return FReply::Handled();})]
                +SHorizontalBox::Slot().AutoWidth().Padding(1)
                [SNew(SButton).Text(LOCTEXT("Remove","Убрать")).IsEnabled_Lambda([this](){return !BeforeRustImport;})
                    .OnClicked_Lambda([this,I](){if(Active.Remove(I))RefreshProfileItems();return FReply::Handled();})]
            ];
        }
        if(ProfileItems->NumSlots()==0)
            ProfileItems->AddSlot().Padding(2,4)[SNew(STextBlock).Text(LOCTEXT("Empty","Нет совпадений.")).ColorAndOpacity(Pale)];
    }
    TSharedRef<SWidget> BuildProfile()
    {
        return SNew(SWidgetSwitcher).WidgetIndex_Lambda([this](){return RustPreview?1:0;})
        +SWidgetSwitcher::Slot()
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(WorkshopHost,SBox)]
            +SVerticalBox::Slot().AutoHeight().Padding(2,3)
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().Padding(2)
                [SNew(SButton).Text(LOCTEXT("HQImportBoth","Импорт колод…")).ToolTipText(LOCTEXT("HQImportHint","Открывает текстовые колоды Rust и UE5 v2."))
                    .IsEnabled_Lambda([this](){return PLATFORM_WINDOWS&&!bProfileSaveBlocked&&!HasPendingProfileEdits();})
                    .OnClicked(this,&SFCMainMenu::PickRustDeckFile)]
                +SHorizontalBox::Slot().AutoWidth().Padding(2)
                [SNew(SButton).Text(LOCTEXT("HQExport","Экспорт колод…")).ToolTipText(LOCTEXT("HQExportFormatHint","Старые карточки: совместимый Rust TXT. Новые карточки: UE5 v2 TXT."))
                    .IsEnabled_Lambda([this](){return !bProfileSaveBlocked&&!HasPendingProfileEdits();})
                    .OnClicked(this,&SFCMainMenu::ExportSavedDecks)]
                +SHorizontalBox::Slot().AutoWidth().Padding(2)
                [SNew(SButton).Text(LOCTEXT("HQSaveImport","Сохранить импорт"))
                    .Visibility_Lambda([this](){return BeforeRustImport?EVisibility::Visible:EVisibility::Collapsed;})
                    .IsEnabled_Lambda([this](){return !bProfileSaveBlocked;}).OnClicked(this,&SFCMainMenu::SaveProfile)]
                +SHorizontalBox::Slot().AutoWidth().Padding(2)
                [SNew(SButton).Text(LOCTEXT("HQUndoImport","Отменить импорт"))
                    .Visibility_Lambda([this](){return BeforeRustImport?EVisibility::Visible:EVisibility::Collapsed;})
                    .OnClicked(this,&SFCMainMenu::UndoProfileDraft)]
                +SHorizontalBox::Slot().FillWidth(1).Padding(2)
                [SNew(SEditableTextBox).IsReadOnly(true).SelectAllTextWhenFocused(true)
                    .Text_Lambda([this](){return FText::FromString(LastDeckExportPath);})
                    .Visibility_Lambda([this](){return LastDeckExportPath.IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})]
            ]
        ]
        +SWidgetSwitcher::Slot()[BuildRustDeckPreview()];
    }

    void ObserveSettingsFields(const TCHAR* ObservationTag,int32 Q,float Cap,int32 Screen) const
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("FrontlineSettingsObserve"))||LoadedProfileId.IsEmpty())return;
        if(!FCMenu::Index(PersistedMenuGroup,FCMenu::Groups))return;
        // The observed deck identifies what was explicitly saved, not an unsaved launch selector.
        FCMatch::Config DeckContext=LocalConfig;
        DeckContext.DeckGroup=PersistedMenuGroup;
        const auto& PersistedData=BeforeRustImport?BeforeRustImport->Data:Active.Data;
        DeckContext.DeckSlot=PersistedData.Selected[PersistedMenuGroup];
        const FTCHARToUTF8 Id(*LoadedProfileId);
        FCSettings::Snapshot Actual{Q,Cap,Screen,FCMatch::DeckId(DeckContext),std::string(Id.Get(),Id.Length())};
        if(const auto Fields=FCSettings::ObservationJson(Actual))
        {
            static const FString ProcessId=FGuid::NewGuid().ToString(EGuidFormats::Digits);
            UE_LOG(LogTemp,Display,TEXT("%s process=%s pid=%u %s"),ObservationTag,*ProcessId,FPlatformProcess::GetCurrentProcessId(),UTF8_TO_TCHAR(Fields->c_str()));
        }
    }
    void ObserveNativeSettings(const TCHAR* ObservationTag) const
    {
        if(const UGameUserSettings* S=UGameUserSettings::GetGameUserSettings())
        {
            const auto ActualMode=S->GetFullscreenMode();
            const int32 M=ActualMode==EWindowMode::Windowed?0:ActualMode==EWindowMode::WindowedFullscreen?1:ActualMode==EWindowMode::Fullscreen?2:INDEX_NONE;
            ObserveSettingsFields(ObservationTag,S->GetOverallScalabilityLevel(),S->GetFrameRateLimit(),M);
        }
    }
    int32 EffectsLevel=100;
    bool bEffectsDragging=false,bEffectsDirty=false;
    void SaveEffectsChange()
    {
        if(!bEffectsDirty)return;
        const FText WriteFailed=LOCTEXT("ShilnaEffectsWriteFailed","Не удалось сохранить громкость эффектов.");
        if(UShilnaAudioSubsystem::SaveEffectsPercent(EffectsLevel))
        {
            bEffectsDirty=false;
            if(SettingsNotice.EqualTo(WriteFailed))SettingsNotice=FText::GetEmpty();
        }
        else SettingsNotice=WriteFailed;
    }
    void CommitEffectsSelection()
    {
        // Slate does not emit OnValueChanged at an already displayed endpoint.
        UShilnaAudioSubsystem::SetEffectsPercent(EffectsLevel);
        bEffectsDirty=true;
        SaveEffectsChange();
    }
    void ReadSettings()
    {
        EffectsLevel=UShilnaAudioSubsystem::GetEffectsPercent();
        bShilnaPerformanceShadows=FCShilnaShadowProfile::WantsPerformance();
        bShilnaShadowPreferenceChanged=false;
        if(UGameUserSettings* S=UGameUserSettings::GetGameUserSettings())
        {
            DefaultResolution=S->GetScreenResolution();
            Preset=FCMenu::FindResolution(DefaultResolution.X,DefaultResolution.Y);
            Mode=ModeIndex(S->GetFullscreenMode());bVSync=S->IsVSyncEnabled();
            FpsDraft=FCSettings::SafeCap(S->GetFrameRateLimit());
            bFpsChanged=false;
            const int32 CurrentQuality=S->GetOverallScalabilityLevel();
            Quality=FMath::Clamp(CurrentQuality, -1, 4);
        }
    }
    void RevertDisplayPreview()
    {
        if(!DisplayPreview.IsSet())return;
        const auto Prior=DisplayPreview.GetValue();
        DisplayPreview.Reset();
        ++DisplayPreviewGeneration;
        if(auto* S=UGameUserSettings::GetGameUserSettings())
        {
            S->SetScreenResolution(Prior.BeforeSize);
            S->SetFullscreenMode(Prior.BeforeMode);
            S->ApplyResolutionSettings(false);
        }
        ReadSettings();
        SettingsNotice=LOCTEXT("SettingsPreviewRestored","Предыдущий режим экрана восстановлен.");
    }

    EActiveTimerReturnType TickDisplayPreview(double,float,uint32 Generation)
    {
        if(!DisplayPreview.IsSet()||Generation!=DisplayPreviewGeneration)return EActiveTimerReturnType::Stop;
        if(DecideDisplayPreview(FPlatformTime::Seconds(),DisplayPreview->EndsAt,DisplayConfirmSeconds)==EDisplayPreviewDecision::Revert)
        {
            RevertDisplayPreview();
            return EActiveTimerReturnType::Stop;
        }
        return EActiveTimerReturnType::Continue;
    }

    void CommitSettings(UGameUserSettings& S)
    {
        ObserveSettingsFields(TEXT("FRONTLINE_SETTINGS_DRAFT"),Quality,bFpsChanged?FpsDraft:S.GetFrameRateLimit(),Mode);
        S.ConfirmVideoMode();
        S.SetVSyncEnabled(bVSync);
        if(Quality>=0)S.SetOverallScalabilityLevel(Quality);
        if(bFpsChanged&&FCSettings::ValidCap(FpsDraft))S.SetFrameRateLimit(FpsDraft);
        S.ApplyNonResolutionSettings();
        S.SaveSettings();
        if(bShilnaShadowPreferenceChanged)FCShilnaShadowProfile::SavePreference(bShilnaPerformanceShadows);
        ObserveNativeSettings(TEXT("FRONTLINE_SETTINGS_APPLIED"));
        ReadSettings();
        SettingsNotice=LOCTEXT("SettingsSaved","Настройки сохранены для UE.");
    }

    FReply ApplyOrConfirmSettings()
    {
        auto* S=UGameUserSettings::GetGameUserSettings();
        if(!S)return FReply::Handled();
        const double Now=FPlatformTime::Seconds();
        if(DisplayPreview.IsSet())
        {
            const auto Decision=DecideDisplayPreview(Now,DisplayPreview->EndsAt,DisplayConfirmSeconds);
            if(Decision==EDisplayPreviewDecision::Revert){RevertDisplayPreview();return FReply::Handled();}
            if(Decision==EDisplayPreviewDecision::Wait)return FReply::Handled();
            DisplayPreview.Reset();
            ++DisplayPreviewGeneration;
            CommitSettings(*S);
            return FReply::Handled();
        }
        const auto PriorSize=S->GetScreenResolution();
        const auto PriorMode=S->GetFullscreenMode();
        const auto NextMode=WindowMode(Mode);
        FIntPoint NextSize=PriorSize;
        if(FCMenu::Index(Preset,static_cast<int>(FCMenu::Resolutions.size())))
            NextSize=FIntPoint(FCMenu::Resolutions[Preset].W,FCMenu::Resolutions[Preset].H);
        if(NextSize==PriorSize&&NextMode==PriorMode)
        {
            CommitSettings(*S);
            return FReply::Handled();
        }
        DisplayPreview=FDisplayDraft{PriorSize,PriorMode,Now+DisplayConfirmSeconds};
        ++DisplayPreviewGeneration;
        S->SetFullscreenMode(NextMode);
        S->SetScreenResolution(NextSize);
        // ApplySettings would write the ini; the preview intentionally never does.
        S->ApplyResolutionSettings(false);
        RegisterActiveTimer(.25f,FWidgetActiveTimerDelegate::CreateSP(this,&SFCMainMenu::TickDisplayPreview,DisplayPreviewGeneration));
        return FReply::Handled();
    }

    TSharedRef<SWidget> BuildSettings()
    {
        return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(2,8)[SNew(STextBlock).Text(LOCTEXT("Display","ЭКРАН")).ColorAndOpacity(Mint)]
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SButton).Text_Lambda([this]()
          {
              const auto Size=FCMenu::Index(Preset,static_cast<int>(FCMenu::Resolutions.size()))?FCMenu::Resolutions[Preset]
                  :FCMenu::Display{DefaultResolution.X,DefaultResolution.Y};
              return FText::Format(LOCTEXT("Res","Разрешение: {0} × {1}"),FText::AsNumber(Size.W),FText::AsNumber(Size.H));
          }).IsEnabled_Lambda([this](){return !DisplayPreview.IsSet();}).OnClicked_Lambda([this](){Preset=FCMenu::Cycle(Preset,static_cast<int>(FCMenu::Resolutions.size()));return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SButton).Text_Lambda([this](){return FText::Format(LOCTEXT("Mode","Режим: {0}"),ModeLabel(Mode));})
          .IsEnabled_Lambda([this](){return !DisplayPreview.IsSet();}).OnClicked_Lambda([this](){Mode=FCMenu::Cycle(Mode,3);return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SButton).Text_Lambda([this](){return bVSync?LOCTEXT("VOn","Вертикальная синхронизация: вкл."):LOCTEXT("VOff","Вертикальная синхронизация: выкл.");})
          .IsEnabled_Lambda([this](){return !DisplayPreview.IsSet();}).OnClicked_Lambda([this](){bVSync=!bVSync;return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SButton).Text_Lambda([this](){return Quality>=0?FText::Format(LOCTEXT("Quality","Графика: уровень {0} / 4"),FText::AsNumber(Quality)):LOCTEXT("Custom","Графика: индивидуально");})
          .IsEnabled_Lambda([this](){return !DisplayPreview.IsSet();}).OnClicked_Lambda([this](){Quality=FCMenu::Cycle(Quality,5);return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SButton).Text_Lambda([this](){
            return FpsDraft==0.f?LOCTEXT("FpsUnlimited","Лимит FPS: без лимита")
               :FText::Format(LOCTEXT("FpsLimit","Лимит FPS: {0}"),FText::AsNumber(static_cast<double>(FpsDraft)));
          }).IsEnabled_Lambda([this](){return !DisplayPreview.IsSet();}).OnClicked_Lambda([this](){FpsDraft=FCSettings::NextCap(FpsDraft);bFpsChanged=true;return FReply::Handled();})]
#if PLATFORM_WINDOWS
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SButton).Text_Lambda([this](){
            return bShilnaPerformanceShadows
                ?LOCTEXT("ShilnaShadowPerformance","Тени карт: производительность (1024)")
                :LOCTEXT("ShilnaShadowStandard","Тени карт: как в общих настройках");
          }).ToolTipText(LOCTEXT("ShilnaShadowTip","Шильна и Атня: немного мягче края теней, меньше нагрузка на видеокарту. Объекты, дальность и сами тени сохраняются. Явные параметры запуска не заменяются."))
          .IsEnabled_Lambda([this](){return !DisplayPreview.IsSet();})
          .OnClicked_Lambda([this](){bShilnaPerformanceShadows=!bShilnaPerformanceShadows;bShilnaShadowPreferenceChanged=true;return FReply::Handled();})]
#endif
        +SVerticalBox::Slot().AutoHeight().Padding(2,5)
        [SNew(SHorizontalBox).IsEnabled_Lambda([this](){return !DisplayPreview.IsSet();})
            .ToolTipText(LOCTEXT("ShilnaEffectsTip","Громкость техники и боя на Шильне. Сохраняется автоматически. В обычной Windows-сборке эти звуки включены по умолчанию."))
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
              [SNew(STextBlock).ColorAndOpacity(Mint).Text(LOCTEXT("ShilnaEffects","Громкость эффектов"))]
            +SHorizontalBox::Slot().FillWidth(1.f).Padding(12,0).VAlign(VAlign_Center)
              [SNew(SSlider).MinValue(0.f).MaxValue(100.f).StepSize(1.f).MouseUsesStep(true)
                .SliderHandleColor(Mint)
                .Value_Lambda([this](){return float(EffectsLevel);})
                .OnMouseCaptureBegin_Lambda([this](){bEffectsDragging=true;})
                .OnMouseCaptureEnd_Lambda([this](){bEffectsDragging=false;CommitEffectsSelection();})
                .OnControllerCaptureEnd_Lambda([this](){if(!bEffectsDragging)CommitEffectsSelection();})
                .OnValueChanged_Lambda([this](float Value){
                    const int32 Next=FMath::Clamp(FMath::RoundToInt(Value),0,100);
                    if(Next==EffectsLevel)return;
                    EffectsLevel=Next;
                    UShilnaAudioSubsystem::SetEffectsPercent(Next);
                    bEffectsDirty=true;
                    if(!bEffectsDragging)SaveEffectsChange();
                })]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
              [SNew(SBox).WidthOverride(60.f).HAlign(HAlign_Right)
                [SNew(STextBlock).ColorAndOpacity(Pale).Text_Lambda([this](){
                    return FText::Format(LOCTEXT("EffectsPct","{0}%"),FText::AsNumber(EffectsLevel));
                })]]]
        +SVerticalBox::Slot().AutoHeight().Padding(2,7)
        [SNew(SButton)
          .Text_Lambda([this](){return DisplayPreview.IsSet()?LOCTEXT("ConfirmDisplay","Сохранить новый режим экрана"):
                                      LOCTEXT("TryDisplay","Применить настройки");})
          .OnClicked(this,&SFCMainMenu::ApplyOrConfirmSettings)]
        +SVerticalBox::Slot().AutoHeight().Padding(2)
        [SNew(SButton).Text(LOCTEXT("Reload","Отменить несохранённые изменения"))
           .OnClicked_Lambda([this](){if(DisplayPreview.IsSet())RevertDisplayPreview();
            else {ReadSettings();SettingsNotice=FText::GetEmpty();}return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(2)[SNew(STextBlock) .Text_Lambda([this](){
            if(!DisplayPreview.IsSet())return SettingsNotice;
            const int32 Seconds=FMath::Max(0,FMath::CeilToInt(DisplayPreview->EndsAt-FPlatformTime::Seconds()));
            return FText::Format(LOCTEXT("DisplayConfirmTimer","Подтвердите новый экран: {0} сек."),FText::AsNumber(Seconds));
          }).ColorAndOpacity(Gold)];
    }
};

AFCMainMenuGameMode::AFCMainMenuGameMode()
{
    PlayerControllerClass=AFCMainMenuController::StaticClass();
    DefaultPawnClass=nullptr;
    HUDClass=nullptr;
}

void AFCMainMenuController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController() || IsRunningDedicatedServer() || !GetWorld()) return;
    if(UGameViewportClient* Viewport=GetWorld()->GetGameViewport())
    {
        Menu=SNew(SFCMainMenu).Controller(this);
        Viewport->AddViewportWidgetContent(Menu.ToSharedRef(),25);
        bShowMouseCursor=true;
        FInputModeUIOnly Mode;
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        Mode.SetWidgetToFocus(Menu);
        SetInputMode(Mode);
        if(FParse::Param(FCommandLine::Get(),TEXT("FrontlineHQSmoke")))
        {
            if(auto* S=UFCMatchSession::Find(this); S && S->ClaimHQSmoke())
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HQ_SMOKE_WIDGET_ATTACHED"));
                GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]()
                {
                    if(Menu)Menu->RunHQSmoke();
                }));
            }
        }
    }
}
void AFCMainMenuController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if(Menu&&GetWorld())
        if(UGameViewportClient* Viewport=GetWorld()->GetGameViewport())
            Viewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
    Menu.Reset();
    Super::EndPlay(EndPlayReason);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCMenuSyntheticSerialization,"Frontline.Menu.SyntheticProfileRoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCMenuSyntheticSerialization::RunTest(const FString&)
{
    auto* Save=NewObject<UFCMenuSyntheticSave>();
    auto Original=FCMenu::Synthetic();
    std::swap(Original.Rows[4][1][0],Original.Rows[4][1][1]);
    Original.Selected[4]=2;
    EncodeSave(*Save,Original);
    Save->LastDeckGroup=4;
    Save->ObservationProfileId=TEXT("0123456789abcdef0123456789abcdef");
    TArray<uint8> Bytes;
    TestTrue(TEXT("save to memory"),UGameplayStatics::SaveGameToMemory(Save,Bytes));
    const auto* Reloaded=Cast<UFCMenuSyntheticSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    const auto ReloadedRecord=ReadProfileRecord(Reloaded);
    const auto Result=FCProfile::Recover(true,ReloadedRecord?&*ReloadedRecord:nullptr,FCMenu::Synthetic());
    TestTrue(TEXT("read valid UFCMenuSyntheticSave"),Result.Status==FCProfile::Kind::Current);
    TestEqual(TEXT("cold group property serialized"),Result.LastGroup,4);
    TestTrue(TEXT("persistent synthetic GUID"),Result.ProfileId=="0123456789abcdef0123456789abcdef");
    TestTrue(TEXT("all 21 ordered slots and 7 active selections preserved"),Original==Result.Data);
    // The binary SaveGame layout is unchanged: both old and appended IDs preserve every row.
    auto Expanded=Original;
    for(int G=0;G<FCMenu::Groups;++G){Expanded.Rows[G][0].push_back(100);Expanded.Rows[G][2].push_back(112);}
    if(!TestTrue(TEXT("expanded profile remains valid"),FCMenu::Validate(Expanded)))return false;
    EncodeSave(*Save,Expanded);Bytes.Reset();
    if(!TestTrue(TEXT("expanded profile save to memory"),UGameplayStatics::SaveGameToMemory(Save,Bytes)))return false;
    const auto* ExpandedSave=Cast<UFCMenuSyntheticSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    const auto ExpandedRecord=ReadProfileRecord(ExpandedSave);
    const auto ExpandedResult=FCProfile::Recover(true,ExpandedRecord?&*ExpandedRecord:nullptr,Original);
    TestTrue(TEXT("native v1 preserves appended IDs, all 21 rows, active slots and GUID"),ExpandedRecord&&ExpandedRecord->Version==1&&
        ExpandedResult.Status==FCProfile::Kind::Current&&ExpandedResult.Data==Expanded&&ExpandedResult.LastGroup==4&&
        ExpandedResult.ProfileId=="0123456789abcdef0123456789abcdef");
    Save->FormatVersion=2;
    TestFalse(TEXT("reject unknown save version"),ReadProfileRecord(Save).has_value());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCMenuMatchDeckSlot,"Frontline.Menu.MatchDeckSlotChoice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCMenuMatchDeckSlot::RunTest(const FString&)
{
    auto Profile=FCRustSoloDefaults::Make();
    FCProfile::DeckPick P{4,Profile.Selected[4]};
    const auto Before=Profile;
    TestTrue(TEXT("Direct slot selection"),FCProfile::SelectMatchSlot(Profile,2,P));
    TestEqual(TEXT("Selected group preserved"),P.Group,4);
    TestEqual(TEXT("Exact slot is selected"),P.Slot,2);
    const auto* Items=FCProfile::SelectedItems(Profile,P);
    TestTrue(TEXT("Match slot preserves saved ordered cards"),Items&&*Items==Before.Rows[4][2]);
    TestTrue(TEXT("Profile unchanged by temporary choice"),Profile==Before);
    TestFalse(TEXT("Invalid slot rejected"),FCProfile::SelectMatchSlot(Profile,3,P));
    Profile.Rows[4][1].clear();
    TestFalse(TEXT("Empty slot rejected"),FCProfile::SelectMatchSlot(Profile,1,P));
    TestEqual(TEXT("Rejected slot leaves last choice intact"),P.Slot,2);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCMenuCatalogDraft,"Frontline.Menu.CatalogToDraft",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCMenuCatalogDraft::RunTest(const FString&)
{
    using namespace FCCatalogPreview;
    FCMenu::Editor Draft;
    Draft.Replace(FCRustSoloDefaults::Make());
    Draft.Focus(4,2);
    const auto Before=Draft.Data;
    constexpr int Local=63;
    const int Id=DeckCatalogId(Draft.Group,Local);
    Draft.Draft.erase(std::remove(Draft.Draft.begin(),Draft.Draft.end(),Local),Draft.Draft.end());
    TestTrue(TEXT("Catalog group filter accepts exact variant"),InDeckGroup(4,Id,Local));
    TestFalse(TEXT("Catalog group filter rejects similarly numbered variant"),InDeckGroup(4,DeckCatalogId(3,Local),Local));
    TestFalse(TEXT("Same local number in another group cannot enter this deck"),AddDraftCard(Draft,DeckCatalogId(3,Local),Local));
    TestFalse(TEXT("Shared headquarters is not a deck card"),AddDraftCard(Draft,FCCatalogData::HQId,48));
    TestTrue(TEXT("Catalog card enters ordered in-memory draft only"),AddDraftCard(Draft,Id,Local));
    TestTrue(TEXT("New card added last"),Draft.Draft.back()==Local);
    TestTrue(TEXT("Original 21 slots are unchanged"),Before==Draft.Data);
    TestFalse(TEXT("Duplicate catalog card refused"),AddDraftCard(Draft,Id,Local));
    TestTrue(TEXT("Duplicate button reports already present"),CheckDraft(Draft,Id,Local)==DraftAction::Already);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCHQMapSketch,"Frontline.Menu.FictionalMapSketch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCHQMapSketch::RunTest(const FString&)
{
    const auto Atnya=ScenarioSketchFor(FCMatch::Worlds[FCMatch::Index(FCMatch::World::Atnya)]);
    const auto AtnyaRect=FCHQMapSketch::Board(210.,136.,Atnya.Bounds);
    TestTrue(TEXT("Atnya preview has exact 2:1 aspect"),AtnyaRect.w>0.&&FMath::IsNearlyEqual(AtnyaRect.w/AtnyaRect.h,2.));
    TestEqual(TEXT("Only two maps exposed in both setup pages"),static_cast<int32>(FCMatch::SelectableWorlds.size()),2);
    for(int32 I=0;I<static_cast<int32>(FCMatch::Worlds.size());++I)
        TestTrue(TEXT("No technical map selectable"),FCMatch::Playable(static_cast<FCMatch::World>(I))==(I>=4));
    TestEqual(TEXT("Map labels match the registry"),Routes().Num(),static_cast<int32>(FCMatch::Worlds.size()));
    const auto Box=FCHQMapSketch::Board(210.,136.);
    TestTrue(TEXT("Sketch preserves fictional map aspect ratio"),Box.w>0.&&FMath::IsNearlyEqual(Box.w/Box.h,FCOverviewMap::X/FCOverviewMap::Y));
    TestTrue(TEXT("Sketch fits inside card with margins"),Box.x>=6.999&&Box.y>=6.999&&Box.x+Box.w<=203.001&&Box.y+Box.h<=129.001);
    TestTrue(TEXT("Tiny view does not draw geometry"),FCHQMapSketch::Board(70.,40.).w==0.);
    for(int I=0;I<3;++I){
        const auto S=FCHQMapSketch::For(I);
        TestTrue(TEXT("Fictional map draws routes"),S.Edges&&S.EdgeCount>=9);
        TestEqual(TEXT("Fictional map displays only three existing objective markers"),static_cast<int32>(S.MarkCount),3);
        TestEqual(TEXT("Water is shown on the map that has it"),static_cast<int32>(S.WaterCount),I==0?1:0);
    }
    TestTrue(TEXT("Training and invalid map IDs do not invent terrain"),FCHQMapSketch::For(3).MarkCount==0&&FCHQMapSketch::For(-1).MarkCount==0);
    const auto Legacy=ScenarioSketchFor({"shilna","/Game/Frontline/Maps/FullPort/ShilnaMatch"});
    TestTrue(TEXT("Original Shilna still uses standard bounds and original markers"),
        Legacy.Bounds.X==FCOverviewMap::X&&Legacy.Bounds.Y==FCOverviewMap::Y&&
        Legacy.Geometry.MarkCount==3&&Legacy.Geometry.Marks[0].x==0);
    const auto Abandoned=ScenarioSketchFor({"shilna","/Game/Frontline/Maps/FullPort/ShilnaMatchCompact"});
    TestTrue(TEXT("Abandoned compact package does not trigger the scaled preview"),
        Abandoned.Bounds.X==FCOverviewMap::X&&Abandoned.Bounds.Y==FCOverviewMap::Y);
    const auto Compact=ScenarioSketchFor({"shilna","/Game/Frontline/Maps/FullPort/ShilnaMatchScaled"});
    const auto Rev2=ScenarioSketchFor({"shilna","/Game/Frontline/Maps/FullPort/ShilnaMatchRev2"});
    const auto Rev2Box=FCHQMapSketch::Board(210.,136.,Rev2.Bounds);
    TestTrue(TEXT("Rev2 Shilna retains its compact preview"),
        Rev2.Bounds.X==Compact.Bounds.X&&Rev2.Bounds.Y==Compact.Bounds.Y&&
        Rev2Box.h>0.&&FMath::IsNearlyEqual(Rev2Box.w/Rev2Box.h,236./177.)&&
        Rev2.Geometry.MarkCount==Compact.Geometry.MarkCount&&Rev2.Geometry.MarkCount==3);
    const auto Plus=ScenarioSketchFor({"shilna","/Game/Frontline/Maps/FullPort/ShilnaMatchPlus"});
    const auto PlusBox=FCHQMapSketch::Board(210.,136.,Plus.Bounds);
    TestTrue(TEXT("Plus Shilna is the advertised compact board"),
        FCMatch::Worlds[FCMatch::Index(FCMatch::World::Shilna)].Package=="/Game/Frontline/Maps/FullPort/ShilnaMatchPlus"&&
        Plus.Bounds.X==Compact.Bounds.X&&Plus.Bounds.Y==Compact.Bounds.Y&&
        PlusBox.h>0.&&FMath::IsNearlyEqual(PlusBox.w/PlusBox.h,236./177.)&&
        Plus.Geometry.MarkCount==FCShilnaObjectiveAreas::Count&&Plus.Geometry.MarkCount==11);
    const auto CompactBox=FCHQMapSketch::Board(210.,136.,Compact.Bounds);
    TestTrue(TEXT("Scaled Shilna card preserves the 236 by 177 metre aspect ratio"),
        CompactBox.h>0.&&FMath::IsNearlyEqual(CompactBox.w/CompactBox.h,236./177.));
    TestTrue(TEXT("Scaled Shilna uses its three authored objective markers"),
        Compact.Geometry.MarkCount==3&&Compact.Geometry.Marks[0].x==-6500&&Compact.Geometry.Marks[2].x==6500);
    for(std::size_t I=0;I<Compact.Geometry.MarkCount;++I){
        const auto& M=Compact.Geometry.Marks[I];
        const auto P=FCOverviewMap::ToPanel(CompactBox,M.x,M.y,Compact.Bounds);
        TestTrue(TEXT("Compact marker remains inside card outline without clipping"),
            P.x>CompactBox.x+3.&&P.x<CompactBox.x+CompactBox.w-3.&&P.y>CompactBox.y+3.&&P.y<CompactBox.y+CompactBox.h-3.);
    }
    return !HasAnyErrors();
}

// Deliberately separate from the Frontline suite: two explicitly selected fresh editor processes.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCIsolatedColdFixture,"FCCold.IsolatedSettingsAndDeck",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCIsolatedColdFixture::RunTest(const FString&)
{
    const bool bWriter=FParse::Param(FCommandLine::Get(),TEXT("FCColdWriter"));
    const bool bReader=FParse::Param(FCommandLine::Get(),TEXT("FCColdReader"));
    if(!TestTrue(TEXT("Choose exactly one explicit fixture phase"),bWriter!=bReader))return false;
    const FString Root=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("IsolatedColdFixture20261219")));
    const FString Ini=FPaths::Combine(Root,TEXT("SyntheticSettings.ini"));
    const FString Sav=FPaths::Combine(Root,TEXT("SyntheticProfile.sav"));
    auto* Stub=NewObject<UGameUserSettings>();
    const auto Pid=FPlatformProcess::GetCurrentProcessId();
    auto Expected=FCRustSoloDefaults::Make();
    Expected.Selected[3]=2;
    std::swap(Expected.Rows[3][2][0],Expected.Rows[3][2][1]);
    const FIntPoint Res(1600,900);
    constexpr float Cap=144.f;
    if(bWriter)
    {
        if(!TestFalse(TEXT("Never overwrite an existing fixture settings file"),IFileManager::Get().FileExists(*Ini))||
            !TestFalse(TEXT("Never overwrite an existing fixture save"),IFileManager::Get().FileExists(*Sav)))return false;
        if(!TestTrue(TEXT("Create dedicated test folder"),IFileManager::Get().MakeDirectory(*Root,true)))return false;
        // Only mutate this temporary object. Do not apply a display mode or call SaveSettings.
        Stub->SetScreenResolution(Res);
        Stub->SetFullscreenMode(EWindowMode::WindowedFullscreen);
        Stub->SetVSyncEnabled(true);
        Stub->SetFrameRateLimit(Cap);
        Stub->ConfirmVideoMode();
        Stub->SaveConfig(CPF_Config,*Ini,GConfig,false);
        TestTrue(TEXT("Only isolated INI exists"),IFileManager::Get().FileSize(*Ini)>0);
        auto* Save=NewObject<UFCMenuSyntheticSave>();
        EncodeSave(*Save,Expected);Save->LastDeckGroup=3;
        Save->ObservationProfileId=TEXT("0123456789abcdef0123456789abcdef");
        TArray<uint8> Bytes;
        if(!TestTrue(TEXT("Serialize isolated profile"),UGameplayStatics::SaveGameToMemory(Save,Bytes)))return false;
        if(!TestTrue(TEXT("Write bytes outside the player save slots"),FFileHelper::SaveArrayToFile(Bytes,*Sav)))return false;
        if(!HasAnyErrors())UE_LOG(LogTemp,Display,TEXT("FC_COLD_FIXTURE_WRITTEN pid=%u"),Pid);
        return !HasAnyErrors();
    }
    if(!TestTrue(TEXT("Fresh process sees isolated INI"),IFileManager::Get().FileSize(*Ini)>0))return false;
    Stub->LoadConfig(UGameUserSettings::StaticClass(),*Ini);
    TestTrue(TEXT("Resolution read from isolated cold file"),Stub->GetScreenResolution()==Res);
    TestTrue(TEXT("Confirmed resolution read from isolated cold file"),Stub->GetLastConfirmedScreenResolution()==Res);
    TestTrue(TEXT("Fullscreen mode read without applying it"),Stub->GetFullscreenMode()==EWindowMode::WindowedFullscreen);
    TestTrue(TEXT("VSync read from isolated cold file"),Stub->IsVSyncEnabled());
    TestTrue(TEXT("Frame limit read from isolated cold file"),FMath::IsNearlyEqual(Stub->GetFrameRateLimit(),Cap));
    TArray<uint8> Bytes;
    if(!TestTrue(TEXT("Open synthetic deck fixture after editor restart"),FFileHelper::LoadFileToArray(Bytes,*Sav)))return false;
    const auto* Save=Cast<UFCMenuSyntheticSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    const auto Record=ReadProfileRecord(Save);
    const auto R=FCProfile::Recover(true,Record?&*Record:nullptr,FCRustSoloDefaults::Make());
    TestTrue(TEXT("All ordered slots and focused group persisted"),R.Data==Expected&&R.LastGroup==3&&R.CanObserve());
    TestTrue(TEXT("Same saved slot is selected on cold read"),FCProfile::ResolveHQ(R,std::nullopt)==FCProfile::DeckPick{3,2});
    if(!HasAnyErrors())UE_LOG(LogTemp,Display,TEXT("FC_COLD_FIXTURE_READ pid=%u"),Pid);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCHQDirectRosterPick,"Frontline.Menu.DirectLocalRosterChoices",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCHQDirectRosterPick::RunTest(const FString&)
{
    auto Profile=FCRustSoloDefaults::Make();Profile.Selected[6]=2;
    const auto Before=Profile;
    FCMatch::Config C;
    TestTrue(TEXT("Direct player group selected"),PickSoloRoster(C,Profile,false,6));
    TestEqual(TEXT("Player group index exact"),C.DeckGroup,6);
    TestEqual(TEXT("Saved slot for direct group selected"),C.DeckSlot,2);
    C.DeckSlot=1;
    TestTrue(TEXT("Re-selecting same group preserves temporary slot"),PickSoloRoster(C,Profile,false,6)&&C.DeckSlot==1);
    TestTrue(TEXT("Direct AI group independent from player"),PickSoloRoster(C,Profile,true,4)&&C.DeckGroup==6&&C.DeckSlot==1);
    TestEqual(TEXT("Chosen AI group exact"),FCMatch::RivalGroup(C),4);
    TestFalse(TEXT("Unknown AI group rejected"),PickSoloRoster(C,Profile,true,7));
    TestTrue(TEXT("Auto restores the default AI group"),PickSoloRoster(C,Profile,true,-1)&&FCMatch::RivalGroup(C)==0);
    TestTrue(TEXT("Neither roster choice writes profile"),Profile==Before);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCHQDirectMatchSettings,"Frontline.Menu.DirectMatchSettings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCHQDirectMatchSettings::RunTest(const FString&)
{
    using namespace FCMatchSetupChoices;
    FCMatch::Config C;C.DeckSlot=2;C.Rival=6;
    for(Field F:Fields){
        for(int I=0;I<Count(F);++I){
            TestTrue(TEXT("Direct chosen setting applied"),Select(C,F,I));
            TestEqual(TEXT("Menu reflects exact selection"),Selected(C,F),I);
            const auto RoundTrip=FCMatch::Parse(FCMatch::Encode(C),FCMatch::Worlds[0].Package);
            TestTrue(TEXT("All options survive exact travel wire"),RoundTrip&&*RoundTrip==C);
        }
        const auto Before=C;
        TestFalse(TEXT("Unknown setting index rejected"),Select(C,F,Count(F)));
        TestTrue(TEXT("Invalid choice cannot modify other settings"),Before==C);
    }
    TestEqual(TEXT("Deck selector untouched"),C.DeckSlot,2);
    TestEqual(TEXT("Rival selector untouched"),C.Rival,6);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCDisplayPreviewDecisionAudit,"Frontline.Menu.PreviewConfirmationGuard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCDisplayPreviewDecisionAudit::RunTest(const FString&)
{
    using E=EDisplayPreviewDecision;
    TestTrue(TEXT("Repeat click during opening delay does not save"),DecideDisplayPreview(80.4,92.,12.)==E::Wait);
    TestTrue(TEXT("Intentional click after the delay may save"),DecideDisplayPreview(80.7,92.,12.)==E::Commit);
    TestTrue(TEXT("Exact deadline never saves an expired mode"),DecideDisplayPreview(92.,92.,12.)==E::Revert);
    TestTrue(TEXT("Long pause or sleep still expires against wall time"),DecideDisplayPreview(920.,92.,12.)==E::Revert);
    TestTrue(TEXT("Broken preview window never saves"),DecideDisplayPreview(90.,92.,0.)==E::Revert);
    return !HasAnyErrors();
}

#endif
#undef LOCTEXT_NAMESPACE
