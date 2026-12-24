#include "FCViewMath.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"

bool AFCFullPortUnit::IntersectShilnaCombatPresentation(FVector Origin,FVector Ray,double& OutDistance) const
{
    // Use only visible presentation components, never the invisible floor-clearance sphere or the selection ring.
    const double O[]={Origin.X,Origin.Y,Origin.Z},D[]={Ray.X,Ray.Y,Ray.Z};
    double Closest=OutDistance;
    const auto Test=[&](const UStaticMeshComponent* C){
        if(!IsValid(C)||!C->IsVisible()||!C->GetStaticMesh())return;
        const FBox Bounds=C->Bounds.GetBox();
        const double Min[]={Bounds.Min.X,Bounds.Min.Y,Bounds.Min.Z},Max[]={Bounds.Max.X,Bounds.Max.Y,Bounds.Max.Z};
        double T=0.;
        if(FCView::Slab(O,D,Min,Max,T)&&T<Closest)Closest=T;
    };
    Test(Model.Get());Test(LeftFoot.Get());Test(RightFoot.Get());Test(RotorArt.Get());
    for(const auto& C:SquadArtBatches)if(IsValid(C.Get())&&C->GetInstanceCount()>0)Test(C.Get());
    if(Closest>=OutDistance)return false;
    OutDistance=Closest;
    return true;
}

AFCFullPortUnit* UFCFullPortRosterComponent::PickShilnaVisibleEnemy(APlayerController* PC,FVector2D Cursor,bool& bFromPlate) const
{
    bFromPlate=false;
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    if(!UsesShilnaUnitPlates(PC)||!Game||!CanAcceptLocalOrders()||!Game->CanRunShilnaCombat())return nullptr;
    if(ShilnaUnitPlateCacheCurrent(PC))
        for(const auto& P:ShilnaUnitPlateHits)
        {
            auto* U=P.Unit.Get();
            if(!IsVisibleOnBoard(U)||!FCShilnaUnitPlates::ClickInside({P.TopLeft.X,P.TopLeft.Y,P.Size.X,P.Size.Y},Cursor.X,Cursor.Y))continue;
            if(U->GetSide()!=EFCFullPortSide::Opponent||!U->HasCombatStats()||U->GetCombatHP()<=0)return nullptr;
            bFromPlate=true;
            return U;
        }
    // A model hit must not pass through on-screen board UI or a housing card.
    int32 W=0,H=0;PC->GetViewportSize(W,H);
    if(W<=0||H<=0||!FCShilnaUnitPlates::ClickInside({0.,0.,double(W),double(H)},Cursor.X,Cursor.Y))return nullptr;
    const auto* Pawn=Cast<AFCOverviewPawn>(PC->GetPawn());
    const double Panel=FMath::Max(0.,FMath::Min(695.,W-24.)),PanelHeight=Pawn&&!Pawn->GetInspection().IsEmpty()?143.:117.;
    const auto Mini=FCOverviewMap::Layout(W,H,FCOverviewMap::Compact);
    const auto Hit=[&](FCOverviewMap::Rect R){return FCShilnaUnitPlates::ClickInside(R,Cursor.X,Cursor.Y);};
    if(Hit({12.,12.,Panel,PanelHeight})||Hit(Mini)||Hit(FCOverviewMap::CameraButton(Mini,true))||
       Hit(FCOverviewMap::CameraButton(Mini,false))||(W>=1055&&Hit({W-356.,12.,343.,91.})))return nullptr;
    if(Pawn&&Pawn->IsHelpVisible()&&H>230)
    {
        const double Height=W>=620&&H>=400?153.:105.;
        if(Hit({12.,H-Height-12.,Panel,Height}))return nullptr;
    }
    bool bHomeBadge=false;
    AppendHousingPlateReservations(PC,W,H,[&](double X,double Y,double Width,double Height){bHomeBadge|=Hit({X,Y,Width,Height});});
    if(bHomeBadge)return nullptr;
    FVector Origin,Ray;
    if(!PC->DeprojectScreenPositionToWorld(Cursor.X,Cursor.Y,Origin,Ray)||Origin.ContainsNaN()||Ray.ContainsNaN())return nullptr;
    Ray=Ray.GetSafeNormal();
    if(Ray.IsNearlyZero())return nullptr;
    AFCFullPortUnit* Best=nullptr;
    double Distance=140000.;
    // Consider both sides to avoid selecting a hostile token through a nearer friendly render.
    for(AFCFullPortUnit* U:Units)
    {
        if(!IsVisibleOnBoard(U)||(U->HasCombatStats()&&U->GetCombatHP()<=0))continue;
        if(U->IntersectShilnaCombatPresentation(Origin,Ray,Distance))Best=U;
    }
    if(!Best||Best->GetSide()!=EFCFullPortSide::Opponent||!Best->HasCombatStats()||Best->GetCombatHP()<=0)return nullptr;
    FVector Ground;
    if(Game->TraceShilnaTerrain(Origin,Origin+Ray*Distance,Ground)&&FVector::DistSquared(Origin,Ground)+.25<FMath::Square(Distance))
        return nullptr;
    return Best;
}

