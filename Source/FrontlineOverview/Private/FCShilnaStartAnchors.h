#pragma once
#include "EngineUtils.h"
namespace FCShilnaStartAnchors {
inline bool Find(UWorld* W,const AActor* (&Markers)[2]){
    if(!W)return false;
    static const FName SpawnTag(TEXT("Frontline.Spawn")),PlayerTag(TEXT("Frontline.Side.Player")),OpponentTag(TEXT("Frontline.Side.Opponent"));
    for(TActorIterator<AActor> It(W);It;++It)
    {
        const AActor* A=*It;
        if(!A->ActorHasTag(SpawnTag))continue;
        const bool bPlayer=A->ActorHasTag(PlayerTag);
        const bool bOpp=A->ActorHasTag(OpponentTag);
        if(bPlayer==bOpp)continue;
        const int32 I=bPlayer?0:1;
        if(!Markers[I] || A->GetFName().LexicalLess(Markers[I]->GetFName()))Markers[I]=A;
    }
    return Markers[0]&&Markers[1];
}
}
