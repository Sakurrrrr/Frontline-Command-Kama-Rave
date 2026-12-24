#pragma once
#if !UE_BUILD_SHIPPING
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

namespace FCRevisionLowHerb
{
    struct FExpected { const TCHAR* Tag; const TCHAR* Mesh; int32 Count; };
    static constexpr FExpected Expected[]={
#include "FCRevisionLowHerbData.inl"
    };
    static_assert(UE_ARRAY_COUNT(Expected)==40);

    struct FScopedTest
    {
        TArray<TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Cohort;
        bool bChanged=false;
        bool Gather(UWorld& W)
        {
            if(W.GetPackage()->GetName()!=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus"))return false;
            Cohort.Reset(UE_ARRAY_COUNT(Expected)); Cohort.SetNum(UE_ARRAY_COUNT(Expected));
            int32 Total=0;
            const FName Source(TEXT("Frontline.Shilna.Plus.SourceArt"));
            for(TActorIterator<AActor> It(&W);It;++It)
            {
                if(!It->ActorHasTag(Source))continue;
                for(int32 I=0;I<UE_ARRAY_COUNT(Expected);++I)
                {
                    if(!It->ActorHasTag(FName(Expected[I].Tag)))continue;
                    if(Cohort[I].IsValid())return false;
                    TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Pieces(*It);
                    if(Pieces.Num()!=1)return false;
                    auto* C=Pieces[0];
                    if(!C||!C->GetStaticMesh()||C->GetStaticMesh()->GetPathName()!=Expected[I].Mesh||
                        C->GetInstanceCount()!=Expected[I].Count||!C->CastShadow)return false;
                    Cohort[I]=C;Total+=C->GetInstanceCount();
                }
            }
            if(Total!=154622)return false;
            for(const auto& C:Cohort)if(!C.IsValid())return false;
            UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_LOW_HERB_COHORT groups=40 instances=154622 max_source_height_cm=4.48434"));
            return true;
        }
        bool SetOff(bool Off)
        {
            for(const auto& C:Cohort)if(!C.IsValid())return false;
            for(const auto& C:Cohort)
            {
                if(C->CastShadow==Off)C->SetCastShadow(!Off);
                if(C->CastShadow==Off)return false;
            }
            bChanged=Off;
            return true;
        }
        void Restore()
        {
            if(bChanged)for(const auto& C:Cohort)if(C.IsValid())C->SetCastShadow(true);
            Cohort.Reset();bChanged=false;
        }
    };
}
#endif

