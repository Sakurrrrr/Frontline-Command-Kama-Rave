#pragma once
#include "FCFullPortOrders.h"
#include "FCShilnaBuildingGeometry.h"
#include <vector>

// Pure ground movement geometry for Shilna only, in final board centimetres.
// Nothing added to the world: no per-house actors, no recook of the terrain.
// A garrison is an interaction region; only the individual authored footprints
// are solid. Courtyards and gaps remain traversable. Aircraft do not use this.
namespace FCShilnaBuildingCollision {
using Point=FCFullPortOrder::Point;
namespace Detail {
using FCShilnaBuildingData::Foot;
// Garrison eligibility and physical solidity are independent: a garage, school,
 // shed or warehouse still stops vehicles even if it is not a selectable room.
 inline constexpr Foot Additional[]={
 #include "FCShilnaBuildingSolids.inl"
 };
 inline constexpr Foot AtnyaAdditional[]={
 #include "FCAtnyaBuildingSolids.inl"
 };
 inline constexpr int HomeCount=static_cast<int>(std::size(FCShilnaBuildingData::Rows));
 inline constexpr int AdditionalCount=static_cast<int>(std::size(Additional));
 inline constexpr int N=HomeCount+AdditionalCount;
 struct SolidView{
  constexpr const Foot& operator[](int i)const{
   return i<HomeCount?FCShilnaBuildingData::Rows[i]:Additional[i-HomeCount];
  }
 };
 inline constexpr SolidView Rows{};
 // Keep the original constants available for Shilna-only portable fixtures.
 inline constexpr int RowCount(FCAuthoredMap::Id M){return M==FCAuthoredMap::Id::Atnya?FCShilnaBuildingData::HomeCount(M)+int(std::size(AtnyaAdditional)):N;}
 inline constexpr const Foot& RowAt(FCAuthoredMap::Id M,int i){
  if(M==FCAuthoredMap::Id::Shilna)return Rows[i];
  const int h=FCShilnaBuildingData::HomeCount(M);return i<h?FCShilnaBuildingData::HomeAt(M,i):AtnyaAdditional[i-h];
 }
inline constexpr int NX=192,NY=144;
inline constexpr double X0=-12288.,Y0=-9216.,Tile=128.,PadForIndex=8.;
inline int IX(double x){return static_cast<int>(std::floor((x-X0)/Tile));}
inline int IY(double y){return static_cast<int>(std::floor((y-Y0)/Tile));}
inline bool InBounds(Point p){return p.X>=X0&&p.X<X0+NX*Tile&&p.Y>=Y0&&p.Y<Y0+NY*Tile;}
struct Grid{
 std::array<std::uint32_t,NX*NY+1> Off{};
 std::vector<std::uint32_t> Ids;
 explicit Grid(FCAuthoredMap::Id M){
  const auto visit=[&](int i,auto emit){
   const Foot& h=RowAt(M,i);
   const double c=std::abs(static_cast<double>(h.C)),s=std::abs(static_cast<double>(h.S));
   const double dx=(c*(h.HX+PadForIndex)+s*(h.HY+PadForIndex))/(c*c+s*s)+.001;
   const double dy=(s*(h.HX+PadForIndex)+c*(h.HY+PadForIndex))/(c*c+s*s)+.001;
   const int a=std::clamp(IX(h.X-dx),0,NX-1),b=std::clamp(IX(h.X+dx),0,NX-1);
   const int d=std::clamp(IY(h.Y-dy),0,NY-1),e=std::clamp(IY(h.Y+dy),0,NY-1);
   for(int y=d;y<=e;++y)for(int x=a;x<=b;++x)emit(y*NX+x);
  };
  for(int i=0;i<RowCount(M);++i)visit(i,[&](int k){++Off[k+1];});
  for(std::size_t k=1;k<Off.size();++k)Off[k]+=Off[k-1];
  Ids.resize(Off.back());
  std::vector<std::uint32_t> pos(Off.begin(),Off.end());
  for(int i=0;i<RowCount(M);++i)visit(i,[&](int k){Ids[pos[k]++]=static_cast<std::uint32_t>(i);});
 }
};
inline const Grid& Index(FCAuthoredMap::Id M=FCAuthoredMap::Active()){
 if(M==FCAuthoredMap::Id::Atnya){static const Grid a(M);return a;}
 static const Grid g(M);return g;
}
inline bool ClipAxis(double p,double v,double extent,double& t0,double& t1){
 if(v==0.)return std::abs(p)<=extent;
 double s=(-extent-p)/v,e=(extent-p)/v;
 if(s>e)std::swap(s,e);
 t0=std::max(t0,s);t1=std::min(t1,e);
 return t0<=t1;
}
inline bool Touch(const Foot& h,Point a,Point delta,double r,double& t){
 const double x=a.X-h.X,y=a.Y-h.Y;
 double t0=0.,t1=1.;
 if(!ClipAxis(x*h.C+y*h.S,delta.X*h.C+delta.Y*h.S,h.HX+r,t0,t1)||
    !ClipAxis(-x*h.S+y*h.C,-delta.X*h.S+delta.Y*h.C,h.HY+r,t0,t1))return false;
 t=t0;return true;
}
template<bool Any> inline int Query(Point a,Point b,double r){
 // Invalid input is a blocked segment, never an index usable for Corners.
 if(!FCFullPortOrder::Finite(a)||!FCFullPortOrder::Finite(b)||!std::isfinite(r)||r<0.)return -2;
 const Point delta{b.X-a.X,b.Y-a.Y};
 if(!FCFullPortOrder::Finite(delta))return -2;
 const auto M=FCAuthoredMap::Active();
 double best=2.;int id=-1;
 const auto test=[&](int i){
  double t;
  if(!Touch(RowAt(M,i),a,delta,r,t))return false;
  if(t<best||(t==best&&(id<0||i<id))){best=t;id=i;}
  return true;
 };
 // Broader clearance is supported without trusting the grid envelope.
 if(r>PadForIndex||!InBounds(a)||!InBounds(b)){
  for(int i=0;i<RowCount(M);++i)if(test(i)&&Any)return i;
  return id;
 }
 const auto& g=Index(M);
 int x=IX(a.X),y=IY(a.Y);
 const int ex=IX(b.X),ey=IY(b.Y),sx=delta.X>=0?1:-1,sy=delta.Y>=0?1:-1;
 const double inf=std::numeric_limits<double>::infinity();
 const double txStep=delta.X==0.?inf:Tile/std::abs(delta.X),tyStep=delta.Y==0.?inf:Tile/std::abs(delta.Y);
 double tx=delta.X==0.?inf:(X0+Tile*(x+(sx>0))-a.X)/delta.X;
 double ty=delta.Y==0.?inf:(Y0+Tile*(y+(sy>0))-a.Y)/delta.Y;
 // The inflated grid indexes both cells touching a tile boundary.
 for(int i=0;i<NX+NY+2;++i){
  const int k=y*NX+x;
  for(std::uint32_t j=g.Off[k];j<g.Off[k+1];++j)if(test(static_cast<int>(g.Ids[j]))&&Any)return id;
  if(x==ex&&y==ey)break;
  const double nextX=x==ex?inf:tx,nextY=y==ey?inf:ty;
  if(best<std::min(nextX,nextY))break;
  if(nextX<nextY){x+=sx;tx+=txStep;}
  else{y+=sy;ty+=tyStep;}
 }
 return id;
}
}
// Exact axis-aligned miniature unit box versus authored rotated building footprints.
inline bool OverlapsBox(Point p,Point h){
    if(!FCFullPortOrder::Finite(p)||!FCFullPortOrder::Finite(h)||h.X<0||h.Y<0||
       !Detail::InBounds({p.X-h.X,p.Y-h.Y})||!Detail::InBounds({p.X+h.X,p.Y+h.Y}))return true;
    const auto M=FCAuthoredMap::Active();
    const auto& g=Detail::Index(M);
    const int lx=Detail::IX(p.X-h.X),hx=Detail::IX(p.X+h.X),ly=Detail::IY(p.Y-h.Y),hy=Detail::IY(p.Y+h.Y);
    for(int y=ly;y<=hy;++y)for(int x=lx;x<=hx;++x){
        const int k=y*Detail::NX+x;
        for(auto j=g.Off[k];j<g.Off[k+1];++j){
            const auto& f=Detail::RowAt(M,int(g.Ids[j]));const double dx=p.X-f.X,dy=p.Y-f.Y,c=std::abs(f.C),s=std::abs(f.S);
            if(std::abs(dx)<=h.X+c*f.HX+s*f.HY && std::abs(dy)<=h.Y+s*f.HX+c*f.HY &&
               std::abs(dx*f.C+dy*f.S)<=f.HX+c*h.X+s*h.Y && std::abs(-dx*f.S+dy*f.C)<=f.HY+s*h.X+c*h.Y)return true;
        }
    }
    return false;
}
inline int FirstHit(Point a,Point b,double clearance=1.){return Detail::Query<false>(a,b,clearance);}
inline bool ClearSegment(Point a,Point b,double clearance=1.){return Detail::Query<true>(a,b,clearance)==-1;}
inline bool BlocksPoint(Point a,double clearance=1.){return !ClearSegment(a,a,clearance);}
// Perimeter order, successive corners joined by exterior faces. Use strictly more
// clearance than the collision query to avoid treating grazing the wall as clear.
inline std::array<Point,4> Corners(int id,double clearance=2.){
 std::array<Point,4> out{};
 const auto M=FCAuthoredMap::Active();
 if(id<0||id>=Detail::RowCount(M)||!std::isfinite(clearance)||clearance<0.)return out;
 const auto& h=Detail::RowAt(M,id);
 const double n2=double(h.C)*h.C+double(h.S)*h.S;
 const double u=h.HX+clearance,v=h.HY+clearance;
 const auto p=[&](double x,double y){return Point{h.X+(x*h.C-y*h.S)/n2,h.Y+(x*h.S+y*h.C)/n2};};
 return {p(-u,-v),p(-u,v),p(u,v),p(u,-v)};
}
}
