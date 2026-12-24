#include "FCDeckWorkshop.h"
#include "FCDeckWorkshopRules.h"
#include "FCCatalogPreview.h"
#include "FCRustRosterLabels.h"
#include "FCUnitPreview.h"
#include "FCWorkshopFacts.h"
#include "FCRustVisualResolver.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/FileHelper.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Text/STextBlock.h"
#include "Rendering/DrawElements.h"

namespace FCWorkshopUI {
using Card=FCCatalogPreview::FCard;
using State=FCDeckWorkshopRules::AddState;
const FLinearColor Ink(.014f,.029f,.024f,.94f),Panel(.028f,.052f,.040f,.96f),Soft(.055f,.085f,.054f,.94f);
const FLinearColor Green(.54f,.80f,.37f),White(.90f,.94f,.84f),Muted(.60f,.70f,.63f),Gold(.98f,.73f,.32f),Selected(.105f,.215f,.138f,.98f);
const TCHAR* const Roles[]={TEXT("Разведка"),TEXT("Пехота"),TEXT("Танки"),TEXT("Поддержка"),TEXT("Ремонт"),TEXT("Транспорт"),TEXT("Вертолёты"),TEXT("Авиация"),TEXT("Штаб")};
const TCHAR* const Codes[]={TEXT("РТ"),TEXT("UA"),TEXT("РФ"),TEXT("US"),TEXT("DE"),TEXT("FR"),TEXT("PL")};
const TCHAR* const Marks[]={TEXT("◇"),TEXT("×"),TEXT("▰"),TEXT("⊙"),TEXT("+"),TEXT("▣"),TEXT("⊕"),TEXT("△"),TEXT("◆")};
const TCHAR* const Sorts[]={TEXT("По категории"),TEXT("По названию"),TEXT("По цене"),TEXT("По запасу")};
constexpr int PageSize=FCWorkshopFacts::PageSize;
const FLinearColor Surface(.035f,.055f,.055f), CardDark(.038f,.060f,.061f), ArtBack(.044f,.070f,.068f), LineColor(.098f,.14f,.127f);
const FLinearColor RoleColors[]={
    {.42f,.75f,.63f},{.65f,.76f,.47f},{.80f,.65f,.30f},{.82f,.47f,.31f},
    {.47f,.71f,.79f},{.61f,.67f,.69f},{.54f,.66f,.84f},{.70f,.59f,.83f},{.88f,.76f,.48f}};
const TCHAR* const RoleKeys[]={TEXT("R"),TEXT("I"),TEXT("T"),TEXT("S"),TEXT("M"),TEXT("L"),TEXT("H"),TEXT("A"),TEXT("HQ")};

FText T(const FString& S){return FText::FromString(S);}
TSharedRef<STextBlock> Label(FString S,FLinearColor C=White,int32 Size=10,bool Bold=false){
    return SNew(STextBlock).Text(T(S)).Font(FCoreStyle::GetDefaultFontStyle(Bold?"Bold":"Regular",Size)).ColorAndOpacity(C);
}
TSharedRef<SBorder> Frame(TSharedRef<SWidget> Child,const FLinearColor& Col=Panel,FMargin Pad=FMargin(5)){
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Col).Padding(Pad)[Child];
}
TSharedRef<SButton> Action(FString Name,TFunction<void()> Do,FString Tip={},TAttribute<bool> Enabled=true,TAttribute<bool> On=false){
    return SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(5,3))
        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
        .IsEnabled(Enabled).ToolTipText(T(Tip.IsEmpty()?Name:Tip)).OnClicked_Lambda([Do=MoveTemp(Do)](){if(Do)Do();return FReply::Handled();})
        [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
          .BorderBackgroundColor_Lambda([On](){return On.Get(false)?Selected:Soft;}).Padding(FMargin(5,3))
          [Label(Name,White,9,true)]];
}
TAttribute<bool> B(TFunction<bool()> Fn){return TAttribute<bool>::CreateLambda([Fn=MoveTemp(Fn)](){return Fn();});}
FString StateText(State A){
    switch(A){
      case State::Ready:return TEXT("＋  Добавить в колоду");
      case State::Locked:return TEXT("Редактирование недоступно");
      case State::Headquarters:return TEXT("Общий штаб • вне колоды");
      case State::WrongGroup:return TEXT("Другая армия");
      case State::Already:return TEXT("Уже в колоде");
      case State::Full:return TEXT("Достигнут лимит: 40 карт");
      case State::OverBudget:return TEXT("Недостаточно очков колоды");
    } return {};
}
// Tiny original geometric national markers, not downloaded flag assets. Use with textual short code.
class SFlag final: public SLeafWidget {
public:
    SLATE_BEGIN_ARGS(SFlag){} SLATE_END_ARGS()
    void Construct(const FArguments&,int32 Value){Country=Value;}
    FVector2D ComputeDesiredSize(float) const override{return FVector2D(21,13);}
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Draw,int32 Z,const FWidgetStyle&,bool) const override{
        const FVector2D Size=G.GetLocalSize();const FLinearColor R(.76f,.035f,.06f),W(.95f,.94f,.87f),Blue(.035f,.14f,.56f),Yellow(.99f,.74f,.12f),Black(.012f,.014f,.017f),Gr(.02f,.42f,.20f);
        auto Rect=[&](float x,float y,float w,float h,FLinearColor c){FSlateDrawElement::MakeBox(Draw,Z,G.ToPaintGeometry(FVector2f(w*Size.X,h*Size.Y),FSlateLayoutTransform(FVector2f(x*Size.X,y*Size.Y))),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,c);};
        auto H=[&](FLinearColor a,FLinearColor b,FLinearColor c){Rect(0,0,1,.34f,a);Rect(0,.333f,1,.34f,b);Rect(0,.666f,1,.334f,c);};
        if(Country==0){Rect(0,0,1,.47f,Gr);Rect(0,.47f,1,.07f,W);Rect(0,.53f,1,.47f,R);}
        if(Country==1){Rect(0,0,1,.5f,Blue);Rect(0,.5f,1,.5f,Yellow);}
        if(Country==2){H(W,Blue,R);}
        if(Country==3){Rect(0,0,1,1,W);for(int I=0;I<13;I+=2)Rect(0,I/13.f,1,1.f/13,R);Rect(0,0,.4f,7.f/13,Blue);
            for(int Y=0;Y<3;++Y)for(int X=0;X<3;++X)Rect(.047f+X*.12f,.06f+Y*.16f,.038f,.05f,W);}
        if(Country==4){H(Black,R,Yellow);}
        if(Country==5){Rect(0,0,.34f,1,Blue);Rect(.333f,0,.34f,1,W);Rect(.666f,0,.334f,1,R);}
        if(Country==6){Rect(0,0,1,.5f,W);Rect(0,.5f,1,.5f,R);}
        return Z;
    }
