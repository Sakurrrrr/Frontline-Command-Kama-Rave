// Independent segment oracle and synthetic fixtures; no map or engine data.
#include "FCBoardLocalWalk.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>
namespace O=FCFullPortOrder;
namespace W=FCBoardLocalWalk;
using O::Point;using O::Bounds;
bool same(Point a,Point b){return std::abs(a.X-b.X)<1.e-8 && std::abs(a.Y-b.Y)<1.e-8;}
bool crosses(Point a,Point b,Bounds box){
    double entry=0.,exit=1.;
    auto axis=[&](double v,double w,double lo,double hi){
        if(std::abs(w-v)<1e-12)return v>=lo && v<=hi;
        double t0=(lo-v)/(w-v),t1=(hi-v)/(w-v);if(t0>t1)std::swap(t0,t1);
        entry=std::max(entry,t0);exit=std::min(exit,t1);return entry<=exit;
    };
    return axis(a.X,b.X,box.Min.X,box.Max.X)&&axis(a.Y,b.Y,box.Min.Y,box.Max.Y);
}
int main(){
    int n=0,worst=0;
    for(double scale:{.4,1.,2.})for(bool flip:{false,true})for(bool rotate:{false,true}){
        auto map=[&](double x,double y){return Point{(rotate?y:x)*scale+9.,(rotate?x:y)*scale-5.};};
        auto normalize=[&](Point a,Point b){return Bounds{{std::min(a.X,b.X),std::min(a.Y,b.Y)},{std::max(a.X,b.X),std::max(a.Y,b.Y)}};};
        auto b=normalize(map(-25.,-25.),map(25.,25.));auto a=map(flip?13.:-13.,.37);auto z=map(flip?-13.:13.,.37);
        auto box=normalize(map(-3.1,-3.1),map(3.1,3.1));
        auto isClear=[&](Point p,Point q){return O::Fits(p,b)&&O::Fits(q,b)&&!crosses(p,q,box);};
        int calls=0;
        auto measured=[&](Point p,Point q){++calls;return isClear(p,q);};
        std::vector<Point> path;
        assert(!isClear(a,z)); assert(W::Plan(a,z,b,scale,measured,path));assert(calls<=W::MaxTests);worst=std::max(calls,worst);
        assert(path.size()>1&&same(path.back(),z));auto last=a;for(auto p:path){assert(!same(last,p)&&isClear(last,p));last=p;}++n;
        calls=0;std::vector<Point> duplicate;assert(W::Plan(a,z,b,scale,measured,duplicate));assert(duplicate.size()==path.size());
        for(size_t i=0;i<path.size();++i)assert(same(duplicate[i],path[i]));++n;
        auto noWall=map(flip?-13.:13.,10.);auto eye=map(flip?13.:-13.,10.);
        calls=0;assert(W::Plan(eye,noWall,b,scale,measured,path)); assert(path.size()==1&&same(path[0],noWall)&&calls==1);++n;
        auto old=path;auto blocked=map(0.,0.);calls=0;assert(!W::Plan(a,blocked,b,scale,measured,path));assert(path.size()==1&&same(path[0],old[0]));++n;
        auto wall=normalize(map(-1.,-30.),map(1.,30.));calls=0;
        auto sealed=[&](Point p,Point q){++calls;return O::Fits(p,b)&&O::Fits(q,b)&&!crosses(p,q,wall);};
        assert(!W::Plan(a,z,b,scale,sealed,path));assert(calls<=W::MaxTests&&path.size()==1&&same(path[0],old[0]));worst=std::max(calls,worst);++n;
        calls=0;assert(!W::Plan(map(-30.,-30.),z,b,scale,measured,path)&&calls==0&&path.size()==1&&same(path[0],old[0]));++n;
    }
    std::cout<<"PASS "<<n<<" independent fictional-grid routes (direct, detour, repeat, blocked goal, sealed wall, out of bounds); max callbacks="<<worst<<"\n";
}