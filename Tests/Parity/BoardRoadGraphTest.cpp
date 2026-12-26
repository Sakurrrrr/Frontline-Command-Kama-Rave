// Generic game-board-only tests with tiny fictional coordinates.
#include "FCBoardRoadGraph.h"
#include <iostream>
#include <stdexcept>
#include <string>
namespace R=FCBoardRoadGraph; using R::Point;
int n=0;
#define FC_CHECK(e) do{++n;if(!(e))throw std::runtime_error(std::to_string(__LINE__)+": "+#e);}while(false)
int main(){try{
 constexpr R::Node Nodes[]={{0,{0,0}},{1,{0,10}},{2,{20,10}},{3,{100,100}},{4,{110,100}}};
 constexpr R::Edge Edges[]={{0,1},{1,2},{3,4}};
 const FCFullPortOrder::Bounds Board{{-5,-5},{120,120}};
 R::View V{true,5.,Nodes,5,Edges,3};std::vector<Point> Q{{-2,-2}};
 const auto Clear=[](Point,Point){return true;};
 FC_CHECK(R::Valid(V,Board));
 FC_CHECK(R::Path(V,{-1,0},{21,10},Board,Clear,Q));
 FC_CHECK(Q.size()==4&&Q[0].X==0&&Q[0].Y==0&&Q[1].Y==10&&Q[2].X==20&&Q[3].X==21);
 const auto Before=Q.size();
 FC_CHECK(!R::Path(V,{-1,0},{101,100},Board,Clear,Q)&&Q.size()==Before);
 FC_CHECK(!R::Path(V,{50,50},{21,10},Board,Clear,Q)&&Q.size()==Before);
 const auto Block=[](Point A,Point B){return !(A.Y==10&&B.Y==10&&A.X==0&&B.X==20);};
 FC_CHECK(!R::Path(V,{-1,0},{21,10},Board,Block,Q)&&Q.size()==Before);
 FC_CHECK(R::Path(V,{0,0},{20,10},Board,Clear,Q)&&Q.size()==2&&Q.back().X==20);
 auto Draft=V;Draft.Reviewed=false;FC_CHECK(!R::Valid(Draft,Board)&&!R::Path(Draft,{0,0},{20,10},Board,Clear,Q));
 FC_CHECK(!R::Path({}, {0,0},{20,10},Board,Clear,Q));
 constexpr R::Edge BadEdges[]={{0,99}}; auto Bad=V;Bad.Edges=BadEdges;Bad.EdgeCount=1;
 FC_CHECK(!R::Valid(Bad,Board));
 FC_CHECK(!R::Path(V,{0,0},{0,1},Board,Clear,Q)); // no actual road edge
 FCFullPortOrder::Queue Orders;
 FC_CHECK(FCFullPortOrder::Issue(Orders,{0,0},FCFullPortOrder::Pace::Move,false,Board));
 FC_CHECK(R::Issue(V,Orders,{-1,0},{21,10},FCFullPortOrder::Pace::March,true,Board,Clear));
 FC_CHECK(Orders.Count==4&&Orders.Items[0].IsCommandEnd&&!Orders.Items[1].IsCommandEnd&&Orders.Items[3].IsCommandEnd);
 FC_CHECK(Orders.Items[1].Travel==FCFullPortOrder::Pace::March&&Orders.Items[3].Pos.X==21);
 const auto Count=Orders.Count;
 FC_CHECK(!R::Issue(V,Orders,{-1,0},{101,100},FCFullPortOrder::Pace::March,true,Board,Clear)&&Orders.Count==Count);
 std::cout<<"PASS "<<n<<" explicit graph, reviewed/draft, connector, blocked link and disconnected component cases\n";
 return 0;
}catch(std::exception const&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
