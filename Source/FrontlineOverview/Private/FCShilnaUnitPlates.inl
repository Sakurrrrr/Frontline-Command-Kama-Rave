#include "FCShilnaUnitPlates.h"
#include "CoreGlobals.h"
#include "Containers/StringConv.h"

namespace
{
    const TCHAR* ShilnaUnitPlateStatus(const AFCFullPortUnit& Unit)
    {
        if(Unit.GetSide()==EFCFullPortSide::Opponent)return TEXT("\u041F\u0420\u041E\u0422\u0418\u0412\u041D\u0418\u041A");
        if(Unit.IsMovementBlocked())return TEXT("\u0421\u0412\u041E\u0419  /  \u0417\u0410\u0411\u041B\u041E\u041A\u0418\u0420\u041E\u0412\u0410\u041D");
        if(Unit.HasMoveOrder())return TEXT("\u0421\u0412\u041E\u0419  /  \u0412 \u041F\u0423\u0422\u0418");
        return TEXT("\u0421\u0412\u041E\u0419");
    }
    void DrawUnitPlateIcon(AHUD* HUD,const AFCFullPortUnit& U,float X,float Y,FLinearColor Ink)
    {
        const auto Line=[&](float A,float B,float C,float D){HUD->DrawLine(X+A,Y+B,X+C,Y+D,Ink,1.15f);};
        Line(0,0,20,0);Line(20,0,20,14);Line(20,14,0,14);Line(0,14,0,0);
        const int32 Local=U.GetBoardCardId();
        if(Local==48){Line(7,11,7,3);Line(7,3,14,3);Line(7,7,14,3);return;}
        const int32 Kind=Local<0?static_cast<int32>(U.GetRole()):Local==49?0:Local==60?3:Local==63?5:(Local%24)/3;
        switch(Kind)
        {
        case 0: Line(4,11,16,3);break;
        case 1: Line(4,3,16,11);Line(4,11,16,3);break;
        case 2: Line(6,4,14,4);Line(14,4,16,7);Line(16,7,14,10);Line(14,10,6,10);Line(6,10,4,7);Line(4,7,6,4);break;
        case 3: case 4: Line(4,7,16,7);Line(10,3,10,11);break;
        case 5: Line(4,10,16,10);Line(6,8,6,4);Line(6,4,14,4);Line(14,4,14,8);break;
        default: Line(4,10,10,4);Line(10,4,16,10);break;
        }
    }
}

bool UFCFullPortRosterComponent::UsesShilnaUnitPlates(const APlayerController* PC) const
{
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    return bScenarioActive&&bShilnaHomesActive&&PC&&PC->IsLocalController()&&GetNetMode()==NM_Standalone&&
        Game&&Game->UsesSelectedParity();
}

