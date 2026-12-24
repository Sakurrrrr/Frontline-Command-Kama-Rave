// Included inside the local session namespace. No live actor bindings.
struct FLocalDebrief
{
    struct FRow { FText Label, Side, Stat, Score; FLinearColor Stripe; };
    FRow Rows[2];
    FText Title, Reason, Context, Duration, StatHeading, ScoreHeading;
    FLinearColor Accent = FLinearColor::FromSRGBColor(FColor(243,197,110));
    bool bReplay=false, bHQ=false;
};

FLocalDebrief CaptureDebrief(AFCLocalNavigationController* PC, const UFCObjectiveLoopComponent* Loop,
                              EFCObjectiveSide Winner, EFCObjectiveFinish Reason)
{
    FLocalDebrief D;
    D.Reason=Reason==EFCObjectiveFinish::TimeLimit?LOCTEXT("Time","Время вышло"):
        Reason==EFCObjectiveFinish::ScoreGoal?LOCTEXT("FinalGoal","Достигнут лимит очков"):LOCTEXT("End","Матч завершён");
    D.Title=Winner==EFCObjectiveSide::None?LOCTEXT("Draw","Ничья"):
        Winner==EFCObjectiveSide::Amber?LOCTEXT("Amber","Победа янтарной стороны"):LOCTEXT("Teal","Победа бирюзовой стороны");
    auto& A=D.Rows[0];
    auto& T=D.Rows[1];
    A.Label=LOCTEXT("FinalAmber","Янтарные");
    T.Label=LOCTEXT("FinalTeal","Бирюзовые");
    A.Stripe=FLinearColor::FromSRGBColor(FColor(240,178,78));
    T.Stripe=FLinearColor::FromSRGBColor(FColor(80,204,194));
    if(Loop && Loop->FinishedSeconds()>0)
    {
        const int32 Seconds=Loop->FinishedSeconds();
        D.Duration=FText::Format(LOCTEXT("FinalDuration","Время   {0}"),
            FText::FromString(FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60)));
        D.ScoreHeading=LOCTEXT("FinalPoints","Очки");
        A.Score=FText::AsNumber(Loop->GetAmberScore());
        T.Score=FText::AsNumber(Loop->GetTealScore());
        int32 Left=0, Right=0;
        if(Loop->TryFinalOwnership(Left,Right)) D.StatHeading=LOCTEXT("FinalOwned","Зоны на финише");
        else if(Loop->TryFinalLosses(Left,Right)) D.StatHeading=LOCTEXT("FinalLost","Потери, ед.");
        if(!D.StatHeading.IsEmpty())
        {
            A.Stat=FText::AsNumber(Left);
            T.Stat=FText::AsNumber(Right);
        }
    }
    const auto* Session=UFCMatchSession::Find(PC);
    D.bHQ=Session && FPackageName::DoesPackageExist(UnrealString(FCMatch::HQ));
    const auto* C=Session?Session->GetActive():nullptr;
    if(C && FCMatch::Valid(*C))
    {
        D.Context=MatchDebriefContext(*C);
        D.bReplay=C->Map!=FCMatch::World::PortVillage &&
            FPackageName::DoesPackageExist(UnrealString(FCMatch::Worlds[FCMatch::Index(C->Map)].Package));
        const bool bAmber=C->Human==FCMatch::Side::Amber;
        if(!bAmber) Swap(A,T);
        A.Side=A.Label;
        T.Side=T.Label;
        A.Label=FText::Format(LOCTEXT("FinalYou","Вы   /   {0}"),FCRustRosterLabels::Name(C->DeckGroup));
        T.Label=FText::Format(LOCTEXT("FinalBot","ИИ   /   {0}"),FCRustRosterLabels::Name(FCMatch::RivalGroup(*C)));
        if(Winner!=EFCObjectiveSide::None)
        {
            const bool bWon=Winner==(bAmber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal);
            D.Title=bWon?LOCTEXT("RustResultWin","Победа"):LOCTEXT("RustResultLoss","Поражение");
            D.Accent=FLinearColor::FromSRGBColor(bWon?FColor(181,226,122):FColor(255,137,116));
        }
    }
    else
    {
        const FString Package=PC->GetWorld()->GetOutermost()->GetName();
        for(const auto& Spec:FCMatch::Worlds)
            if(UnrealString(Spec.Package)==Package)
                if(const auto Map=FCMatch::WorldFromId(Spec.Id)) D.Context=DebriefMapTitle(*Map);
        if(Loop && Loop->GetParityOptions())
        {
            const FText Mode=Loop->IsParityDestruction()?LOCTEXT("DebriefDestruction","Уничтожение"):LOCTEXT("DebriefCapture","Захват");
            D.Context=D.Context.IsEmpty()?Mode:FText::Format(LOCTEXT("FinalPartial","{0}   /   {1}"),D.Context,Mode);
        }
    }
    return D;
}

