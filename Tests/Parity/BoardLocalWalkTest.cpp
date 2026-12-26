#include "FCBoardLocalWalk.h"
#include "FCBoardRoadMask.h"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace FCFullPortOrder;
using namespace FCBoardLocalWalk;
namespace RM=FCBoardRoadMask;
int Total=0;
#define CHECK(v) do{++Total;if(!(v))throw std::runtime_error(std::string("L")+std::to_string(__LINE__)+" " #v);}while(false)
struct Rect {double x0,y0,x1,y1;};
bool Cuts(Point a,Point b,Rect r){
    double t0=0.,t1=1.;
    auto slab=[&](double p,double d,double lo,double hi){
        if(std::abs(d)<1.e-12)return p>=lo&&p<=hi;
        double x=(lo-p)/d,y=(hi-p)/d;if(x>y)std::swap(x,y);
        t0=std::max(t0,x);t1=std::min(t1,y);return t0<=t1;
    };
    return slab(a.X,b.X-a.X,r.x0,r.x1)&&slab(a.Y,b.Y-a.Y,r.y0,r.y1);
}
bool Same(Point a,Point b){return a.X==b.X&&a.Y==b.Y;}
int main(){try{
    for(double scale:{.3,1.,4.})for(bool reverse:{false,true})for(bool rotate:{false,true}){
        Bounds area{{-50*scale,-50*scale},{50*scale,50*scale}};
        auto T=[&](double x,double y){return Point{(rotate?y:x)*scale,(rotate?x:y)*scale};};
        Point s=T(-12.,0.),g=T(14.,0.);if(reverse)std::swap(s,g);
        Point lo=T(-3.,-4.),hi=T(3.,4.);
        int calls=0;
        auto closed=[&](Point a,Point b){
            ++calls;
            return !Cuts(a,b,{lo.X,lo.Y,hi.X,hi.Y});
        };
        std::vector<Point> route{{-1000,-1000}};
        CHECK(Plan(s,g,area,scale,closed,route));CHECK(calls<=MaxTests);
        CHECK(route.size()>=2&&route.size()<=6&&Same(route.back(),g));
        Point prev=s;
        for(auto p:route){CHECK(Fits(p,area)&&closed(prev,p));prev=p;}
        auto expected=route;
        CHECK(Plan(s,g,area,scale,closed,route)&&route.size()==expected.size());
        for(std::size_t k=0;k<route.size();++k)CHECK(Same(route[k],expected[k]));
        CHECK(Plan(s,g,area,scale,[](Point,Point){return true;},route)&&route.size()==1&&Same(route[0],g));
    }
    Bounds area{{-30,-16},{30,16}};std::vector<Point> out{{9,97}};
    int calls=0;
    auto wall=[&](Point a,Point b){++calls;return !Cuts(a,b,{-2,-17,2,17});};
    CHECK(!Plan({-12,0},{12,0},area,1.,wall,out)&&Same(out.front(),{9,97}));
    CHECK(calls<=MaxTests);
    CHECK(!Plan({-12,0},{0,0},area,1.,wall,out)&&Same(out.front(),{9,97}));
    CHECK(!Plan({-12,0},{900,0},area,1.,wall,out)&&Same(out.front(),{9,97}));
    CHECK(!Plan({-12,0},{5,0},area,0.,wall,out)&&Same(out.front(),{9,97}));
    auto zig=[&](Point a,Point b){return !Cuts(a,b,{-4,-17,-2,2})&&!Cuts(a,b,{3,-2,5,17});};
    CHECK(Plan({-13,0},{13,0},area,1.,zig,out));Point p{-13,0};
    for(auto q:out){CHECK(zig(p,q));p=q;}CHECK(Same(p,{13,0}));
    // Abstract tiled loop: shortest top branch is blocked by a tile seam,
    // longer lower branch remains wholly traversable. No geographical data.
    constexpr RM::Run ring[]={{0,1,RM::East|RM::South},{1,2,RM::West|RM::East},{3,1,RM::West|RM::South},
                              {4,1,RM::North|RM::East},{5,2,RM::West|RM::East},{7,1,RM::West|RM::North}};
    const RM::Prepared layer({true,4,2,1.,ring,6});
    const Bounds loop{{0.,0.},{4.,2.}};const Point a{.5,.5},b{3.5,.5};
    auto seam=[](Point a,Point b){return !Cuts(a,b,{1.9,0.,2.1,1.});};
    CHECK(layer.Ready()); CHECK(RM::Path(layer,a,b,loop,seam,out,.2));CHECK(out.size()==3&&Same(out.back(),b));
    p=a;for(auto q:out){CHECK(seam(p,q));p=q;}
    auto both=[](Point a,Point b){return !Cuts(a,b,{1.9,0.,2.1,2.});};
    CHECK(!RM::Path(layer,a,b,loop,both,out,.2)&&out.size()==3&&Same(out.back(),b));
    Queue queue;CHECK(FCFullPortOrder::Issue(queue,a,Pace::Move,false,loop));
    CHECK(RM::Issue(layer,queue,a,b,Pace::March,true,loop,seam,.2));
    CHECK(queue.Count==4&&queue.Items[0].IsCommandEnd&&!queue.Items[1].IsCommandEnd&&queue.Items[3].IsCommandEnd);
    auto before=queue;
    CHECK(!RM::Issue(layer,queue,b,a,Pace::March,true,loop,both,.2));
    CHECK(queue.Count==before.Count&&Same(queue.Items[3].Pos,b));
    std::cout<<"PASS "<<Total<<" neutral local-board/branch checks\n";return 0;
}catch(std::exception const&e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
