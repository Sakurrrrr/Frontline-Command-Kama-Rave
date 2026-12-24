#pragma once
#include "FCWorkshopFacts.h"
#include "FCRustRosterLabels.h"
#include "CoreMinimal.h"
#include "FCCatalogData.h"
#include "FCMenuModel.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"

namespace FCCatalogPreview
{
struct FCard
{
    int32 Id, Local, Price, Stock;
    FString Label, Role;
};
// Converts a deck group and local card ID to a catalog label only; never used in saves or match state.
// Numbering follows Rust data::roster_id. The shared HQ is not a deck card.
inline constexpr int32 DeckCatalogId(int32 Group,int32 Local)
{
    return FCWorkshopFacts::DeckCatalogId(Group,Local);
}
inline bool InDeckGroup(int32 Group,int32 Id,int32 Local)
{
    return FCMenu::Known(Local)&&DeckCatalogId(Group,Local)==Id;
}
enum class DraftAction { Hidden,Ready,Already,Full,OverBudget };
inline DraftAction CheckDraft(const FCMenu::Editor& Draft,int32 Global,int32 Local)
{
    if(!InDeckGroup(Draft.Group,Global,Local))return DraftAction::Hidden;
    if(std::find(Draft.Draft.begin(),Draft.Draft.end(),Local)!=Draft.Draft.end())return DraftAction::Already;
    if(Draft.Draft.size()>=40)return DraftAction::Full;
    if(FCMenu::GetDeckPoints(Draft.Draft)+FCMenu::CardPoints(Local)>FCMenu::DeckPointLimit)return DraftAction::OverBudget;
    return DraftAction::Ready;
}
inline bool AddDraftCard(FCMenu::Editor& Draft,int32 Global,int32 Local)
{
    return CheckDraft(Draft,Global,Local)==DraftAction::Ready&&Draft.Add(Local);
}
static_assert(DeckCatalogId(0,0)==0 && DeckCatalogId(6,47)==335 && DeckCatalogId(6,63)==357);
static_assert(DeckCatalogId(0,49)==337 && DeckCatalogId(1,60)==341 && DeckCatalogId(0,48)==INDEX_NONE);
static_assert(DeckCatalogId(7,0)==INDEX_NONE && DeckCatalogId(-1,1)==INDEX_NONE && DeckCatalogId(2,59)==INDEX_NONE);
inline FString UEText(std::string_view Input)
{
    const FUTF8ToTCHAR Value(Input.data(),static_cast<int32>(Input.size()));
    return FString(Value.Length(),Value.Get());
}
inline bool Number(const FString& Value,int32& Out)
{
    const FTCHARToUTF8 Characters(*Value);
    int N=0;
    if(!FCCatalogData::Integer(std::string_view(Characters.Get(),Characters.Length()),999999999,N))return false;
    Out=N;
    return true;
}
inline bool ReadTable(bool bHQ,TMap<int32,FCard>& Cards,FString& Problem)
{
    // Fixed, package-relative file names. Neither search nor UI data become a path.
    const TCHAR* File=bHQ?TEXT("ue-hq.csv"):TEXT("ue-cards.csv");
    const FString Path=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CatalogPreview"),File);
    Problem=FString::Printf(TEXT("Не удалось прочитать %s"),File);
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
    if(!Reader)return false;
    const int64 Size=Reader->TotalSize();
    if(Size<=0||Size>static_cast<int64>(FCCatalogData::MaxFileSize))
    {
        Problem=FString::Printf(TEXT("%s: недопустимый размер файла"),File);
        return false;
    }
    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(static_cast<int32>(Size));
    Reader->Serialize(Bytes.GetData(),Size);
    if(Reader->IsError())return false;
    const auto Parsed=FCCatalogData::Parse(std::string_view(reinterpret_cast<const char*>(Bytes.GetData()),
                                                            static_cast<std::size_t>(Size)),bHQ);
    if(!Parsed)
    {
        Problem=FString::Printf(TEXT("%s: каталог отклонён, строка %d"),File,Parsed.Line);
        return false;
    }
    for(const auto& C:Parsed.Rows)
    {
        if(!FCWorkshopFacts::MetadataValid(C.Id,C.Local)){
            Problem=FString::Printf(TEXT("%s: неизвестная роль или несовпадающий ID %d"),File,C.Id);
            return false;
        }
        if(Cards.Contains(C.Id))
        {
            Problem=FString::Printf(TEXT("%s: повтор идентификатора"),File);
            return false;
        }
        Cards.Add(C.Id,FCard{C.Id,C.Local,C.Price,C.Stock,UEText(C.Label),bHQ?FString(TEXT("Штаб • вне колоды")):UEText(C.Role)});
    }
    Problem.Reset();
    return true;
}

class SPreview final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SPreview) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        ChildSlot
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(4,8)
            [SNew(STextBlock).Text(FText::FromString(TEXT("Игровой каталог • 7 армий и общий штаб. Варианты карточек могут использовать одну модель."))).AutoWrapText(true)]
            +SVerticalBox::Slot().AutoHeight().Padding(4)
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)
                [SAssignNew(Search,SEditableTextBox).SelectAllTextWhenFocused(true)
                    .HintText(FText::FromString(TEXT("Глобальный ID, название или роль")))
                    .OnTextChanged_Lambda([this](const FText& T){EnterQuery(T.ToString());})]
                +SHorizontalBox::Slot().AutoWidth().Padding(5,0)
                [SNew(SButton).Text(FText::FromString(TEXT("Все карточки")))
                    .OnClicked_Lambda([this](){ShowLocal(INDEX_NONE);return FReply::Handled();})]
                +SHorizontalBox::Slot().AutoWidth().Padding(5,0)
                [SNew(SButton).Text_Lambda([this](){return FText::FromString(bOwnGroupOnly?TEXT("Моя группа"):TEXT("Все группы"));})
                    .ToolTipText(FText::FromString(TEXT("Переключить между текущей группой колоды и всем каталогом.")))
                    .IsEnabled_Lambda([this](){return bool(DeckGroup);})
                    .OnClicked_Lambda([this](){LocalFilter=INDEX_NONE;bOwnGroupOnly=!bOwnGroupOnly;Page=0;Refresh();return FReply::Handled();})]
                +SHorizontalBox::Slot().AutoWidth()
                [SNew(SButton).Text(FText::FromString(TEXT("Обновить CSV")))
                    .OnClicked_Lambda([this](){Reload();return FReply::Handled();})]
            ]
            +SVerticalBox::Slot().AutoHeight().Padding(4,6)
            [SAssignNew(Summary,STextBlock).AutoWrapText(true)]
            +SVerticalBox::Slot().AutoHeight().Padding(4,4)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return DeckTarget?DeckTarget():FText::GetEmpty();})]
                +SHorizontalBox::Slot().AutoWidth()
                [SNew(SButton).Text(FText::FromString(TEXT("К колоде")))
                    .IsEnabled_Lambda([this](){return bool(OpenDeck);})
                    .OnClicked_Lambda([this](){if(OpenDeck)OpenDeck();return FReply::Handled();})]
            ]
            +SVerticalBox::Slot().FillHeight(1)
            [SAssignNew(List,SScrollBox)]
            +SVerticalBox::Slot().AutoHeight().Padding(4)
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)
                [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(TEXT("Назад")))
                    .IsEnabled_Lambda([this](){return Page>0;})
                    .OnClicked_Lambda([this](){if(Page>0){--Page;Refresh();}return FReply::Handled();})]
                +SHorizontalBox::Slot().FillWidth(1)
                [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(TEXT("Далее")))
                    .IsEnabled_Lambda([this](){return (Page+1)*PageSize<Hits;})
                    .OnClicked_Lambda([this](){if((Page+1)*PageSize<Hits){++Page;Refresh();}return FReply::Handled();})]
            ]
        ];
        Summary->SetText(FText::FromString(TEXT("Открой наборы или каталог, чтобы загрузить список.")));
    }
    void EnsureLoaded(){if(!bLoadAttempted)Reload();}
    void RefreshDeckGroup(){
        const int32 Current=DeckGroup?DeckGroup():INDEX_NONE;
        if(bOwnGroupOnly&&Current!=ShownGroup){Page=0;Refresh();}
    }
    void SetDeckActions(TFunction<FText()> Name,TFunction<int32()> Group,TFunction<DraftAction(int32,int32)> Check,
        TFunction<void(int32,int32)> Add,TFunction<void()> Open)
    {
        DeckTarget=MoveTemp(Name);DeckGroup=MoveTemp(Group);DraftState=MoveTemp(Check);TryAdd=MoveTemp(Add);OpenDeck=MoveTemp(Open);
    }
    // Pure lookup; RefreshProfileItems also runs while the HQ is being constructed.
    // It must never load files until the profile or catalog is actually opened.
    const FCard* FindDeckCard(int32 Group,int32 Local) const
    {
        const int32 Id=DeckCatalogId(Group,Local);
        if(Id==INDEX_NONE)return nullptr;
        const FCard* Found=Cards.Find(Id);
        return Found && Found->Local==Local ? Found : nullptr;
    }
    TSharedPtr<SWidget> SearchFocusTarget() const{return Search;}