TSharedRef<SWidget> MakeLocalDebrief(const FLocalDebrief& D, FOnClicked Replay, FOnClicked HQ, TSharedRef<SWidget> NoticeLine)
{
    const auto* White=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    const auto Ink=FLinearColor::FromSRGBColor(FColor(238,244,235));
    const auto Muted=FLinearColor::FromSRGBColor(FColor(169,189,180));
    const auto Panel=FLinearColor::FromSRGBColor(FColor(19,31,32));
    const auto Band=FLinearColor::FromSRGBColor(FColor(35,51,51));
    auto Cell=[](FText Text,int32 Size,float W,float H,FLinearColor Color,EHorizontalAlignment Align=HAlign_Left)->TSharedRef<SWidget>
    {
        return SNew(SBox).WidthOverride(W).HeightOverride(H)
        [ SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(Align)
          [ SNew(STextBlock).Text(Text).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),Size)).ColorAndOpacity(Color) ] ];
    };
    auto Pair=[&](FText L,FText R,int32 Size,float Height,FLinearColor Tint,float Width)->TSharedRef<SWidget>
    {
        return SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Cell(L,Size,Width,Height,Tint)]
            +SHorizontalBox::Slot().AutoWidth().Padding(16,0,0,0)[Cell(R,13,784-Width,Height,Muted,HAlign_Right)];
    };
    auto Row=[&](const FLocalDebrief::FRow& V)->TSharedRef<SWidget>
    {
        return SNew(SBorder).BorderImage(White).BorderBackgroundColor(Band).Padding(0)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(5)[SNew(SBorder).Padding(0).BorderImage(White).BorderBackgroundColor(V.Stripe)]]
            +SHorizontalBox::Slot().AutoWidth().Padding(15,0,0,0)[Cell(V.Label,17,252,72,Ink)]
            +SHorizontalBox::Slot().AutoWidth()[Cell(V.Side,13,148,72,V.Stripe)]
            +SHorizontalBox::Slot().AutoWidth()[Cell(V.Stat,17,180,72,Ink,HAlign_Right)]
            +SHorizontalBox::Slot().AutoWidth().Padding(16,0,0,0)[Cell(V.Score,23,164,72,Ink,HAlign_Right)]
        ];
    };
    static const FButtonStyle Flat=FButtonStyle()
        .SetNormal(FSlateColorBrush(FLinearColor::White))
        .SetHovered(FSlateColorBrush(FLinearColor(1.25f,1.25f,1.25f)))
        .SetPressed(FSlateColorBrush(FLinearColor(0.8f,0.8f,0.8f)))
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    auto Action=[&](bool Enabled,FText Label,FOnClicked Click,bool Primary)->TSharedRef<SWidget>
    {
        return SNew(SButton).ButtonStyle(&Flat).Visibility(Enabled?EVisibility::Visible:EVisibility::Collapsed)
            .ButtonColorAndOpacity(Primary?FLinearColor::FromSRGBColor(FColor(181,226,122)):FLinearColor::FromSRGBColor(FColor(53,76,76)))
            .ContentPadding(0).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(Click)
            [Cell(Label,14,208,46,Primary?Panel:Ink,HAlign_Center)];
    };
    return SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.003f,0.008f,0.009f,0.76f)).Padding(16)
    [ SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
      [ SNew(SBox).WidthOverride(864)
        [ SNew(SBorder).BorderImage(White).BorderBackgroundColor(Panel).Padding(0)
          [ SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(4)[SNew(SBorder).Padding(0).BorderImage(White).BorderBackgroundColor(D.Accent)]]
            +SVerticalBox::Slot().AutoHeight().Padding(32,20,32,0)[Pair(LOCTEXT("FinalReport","ИТОГИ МАТЧА"),FText::FromString(TEXT("FRONTLINE COMMAND   /   KAMA RAVE")),13,28,Muted,312)]
            +SVerticalBox::Slot().AutoHeight().Padding(32,0)[Pair(D.Title,D.Reason,34,72,D.Accent,510)]
            +SVerticalBox::Slot().AutoHeight().Padding(32,0)[Pair(D.Context,D.Duration,14,40,Ink,610)]
            +SVerticalBox::Slot().AutoHeight().Padding(52,16,52,0)
            [ SNew(SHorizontalBox)
              +SHorizontalBox::Slot().AutoWidth()[Cell(LOCTEXT("FinalSide","Сторона"),12,400,34,Muted)]
              +SHorizontalBox::Slot().AutoWidth()[Cell(D.StatHeading,12,180,34,Muted,HAlign_Right)]
              +SHorizontalBox::Slot().AutoWidth()[Cell(D.ScoreHeading,12,180,34,Muted,HAlign_Right)] ]
            +SVerticalBox::Slot().AutoHeight().Padding(32,0)[Row(D.Rows[0])]
            +SVerticalBox::Slot().AutoHeight().Padding(32,6,32,0)[Row(D.Rows[1])]
            +SVerticalBox::Slot().AutoHeight().Padding(32,24,32,0)
            [ SNew(SHorizontalBox)
              +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[NoticeLine]
              +SHorizontalBox::Slot().AutoWidth()[Action(D.bReplay,LOCTEXT("FinalReplay","Ещё бой"),Replay,true)]
              +SHorizontalBox::Slot().AutoWidth().Padding(12,0,0,0)[Action(D.bHQ,LOCTEXT("ResultReturnHQ","В штаб [Enter]"),HQ,!D.bReplay)] ]
            +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(28)]
          ] ] ] ] ;
}
