#pragma once
#include "FCFullPortOrders.h"
#include <vector>
#include <cstdint>
#include <utility>
namespace FCLegacyHouseRoute {
using namespace FCFullPortOrder;
struct Box {double X,Y,HX,HY;};
#include "FCLegacyHouseData.inl"
inline bool Clips(const Box& H,Point A,Point B,double R){
 double L=0.,U=1.;const auto Axis=[&](double A0,double A1,double E){
  const double D=A1-A0;
  if(std::abs(D)<1.e-10)return std::abs(A0)<=E;
  double l=(-E-A0)/D,u=(E-A0)/D; if(l>u)std::swap(l,u);
  L=std::max(L,l);U=std::min(U,u);return L<=U;
 };return Axis(A.X-H.X,B.X-H.X,H.HX+R)&&Axis(A.Y-H.Y,B.Y-H.Y,H.HY+R);
}
struct Graph {
 const Box* Boxes; std::size_t N; std::vector<Point> Nodes; std::vector<std::vector<std::pair<int,double>>> Edges;
 // Legacy ground pawns use a 39 cm sphere. This is intentionally independent of Shilna miniature geometry.
 static constexpr double Radius=39.;
 bool Clear(Point A,Point B)const{for(std::size_t i=0;i<N;++i)if(Clips(Boxes[i],A,B,Radius))return false; return true;}
 template<std::size_t K> explicit Graph(const Box(&V)[K]):Boxes(V),N(K){
  for(const Box& H:V)for(int sx:{-1,1})for(int sy:{-1,1}){
   const Point P{H.X+sx*(H.HX+Radius+3.),H.Y+sy*(H.HY+Radius+3.)};if(Clear(P,P))Nodes.push_back(P);
  }
  Edges.resize(Nodes.size());
  for(int i=0;i<int(Nodes.size());++i)for(int j=0;j<i;++j)if(Clear(Nodes[i],Nodes[j])){
   const double D=Length(Sub(Nodes[i],Nodes[j]));Edges[i].push_back({j,D});Edges[j].push_back({i,D});}
 }
 bool IssueRoute(Queue& Q,Point Cur,Point End,Pace Mode,bool Append,Bounds Area)const{
  const Point Start=Append&&Q.Count?Q.Items[Q.Count-1].Pos:Cur;
  if(!Fits(Start,Area)||!Fits(End,Area)||!Clear(End,End)||!Clear(Start,Start))return false;
  if(Append&&Q.Count&&Length(Sub(Start,End))<=.1&&Q.Items[Q.Count-1].Travel==Mode)return true;
  std::size_t commands=0;if(Append)for(std::size_t i=0;i<Q.Count;++i)commands+=Q.Items[i].IsCommandEnd;
  if(commands>=Queue::Capacity)return false;
  std::vector<int> via;
  if(!Clear(Start,End)){
   const int count=int(Nodes.size());const double inf=std::numeric_limits<double>::infinity();
   std::vector<double> dist(count,inf);
   std::vector<int> prev(count,-1); std::vector<std::uint8_t> closed(count,0);
   for(int i=0;i<count;++i)if(Fits(Nodes[i],Area)&&Clear(Start,Nodes[i]))dist[i]=Length(Sub(Start,Nodes[i]));
   int goal=-1;
   while(true){
    int u=-1;double low=inf;
    for(int i=0;i<count;++i)if(!closed[i]){const auto f=dist[i]+Length(Sub(Nodes[i],End));if(f<low){low=f;u=i;}}
    if(u<0)return false; if(Clear(Nodes[u],End)){goal=u;break;} closed[u]=1;
    for(const auto& edge:Edges[u]){const auto v=edge.first;if(closed[v]||!Fits(Nodes[v],Area))continue;
     const auto n=dist[u]+edge.second;if(n<dist[v]){dist[v]=n;prev[v]=u;}}
   }
   for(int i=goal;i>=0;i=prev[i]) via.push_back(i);
  }
  const auto base=Append?Q.Count:0; if(base+via.size()+1>Queue::RoutedCapacity)return false;
  if(!Append)Q.Clear();for(auto it=via.rbegin();it!=via.rend();++it)Q.Items[Q.Count++]={Nodes[*it],Mode,false,false};
  Q.Items[Q.Count++]={End,Mode,true,false};return true;
 }
 Point Step(Queue& Q,Point Start,double Dt,double Speed)const{
  Queue next=Q;const Point end=Advance(next,Start,Dt,Speed);
  if(Clear(Start,end)){Q=next;return end;}
  // A large frame may span corners; never shortcut the wall joining those legs.
  if(Q.Count&&Clear(Start,Q.Items[0].Pos)&&next.Count<Q.Count){const auto first=Q.Items[0].Pos;Q.Pop();return first;}
  return Start;
 }
};
inline const Graph* Board(int i){
 switch(i){case 0:{static const Graph g(AlderQuay);return &g;}case 1:{static const Graph g(OrchardRise);return &g;}
 case 2:{static const Graph g(KilnFields);return &g;}default:return nullptr;}
}
}
