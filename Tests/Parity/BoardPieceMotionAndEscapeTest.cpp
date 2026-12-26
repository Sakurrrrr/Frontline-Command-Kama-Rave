#include "FCBoardPieceTurn.h"
#include "FCBoardEscapeStep.h"
#include <cassert>
#include <limits>
#include <cstdio>
using namespace FCFullPortOrder;
namespace T=FCBoardPieceTurn;
static int checks=0;
static void check(bool b){++checks;assert(b);}
static bool close(double a,double b){return std::abs(a-b)<1.e-8;}
static double run(int fps){
    double h=0.,d=0.;
    for(int i=0;i<fps;++i){
        auto t=T::Solve(h,T::Pi,1./fps);
        check(std::abs(FCShilnaGroundVehiclePacing::Angle(t.Heading-h))<=4.8/fps+1.e-10);
        check(t.TravelScale>=0.&&t.TravelScale<=1.);
        h=t.Heading;d+=t.TravelScale/fps;
    }
    check(close(h,T::Pi));return d;
}
static void turns(){
    const double baseline=run(30);
    for(int fps:{12,24,60,120,240})check(close(run(fps),baseline));
    check(T::Solve(0.,T::Pi,.025).TravelScale==0.);
    check(T::Solve(.2,.2,.025).TravelScale==1.);
    check(T::Solve(0.,T::Pi/2,.025).TravelScale<.5);
    check(T::Solve(T::Pi-.01,-T::Pi+.01,.025).TravelScale==1.);
    check(T::Solve(.4,2.,0.).Heading==.4);
    check(T::Solve(.4,std::numeric_limits<double>::quiet_NaN(),.025).TravelScale==0.);
    Queue q;q.Items[q.Count++]={{0.,0.},Pace::Move,false};q.Items[q.Count++]={{0.,.0004},Pace::Move,true};
    check(close(T::Aim(q,0.,0.,0.,false),T::Pi/2));
    check(close(T::Aim(q,0.,0.,0.,true),-T::Pi/2));
}
static void corridors(double s){
    namespace E=FCBoardEscapeStep;
    // Synthetic rectangle, narrow corridor. The first side tap fits; its diagonal
    // return goes through the rectangle. Only an offset carried forward clears it.
    const Bounds b{{-s,-14*s},{160*s,14*s}}; const Point from{}, goal{100*s,0.}, next{140*s,0.};
    const auto free=[&](Point a,Point z){
        a=Scale(a,1/s);z=Scale(z,1/s);
        const auto d=Sub(z,a);double lo=0.,hi=1.;
        auto band=[&](double v,double delta,double low,double high){
            if(std::abs(delta)<1.e-12)return v>=low&&v<=high;
            double m=(low-v)/delta,n=(high-v)/delta;if(m>n)std::swap(m,n);
            lo=std::max(lo,m);hi=std::min(hi,n);return lo<=hi;
        };
        return !(band(a.X,d.X,2.,20.)&&band(a.Y,d.Y,-11.,11.));
    };
    auto rebuild=[&](Point,Queue& q){q.Items[q.Count++]={goal,Pace::Move,true};q.Items[q.Count++]={next,Pace::March,true};return true;};
    Queue q;rebuild(from,q);
    check(free(from,{0.,12.*s})&&!free({0.,12.*s},goal)); // old single-leg acceptance
    check(!E::ClearPrefix(q,0,from,32.*s,free));
    check(E::TryDetour(q,from,goal,Pace::Move,b,s,free,rebuild));
    check(q.Count==4&&close(q.Items[1].Pos.X,24.*s));
    Point at=from;for(std::size_t i=0;i<q.Count;++i){check(free(at,q.Items[i].Pos));at=q.Items[i].Pos;}
    check(!q.Items[0].IsCommandEnd&&!q.Items[1].IsCommandEnd&&q.Items[2].IsCommandEnd&&q.Items[3].IsCommandEnd&&q.Items[3].Travel==Pace::March&&close(at.X,next.X));
    Queue locked;rebuild(from,locked);
    check(!E::TryDetour(locked,from,goal,Pace::Move,b,s,[](Point,Point){return false;},rebuild));
    check(locked.Count==2&&close(locked.Items[0].Pos.X,goal.X));
    Queue dup;dup.Items[dup.Count++]={from,Pace::Move,false};rebuild(from,dup);
    check(!E::ClearPrefix(dup,0,from,32*s,free));
}
int main(){turns();corridors(1.);corridors(.273);std::printf("PASS %d assertions; 6 frame rates; blocked/reachable synthetic corridors on 2 coordinate scales; pending orders preserved.\n",checks);}