private:int32 Country=0;
};
// Compact in-house class silhouettes (not a thumbnail/photo of a particular card).
class SPictogram final: public SLeafWidget {
public:
    SLATE_BEGIN_ARGS(SPictogram){} SLATE_END_ARGS()
    void Construct(const FArguments&,int32 Class){Role=Class;}
    FVector2D ComputeDesiredSize(float) const override{return FVector2D(72,20);}
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& W,int32 Z,const FWidgetStyle&,bool) const override{
        const FVector2f Size=FVector2f(G.GetLocalSize());
        const float K=FMath::Min(Size.X/80.f,Size.Y/22.f),Left=(Size.X-80.f*K)*.5f;
        const FLinearColor C(.60f,.76f,.64f),D(.37f,.54f,.43f);
        auto Rect=[&](float x,float y,float a,float b,const FLinearColor& col){
            FSlateDrawElement::MakeBox(W,Z,G.ToPaintGeometry(FVector2f(a*K,b*K),FSlateLayoutTransform(FVector2f(Left+x*K,y*K))),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,col);};
        auto Line=[&](std::initializer_list<FVector2f> A,float Width=1.5f){TArray<FVector2f> P;
            for(auto& q:A)P.Emplace(Left+q.X*K,q.Y*K);
            FSlateDrawElement::MakeLines(W,Z,G.ToPaintGeometry(),P,ESlateDrawEffect::None,C,true,Width*K);};
        if(Role==1){for(float x:{24.f,39.f,54.f}){Rect(x-2,2,4,4,C);Rect(x-3,7,6,7,D);Line({{x-6,13},{x-3,8},{x+3,8},{x+6,12}});Line({{x-4,20},{x,13},{x+4,20}});}}
        else if(Role==6){Line({{16,8},{32,12},{36,8},{47,8},{54,14},{49,16},{33,16},{29,13},{15,11},{12,5}});Line({{40,7},{40,4},{19,4},{63,4}});Line({{33,19},{56,19}});Line({{37,16},{36,19}});Line({{47,16},{49,19}});}
        else if(Role==7){Line({{9,12},{32,10},{41,1},{46,1},{43,9},{64,8},{72,11},{64,13},{43,14},{49,21},{44,21},{32,14},{11,15},{9,12}});}
        else if(Role==8){Line({{22,20},{22,11},{31,11},{31,7},{39,7},{39,2},{40,2},{40,7},{50,7},{50,11},{58,11},{58,20},{22,20}});Rect(37,13,7,7,D);}
        else{
            if(Role==2||Role==3){Rect(17,12,43,5,D);Line({{18,13},{23,19},{53,19},{60,13}});Rect(30,8,17,5,C);
                if(Role==2)Rect(45,8,20,2,C);else Line({{43,9},{60,2}},2.3f);}
            else{Rect(18,9,28,8,D);Line({{46,8},{53,8},{59,13},{60,16},{15,16},{15,11},{18,9}});Rect(49,10,5,3,C);
                if(Role==0){Line({{23,9},{27,5},{38,5},{40,9}});}
                if(Role==4){Rect(29,8,3,7,C);Rect(27,10,7,3,C);}
                if(Role==5){Line({{18,8},{20,5},{39,5},{42,8}});}
            }
            for(int x=22;x<=52;x+=10)Rect(float(x),16,5,3,Ink);
        }
        return Z;
    }
