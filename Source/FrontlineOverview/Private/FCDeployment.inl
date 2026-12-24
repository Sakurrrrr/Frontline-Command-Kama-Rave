#pragma once
#include "FCDeploymentRules.h"
#include "FCShilnaSetupSurface.h"
#include "FCShilnaHUDProjection.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Components/StaticMeshComponent.h"

namespace {
FVector DeploymentExtent(const AFCFullPortUnit& Unit)
{
    const FVector Origin=Unit.GetActorLocation();
    FVector Extent(6.,6.,5.);
    for(const auto* M:TInlineComponentArray<UStaticMeshComponent*>(&Unit))
    {
        if(!IsValid(M)||!M->IsVisible()||!M->GetStaticMesh()||M->GetFName()==FName(TEXT("UnitSelection")))continue;
        const FBox Bounds=M->CalcBounds(Unit.GetDeploymentMeshTransform(*M)).GetBox();
        if(!Bounds.IsValid||Bounds.Min.ContainsNaN()||Bounds.Max.ContainsNaN())continue;
        Extent.X=FMath::Max(Extent.X,FMath::Max(FMath::Abs(Bounds.Min.X-Origin.X),FMath::Abs(Bounds.Max.X-Origin.X)));
        Extent.Y=FMath::Max(Extent.Y,FMath::Max(FMath::Abs(Bounds.Min.Y-Origin.Y),FMath::Abs(Bounds.Max.Y-Origin.Y)));
        Extent.Z=FMath::Max(Extent.Z,Bounds.GetExtent().Z);
    }
    return Extent;
}
// Source-tested dry, site-clear corridors for the two exact Shilna authored setup anchors.
FVector2D ShilnaEdgeSetupOffset(FVector2D Anchor,FCFullPortOrder::Point Edge)
{
    const double Lateral=FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya?0.:(Anchor.X<0.?-1700.:1700.);
    return ToVector(Edge)+FVector2D(0.,Lateral);
}

bool KeepsShilnaSetupEntrancesFree(FVector2D P,FVector E)
{
    return FCShilnaSetupSurface::KeepsEntrancesFree({P.X,P.Y},{E.X,E.Y});
}
}

FCFullPortOrder::Bounds UFCFullPortRosterComponent::DeploymentZone(EFCFullPortSide Side) const
{
    if(!bHasDeckSpawn||(Side!=EFCFullPortSide::Player&&Side!=EFCFullPortSide::Opponent))return {{1.,1.},{-1.,-1.}};
    const bool bPlayer=Side==EFCFullPortSide::Player;
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const auto Depth=Game&&Game->UsesShilnaSourceCover()?FCDeployment::Depth::HalfAtRearEdge:FCDeployment::Depth::Legacy;
    // Manual placement, reserve scanning and both HUD surfaces use exactly these bounds.
    return FCDeployment::Zone(MoveArea,ToPoint(bPlayer?DeckSpawnXY:RivalDeckSpawnXY),
        ToPoint(bPlayer?RivalDeckSpawnXY:DeckSpawnXY),Depth);
}
bool UFCFullPortRosterComponent::CanPlaceDuringDeployment(FVector2D P,FVector E,EFCFullPortSide Side,
    TConstArrayView<AFCFullPortUnit*> Ignored,bool bKeepEntrancesFree) const
{
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    return Game&&Game->IsSoloDeploymentPhase()&&
        CanPlaceInDeploymentZone(P,E,DeploymentZone(Side),Ignored,bKeepEntrancesFree);
}