bool UFCFullPortRosterComponent::HandleShilnaAttackClick(APlayerController* PC,FVector2D Cursor)
{
    if(Selected.IsEmpty())return false;
    bool bPlate=false;
    AFCFullPortUnit* Target=PickShilnaVisibleEnemy(PC,Cursor,bPlate);
    if(!IsValid(Target))return false;
#if !UE_BUILD_SHIPPING
    const int32 TargetId=Target->GetUnitId();
#endif
    const bool bAccepted=TryIssueSelectedAttack(Target); // The gameplay authority again checks team, ownership, readiness and visibility.
    ShilnaAttackNoticeAccepted=bAccepted;
    if(const UWorld* W=GetWorld())ShilnaAttackNoticeUntil=W->GetRealTimeSeconds()+2.1;
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_ATTACK_ORDER target=%d source=%s accepted=%d"),TargetId,
        bPlate?TEXT("plate"):TEXT("model"),bAccepted?1:0);
#endif
    // Do not turn a rejected explicit attack on a still-visible hostile into accidental movement.
    return true;
}

void UFCFullPortRosterComponent::DrawShilnaAttackNotice(AHUD* HUD,int32 W,int32 H,
    const FCOverviewMap::Rect* Reserved,int32 ReservedCount) const
{
    const UWorld* World=GetWorld();
    if(!World||World->GetRealTimeSeconds()>=ShilnaAttackNoticeUntil)return;
    const FString Caption=ShilnaAttackNoticeAccepted?
        TEXT("\u0426\u0435\u043B\u044C \u043F\u0440\u0438\u043D\u044F\u0442\u0430") :
        TEXT("\u0410\u0442\u0430\u043A\u0430 \u043D\u0435\u0434\u043E\u0441\u0442\u0443\u043F\u043D\u0430");
    constexpr float Scale=.83f;
    float TW=0.f,TH=0.f;HUD->GetTextSize(Caption,TW,TH,nullptr,Scale);
    if(TW<=0.f||TH<=0.f)return;
    const auto Box=FCShilnaUnitPlates::Place(W,H,W*.5,H-45.,TW+18.f,TH+10.f,
        std::span<const FCOverviewMap::Rect>(Reserved,ReservedCount));
    if(!Box)return;
    const FLinearColor Ink=ShilnaAttackNoticeAccepted?FLinearColor(.56f,.95f,.89f,1.f):FLinearColor(1.f,.63f,.41f,1.f);
    HUD->DrawRect(FLinearColor(.012f,.026f,.034f,.92f),Box->x,Box->y,Box->w,Box->h);
    HUD->DrawRect(Ink,Box->x,Box->y,2.f,Box->h);
    HUD->DrawText(Caption,Ink,Box->x+9.,Box->y+5.,nullptr,Scale);
}