private:int32 Role=0;
};
struct Hooks {TFunction<void(int32)> Group,Slot;TFunction<void()> Save,Undo;TFunction<bool()> Edit;TFunction<FText()> Notice;};
class SWorkshop final:public SCompoundWidget {
public:
    SLATE_BEGIN_ARGS(SWorkshop){} SLATE_END_ARGS()
    void Construct(const FArguments&,FCMenu::Editor* In,Hooks InHooks,TSharedPtr<SEditableTextBox>* OutSearch){
        E=In;H=MoveTemp(InHooks);ChosenRow=E->Draft.empty()?INDEX_NONE:E->Draft.front();LoadArt();Browse=E->Group;Sel=FCDeckWorkshopRules::GlobalId(Browse,E->Draft.empty()?0:E->Draft.front());
        if(!FCCatalogPreview::ReadTable(false,Table,Problem)||!FCCatalogPreview::ReadTable(true,Table,Problem)){Table.Reset();}
        else if(Table.Num()!=FCCombatCatalog::CardCount){Table.Reset();Problem=TEXT("Неполный каталог подразделений");}
        ChildSlot[Frame(SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight()[Header()]
           +SVerticalBox::Slot().AutoHeight().Padding(0,2)[CountryBar()]
           +SVerticalBox::Slot().AutoHeight().Padding(0,1)[Tools()]
           +SVerticalBox::Slot().FillHeight(1.f).Padding(0,4)
              [SNew(SWidgetSwitcher).WidgetIndex_Lambda([this](){return Mode;})
                +SWidgetSwitcher::Slot()[Arsenal()]
                +SWidgetSwitcher::Slot()[Deck()]]
           +SVerticalBox::Slot().AutoHeight()[Foot()],Ink,FMargin(6))];
        if(OutSearch)*OutSearch=Search;
        Sync();
    }
    void Tick(const FGeometry& G,const double Now,const float Dt) override {
        SCompoundWidget::Tick(G,Now,Dt);
        // Detect external saves/imports as well as native menu shortcuts. Never write during tick.
        if(LastGroup!=E->Group||LastSlot!=E->Slot||LastDraft!=E->Draft)Sync();
    }
private:
    FCMenu::Editor* E=nullptr;Hooks H;TMap<int32,Card> Table;FString Problem,Query;
    int32 Mode=0,Browse=0,Role=-1,Sort=0,Sel=-1,Compare=-1,Page=0,Hits=0,LastGroup=-1,LastSlot=-1,ChosenRow=-1;
    FCMenu::Items LastDraft;
    TSharedPtr<SEditableTextBox> Search;TSharedPtr<SWrapBox> Cards;TSharedPtr<SVerticalBox> Rows,Specs,Brief;
    TStrongObjectPtr<UTexture2D> CardAtlas;TArray<FSlateBrush> TileBrush;
    // Package presence only; the selected 3D viewport separately validates the actual loaded object.
    // Key by stable source cell so specializations reuse one lookup instead of touching 210 packages.
    mutable TMap<int32,bool> AvailableArt;
    void LoadArt(){
        // Extracted from each native StaticMesh's *own* editor thumbnail. The checked-in UFS atlas
        // is readable in a packaged game; no AssetThumbnail/editor framework or offscreen renders.
        TArray<uint8> Encoded;
        if(!FFileHelper::LoadFileToArray(Encoded,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CatalogPreview/FCWorkshopThumbnails.png"))))return;
        CardAtlas.Reset(FImageUtils::ImportBufferAsTexture2D(Encoded));
        if(!CardAtlas.IsValid()||CardAtlas->GetSizeX()!=FCWorkshopFacts::AtlasWidth||CardAtlas->GetSizeY()!=FCWorkshopFacts::AtlasHeight){CardAtlas.Reset();return;}
        TileBrush.SetNum(FCWorkshopFacts::TileCount);
        for(int I=0;I<TileBrush.Num();++I){auto& Brush=TileBrush[I];Brush.DrawAs=ESlateBrushDrawType::Image;
            Brush.SetResourceObject(CardAtlas.Get());Brush.ImageSize=FVector2D(FCWorkshopFacts::TileWidth,FCWorkshopFacts::TileHeight);
            constexpr int Cols=FCWorkshopFacts::AtlasColumns, AtlasRowCount=FCWorkshopFacts::AtlasRows;
            Brush.SetUVRegion(FBox2f(FVector2f((I%Cols+.01f)/Cols,(I/Cols+.01f)/AtlasRowCount),FVector2f((I%Cols+.99f)/Cols,(I/Cols+.99f)/AtlasRowCount)));}
    }
    bool HasModelPackage(const Card& C)const{
        const int G=Country(C), Cell=FCWorkshopFacts::ThumbnailTile(G,C.Local);
        if(Cell<0)return false;
        if(const auto* V=AvailableArt.Find(Cell))return *V;
        const auto Ref=FCRustVisualResolver::Describe(G,C.Local);
        const bool Available=Ref.IsKnown()&&Ref.PackageAvailable(true);
        AvailableArt.Add(Cell,Available);return Available;
    }
    const FSlateBrush* Art(const Card& C)const{
        const int Id=FCWorkshopFacts::ThumbnailTile(Country(C),C.Local);
        return TileBrush.IsValidIndex(Id)&&HasModelPackage(C)?&TileBrush[Id]:nullptr;
    }
    FString SharedSource(const Card& C)const{
        if(!FCExpanded::Added(C.Id))return {};
        const int Source=FCWorkshopFacts::ArtSourceId(C.Id);
        if(const auto* Donor=Find(Source))return FString::Printf(TEXT("Общая модель: %s  (ID %d)"),*Donor->Label,Source);
        return TEXT("Модель исходной карточки; данные источника недоступны");
    }
    TSharedRef<SWidget> ModelArt(const Card& C,float Height){
        const int R=ClassOf(C);
        if(!HasModelPackage(C)){
            return SNew(SBox).HeightOverride(Height).HAlign(HAlign_Center).VAlign(VAlign_Center)
              .ToolTipText(T(TEXT("Нет пакета модели; недостоверное изображение скрыто")))[Label(TEXT("НЕТ МОДЕЛИ"),Gold,8,true)];
        }
        if(const auto* Brush=Art(C)){
            return SNew(SBox).HeightOverride(Height).HAlign(HAlign_Center).VAlign(VAlign_Center)
              [SNew(SBox).WidthOverride(Height*1.75f).HeightOverride(Height)[SNew(SImage).Image(Brush).ColorAndOpacity(FLinearColor(.91f,.95f,.89f,1))
                .ToolTipText(T(FCExpanded::Added(C.Id)?SharedSource(C):FString(TEXT("Миниатюра исходной модели"))))]];
        }
        return SNew(SBox).HeightOverride(Height).ToolTipText(T(TEXT("Схема категории: миниатюра модели недоступна")))
          [SNew(SVerticalBox)
           +SVerticalBox::Slot().FillHeight(1.f)[SNew(SPictogram,FCWorkshopFacts::ValidRole(R)?R:0)]
           +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Label(TEXT("СХЕМА"),Muted,7)]];
    }
    TSharedRef<SWidget> Tile(const Card& C,int Index,bool DeckTile){
        const int R=ClassOf(C),G=Country(C),Id=C.Id,Local=C.Local;
        if(!FCWorkshopFacts::ValidGroup(G)||!FCWorkshopFacts::ValidRole(R))
            return SNew(SBox).WidthOverride(DeckTile?146.f:157.f).HeightOverride(DeckTile?80.f:115.f)[Label(TEXT("НЕКОРРЕКТНАЯ КАРТА"),Gold,8,true)];
        const bool New=FCExpanded::Added(Id);
        FString Key=DeckTile?FString::Printf(TEXT("№%02d"),Index+1):FString::Printf(TEXT("%s / %03d"),Codes[G],Id);
        if(New)Key+=TEXT(" · В");
        auto Name=Label(C.Label,White,DeckTile?9:10,true);Name->SetOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        auto Detail=FString::Printf(TEXT("%s  •  %s  •  цена %d  •  запас %d  •  ID %d"),*C.Label,Roles[R],C.Price,C.Stock,Id);
        if(New)Detail+=TEXT("\nВариант карточки. ")+SharedSource(C);
        if(!HasModelPackage(C))Detail+=TEXT("\nПакет модели недоступен.");
        auto Body=SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
              +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(17).HeightOverride(10)[SNew(SFlag,G)]]
              +SHorizontalBox::Slot().FillWidth(1).Padding(3,0)[Label(Key,DeckTile&&Index<FCMenu::StandardOpeningSize?Green:Muted,8,true)]
              +SHorizontalBox::Slot().AutoWidth()[Label(FString::Printf(TEXT("%d"),C.Price),Gold,10,true)]]
           +SVerticalBox::Slot().FillHeight(1.f).Padding(0,1)[Frame(ModelArt(C,DeckTile?34.f:61.f),ArtBack,FMargin(0))]
           +SVerticalBox::Slot().AutoHeight()[Name]
           +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
              +SHorizontalBox::Slot().FillWidth(1)[Label(DeckTile?FString::Printf(TEXT("%d очк."),FCMenu::CardPoints(Local)):Roles[R],RoleColors[R],8,true)]
              +SHorizontalBox::Slot().AutoWidth()[Label(FString::Printf(TEXT("×%d"),C.Stock),White,8,true)]];
        return SNew(SBox).WidthOverride(DeckTile?146.f:157.f).HeightOverride(DeckTile?80.f:115.f).Clipping(EWidgetClipping::ClipToBounds)
           [SNew(SButton).HAlign(HAlign_Fill).VAlign(VAlign_Fill).ContentPadding(0).ToolTipText(T(Detail))
             .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
             .OnClicked_Lambda([this,Local,Id,DeckTile](){if(DeckTile){ChosenRow=Local;RefreshBrief();}else Select(Id);return FReply::Handled();})
             [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
               .BorderBackgroundColor_Lambda([this,Local,Id,DeckTile,R](){return (DeckTile?ChosenRow==Local:Sel==Id)?Green:RoleColors[R]*.40f;}).Padding(FMargin(2,1,1,1))
               [Frame(Body,CardDark,FMargin(5,2))]]];
    }
    bool Editable()const{return H.Edit&&H.Edit()&&Problem.IsEmpty()&&Table.Num()==FCCombatCatalog::CardCount;}
    const Card* Find(int Id)const{return Table.Find(Id);}
    int ClassOf(const Card& C)const{return FCWorkshopFacts::ClassOf(C.Id);}
    int Country(const Card& C)const{return FCWorkshopFacts::CountryOf(C.Id,Browse<0?E->Group:Browse);}
    int SelectedCountry()const{auto* C=Find(Sel);return C?Country(*C):INDEX_NONE;}
    int SelectedLocal()const{auto* C=Find(Sel);return C?C->Local:INDEX_NONE;}
    State Eligibility()const{return FCDeckWorkshopRules::CanAdd(*E,SelectedCountry(),SelectedLocal(),Editable());}
    void Sync(){LastGroup=E->Group;LastSlot=E->Slot;LastDraft=E->Draft;if(DraftIndex()<0)ChosenRow=E->Draft.empty()?INDEX_NONE:E->Draft.front();RefreshCards();RefreshDeck();RefreshSpecs();}
    void Select(int Id){if(!Find(Id))return;Sel=Id;RefreshSpecs();}
    void ChangeBrowse(int G){Browse=G;Page=0;Role=-1;RefreshCards();RefreshSpecs();}
    void Add(){
        if(Eligibility()==State::Ready&&E->Add(SelectedLocal())){ChosenRow=SelectedLocal();Sync();}
    }
    TSharedRef<SWidget> Header(){
        return Frame(SNew(SHorizontalBox)
           +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("АРСЕНАЛ"),[this](){Mode=0;},TEXT("Карточки, характеристики и трёхмерная модель"),true,B([this](){return Mode==0;}))]
           +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("СОСТАВ КОЛОДЫ"),[this](){Mode=1;RefreshDeck();},TEXT("Карточки колоды по категориям и стартовый порядок"),true,B([this](){return Mode==1;}))]
           +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[SNew(STextBlock).ColorAndOpacity(Green).Font(FCoreStyle::GetDefaultFontStyle("Bold",12)).Text_Lambda([this](){return T(FString::Printf(TEXT("%s   /   СЛОТ %d     •     ОЧКИ %d / %d"),*FCRustRosterLabels::Name(E->Group).ToString(),E->Slot+1,FCMenu::GetDeckPoints(E->Draft),FCMenu::DeckPointLimit));})],Panel);
    }
    TSharedRef<SWidget> CountryBar(){
        auto Line=SNew(SHorizontalBox);
        Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(3,0)[Label(TEXT("АРМИИ"),Muted,9,true)];
        Line->AddSlot().AutoWidth()[Action(TEXT("Все"),[this](){ChangeBrowse(-1);Mode=0;},TEXT("Показать весь каталог"),true,B([this](){return Browse<0;}))];
        for(int32 I=0;I<FCMenu::Groups;++I){
            Line->AddSlot().FillWidth(1.f).Padding(1,0)[SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(1,3))
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                .ToolTipText(FCRustRosterLabels::Name(I)).OnClicked_Lambda([this,I](){ChangeBrowse(I);Mode=0;return FReply::Handled();})
                [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor_Lambda([this,I](){return Browse==I?Selected:Soft;}).Padding(FMargin(3))
                [SNew(SHorizontalBox)
                 +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(18).HeightOverride(11)[SNew(SFlag,I)]]
                 +SHorizontalBox::Slot().AutoWidth().Padding(3,0)[Label(FCRustRosterLabels::Name(I).ToString(),White,9)]]]];
        }
        return Line;
    }
    TSharedRef<SWidget> Tools(){
        auto Line=SNew(SHorizontalBox);Line->AddSlot().AutoWidth()[Action(TEXT("Все"),[this](){Role=-1;Page=0;RefreshCards();},TEXT("Все категории"),true,B([this](){return Role<0;}))];
        for(int I=0;I<9;++I)Line->AddSlot().AutoWidth()[Action(Roles[I],[this,I](){Role=I;Page=0;RefreshCards();},Roles[I],true,B([this,I](){return Role==I;}))];
        return SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight()[SNew(SScrollBox).Visibility_Lambda([this](){return Mode==0?EVisibility::Visible:EVisibility::Collapsed;}).Orientation(Orient_Horizontal)+SScrollBox::Slot()[Line]]
           +SVerticalBox::Slot().AutoHeight()
           [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1.f).Padding(2)[SAssignNew(Search,SEditableTextBox).HintText_Lambda([this](){return T(Mode==1?TEXT("Найти карту в арсенале  ·  Ctrl+F"):TEXT("Поиск по названию, роли или ID карточки"));}).SelectAllTextWhenFocused(true)
                .OnTextChanged_Lambda([this](const FText& InText){Query=InText.ToString().TrimStartAndEnd();
                    // Ctrl+F uses this same, visible field on both tabs. Entering a deck query
                    // opens the active army, not the last foreign army/category browsed.
                    if(Mode==1&&!Query.IsEmpty()){Mode=0;Browse=E->Group;Role=-1;}
                    int Exact=INDEX_NONE;
                    if(FCCatalogPreview::Number(Query,Exact))if(const auto* C=Find(Exact)){Browse=Country(*C);Role=-1;}
                    Page=0;RefreshCards();})]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Visibility_Lambda([this](){return Mode==0?EVisibility::Visible:EVisibility::Collapsed;}).Text_Lambda([this](){return T(Sorts[Sort]);}).ToolTipText(T(TEXT("Переключить сортировку"))).OnClicked_Lambda([this](){Sort=(Sort+1)%4;Page=0;RefreshCards();return FReply::Handled();})]];
    }
    TSharedRef<SWidget> Arsenal(){
        auto Left=SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight()[Label(TEXT("КАТАЛОГ  /  ВЫБОР ЕДИНИЦЫ"),Green,10,true)]
          +SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Cards,SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4,4))]]
          +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("‹"),[this](){--Page;RefreshCards();},TEXT("Предыдущая страница"),B([this](){return Page>0;}))]
            +SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(STextBlock).ColorAndOpacity(Muted).Text_Lambda([this](){return T(Hits?FString::Printf(TEXT("%d / %d   •   %d карт"),Page+1,(Hits+PageSize-1)/PageSize,Hits):TEXT("Нет карточек"));})]
            +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("›"),[this](){++Page;RefreshCards();},TEXT("Следующая страница"),B([this](){return (Page+1)*PageSize<Hits;}))]];
        auto Center=SNew(SVerticalBox)
           +SVerticalBox::Slot().FillHeight(1)[MakeFCUnitPreview(TAttribute<int32>::CreateLambda([this](){return SelectedCountry();}),TAttribute<int32>::CreateLambda([this](){return SelectedLocal();}))]
           +SVerticalBox::Slot().AutoHeight().Padding(2)[SNew(SButton).HAlign(HAlign_Center).Text_Lambda([this](){return T(StateText(Eligibility()));}).IsEnabled_Lambda([this](){return Eligibility()==State::Ready;}).OnClicked_Lambda([this](){Add();return FReply::Handled();})]
           +SVerticalBox::Slot().AutoHeight()[Action(TEXT("Открыть колоду выбранной армии"),[this](){int G=SelectedCountry();if(G>=0&&H.Group)H.Group(G);if(E->Group==G){Mode=1;Sync();}},TEXT("При несохранённых правках переключение будет остановлено"),B([this](){return SelectedCountry()>=0&&Editable();}))];
        return SNew(SHorizontalBox)
           +SHorizontalBox::Slot().FillWidth(.31f).Padding(1)[Frame(Left)]
           +SHorizontalBox::Slot().FillWidth(.43f).Padding(1)[Frame(Center,Ink,FMargin(2))]
           +SHorizontalBox::Slot().FillWidth(.26f).Padding(1)[Frame(SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Specs,SVerticalBox)])];
    }
    void RefreshCards(bool RevealSelection=false){
      if(!Cards)return;Cards->ClearChildren();TArray<int32> Ids;
      int Exact=INDEX_NONE;const bool bID=FCCatalogPreview::Number(Query,Exact);
      for(const auto& KV:Table){
        const auto& C=KV.Value;
        if(!FCWorkshopFacts::VisibleForGroup(C.Id,Browse))continue;
        if(Role>=0&&ClassOf(C)!=Role)continue;
        if(!Query.IsEmpty()&&(bID?C.Id!=Exact:!C.Label.Contains(Query)&&!C.Role.Contains(Query)))continue;
        Ids.Add(C.Id);
      }
      Ids.Sort([this](int A,int D){
        const auto& X=Table.FindChecked(A);const auto& Y=Table.FindChecked(D);
        if(Sort==1){const auto C=X.Label.Compare(Y.Label,ESearchCase::IgnoreCase);if(C)return C<0;}
        if(Sort==2&&X.Price!=Y.Price)return X.Price<Y.Price;
        if(Sort==3&&X.Stock!=Y.Stock)return X.Stock>Y.Stock;
        if(Sort==0&&ClassOf(X)!=ClassOf(Y))return ClassOf(X)<ClassOf(Y);
        return A<D;
      });
      Hits=Ids.Num();Page=FMath::Clamp(Page,0,FMath::Max(0,(Hits-1)/PageSize));
      const int Index=Ids.IndexOfByKey(Sel);
      if(RevealSelection&&Index>=0)Page=Index/PageSize;
      if(Hits&&(Index<0||Index/PageSize!=Page)){Sel=Ids[Page*PageSize];RefreshSpecs();}
      if(!Hits){Sel=INDEX_NONE;RefreshSpecs();Cards->AddSlot()[Label(Problem.IsEmpty()?TEXT("Нет совпадений. Измени фильтры."):Problem,Gold)];return;}
      for(int I=Page*PageSize;I<FMath::Min(Hits,(Page+1)*PageSize);++I){
        const int Id=Ids[I];Cards->AddSlot()[Tile(Table.FindChecked(Id),INDEX_NONE,false)];
      }
    }
    void RefreshSpecs(){
      if(!Specs)return; Specs->ClearChildren();
      Specs->AddSlot().AutoHeight()[Label(TEXT("ДОСЬЕ  /  ИГРОВЫЕ ПОКАЗАТЕЛИ"),Green,9,true)];
      const auto* C=Find(Sel);if(!C){Specs->AddSlot().AutoHeight().Padding(2,8)[Label(TEXT("Выбери карточку в каталоге."),Muted)];return;}
      const auto* P=Find(Compare);
      auto Column=[this](const Card* CardInfo,bool Pinned)->TSharedRef<SWidget>{
          const auto& X=*CardInfo;const auto* F=FCCombatCatalog::Find(X.Id);const int32 G=Country(X);
          auto V=SNew(SVerticalBox);
          auto Add=[&](FString A,FString Value){V->AddSlot().AutoHeight().Padding(0,2)[SNew(SHorizontalBox)
              +SHorizontalBox::Slot().FillWidth(1)[Label(A,Muted,9)]
              +SHorizontalBox::Slot().AutoWidth()[Label(Value,White,10,true)]];};
          auto Name=Label(X.Label,White,12,true);Name->SetAutoWrapText(true);
          V->AddSlot().AutoHeight()[Name];
          V->AddSlot().AutoHeight().Padding(0,3)[Label((X.Id==336?FString(TEXT("Общий штаб")):FCRustRosterLabels::Name(G).ToString())+TEXT("   /   ")+X.Role,Green,9)];
          if(FCExpanded::Added(X.Id)){
              V->AddSlot().AutoHeight().Padding(0,2)[Label(TEXT("ВАРИАНТ КАРТОЧКИ  /  ОБЩАЯ МОДЕЛЬ"),Gold,8,true)];
              auto Source=Label(SharedSource(X),Muted,9);Source->SetAutoWrapText(true);
              V->AddSlot().AutoHeight().Padding(0,0,0,4)[Source];
          }
          if(!HasModelPackage(X))V->AddSlot().AutoHeight()[Label(TEXT("Пакет модели не найден"),Gold,9,true)];
          Add(TEXT("Цена в матче"),FString::FromInt(X.Price));Add(TEXT("Запас"),FString::FromInt(X.Stock));
          if(X.Local!=48)Add(TEXT("Очки колоды"),FString::FromInt(FCMenu::CardPoints(X.Local)));
          if(F){Add(TEXT("Прочность"),FString::Printf(TEXT("%.0f"),F->MaxHP));Add(TEXT("Защита"),FString::Printf(TEXT("%.0f%%"),F->ArmorPct));
              Add(TEXT("Игровые действия"),FString::FromInt(static_cast<int32>(F->SlotCount)));
          }
          if(Pinned)V->AddSlot().AutoHeight()[Action(TEXT("Снять сравнение"),[this](){Compare=INDEX_NONE;RefreshSpecs();})];
          return Frame(V,Soft);
      };
      Specs->AddSlot().AutoHeight().Padding(0,4)[Column(C,false)];
      if(P&&P->Id!=C->Id){
          Specs->AddSlot().AutoHeight().Padding(0,5)[Label(TEXT("СРАВНИТЬ С ЗАКРЕПЛЁННОЙ"),Gold,9,true)];
          Specs->AddSlot().AutoHeight()[Column(P,true)];
      }else{
          Specs->AddSlot().AutoHeight()[Action(P?TEXT("Снять сравнение"):TEXT("Закрепить для сравнения"),[this](){Compare=Compare==Sel?INDEX_NONE:Sel;RefreshSpecs();},
              TEXT("Закрепи карточку и выбери другую, чтобы сравнить"))];
          if(P)Specs->AddSlot().AutoHeight().Padding(1,5)[Label(TEXT("Теперь выбери другую карточку."),Muted,9)];
      }
    }
    TSharedRef<SWidget> Deck(){
        auto SlotBar=SNew(SHorizontalBox);
        SlotBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(3,0)[Label(TEXT("СЛОТ АРМИИ"),Muted,9,true)];
        for(int I=0;I<FCMenu::Slots;++I)SlotBar->AddSlot().AutoWidth()[Action(FString::FromInt(I+1),[this,I](){if(H.Slot)H.Slot(I);ChosenRow=INDEX_NONE;Sync();},
          TEXT("Переключить колоду этой армии"),B([this](){return Editable();}),B([this,I](){return E->Slot==I;}))];
        SlotBar->AddSlot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center)[SNew(STextBlock).ColorAndOpacity(Green).Text_Lambda([this](){return T(FString::Printf(TEXT("%d / 40 карт     •     %d / 60 очков"),static_cast<int>(E->Draft.size()),FCMenu::GetDeckPoints(E->Draft)));})];
        auto D=SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight()[SlotBar]
         +SVerticalBox::Slot().AutoHeight().Padding(3,4)[Label(TEXT("Первые шесть номеров входят в стартовый состав. Свободные ячейки общие для всех категорий: нажми +, чтобы подобрать карту."),Muted,9)]
         +SVerticalBox::Slot().FillHeight(1.f)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.77f).Padding(0,0,6,0)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Rows,SVerticalBox)]]
            +SHorizontalBox::Slot().FillWidth(.23f)[Frame(SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Brief,SVerticalBox)],Surface,FMargin(11))]];
        auto Root=Frame(D);Root->SetTag(FName(TEXT("FCWorkshopDeckRoot")));return Root;
    }
    void BrowseRole(int R){Browse=E->Group;Role=R;Mode=0;Page=0;Query.Reset();if(Search)Search->SetText(FText::GetEmpty());RefreshCards();}
    void RefreshBrief(){
        if(!Brief)return;Brief->ClearChildren();
        const int I=DraftIndex(),N=static_cast<int>(E->Draft.size()),Points=FCMenu::GetDeckPoints(E->Draft);
        Brief->AddSlot().AutoHeight()[Label(TEXT("ШТАБ   /   СОСТАВ КОЛОДЫ"),Green,10,true)];
        Brief->AddSlot().AutoHeight().Padding(0,8,0,3)[SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(26).HeightOverride(16)[SNew(SFlag,E->Group)]]
          +SHorizontalBox::Slot().AutoWidth().Padding(7,0)[Label(FCRustRosterLabels::Name(E->Group).ToString(),White,15,true)]];
        Brief->AddSlot().AutoHeight().Padding(0,0,0,7)[Label(FString::Printf(TEXT("Слот %d   /   %d карт   /   %d свободно"),E->Slot+1,N,40-N),Muted,10)];
        auto Meter=SNew(SHorizontalBox);for(int J=0;J<12;++J){Meter->AddSlot().FillWidth(1).Padding(0,0,2,0)[SNew(SBox).HeightOverride(5)[Frame(SNullWidget::NullWidget,J*5<Points?Gold:LineColor,FMargin(0))]];}
        Brief->AddSlot().AutoHeight()[Meter];
        Brief->AddSlot().AutoHeight().Padding(0,4,0,14)[Label(FString::Printf(TEXT("Очки активации   %d / %d"),Points,FCMenu::DeckPointLimit),Gold,10,true)];
        if(!Problem.IsEmpty()){auto Error=Label(Problem,Gold,10,true);Error->SetAutoWrapText(true);Brief->AddSlot().AutoHeight()[Error];return;}
        if(I<0)return;
        const auto* C=Find(FCDeckWorkshopRules::GlobalId(E->Group,E->Draft[I]));if(!C)return;const int R=ClassOf(*C);
        Brief->AddSlot().AutoHeight()[Label(I<FCMenu::StandardOpeningSize?TEXT("ВЫБРАНО  /  СТАРТОВЫЙ СОСТАВ"):TEXT("ВЫБРАНО  /  РЕЗЕРВ"),RoleColors[R],9,true)];
        Brief->AddSlot().AutoHeight().Padding(0,5)[Frame(ModelArt(*C,105.f),ArtBack,FMargin(4))];
        auto Title=Label(C->Label,White,14,true);Title->SetAutoWrapText(true);
        Brief->AddSlot().AutoHeight()[Title];
        Brief->AddSlot().AutoHeight().Padding(0,3)[Label(FString::Printf(TEXT("№ %02d    /    %s"),I+1,Roles[R]),RoleColors[R],10,true)];
        if(FCExpanded::Added(C->Id)){auto Source=Label(SharedSource(*C),Muted,9);Source->SetAutoWrapText(true);Brief->AddSlot().AutoHeight()[Source];}
        if(!HasModelPackage(*C))Brief->AddSlot().AutoHeight()[Label(TEXT("Пакет модели не найден"),Gold,9,true)];
        Brief->AddSlot().AutoHeight()[Label(FString::Printf(TEXT("Цена %d    •    Запас ×%d    •    %d очк."),C->Price,C->Stock,FCMenu::CardPoints(C->Local)),Muted,10)];
        Brief->AddSlot().AutoHeight().Padding(0,15,0,4)[Label(TEXT("СТАРТОВАЯ ШЕСТЁРКА"),Green,9,true)];
        for(int J=0;J<FMath::Min(N,int(FCMenu::StandardOpeningSize));++J){
            auto* CardInfo=Find(FCDeckWorkshopRules::GlobalId(E->Group,E->Draft[J]));if(!CardInfo)continue;
            auto L=Label(FString::Printf(TEXT("%02d   %s"),J+1,*CardInfo->Label),I==J?White:Muted,9,I==J);L->SetOverflowPolicy(ETextOverflowPolicy::Ellipsis);
            Brief->AddSlot().AutoHeight().Padding(0,2)[L];
        }
    }
    int DraftIndex()const{
        auto It=std::find(E->Draft.begin(),E->Draft.end(),ChosenRow);return It==E->Draft.end()?-1:static_cast<int>(It-E->Draft.begin());
    }
    void RefreshDeck(){
      if(!Rows)return;Rows->ClearChildren();
      const int Count=static_cast<int>(E->Draft.size());
      int Used[8]={},Free[8]={};for(const int Local:E->Draft){const auto* C=Find(FCDeckWorkshopRules::GlobalId(E->Group,Local));if(C){int R=ClassOf(*C);if(R>=0&&R<8)++Used[R];}}
      // Show *exactly* the shared spare capacity, not eight fictitious per-role quotas.
      // Choose the shortest row for each illustrative hole; a slot can always be used by another role.
      for(int J=Count;J<40;++J){int Min=0;for(int R=1;R<8;++R)if(Used[R]+Free[R]<Used[Min]+Free[Min])Min=R;++Free[Min];}
      for(int R=0;R<8;++R){
        auto Grid=SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4,4));int Stock=0;
        for(int I=0;I<Count;++I){const int Local=E->Draft[I];const auto* C=Find(FCDeckWorkshopRules::GlobalId(E->Group,Local));
            if(!C||ClassOf(*C)!=R)continue;Stock+=C->Stock;Grid->AddSlot()[Tile(*C,I,true)];}
        for(int J=0;J<Free[R];++J){
            Grid->AddSlot()[SNew(SBox).WidthOverride(146).HeightOverride(80)
              [SNew(SButton).HAlign(HAlign_Fill).VAlign(VAlign_Fill).ContentPadding(0)
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                .OnClicked_Lambda([this,R](){BrowseRole(R);return FReply::Handled();}).ToolTipText(T(TEXT("Подобрать карту этой категории; ячейки общие для всей колоды")))
                [Frame(SNew(SBorder).Padding(1).HAlign(HAlign_Center).VAlign(VAlign_Center).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink)
                   [SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Label(TEXT("+"),Muted,16)]
                    +SVerticalBox::Slot().AutoHeight()[Label(TEXT("СВОБОДНО"),Muted,8)]],LineColor,FMargin(1))]]];
        }
        auto Legend=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Label(FString::Printf(TEXT("СЕКЦИЯ %02d   /   %s"),R+1,RoleKeys[R]),RoleColors[R],8,true)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,2)[Label(Roles[R],White,12,true)]
            +SVerticalBox::Slot().AutoHeight()[Label(FString::Printf(TEXT("Карт: %d   •   ×%d"),Used[R],Stock),Muted,9)];
        Rows->AddSlot().AutoHeight().Padding(0,2)[Frame(SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(128)
            [SNew(SButton).HAlign(HAlign_Left).ContentPadding(FMargin(5,3)).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
              .OnClicked_Lambda([this,R](){BrowseRole(R);return FReply::Handled();}).ToolTipText(T(TEXT("Посмотреть категорию в арсенале")))[Legend]]]
          +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Grid],Ink,FMargin(4))];
      }
      RefreshBrief();
    }
    TSharedRef<SWidget> Foot(){
        auto Changes=SNew(SHorizontalBox);
        Changes->AddSlot().AutoWidth()[Action(TEXT("В арсенал"),[this](){if(DraftIndex()<0)return;Browse=E->Group;Role=-1;Query.Reset();if(Search)Search->SetText(FText::GetEmpty());Sel=FCDeckWorkshopRules::GlobalId(E->Group,ChosenRow);Page=0;Mode=0;RefreshCards(true);RefreshSpecs();},TEXT("Показать выбранную карту"),B([this](){return DraftIndex()>=0;}))];
        for(int D:{-1,1})Changes->AddSlot().AutoWidth()[Action(D<0?TEXT("← Раньше"):TEXT("Позже →"),[this,D](){if(Editable()&&E->Move(DraftIndex(),D))Sync();},TEXT("Изменить порядок в колоде"),B([this,D](){const int I=DraftIndex();return Editable()&&I>=0&&I+D>=0&&I+D<static_cast<int>(E->Draft.size());}))];
        Changes->AddSlot().AutoWidth()[Action(TEXT("Убрать"),[this](){if(Editable()&&E->Remove(DraftIndex())){ChosenRow=-1;Sync();}},TEXT("Убрать выбранную карту из черновика"),B([this](){return Editable()&&DraftIndex()>=0;}))];
        return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()
        [SNew(SHorizontalBox)
         +SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[SNew(SBox).Visibility_Lambda([this](){return Mode==1?EVisibility::Visible:EVisibility::Collapsed;})[Changes]]
         +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("Отменить правки"),[this](){if(H.Undo)H.Undo();ChosenRow=-1;Sync();},TEXT("Восстановить последнюю сохранённую колоду"),B([this](){return Editable()&&E->Dirty();}))]
         +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("Сохранить и выбрать"),[this](){if(Editable()&&FCMenu::Validate(E->Draft)==FCMenu::Reject::None&&H.Save){H.Save();Sync();}},TEXT("Сохранить колоду в профиль и выбрать для матча"),B([this](){return Editable()&&FCMenu::Validate(E->Draft)==FCMenu::Reject::None;}))]]
        +SVerticalBox::Slot().AutoHeight().Padding(4,1)[SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Gold).Font(FCoreStyle::GetDefaultFontStyle("Regular",9)).Text_Lambda([this](){
            FText Note=H.Notice?H.Notice():FText::GetEmpty();FString S=Note.ToString();
            if(E->Dirty()){if(!S.IsEmpty())S+=TEXT("   •   ");S+=TEXT("Есть несохранённые правки");}
            if(E->Draft.size()<6)S+=TEXT("   •   Для сохранения нужно минимум 6 карт.");
            if(FCMenu::Validate(E->Draft)==FCMenu::Reject::Composition)S+=TEXT("   •   Нужна карта основного состава.");
            return T(S);})];
    }
};
}
TSharedRef<SWidget> MakeFCDeckWorkshop(FCMenu::Editor& Editor,TFunction<void(int32)> ChangeGroup,TFunction<void(int32)> ChangeSlot,
      TFunction<void()> Save,TFunction<void()> Undo,TFunction<bool()> CanEdit,TFunction<FText()> Notice,TSharedPtr<SEditableTextBox>* OutSearch)
{
    FCWorkshopUI::Hooks H{MoveTemp(ChangeGroup),MoveTemp(ChangeSlot),MoveTemp(Save),MoveTemp(Undo),MoveTemp(CanEdit),MoveTemp(Notice)};
    return SNew(FCWorkshopUI::SWorkshop,&Editor,MoveTemp(H),OutSearch);
}
