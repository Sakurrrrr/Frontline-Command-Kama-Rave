// Portable regression of the same sampled marker install adapter used by the game mode and the HUD.
#include "FCObjectiveMarkerSurface.h"
#include "FCFictionalMinimap.h"
#include "FCOverviewMap.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <set>
int main(){
    namespace S=FCObjectiveMarkerSurface;namespace A=FCShilnaObjectiveAreas;namespace G=FCAtnyaMarkerGround;
    int traces=0,dryCalls=0,centers=0,points=0,validHud=0;
    auto Missing=[&](double,double,double&){++traces;return false;};
    auto NotDry=[&](double,double){++dryCalls;return false;};
    {
        FCAuthoredMap::Scoped scope(FCAuthoredMap::Id::Atnya);
        const auto sky=FCFictionalMinimap::For("atnya",true,true);const auto mini=FCOverviewMap::Layout(1920,1080,{11800,5900});
        assert(A::Valid()&&A::MapCount()==15&&A::MapEntryCount()==6&&A::MapTotalIncome()==31&&sky.MarkCount==15);
        for(int i=0;i<A::AtnyaCount;++i){
            const auto& a=A::AtnyaAreas[i];double z=0.;
            assert(S::Center(true,i,z,Missing,NotDry)&&z==G::Centers[i].Z&&std::isfinite(z)&&A::Contains(i,a.Center));++centers;
            assert(sky.Marks[i].ordinal==i+1&&std::abs(sky.Marks[i].x-a.Center.X)<1&&std::abs(sky.Marks[i].y-a.Center.Y)<1);
            auto P=FCOverviewMap::ToPanel(mini,a.Center.X,a.Center.Y,{11800,5900});double x=0,y=0;
            assert(FCOverviewMap::ToWorld(mini,P.x,P.y,x,y,{11800,5900})&&std::abs(x-a.Center.X)<1e-8&&std::abs(y-a.Center.Y)<1e-8);++validHud;
            int k=G::Offsets[i];
            S::Boundary(true,i,z,Missing,[&](double px,double py,double pz){
                assert(k<G::Offsets[i+1]);const auto& P=G::Boundary[k++];
                assert(px==P.X&&py==P.Y&&pz==P.Z+4.);++points;});
            assert(k==G::Offsets[i+1]);
            for(size_t j=0;j<a.VertexCount;++j){const auto n=G::Corners[i][j];assert(n>=G::Offsets[i]&&n<G::Offsets[i+1]);assert(a.Outline[j].X==G::Boundary[n].X&&a.Outline[j].Y==G::Boundary[n].Y);}
        }
        double z=0.;assert(!S::Center(true,-1,z,Missing,NotDry)&&!S::Center(true,15,z,Missing,NotDry));
        assert(traces==0&&dryCalls==0&&points==620&&centers==15&&validHud==15);
    }
    {
        FCAuthoredMap::Scoped scope(FCAuthoredMap::Id::Shilna);
        assert(A::Valid()&&A::MapCount()==11&&A::MapEntryCount()==4&&A::MapTotalIncome()==21);
        const auto Good=[](double x,double y,double& z){z=.001*x+.002*y;return true;};
        const auto Dry=[](double,double){return true;};int edges=0;
        for(int i=0;i<A::Count;++i){double z=0.;assert(S::Center(false,i,z,Good,Dry));const auto c=A::Areas[i].Center;
            assert(z==.001*c.X+.002*c.Y);
            S::Boundary(false,i,z,Good,[&](double x,double y,double h){assert(std::abs(h-4.-(.001*x+.002*y))<1e-10);++edges;});
            assert(!S::Center(false,i,z,Missing,Dry)&&!S::Center(false,i,z,Good,NotDry));}
        assert(edges>A::Count&&traces==11&&dryCalls==11);
        printf("PASS Atnya %d/15 semantic markers installed without mesh queries; %d/620 boundary heights, 240/240 LAN corners, %d/15 minimap round-trips, 31 income/6 entries. Shilna 11/11 existing validations and %d ring samples preserved (11 rejected missing, 11 rejected wet).\n",centers,points,validHud,edges);
    }
}

