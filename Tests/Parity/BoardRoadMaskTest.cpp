// Generic symbolic fictional-board regression, no actual map data.
#include "FCBoardRoadMask.h"
#include <iostream>
#include <stdexcept>
#include <string>
namespace R=FCBoardRoadMask;
using namespace FCFullPortOrder;
int n=0;
#define FC_CHECK(e) do{++n;if(!(e))throw std::runtime_error(std::to_string(__LINE__)+": "+#e);}while(false)
int main(){try{
 constexpr R::Run Runs[]={{0,1,R::East},{1,1,R::East|R::West},{2,1,R::South|R::West},
                           {6,1,R::North|R::South},{10,1,R::North},{12,1,R::East},{13,1,R::West}};
 const Bounds Board{{0,0},{4,4}};
 const R::View V{true,4,4,1.5,Runs,7};
 const R::Prepared Layer(V);
 FC_CHECK(Layer.Ready()&&R::Bits(V,0)==R::East&&R::Bits(V,3)==0);
 const auto Clear=[](Point,Point){return true;};
 std::vector<Point> Out{{-1,-1}};
 FC_CHECK(R::Path(Layer,{.5,.5},{2.5,2.5},Board,Clear,Out));
 FC_CHECK(Out.size()==2&&Out[0].X==2.5&&Out[0].Y==.5&&Out[1].Y==2.5);
 const auto Before=Out;
 FC_CHECK(!R::Path(Layer,{.1,.5},{2.5,2.5},Board,Clear,Out,.2)&&Out.size()==Before.size());
 FC_CHECK(!R::Path(Layer,{.5,.5},{1.5,3.5},Board,Clear,Out)&&Out.size()==Before.size());
 const auto Block=[](Point A,Point B){return !(A.X==2.5&&B.X==2.5&&A.Y==.5&&B.Y==2.5);};
 FC_CHECK(!R::Path(Layer,{.5,.5},{2.5,2.5},Board,Block,Out)&&Out.size()==Before.size());
 auto Draft=V;Draft.VerifiedLinks=false;
 FC_CHECK(!R::Prepared(Draft).Ready()&&!R::Path(R::Prepared(Draft),{.5,.5},{2.5,2.5},Board,Clear,Out));
 constexpr R::Run Bad[]={{0,1,R::East},{1,1,R::East}};
 FC_CHECK(!R::Valid({true,4,4,1.5,Bad,2}));
 constexpr R::Run CrossRow[]={{3,2,R::East}};
 FC_CHECK(!R::Valid({true,4,4,1.5,CrossRow,1}));
 constexpr R::Run BadWrap[]={{3,1,R::East},{4,1,R::West}};
 FC_CHECK(!R::Valid({true,4,4,1.5,BadWrap,2}));
 constexpr R::Run Long[]={{0,1,R::East},{1,19,R::East|R::West},{20,1,R::West}};
 const R::Prepared Huge({true,12000,6000,1.,Long,3});
 FC_CHECK(Huge.Ready()); // 72 million possible cells, but only 3 spans
 FC_CHECK(R::Path(Huge,{.5,.5},{20.5,.5},{{0,0},{12000,6000}},Clear,Out));
 FC_CHECK(Out.size()==1&&Out[0].X==20.5); // consecutive verified links compressed only in a straight line
 Queue Q;FC_CHECK(FCFullPortOrder::Issue(Q,{.5,.5},Pace::Move,false,Board));
 FC_CHECK(R::Issue(Layer,Q,{.5,.5},{2.5,2.5},Pace::March,true,Board,Clear));
 FC_CHECK(Q.Count==3&&Q.Items[0].IsCommandEnd&&!Q.Items[1].IsCommandEnd&&Q.Items[2].IsCommandEnd&&Q.Items[1].Travel==Pace::March);
 const auto Count=Q.Count;
 FC_CHECK(!R::Issue(Layer,Q,{.5,.5},{1.5,3.5},Pace::March,true,Board,Clear)&&Q.Count==Count);
 std::cout<<"PASS "<<n<<" sparse reviewed game-layer, no guessed links, bounded path, fallback and queue checks\n";
 return 0;
}catch(std::exception const&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
