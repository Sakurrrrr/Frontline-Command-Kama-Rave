#pragma once
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaWater.h"
#include "FCObjectiveMarkerSurface.h"

bool AFCOverviewGameMode::InstallShilnaObjectiveAreas()
{
    if(!UsesShilnaAuthoredObjectiveAreas()||!FCShilnaObjectiveAreas::Valid())return false;
    auto* W=GetWorld();if(!W)return false;
    const FName ObjectiveTag(TEXT("Frontline.Objective"));
    TArray<AActor*> Legacy;
    for(TActorIterator<AActor> It(W);It;++It)if(It->ActorHasTag(ObjectiveTag))Legacy.Add(*It);
    TArray<ATargetPoint*> Created;
    FVector Locations[FCShilnaObjectiveAreas::MaximumCount];
    const bool bAtnyaMarkerMap=IsAtnya();
    const auto Sample=[this](double X,double Y,double& Z){return SampleShilnaTerrain(X,Y,Z);};
    const auto Dry=[](double X,double Y){return FCShilnaWater::OnDryLand({X,Y});};
    for(int32 I=0;I<FCShilnaObjectiveAreas::MapCount();++I)
    {
        const auto& A=FCShilnaObjectiveAreas::MapAreas()[I];
        double Z=0.;
        if(!FCObjectiveMarkerSurface::Center(bAtnyaMarkerMap,I,Z,Sample,Dry))
        {
            UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SHILNA_OBJECTIVES invalid_ground index=%d"),I);
            return false;
        }
        Locations[I]={A.Center.X,A.Center.Y,Z};
    }
    for(int32 I=0;I<FCShilnaObjectiveAreas::MapCount();++I)
    {
        FActorSpawnParameters S;
        S.ObjectFlags|=RF_Transient;
        S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* P=W->SpawnActor<ATargetPoint>(Locations[I],FRotator::ZeroRotator,S);
        if(!IsValid(P))
        {
            for(AActor* Existing:Created)Existing->Destroy();
            return false;
        }
        Created.Add(P);
    }
    for(AActor* Old:Legacy)Old->Tags.Remove(ObjectiveTag);
    for(int32 I=0;I<Created.Num();++I)
    {
        const auto& A=FCShilnaObjectiveAreas::MapAreas()[I];auto* P=Created[I];
        P->Tags.Add(ObjectiveTag);
        P->Tags.Add(FName(*FString::Printf(TEXT("Frontline.Objective.Index.%d"),I)));
        P->Tags.Add(FName(*FString::Printf(TEXT("Frontline.Objective.RadiusCm.%d"),static_cast<int32>(FMath::CeilToInt(A.Radius)))));
        FullPortGoals[I]=P;
        FullPortGoalRadii[I]=static_cast<float>(A.Radius);
        ShilnaGoalGroundZ[I]=Locations[I].Z;
        auto& Path=ShilnaObjectiveOutlines[I];Path.Reset();
        if(bAtnyaMarkerMap)Path.Reserve(FCAtnyaMarkerGround::Offsets[I+1]-FCAtnyaMarkerGround::Offsets[I]);
        FCObjectiveMarkerSurface::Boundary(bAtnyaMarkerMap,I,Locations[I].Z,Sample,[&Path](double X,double Y,double Z){Path.Emplace(X,Y,Z);});
        UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_SHILNA_OBJECTIVE index=%d name=%s income=%d entrance=%d x=%.1f y=%.1f vertices=%d"),
            I,A.Name,A.Income,int32(A.IsEntrance),A.Center.X,A.Center.Y,int32(A.VertexCount));
    }
    UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_SHILNA_OBJECTIVES count=%d income_total=%d entrances=%d legacy_removed=%d"),
        FCShilnaObjectiveAreas::MapCount(),FCShilnaObjectiveAreas::MapTotalIncome(),FCShilnaObjectiveAreas::MapEntryCount(),Legacy.Num());
    return true;
}
bool AFCOverviewGameMode::ContainsFullPortGoal(int32 I,const FVector& Location) const
{
    if(I<0||I>=UE_ARRAY_COUNT(FullPortGoals)||!FullPortGoals[I].IsValid()||Location.ContainsNaN())return false;
    if(UsesShilnaAuthoredObjectiveAreas())return FCShilnaObjectiveAreas::Contains(I,{Location.X,Location.Y});
    return FVector::DistSquared2D(Location,FullPortGoals[I]->GetActorLocation())<=FMath::Square(double(FullPortGoalRadii[I]));
}
int32 AFCOverviewGameMode::CountFullPortGoalPresence(int32 I,EFCFullPortSide Side,bool bControlOnly) const
{
    return FullPortRoster?FullPortRoster->CountObjectiveFigures(Side,bControlOnly,[this,I](const FVector& P){return ContainsFullPortGoal(I,P);}):0;
}
int32 AFCOverviewGameMode::GetExpectedFullPortObjectiveCount() const
{
    return UsesShilnaAuthoredObjectiveAreas()?FCShilnaObjectiveAreas::MapCount():3;
}
TConstArrayView<FVector> AFCOverviewGameMode::GetSoloMapMarkerOutline(int32 I) const
{
    if(!UsesShilnaAuthoredObjectiveAreas()||I<0||I>=UE_ARRAY_COUNT(ShilnaObjectiveOutlines))return {};
    return MakeArrayView(ShilnaObjectiveOutlines[I]);
}