void UFCFullPortRosterComponent::DrawShilnaUnitPlates(AHUD* HUD,APlayerController* PC,int32 W,int32 H,
    bool bPlayerAmber,const FCOverviewMap::Rect* Reserved,int32 ReservedCount) const
{
    if(!UsesShilnaUnitPlates(PC)||PC->IsInputKeyDown(EKeys::H)||W<220||H<160)return;
    ShilnaUnitPlateView=PC;
    ShilnaUnitPlateFrame=GFrameCounter;
    ShilnaUnitPlateWidth=W;ShilnaUnitPlateHeight=H;
    struct FCandidate
    {
        AFCFullPortUnit* Unit;
        FVector2D Pin;
        FCShilnaUnitPlates::Priority Sort;
    };
    TArray<FCandidate,TInlineAllocator<48>> Candidates;
    FVector Eye;FRotator ViewAngle;PC->GetPlayerViewPoint(Eye,ViewAngle);
    const FVector Look=ViewAngle.Vector();
    for(AFCFullPortUnit* Unit:Units)
    {
        FVector2D P;
        // ProjectUnit uses the same visibility predicate as the minimap: actor-hidden or seated never draws.
        if(!ProjectUnit(PC,Unit,P)||(Unit->HasCombatStats()&&Unit->GetCombatHP()<=0))continue;
        const double Depth=FVector::DotProduct(Unit->GetSelectionAnchor()-Eye,Look);
        if(!FMath::IsFinite(Depth)||Depth<=0.)continue;
        const bool Friendly=Unit->GetSide()==EFCFullPortSide::Player;
        Candidates.Add({Unit,P,{Friendly&&Selected.Contains(Unit->GetUnitId()),Friendly,Depth,Unit->GetUnitId()}});
    }
    Candidates.Sort([](const FCandidate& A,const FCandidate& B){return FCShilnaUnitPlates::Before(A.Sort,B.Sort);});
    TArray<FCOverviewMap::Rect,TInlineAllocator<96>> Used;
    if(ReservedCount>0)Used.Append(Reserved,ReservedCount);
    float MouseX=0.f,MouseY=0.f;
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const bool bAllowAttackHint=Game&&Game->CanRunShilnaCombat()&&CanAcceptLocalOrders()&&!Selected.IsEmpty()&&PC->GetMousePosition(MouseX,MouseY);
    for(const FCandidate& C:Candidates)
    {
        if(ShilnaUnitPlateHits.Num()>=FCShilnaUnitPlates::MaxDrawn)break;
        const auto& U=*C.Unit;
        FString Name;
        if(const auto* Card=FCShilnaUnitPlates::FindCard(U.GetBoardCardGroup(),U.GetBoardCardId()))
        {
            const FUTF8ToTCHAR Label(Card->Name.data(),static_cast<int32>(Card->Name.size()));
            Name=FString(Label.Length(),Label.Get());
        }
        else Name=RoleName(U.GetRole());
        if(U.IsFieldDepot())Name=TEXT("FOB • Снабжение");
        else if(U.GetBoardCardId()==48)Name=TEXT("КШМ");
        if(Name.Len()>28)Name=Name.Left(27)+TEXT("\u2026");
        const TCHAR* State=ShilnaUnitPlateStatus(U);
        const TCHAR* AttackHint=TEXT("\u041F\u041A\u041C  /  \u0410\u0422\u0410\u041A\u0410");
        const bool bLive=U.HasCombatStats()&&U.GetMaxCombatHP()>0;
        const bool bCouldAttack=bAllowAttackHint&&bLive&&!C.Sort.Friendly;
        const FString Health=bLive?FString::Printf(TEXT("%d/%d"),U.GetCombatHP(),U.GetMaxCombatHP()):FString();
        constexpr float NameScale=.85f, StateScale=.65f;
        float NameW=0.f,NameH=0.f,StateW=0.f,StateH=0.f;
        HUD->GetTextSize(Name,NameW,NameH,nullptr,NameScale);
        if(NameW>154.f)
        {
            const int32 Count=FMath::Clamp(FMath::FloorToInt(Name.Len()*150.f/NameW),1,Name.Len());
            Name=Name.Left(Count)+TEXT("\u2026");
            HUD->GetTextSize(Name,NameW,NameH,nullptr,NameScale);
        }
        HUD->GetTextSize(State,StateW,StateH,nullptr,StateScale);
        if(NameW<=0.f||NameH<=0.f||StateH<=0.f)continue;
        float HWW=0.f,HH=0.f,HintW=0.f,HintH=0.f;
        if(bLive)HUD->GetTextSize(Health,HWW,HH,nullptr,StateScale);
        if(bCouldAttack)HUD->GetTextSize(AttackHint,HintW,HintH,nullptr,StateScale);
        const float Secondary=FMath::Max(StateW,HintW)+(bLive?HWW+8.f:0.f);
        const double Width=FMath::Max(88.f,FMath::Max(NameW,Secondary)+39.f);
        const double Height=FMath::Max(26.f,NameH+FMath::Max(StateH,FMath::Max(HH,HintH))+(bLive?8.f:6.f));
        const auto Box=FCShilnaUnitPlates::Place(W,H,C.Pin.X,C.Pin.Y,Width,Height,
            std::span<const FCOverviewMap::Rect>(Used.GetData(),Used.Num()));
        if(!Box)continue;
        const float L=static_cast<float>(Box->x),T=static_cast<float>(Box->y),
            SW=static_cast<float>(Box->w),SH=static_cast<float>(Box->h);
        const bool Amber=C.Sort.Friendly==bPlayerAmber;
        const FLinearColor Team=Amber?FLinearColor(1.f,.62f,.35f,1.f):FLinearColor(.36f,.93f,.89f,1.f);
        const FLinearColor Edge(C.Sort.Selected?.80f*Team.R+.20f:Team.R,
            C.Sort.Selected?.80f*Team.G+.20f:Team.G,C.Sort.Selected?.80f*Team.B+.20f:Team.B,
            C.Sort.Selected?.98f:.69f);
        const float PX=static_cast<float>(C.Pin.X),PY=static_cast<float>(C.Pin.Y);
        HUD->DrawLine(PX,PY,FMath::Clamp(PX,L,L+SW),FMath::Clamp(PY,T,T+SH),Edge,.9f);
        HUD->DrawRect(FLinearColor(.012f,.026f,.034f,.93f),L,T,SW,SH);
        HUD->DrawRect(FLinearColor(.15f*Team.R,.15f*Team.G,.15f*Team.B,.54f),L+2.f,T+1.f,29.f,SH-2.f);
        HUD->DrawRect(Edge,L,T,C.Sort.Selected?3.f:2.f,SH);
        HUD->DrawRect(Edge,L,T,SW,C.Sort.Selected?2.f:1.f);
        DrawUnitPlateIcon(HUD,U,L+6.f,T+(SH-14.f)*.5f,Team);
        HUD->DrawText(Name,FLinearColor(.96f,.97f,.92f,1.f),L+34.f,T+2.f,nullptr,NameScale);
        const bool bAttackHover=bCouldAttack&&FCShilnaUnitPlates::ClickInside(*Box,MouseX,MouseY);
        HUD->DrawText(bAttackHover?AttackHint:State,FLinearColor(Team.R,Team.G,Team.B,.94f),L+34.f,T+3.f+NameH,nullptr,StateScale);
        if(bLive)
        {
            HUD->DrawText(Health,FLinearColor(.92f,.97f,.92f,1.f),L+SW-5.f-HWW,T+3.f+NameH,nullptr,StateScale);
            const float Fraction=static_cast<float>(FCShilnaUnitPlates::HealthFraction(U.GetCombatHP(),U.GetMaxCombatHP()));
            HUD->DrawRect(FLinearColor(.14f,.20f,.22f,.90f),L+3.f,T+SH-3.f,SW-5.f,2.f);
            if(Fraction>0.f)HUD->DrawRect(Team,L+3.f,T+SH-3.f,(SW-5.f)*Fraction,2.f);
        }
        Used.Add(*Box);
        FShilnaUnitPlateHit Hit;
        Hit.Unit=C.Unit;
        Hit.TopLeft={Box->x,Box->y};Hit.Size={Box->w,Box->h};
#if !UE_BUILD_SHIPPING
        Hit.DrawnHealth=Health; // Exact formatted string passed to DrawText above, not a reread getter.
#endif
        ShilnaUnitPlateHits.Add(MoveTemp(Hit));
    }
    DrawShilnaAttackNotice(HUD,W,H,Used.GetData(),Used.Num());
}

