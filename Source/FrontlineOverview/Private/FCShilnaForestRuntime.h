#pragma once
#include "FCOverview.h"
#include "FCFullPortUnits.h"
#include "FCShilnaForestRules.h"
namespace FCShilnaForestRuntime
{
    using namespace FCShilnaForestRules;
    inline bool UnderCover(const AFCFullPortUnit& U)
    {
        const auto P=U.GetActorLocation();
        return Ground(U.GetBoardCardId())&&ForestAt(P.X,P.Y);
    }
    inline bool Seen(const UFCFullPortRosterComponent& R,const AFCFullPortUnit& Target,
                     const TArray<AFCFullPortUnit*>& Observers,bool bWooded)
    {
        if(R.IsSeatedFigure(&Target))return false;
        const FVector P=Target.GetActorLocation();
        for(const auto* Other:Observers)
        {
            // Another faction's render flag is not an authority on what this observer knows.
            if(!R.CanProvideShilnaBoardSight(Other))continue;
            const FVector S=Other->GetActorLocation();
            if(VisibleFrom(P.X,P.Y,S.X,S.Y,Other->GetBoardCardId(),bWooded))return true;
        }
        return false;
    }
    inline void ApplyOpponentVisibilitySnapshot(const UFCFullPortRosterComponent& R,AFCFullPortUnit& U,bool bPlayerKnows)
    {
        if(U.GetSide()!=EFCFullPortSide::Opponent)return; // never change a friendly actor's visibility
        const bool Show=bPlayerKnows&&!R.IsSeatedFigure(&U);
        if(U.IsHidden()==Show)U.SetActorHiddenInGame(!Show);
    }
    inline void SetOpponentVisibility(const UFCFullPortRosterComponent& R,AFCFullPortUnit& U,const TArray<AFCFullPortUnit*>& Observers)
    {
        if(U.GetSide()!=EFCFullPortSide::Opponent)return;
        ApplyOpponentVisibilitySnapshot(R,U,Seen(R,U,Observers,UnderCover(U)));
    }
    inline bool KnownToRival(const UFCFullPortRosterComponent& R,const AFCFullPortUnit& U,const TArray<AFCFullPortUnit*>& Observers)
    {
        return !R.IsSeatedFigure(&U)&&(!UnderCover(U)||Seen(R,U,Observers,true));
    }
#if !UE_BUILD_SHIPPING
    void Audit(UFCFullPortRosterComponent& R);
#endif
    inline int CountKnownPlayerUnits(UFCFullPortRosterComponent& R,FVector C,float Radius)
    {
        // Only opponent decision input is filtered; the objective/scoring simulation always uses the real presence.
        const auto* G=Cast<AFCOverviewGameMode>(R.GetOwner());
        if(!G||!G->UsesShilnaSourceCover())return R.CountSideInRadius(EFCFullPortSide::Player,C,Radius);
        const auto Players=R.GetSideUnits(EFCFullPortSide::Player),Observers=R.GetSideUnits(EFCFullPortSide::Opponent);
        int N=0;const double Limit=double(Radius)*Radius;
        for(const auto* P:Players)if(IsValid(P)&&!R.IsSeatedFigure(P)&&FVector::DistSquared2D(P->GetActorLocation(),C)<=Limit)
        {
            // Open objectives retain the old AI behavior. Woods use exactly the same detection as the local viewport.
            if(KnownToRival(R,*P,Observers))++N;
        }
        return N;
    }
}