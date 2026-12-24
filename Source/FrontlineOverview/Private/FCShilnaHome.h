#pragma once
#include "CoreMinimal.h"
#include "FCShilnaBuildingFoot.h"
// Geometry is exclusively for the fictional, miniaturized Shilna Plus board.
// All dimensions are final in-game centimetres (never scale this generated set again).
namespace FCShilnaHome {
using FFoot=FCShilnaBuildingData::Foot;
int32 Count(); int32 Groups();
const FFoot& At(int32 H); TConstArrayView<int32> Members(int32 G);
int32 Pick(FVector Origin,FVector Ray,double* OutDistance=nullptr);
FVector2D Door(int32 H,FVector2D From);
FVector Roof(int32 H); int32 Nearest(FVector2D P);
}