#if WITH_DEV_AUTOMATION_TESTS
    int32 MatchCount() const { return Hits; }
    int32 ResultAt(int32 Index) const { return ResultIds.IsValidIndex(Index) ? ResultIds[Index] : INDEX_NONE; }
private:
    TArray<int32> ResultIds;
public:
#endif
    void EnterQuery(const FString& Value){ Query=Value.Left(128).TrimStartAndEnd(); Page=0; Refresh(); }
    void ShowLocal(int32 LocalId)
    {
        LocalFilter=LocalId;
        bOwnGroupOnly=false;
        Page=0;
        Query.Reset();
        Search->SetText(FText::GetEmpty());
        Refresh();
    }

private:
    TMap<int32,FCard> Cards;
    TSharedPtr<SScrollBox> List;
    TSharedPtr<STextBlock> Summary;
    TSharedPtr<SEditableTextBox> Search;
    FString Query, Problem;
    static constexpr int32 PageSize=FCWorkshopFacts::PageSize;
    int32 Page=0, Hits=0, LocalFilter=INDEX_NONE, ShownGroup=INDEX_NONE;
    bool bLoadAttempted=false,bOwnGroupOnly=true;
    TFunction<FText()> DeckTarget;
    TFunction<int32()> DeckGroup;
    TFunction<DraftAction(int32,int32)> DraftState;
    TFunction<void(int32,int32)> TryAdd;
    TFunction<void()> OpenDeck;

    void Reload()
    {
        bLoadAttempted=true;
        TMap<int32,FCard> NewCards;
        if(!ReadTable(false,NewCards,Problem)||!ReadTable(true,NewCards,Problem))Cards.Reset();
        else Cards=MoveTemp(NewCards);
        Page=0;
        Refresh();
    }

    void Refresh()
    {
        if(!List || !Summary) return;
        List->ClearChildren();
        List->ScrollToStart();
        Hits=0;
#if WITH_DEV_AUTOMATION_TESTS
        ResultIds.Reset();
#endif
        if(!Problem.IsEmpty()){Summary->SetText(FText::FromString(Problem));return;}
        int32 Exact=INDEX_NONE;
        const bool bId=Number(Query,Exact);
        const int32 Group=DeckGroup?DeckGroup():INDEX_NONE;
        ShownGroup=Group;
        for(int32 Key=0;Key<FCCombatCatalog::CardCount;++Key)
        {
            const FCard* C=Cards.Find(Key);
            if(!C || (LocalFilter!=INDEX_NONE && LocalFilter!=C->Local)) continue;
            if(bOwnGroupOnly&&Group!=INDEX_NONE&&!FCWorkshopFacts::VisibleForGroup(C->Id,Group))continue;
            if(!Query.IsEmpty() && (bId ? Key!=Exact : !C->Label.Contains(Query) && !C->Role.Contains(Query))) continue;
#if WITH_DEV_AUTOMATION_TESTS
            ResultIds.Add(Key);
#endif
            if(Hits++/PageSize!=Page) continue;
            const int Country=FCWorkshopFacts::CountryOf(Key,FCWorkshopFacts::ValidGroup(Group)?Group:0);
            const FString Army=Key==FCCombatCatalog::HQCardId?FString(TEXT("Общий штаб")):FCRustRosterLabels::Name(Country).ToString();
            FString Title=FString::Printf(TEXT("%s   •   %s   /   %s"),*C->Label,*Army,*C->Role);
            if(FCExpanded::Added(Key))Title+=TEXT("   •   Вариант");
            const int32 Local=C->Local;
            FString Meta=FString::Printf(TEXT("ID %d    /    лок. %d"),Key,C->Local);
            if(FCExpanded::Added(Key)){
                const int Source=FCWorkshopFacts::ArtSourceId(Key);
                const auto* Donor=Cards.Find(Source);
                Meta+=Donor?FString::Printf(TEXT("   /   Общая модель: %s (ID %d)"),*Donor->Label,Source):FString(TEXT("   /   Нет исходной модели"));
            }
            const FString Price=FString::Printf(TEXT("%d оч.    •    запас ×%d"),C->Price,C->Stock);
            List->AddSlot().Padding(3,2)
            [
                SNew(SBorder).Padding(FMargin(12,7)).BorderBackgroundColor(FLinearColor(0.055f,0.12f,0.11f,1.f))
                [
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                    [
                        SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Title)).AutoWrapText(true)]
                        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Meta)).ColorAndOpacity(FLinearColor(0.59f,0.78f,0.73f))]
                    ]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8,0)
                    [SNew(STextBlock).Text(FText::FromString(Price)).ColorAndOpacity(FLinearColor(1.f,0.78f,0.36f))]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [SNew(SButton).Text(FText::FromString(TEXT("Варианты")))
                        .Visibility(Local==FCCatalogData::HQLocalId?EVisibility::Collapsed:EVisibility::Visible)
                        .OnClicked_Lambda([this,Local](){ShowLocal(Local);return FReply::Handled();})]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6,0,0,0)
                    [SNew(SButton).Text_Lambda([this,Key,Local](){
                        const auto Check=DraftState?DraftState(Key,Local):DraftAction::Hidden;
                        return FText::FromString(Check==DraftAction::Already?TEXT("В колоде"):
                            Check==DraftAction::Full?TEXT("Лимит"):Check==DraftAction::OverBudget?TEXT("Нет очков"):TEXT("Добавить"));
                    })
                    .Visibility_Lambda([this,Key,Local](){return DraftState&&DraftState(Key,Local)!=DraftAction::Hidden?
                        EVisibility::Visible:EVisibility::Collapsed;})
                    .IsEnabled_Lambda([this,Key,Local](){return DraftState&&DraftState(Key,Local)==DraftAction::Ready;})
                    .ToolTipText(FText::FromString(TEXT("В черновик текущей колоды. Для сохранения открой вкладку колоды.")))
                    .OnClicked_Lambda([this,Key,Local](){if(TryAdd)TryAdd(Key,Local);return FReply::Handled();})]
                ]
            ];
        }
        FString Status=LocalFilter==INDEX_NONE ? FString(TEXT("Весь каталог")) :
            FString::Printf(TEXT("Варианты локального ID %d"),LocalFilter);
        Status+=Hits ? FString::Printf(TEXT("    •    найдено %d    •    страница %d из %d"),Hits,Page+1,(Hits+PageSize-1)/PageSize)
                     : FString(TEXT("    •    нет совпадений"));
        Summary->SetText(FText::FromString(Status));
    }
};
}