bool UFCFullPortRosterComponent::CanPlaceInDeploymentZone(FVector2D P,FVector E,FCFullPortOrder::Bounds Zone,
    TConstArrayView<AFCFullPortUnit*> Ignored,bool bKeepEntrancesFree) const
{
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const UWorld* W=GetWorld();
    if(!Game||!W||P.ContainsNaN()||E.ContainsNaN()||
       !FCDeployment::FitsFootprint(Zone,ToPoint(P),{E.X,E.Y}))return false;
    double Ground=PlaneZ;
    if(Game->IsShilnaScaled()&&!Game->SampleShilnaTerrain(P.X,P.Y,Ground))return false;
    if(Game->UsesShilnaSourceCover())
    {
        if(bKeepEntrancesFree&&!KeepsShilnaSetupEntrancesFree(P,E))return false;
        // Check the whole unit footprint, not just the dry-looking centre.
        if(!FCShilnaSetupSurface::ClearFootprint({P.X,P.Y},{E.X,E.Y}))return false;
    }
    const FCollisionObjectQueryParams StaticGeometry(ECC_WorldStatic);
    const FCollisionQueryParams GeometryQuery(NAME_None,false,GetOwner());
    const auto Box=FCollisionShape::MakeBox(FVector(E.X,E.Y,E.Z));
    if(W->OverlapAnyTestByObjectType(FVector(P.X,P.Y,FMath::Max<double>(Ground,PlaneZ)+E.Z+3.),FQuat::Identity,
         StaticGeometry,Box,GeometryQuery))return false;
    for(const AFCFullPortUnit* Other:Units)
    {
        if(!IsValid(Other)||!IsVisibleOnBoard(Other)||Ignored.Contains(Other))continue;
        const FVector O=Other->GetActorLocation(),H=DeploymentExtent(*Other);
        if(FCDeployment::Overlap(ToPoint(P),{E.X,E.Y},{O.X,O.Y},{H.X,H.Y}))return false;
    }
    return true;
}
bool UFCFullPortRosterComponent::PlaceSelectedDeployment(APlayerController* PC,FVector2D Cursor)
{
    FVector2D P;
    const bool bAccepted=CursorToGround(PC,Cursor,P)&&PlaceSelectedDeploymentAt(P);
    if(!bAccepted&&GetWorld())DeploymentReminderUntil=GetWorld()->GetTimeSeconds()+2.3;
    return bAccepted;
}
bool UFCFullPortRosterComponent::PlaceSelectedDeploymentAt(FVector2D P)
{
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    if(!Game||!Game->IsSoloDeploymentPhase()||!CanAcceptLocalOrders()||!GetOwner()->HasAuthority())return false;
    const auto Group=GetSelectedUnits();
    if(Group.IsEmpty())return false;
    FVector2D Center=FVector2D::ZeroVector;
    for(const auto* U:Group){const auto A=U->GetActorLocation();Center+=FVector2D(A.X,A.Y);}
    Center/=Group.Num();
    const FVector2D Delta=P-Center;
    TArray<FVector2D> Positions,OriginalPositions;
    TArray<FVector> Extents;
    int32 InheritedOverlaps=0;
    for(const auto* U:Group)
    {
        const auto Old=U->GetActorLocation(),E=DeploymentExtent(*U);
        const FVector2D Original(Old.X,Old.Y),Target=Original+Delta;
        if(!CanPlaceDuringDeployment(Target,E,EFCFullPortSide::Player,Group))return false;
        for(int32 I=0;I<Positions.Num();++I)
        {
            // The old board can start with cosmetic bounds sharing space (215 cm art on 155 cm slots).
            // Exempt only unchanged internal overlaps, never a new or altered overlap.
            const FCFullPortOrder::Point A{Extents[I].X,Extents[I].Y},B{E.X,E.Y};
            if(FCDeployment::IntroducesInternalOverlap(ToPoint(OriginalPositions[I]),ToPoint(Positions[I]),A,
                                                       ToPoint(Original),ToPoint(Target),B))return false;
            if(FCDeployment::Overlap(ToPoint(Positions[I]),A,ToPoint(Target),B))++InheritedOverlaps;
        }
        Positions.Add(Target);OriginalPositions.Add(Original);Extents.Add(E);
    }
    for(int32 I=0;I<Group.Num();++I)
    {
        auto* U=Group[I];U->Halt();
        U->SetActorLocation(FVector(Positions[I].X,Positions[I].Y,U->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
        U->RefreshShilnaPresentation();
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_DEPLOYMENT_PLACED count=%d x=%.1f y=%.1f queued=0 inherited_internal_overlaps=%d"),
        Group.Num(),P.X,P.Y,InheritedOverlaps);
    return true;
}
void UFCFullPortRosterComponent::DrawDeployment(AHUD* HUD,APlayerController* PC,int32 W,int32 H) const
{
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    if(!Game||!Game->IsSoloDeploymentPhase())return;
    const auto Zone=DeploymentZone(EFCFullPortSide::Player);
    if(!FCFullPortOrder::Valid(Zone))return;
    if(DeploymentOutline.IsEmpty())
    {
        const FCFullPortOrder::Point A[]={Zone.Min,{Zone.Max.X,Zone.Min.Y},Zone.Max,{Zone.Min.X,Zone.Max.Y}};
        for(int32 E=0;E<4;++E)
        {
            const auto I=A[E],J=A[(E+1)%4];
            const int32 Split=FMath::Clamp(int32(FCFullPortOrder::Length(FCFullPortOrder::Sub(J,I))/120.),3,140);
            for(int32 N=0;N<Split;++N)
            {
                const auto P=FCFullPortOrder::Add(I,FCFullPortOrder::Scale(FCFullPortOrder::Sub(J,I),double(N)/Split));
                double Z=PlaneZ;
                if(Game->IsShilnaScaled())Game->SampleShilnaTerrain(P.X,P.Y,Z);
                DeploymentOutline.Emplace(P.X,P.Y,Z+1.);
            }
        }
    }
    CSV_SCOPED_TIMING_STAT(Exclusive,ShilnaDeploymentHUD);
    const FCShilnaHUDProjection Projection(*PC,Game->UsesShilnaSourceCover());
    const FLinearColor Ink(.45f,.97f,.88f,.95f);
    FVector2D P,Q;
    bool Prev=Projection.Project(DeploymentOutline.Last(),P);
    for(const FVector& V:DeploymentOutline)
    {
        const bool Valid=Projection.Project(V,Q);
        if(Prev&&Valid)
        {
            FCOverviewMap::Point S{P.X,P.Y},E{Q.X,Q.Y};
            if(FCSoloLabelLayout::ClipOrderLine(W,H,S,E))
            {
                HUD->DrawLine(S.x,S.y,E.x,E.y,FLinearColor(.025f,.09f,.07f,.80f),3.7f);
                HUD->DrawLine(S.x,S.y,E.x,E.y,Ink,1.8f);
            }
        }
        if(Valid)P=Q;
        Prev=Valid;
    }
    const FText Text=NSLOCTEXT("FCDeployment","PlacementHint","Своя зона: Ctrl + ЛКМ — поставить выбранных. Enter — начать бой.");
    const bool bRejected=GetWorld()->GetTimeSeconds()<DeploymentReminderUntil;
    const auto* Pawn=PC?Cast<AFCOverviewPawn>(PC->GetPawn()):nullptr;
    const bool bShilnaHelp=Pawn&&Pawn->IsHelpVisible()&&H>230&&Game->UsesShilnaSourceCover();
    // The expanded Shilna guide already gives Ready controls. Keep the error, not a second hint over it.
    if(bShilnaHelp&&!bRejected)return;
    const FString S=bRejected
        ?NSLOCTEXT("FCDeployment","PlacementRejected","Выбери отряд и свободное место внутри своей зоны, на суше.").ToString()
        :Text.ToString();
    float TW=0.,TH=0.;HUD->GetTextSize(S,TW,TH,nullptr,.88f);
    if(TW+20.<W&&H>180)
    {
        const float X=(W-TW)*.5f,Y=bShilnaHelp?H-(W>=620&&H>=400?153.f:105.f)-42.f:H-62.f;
        HUD->DrawRect(FLinearColor(.02f,.06f,.06f,.9f),X-7.,Y-4.,TW+14.,TH+9.);
        HUD->DrawText(S,Ink,X,Y,nullptr,.88f);
    }
}

void UFCFullPortRosterComponent::DrawDeploymentMinimap(AHUD* HUD,int32 W,int32 H) const
{
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    if(!Game||!Game->IsSoloDeploymentPhase()||!HUD)return;
    const auto Zone=DeploymentZone(EFCFullPortSide::Player);
    if(!FCFullPortOrder::Valid(Zone))return;
    const auto Board=Game->IsShilnaCompact()?FCOverviewMap::Compact:FCOverviewMap::Standard;
    const auto M=FCOverviewMap::Layout(W,H,Board);
    if(M.w<=0.||M.h<=0.)return;
    const auto A=FCOverviewMap::ToPanel(M,Zone.Min.X,Zone.Min.Y,Board);
    const auto B=FCOverviewMap::ToPanel(M,Zone.Max.X,Zone.Max.Y,Board);
    const FLinearColor Ink(.45f,.97f,.88f,.95f);
    HUD->DrawRect(FLinearColor(.22f,.9f,.7f,.16f),A.x,A.y,B.x-A.x,B.y-A.y);
    HUD->DrawLine(A.x,A.y,B.x,A.y,Ink,1.f);HUD->DrawLine(B.x,A.y,B.x,B.y,Ink,1.f);
    HUD->DrawLine(B.x,B.y,A.x,B.y,Ink,1.f);HUD->DrawLine(A.x,B.y,A.x,A.y,Ink,1.f);
}
