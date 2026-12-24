#pragma once
#include "FCShilnaWater.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaReserveSpawnData.h"
#include "FCShilnaBuildingCollision.h"
namespace FCShilnaSetupSurface {
using Point=FCFullPortOrder::Point;
inline bool KeepsEntrancesFree(Point P,Point E){
    // Procedural deployment only: do not auto-place on a capturable entrance or its live sites.
    for(const auto& Entrance:FCShilnaReserveSpawn::ForMap())
    {
        const auto& A=FCShilnaObjectiveAreas::MapAreas()[Entrance.Area];
        auto Lo=A.Outline[0],Hi=Lo;
        for(std::size_t I=1;I<A.VertexCount;++I)
        {
            Lo.X=std::min(Lo.X,A.Outline[I].X);Lo.Y=std::min(Lo.Y,A.Outline[I].Y);
            Hi.X=std::max(Hi.X,A.Outline[I].X);Hi.Y=std::max(Hi.Y,A.Outline[I].Y);
        }
        // Conservative bound: no part of an automated setup hull enters any entrance outline.
        if(P.X+E.X>=Lo.X&&P.X-E.X<=Hi.X&&P.Y+E.Y>=Lo.Y&&P.Y-E.Y<=Hi.Y)return false;
        for(const auto& Site:Entrance.Sites)
        {
            if(!std::isfinite(Site.X)||!std::isfinite(Site.Y))continue;
            const double X=std::max(0.,std::abs(P.X-Site.X)-E.X);
            const double Y=std::max(0.,std::abs(P.Y-Site.Y)-E.Y);
            if(X*X+Y*Y<=45.*45.)return false;
        }
    }
    return true;
}
inline bool ClearFootprint(Point P,Point H){
    if(!(H.X>=0&&H.Y>=0)||H.X>2000.||H.Y>2000.||FCShilnaBuildingCollision::OverlapsBox(P,H))return false;
    const auto row=[&](double y){const Point a{P.X-H.X,y},b{P.X+H.X,y};
        return FCShilnaWater::ClearSegment(a,b)&&FCShilnaBuildingCollision::ClearSegment(a,b,.001);};
    for(double y=P.Y-H.Y;y<P.Y+H.Y;y+=2.)if(!row(y))return false;
    return row(P.Y+H.Y);
}
}
