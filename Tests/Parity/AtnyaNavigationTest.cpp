// Map-scoped virtual gameplay geometry regression.
#include "FCAuthoredMap.h"
#include "FCShilnaDrivingRecovery.h"
#include "FCShilnaWater.h"
#include "FCShilnaBuildingCollision.h"
#include "FCShilnaForestRules.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaReserve.h"
#include "FCShilnaReserveSpawnData.h"
#include <iostream>
#include <stdexcept>
using namespace FCFullPortOrder;
namespace A=FCAuthoredMap; namespace W=FCShilnaWater;namespace G=FCShilnaObjectiveAreas;namespace B=FCShilnaBuildingCollision;
#define REQUIRE(c) do{if(!(c))throw std::runtime_error(std::string(#c)+" at "+std::to_string(__LINE__));}while(false)
int main(){
 try{
 A::Set(A::Id::Shilna);REQUIRE(G::MapCount()==11&&G::MapEntryCount()==4&&G::MapTotalIncome()==21&&G::Valid());
 const auto B0=A::Bounds();bool ShilnaWet=W::OnDryLand({-11700,6500});
 {A::Scoped Map(A::Id::Atnya);
 const double R=FCShilnaDrivingRecovery::Clearance();
 REQUIRE(R>1.&&R<1.10&&A::Bounds().Max.Y==5900.&&A::Bounds().Max.X==11800.);
 REQUIRE(G::MapCount()==15&&G::MapEntryCount()==6&&G::MapTotalIncome()==31&&G::Valid());
 REQUIRE(!W::OnDryLand({0,6500})&&!W::ClearSegment({0,5899},{0,6000}));
 for(int i=0;i<FCShilnaReserve::SlotCount();++i){
     int area=FCShilnaReserve::AreaFor(i),n=0;
     const auto& E=FCShilnaReserveSpawn::ForMap()[i];REQUIRE(E.Area==area);
     for(const auto& P:E.Sites){REQUIRE(Finite({P.X,P.Y})&&G::Contains(area,{P.X,P.Y})&&W::CanStand({P.X,P.Y},8.));++n;}
     REQUIRE(n==5);
 }
 std::cout<<"PASS 15 marked game scoring regions and 6 entries, 30 legal candidate game spawn points\n";
 int wet=0,forest=0,dry=0,different=0;
 std::vector<Point> Spots;
 for(int y=-5700;y<5900;y+=150)for(int x=-11600;x<11800;x+=150){
   const Point P{double(x),double(y)}; const bool D=W::OnDryLand(P),F=FCShilnaForestRules::ForestAt(P.X,P.Y);
   wet+=!D;forest+=F;dry+=D;
   if(W::CanStand(P,4.))Spots.push_back(P); // identical initial candidate set for old and correct miniature widths
   {A::Scoped S(A::Id::Shilna); different+=(D!=W::OnDryLand(P))||(F!=FCShilnaForestRules::ForestAt(P.X,P.Y));}
 }
 REQUIRE(wet>0&&dry>0&&forest>0&&different>0);
 std::cout<<"PASS distinct authored wet/forest sampling and crop: wet "<<wet<<" dry "<<dry<<" forest "<<forest<<" changed "<<different<<"\n";
 unsigned rng=18233u;const auto Next=[&](){rng=1664525u*rng+1013904223u;return Spots[(rng>>8)%Spots.size()];};
 int Routes=0,legs=0,FootRoutes=0,LegacyRoutes=0;
 for(int i=0;i<48;++i){
   const Point p=Next();Point q=Next();while(Length(Sub(q,p))<4000.)q=Next();
   Queue Foot;if(W::Issue(Foot,p,q,Pace::Move,false,A::Bounds(),FCShilnaDrivingRecovery::FootClearance()))++FootRoutes;
   Queue Legacy;if(W::Issue(Legacy,p,q,Pace::Move,false,A::Bounds(),4.))++LegacyRoutes;
   Queue L; if(!W::Issue(L,p,q,Pace::Move,false,A::Bounds(),R)){REQUIRE(!L.Count);continue;}
   Point At=p;REQUIRE(L.Count&&L.Items[L.Count-1].IsCommandEnd);
   for(std::size_t j=0;j<L.Count;++j){const auto P=L.Items[j].Pos; REQUIRE(B::ClearSegment(At,P,R)&&W::ClearSegment(At,P)&&W::CanStand(P,R)&&Fits(P,A::Bounds()));++legs;At=P;}
   REQUIRE(Length(Sub(At,q))<.001);++Routes;
 }
 std::cout<<"ATNYA virtual long routes "<<Routes<<"/48; accepted clear legs "<<legs<<", foot "<<FootRoutes<<"/48; old unscaled piece "<<LegacyRoutes<<"/48\n";REQUIRE(Routes>=24&&Routes>=LegacyRoutes);
 }
 REQUIRE(A::Active()==A::Id::Shilna&&A::Bounds().Max.Y==B0.Max.Y&&G::MapCount()==11&&W::OnDryLand({-11700,6500})==ShilnaWet);
 std::cout<<"PASS Shilna dataset restored, no cross-map residue\n";
 return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
