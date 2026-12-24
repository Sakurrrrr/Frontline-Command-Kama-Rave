#pragma once
#include "FCLegacyHouseRoute.h"
#include "FCShilnaWater.h"
#include "Engine/World.h"
#include "UObject/Package.h"
namespace FCLegacyHouseRoute {
inline const Graph* ForGround(const UWorld* W,int32 LocalCard){
 if(!W||W->GetNetMode()!=NM_Standalone||!FCShilnaWater::IsGroundMovementCard(LocalCard))return nullptr;
 // Map names are cached on the game thread; handle PIE prefixes, never match unregistered levels.
 const FName Package=W->GetOutermost()->GetFName(); static FName cached; static const Graph* g=nullptr;
 if(Package!=cached){
  cached=Package;g=nullptr; FString s=Package.ToString();int32 cut=INDEX_NONE;s.FindLastChar(TEXT('/'),cut);
  if(cut!=INDEX_NONE&&s.Left(cut)==TEXT("/Game/Frontline/Maps/FullPort")){
   FString leaf=s.Mid(cut+1);
   if(leaf.StartsWith(TEXT("UEDPIE_"))){int32 sep=INDEX_NONE;const FString tail=leaf.Mid(7);if(tail.FindChar(TEXT('_'),sep))leaf=tail.Mid(sep+1);}
   if(leaf==TEXT("AlderQuay"))g=Board(0);else if(leaf==TEXT("OrchardRise"))g=Board(1);else if(leaf==TEXT("KilnFields"))g=Board(2);
  }
 }
 return g;
}
}