bool UFCFullPortRosterComponent::ShilnaUnitPlateCacheCurrent(const APlayerController* PC) const
{
    if(!UsesShilnaUnitPlates(PC)||PC->IsInputKeyDown(EKeys::H)||ShilnaUnitPlateView.Get()!=PC)return false;
    int32 W=0,H=0;PC->GetViewportSize(W,H);
    return FCShilnaUnitPlates::CacheIsCurrent(GFrameCounter,ShilnaUnitPlateFrame,W,H,ShilnaUnitPlateWidth,ShilnaUnitPlateHeight);
}
int32 UFCFullPortRosterComponent::PickShilnaUnitPlate(const APlayerController* PC,FVector2D Position) const
{
    if(!ShilnaUnitPlateCacheCurrent(PC))return INDEX_NONE;
    for(const auto& P:ShilnaUnitPlateHits)
    {
        const auto* U=P.Unit.Get();
        if(!IsVisibleOnBoard(U)||U->GetSide()!=EFCFullPortSide::Player||(U->HasCombatStats()&&U->GetCombatHP()<=0))continue;
        if(FCShilnaUnitPlates::MayClick({P.TopLeft.X,P.TopLeft.Y,P.Size.X,P.Size.Y},{Position.X,Position.Y},true,true))
            return U->GetUnitId();
    }
    return INDEX_NONE;
}
#if !UE_BUILD_SHIPPING
bool UFCFullPortRosterComponent::GetShilnaUnitPlateForAudit(const APlayerController* PC,int32 Id,FVector2D& Center,FString* OutDrawnHealth) const
{
    if(OutDrawnHealth)OutDrawnHealth->Reset();
    if(!ShilnaUnitPlateCacheCurrent(PC))return false;
    for(const auto& P:ShilnaUnitPlateHits)
        if(const auto* U=P.Unit.Get();IsVisibleOnBoard(U)&&U->GetUnitId()==Id&&(!U->HasCombatStats()||U->GetCombatHP()>0))
        {
            Center=P.TopLeft+P.Size*.5;
            if(OutDrawnHealth)*OutDrawnHealth=P.DrawnHealth;
            return true;
        }
    return false;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaUnitPlateLayoutAudit,"Frontline.Solo.ShilnaUnitPlates",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCShilnaUnitPlateLayoutAudit::RunTest(const FString&)
{
    using namespace FCShilnaUnitPlates;
    const auto Mini=FCOverviewMap::Layout(1440,810,FCOverviewMap::Compact);
    std::array<Rect,4> Used={Mini,FCOverviewMap::CameraButton(Mini,true),
        FCOverviewMap::CameraButton(Mini,false),Rect{550.,435.,140.,38.}};
    const auto A=Place(1440,810,620.,481.,128.,28.,Used);
    if(TestTrue(TEXT("A plate can be placed by a garrison card"),A.has_value()))
    {
        TestTrue(TEXT("Placed card survives only inside its rectangle"),MayClick(*A,{A->x+1.,A->y+1.},true,true));
        TestFalse(TEXT("Half-open right boundary"),ClickInside(*A,A->x+A->w,A->y+1.));
        TestFalse(TEXT("Enemy plates are informational"),MayClick(*A,{A->x+1.,A->y+1.},false,true));
        TestFalse(TEXT("Visibility changes invalidate even a previously drawn plate"),MayClick(*A,{A->x+1.,A->y+1.},true,false));
        for(const auto& R:Used)TestFalse(TEXT("No overlap with minimap/controls/or a home plate"),FCSoloLabelLayout::Intersects(*A,R));
    }
    const auto B=Place(1440,810,Mini.x+10.,Mini.y+5.,108.,25.,Used);
    if(B)for(const auto& R:Used)TestFalse(TEXT("Near-minimap placement yields to the minimap"),FCSoloLabelLayout::Intersects(*B,R));
    const std::array<Rect,1> Full={Rect{0.,0.,1440.,810.}};
    TestFalse(TEXT("Skip clutter instead of intercepting input"),Place(1440,810,620.,481.,120.,28.,Full).has_value());
    TestTrue(TEXT("Cache allows drawing then next-input frame"),CacheIsCurrent(11,10,1440,810,1440,810));
    TestFalse(TEXT("Cache never crosses a resize"),CacheIsCurrent(11,10,1441,810,1440,810));
    TestFalse(TEXT("Cache expires after an interrupted canvas"),CacheIsCurrent(13,10,1440,810,1440,810));
    TestTrue(TEXT("Frontmost otherwise identical friendly plate first"),Before({false,true,12.,5},{false,true,25.,3}));
    TestTrue(TEXT("Selected unit takes the first layout slot"),Before({true,true,50.,5},{false,true,12.,1}));
    TestTrue(TEXT("Same-depth order deterministic"),Before({false,true,12.,2},{false,true,12.,9}));
    TestEqual(TEXT("HQ Rust base only"),FindCard(6,48)->SourceBaseHP,125u);
    TestEqual(TEXT("Stable extra slot follows Rust roster ID"),StableCardID(6,63),357);
    TestEqual(TEXT("Actual first Rust base differs from purchase cost 25"),FindCard(0,0)->SourceBaseHP,39u);
    TestNull(TEXT("Missing source identity is not given invented HP"),FindCard(-1,0));
    TestEqual(TEXT("Actual live UI fill is HP divided by max HP"),HealthFraction(35,100),.35);
    TestEqual(TEXT("No misleading fill when authority absent"),HealthFraction(10,0),0.);
    TestEqual(TEXT("Clamp a stale overfull snapshot safely"),HealthFraction(140,100),1.);
    return true;
}
#endif
