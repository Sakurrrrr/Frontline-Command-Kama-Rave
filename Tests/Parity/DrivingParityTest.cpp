// Deterministic gameplay movement regression, no Unreal, graphics, sockets, or game process.
// Compile this translation unit together with the production FCShilnaWater.cpp.
// Use -DFC_DRIVING_GEOMETRY_BASELINE **only** for testing the old pre-recovery code.
#include "FCShilnaWater.h"
#include "FCShilnaBuildingCollision.h"
#include "FCShilnaFormationTravel.h"
#include "FCShilnaBoardPace.h"
#include "FCShilnaGroundVehiclePacing.h"
#ifndef FC_DRIVING_GEOMETRY_BASELINE
#include "FCShilnaDrivingRecovery.h"
#include "FCShilnaLanRules.h"
#include <fstream>
#include <iterator>
#endif
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <limits>
#include <algorithm>
#include <cmath>

using namespace FCFullPortOrder;
namespace W=FCShilnaWater;
namespace B=FCShilnaBuildingCollision;
namespace F=FCShilnaFormationTravel;
namespace PaceBalance=FCShilnaBoardPace;
static constexpr Bounds Board{{-11800.,-8850.},{11800.,8850.}};
static constexpr Point BridgeA{-9918.86,3397.93}, BridgeB{-9816.50,3329.80};
static constexpr Point BankA{-9115.,1.}, BankB{-9063.,1.}, Wet{1748.148219,686.772474};
#define REQUIRE(cond) do{if(!(cond))throw std::runtime_error(std::string(__FILE__)+":"+std::to_string(__LINE__)+" " #cond);}while(false)

static bool SamePoint(Point a,Point b){return Length(Sub(a,b))<1.e-6;}
static bool Safe(Point a,Point b){return W::ClearSegment(a,b)&&B::ClearSegment(a,b);}
static bool SameQueue(const Queue& a,const Queue& b){
    if(a.Count!=b.Count)return false;
    for(std::size_t i=0;i<a.Count;++i)
        if(!SamePoint(a.Items[i].Pos,b.Items[i].Pos)||a.Items[i].Travel!=b.Items[i].Travel||
           a.Items[i].IsCommandEnd!=b.Items[i].IsCommandEnd)return false;
    return true;
}
static std::vector<Waypoint> Ends(const Queue& q){
    std::vector<Waypoint> out;
    REQUIRE(q.Count<=q.Items.size());
    for(std::size_t i=0;i<q.Count;++i)if(q.Items[i].IsCommandEnd)out.push_back(q.Items[i]);
    return out;
}
static void SameEnds(const Queue& a,const Queue& b){
    const auto x=Ends(a),y=Ends(b);REQUIRE(x.size()==y.size());
    for(std::size_t i=0;i<x.size();++i){REQUIRE(SamePoint(x[i].Pos,y[i].Pos));REQUIRE(x[i].Travel==y[i].Travel);}
}
static double CheckRoute(const Queue& q,Point cur,Point goal){
    REQUIRE(q.Count&&q.Items[q.Count-1].IsCommandEnd&&SamePoint(q.Items[q.Count-1].Pos,goal));
    double dist=0.;
    for(std::size_t i=0;i<q.Count;++i){
        const auto p=q.Items[i].Pos;
        REQUIRE(Fits(p,Board)&&W::CanStand(p)&&Safe(cur,p));
        dist+=Length(Sub(p,cur));cur=p;
    }
    return dist;
}
static void Walk(Queue q,Point cur,Point goal,double speed,double dt){
    CheckRoute(q,cur,goal);
    const auto wanted=Ends(q);
    std::size_t completed=0;double progressed=0.;
    for(int tick=0;q.Count&&tick<160000;++tick){
        const auto before=Ends(q);
        Point next{};
        REQUIRE(W::Advance(q,cur,dt,speed,next));
        REQUIRE(Finite(next)&&Fits(next,Board)&&Safe(cur,next));
        const double leg=Length(Sub(next,cur));
        REQUIRE(leg<=speed*1.35*dt+1.e-6); // no unchecked teleport across a short leg
        progressed+=leg;cur=next;
        const auto after=Ends(q);
        REQUIRE(after.size()<=before.size());completed+=before.size()-after.size();
        REQUIRE(progressed<1000000.); // loop/cycle guard independent of wall clock
    }
    REQUIRE(!q.Count&&SamePoint(cur,goal)&&completed==wanted.size());
}
struct Crossing {int House;Point Start,Goal,Inside;};
static Crossing HouseFixture(){
    for(int i=0;i<B::Detail::N;++i){
        const auto& h=B::Detail::Rows[i];
        const Point c{h.X,h.Y};const double r=h.HX+9.;
        const Point a{c.X-h.C*r,c.Y-h.S*r},z{c.X+h.C*r,c.Y+h.S*r};
        if(!Fits(a,Board)||!Fits(z,Board)||!W::CanStand(a)||!W::CanStand(z)||
           !W::ClearSegment(a,z)||B::ClearSegment(a,z)||!B::BlocksPoint(c))continue;
        // Only pick a demonstrably isolated obstacle (clear exterior), not a route that
        // happened to pass. Such an authored building must be navigable on a correct planner.
        const auto outer=B::Corners(i,2.);
        bool isolated=true;
        for(int k=0;k<4;++k)if(!Safe(outer[k],outer[(k+1)%4]))isolated=false;
        if(!isolated)continue;
        bool access=false,exit=false;
        for(const auto p:outer){access|=Safe(a,p);exit|=Safe(z,p);}
        if(access&&exit)return {i,a,z,c};
    }
    throw std::runtime_error("No suitable isolated authored building; map fixture changed.");
}
static void Geometry(const Crossing& f){
    Queue q;REQUIRE(Safe(BridgeA,BridgeB));
    REQUIRE(W::Issue(q,BridgeA,BridgeB,Pace::Move,false,Board));
    REQUIRE(Ends(q).size()==1);
    // Opposite shores unconnected here. The authored bridge must still be usable.
    REQUIRE(W::CanStand(BankA)&&W::CanStand(BankB)&&!W::ClearSegment(BankA,BankB));
    Queue detour;REQUIRE(W::Issue(detour,BankA,BankB,Pace::March,false,Board));
    REQUIRE(detour.Count>1&&CheckRoute(detour,BankA,BankB)>Length(Sub(BankB,BankA)));
    const double speed=PaceBalance::Cruise(0,6);
    Walk(q,BridgeA,BridgeB,speed,1./60.);
    Walk(detour,BankA,BankB,speed,.125);
    REQUIRE(!B::ClearSegment(f.Start,f.Goal));
    Queue around;
    REQUIRE(W::Issue(around,f.Start,f.Goal,Pace::Move,false,Board));
    REQUIRE(around.Count>=2&&CheckRoute(around,f.Start,f.Goal)>Length(Sub(f.Goal,f.Start)));
    // A long frame that would cross the corner must split or stop at the corner, never clip.
    Walk(around,f.Start,f.Goal,speed,.0166666667);
    Walk(around,f.Start,f.Goal,speed,.25);
    std::cout<<"PASS real bridge, riverbank detour, house "<<f.House<<" ("
             <<f.Start.X<<","<<f.Start.Y<<" -> "<<f.Goal.X<<","<<f.Goal.Y<<"), short/long simulation steps\n";
}
static void QueueAtomic(const Crossing& f){
    Queue q;REQUIRE(W::Issue(q,f.Start,f.Goal,Pace::Move,false,Board));
    REQUIRE(W::Issue(q,f.Start,f.Start,Pace::March,true,Board));
    REQUIRE(W::Issue(q,f.Start,f.Goal,Pace::Move,true,Board));
    REQUIRE(Ends(q).size()==3);
    const auto initial=q;
    for(Point invalid:{f.Inside,Wet,{Board.Max.X+1.,0.},{std::numeric_limits<double>::quiet_NaN(),0.}}){
        for(bool append:{false,true}){
            REQUIRE(!W::Issue(q,f.Start,invalid,Pace::March,append,Board));
            REQUIRE(SameQueue(q,initial));
        }
    }
    Walk(q,f.Start,f.Goal,PaceBalance::Cruise(0,6),.2);
    // A stale direct command points through a real building: a frame guard may
    // reject it, but must not silently consume it or move the unit.
    Queue stale;stale.Items[stale.Count++]={f.Goal,Pace::Move,true};Point next{};
    const auto keep=stale;
    REQUIRE(!W::Advance(stale,f.Start,10.,300.,next));
    REQUIRE(SameQueue(keep,stale)&&SamePoint(f.Start,next));
    std::cout<<"PASS invalid-water/building/board/NaN append and replace leave the exact queue unchanged\n";
}
static double Cross(Point a,Point b,Point c){return (b.X-a.X)*(c.Y-a.Y)-(b.Y-a.Y)*(c.X-a.X);}
static bool ProperCross(Point a,Point b,Point c,Point d){
    return Cross(a,b,c)*Cross(a,b,d)<0&&Cross(c,d,a)*Cross(c,d,b)<0;
}
static void Formation(){
    // Adjacent strips of *actual* clear bridge geometry. Determine if a symmetric narrow
    // formation fits; do not assume there are no railings/houses outside the centre line.
    const auto d=Sub(BridgeB,BridgeA);const double len=Length(d);
    const Point lateral{-d.Y/len,d.X/len};
    std::vector<Point> from,slots;double spacing=0.;
    for(double Gap:{8.,6.,4.,3.,2.}){
        from.clear();slots.clear();bool safe=true;
        for(int i=0;i<3;++i){
            const auto o=Scale(lateral,(i-1)*Gap);
            from.push_back(Add(BridgeA,o));slots.push_back(Add(BridgeB,o));
            if(!Safe(from.back(),slots.back())||!W::CanStand(from.back())||!W::CanStand(slots.back()))safe=false;
        }
        if(safe){spacing=Gap;break;}
    }
    REQUIRE(spacing>0.);
    std::reverse(from.begin(),from.end());
    const auto assignment=F::Assign(from,slots);
    REQUIRE(assignment==F::Indices({2,1,0}));
    for(std::size_t i=0;i<from.size();++i){
        REQUIRE(Safe(from[i],slots[assignment[i]]));
        for(std::size_t j=i+1;j<from.size();++j)
            REQUIRE(!ProperCross(from[i],slots[assignment[i]],from[j],slots[assignment[j]]));
        Queue q;REQUIRE(W::Issue(q,from[i],slots[assignment[i]],Pace::Move,false,Board));
        Walk(q,from[i],slots[assignment[i]],PaceBalance::Cruise(0,6),.1);
        // A pending command's endpoint, rather than its current actor position, is the approach
        // origin for the next formation assignment.
        Point p=F::ApproachOrigin(from[i],q,true);REQUIRE(SamePoint(p,slots[assignment[i]]));
        REQUIRE(SamePoint(F::ApproachOrigin(from[i],q,false),from[i]));
    }
    std::cout<<"PASS real bridge 3-lane assignment, nominal lane gap "<<spacing<<", no avoidable crossing among same-command group\n";
}
static void HalfPace(){
    // Time-integration check using the production card pace and route integrator, not just
    // compile-time value comparison. Compare two virtual movement clocks over the same clear chord.
    const double d=Length(Sub(BridgeB,BridgeA));
    for(Pace kind:{Pace::Move,Pace::March}){
        for(int local:{1,3,6,9,15,18,21}){
            const double slow=PaceBalance::Cruise(0,local),old=slow/PaceBalance::UnitMovementMultiplier;
            REQUIRE(slow>0.&&old>slow&&PaceBalance::UnitMovementMultiplier==.5);
            Queue q;REQUIRE(W::Issue(q,BridgeA,BridgeB,kind,false,Board));Queue fast=q;
            // Small enough interval to prevent reaching goal, independent of card or march factor.
            const double dt=d/(4.*old*1.35);Point a,b;
            REQUIRE(W::Advance(q,BridgeA,dt,slow,a)&&W::Advance(fast,BridgeA,dt,old,b));
            REQUIRE(std::abs(Length(Sub(a,BridgeA))-.5*Length(Sub(b,BridgeA)))<1.e-5);
            REQUIRE(q.Count==fast.Count&&q.Count>0);
        }
    }
    std::cout<<"PASS x0.5 actual Move/March displacement for representative cards on the same dry route\n";
}
#ifndef FC_DRIVING_GEOMETRY_BASELINE
namespace D=FCShilnaDrivingRecovery;
static void VehicleClearance(const Crossing& f){
    const double r=D::VehicleClearance;
    REQUIRE(r>1.);
    const Point d=Sub(BridgeB,BridgeA);const auto n=Scale(Point{-d.Y,d.X},1./Length(d));
    Queue q;REQUIRE(W::Issue(q,BridgeA,BridgeB,Pace::Move,false,Board,r));
    auto p=BridgeA;
    for(int tick=0;q.Count&&tick<16000;++tick){
        Point next;
        REQUIRE(W::Advance(q,p,.1,PaceBalance::Cruise(0,6),next,r));
        REQUIRE(B::ClearSegment(p,next,r));
        REQUIRE(W::ClearSegment(Add(p,Scale(n,r)),Add(next,Scale(n,r))));
        REQUIRE(W::ClearSegment(Add(p,Scale(n,-r)),Add(next,Scale(n,-r))));
        p=next;
    }
    REQUIRE(!q.Count&&SamePoint(p,BridgeB));
    // The tight building corner is independently checked with the vehicle margin.
    Queue around;REQUIRE(W::Issue(around,f.Start,f.Goal,Pace::Move,false,Board,r));
    Point at=f.Start;
    for(std::size_t i=0;i<around.Count;++i){REQUIRE(B::ClearSegment(at,around.Items[i].Pos,r));at=around.Items[i].Pos;}
    at=f.Start;
    for(int tick=0;around.Count&&tick<16000;++tick){
        Point next;REQUIRE(W::Advance(around,at,.075,PaceBalance::Cruise(0,6),next,r));
        REQUIRE(B::ClearSegment(at,next,r));at=next;
    }
    REQUIRE(!around.Count&&SamePoint(at,f.Goal));
    std::cout<<"PASS vehicle clearance "<<r<<" across actual narrow bridge and around real house\n";
}
static void RepairedFormation(){
    const Point center{-11588.05,5952.3},a{-11728.05,5832.3},b{-11728.05,6072.3};
    const auto left=Target(0,2,center,Board,Pattern::Row,72.);
    const auto blocked=Target(1,2,center,Board,Pattern::Row,72.);
    REQUIRE(W::CanStand(center)&&W::CanStand(left)&&!W::CanStand(blocked));
    Queue qa,qb;
    REQUIRE(W::IssueFormation(qa,a,left,center,Pace::Move,false,Board));
    REQUIRE(W::IssueFormation(qb,b,blocked,center,Pace::March,false,Board,1.,[&](Point p){return Length(Sub(p,left))>=12.;}));
    const auto safeTarget=qb.Items[qb.Count-1].Pos;
    REQUIRE(W::CanStand(safeTarget)&&Length(Sub(safeTarget,blocked))<=24.00001&&!SamePoint(blocked,safeTarget));
    REQUIRE(Length(Sub(safeTarget,left))>=12.&&SamePoint(qa.Items[qa.Count-1].Pos,left));
    CheckRoute(qa,a,left);CheckRoute(qb,b,safeTarget);
    const auto old=qb;
    for(bool append:{false,true}){
        REQUIRE(!W::IssueFormation(qb,b,blocked,center,Pace::Move,append,Board,1.,[](Point){return false;}));
        REQUIRE(SameQueue(qb,old));
        const Point wetCenter{-9221,-99},drySlot{-9257,-99};
        REQUIRE(!W::OnDryLand(wetCenter)&&W::OnDryLand(drySlot));
        REQUIRE(!W::IssueFormation(qb,b,drySlot,wetCenter,Pace::Move,append,Board));
        REQUIRE(SameQueue(qb,old));
    }
    std::cout<<"PASS real formation with wall-blocked slot repaired nearby; occupied and wet-center targets rejected atomically\n";
}
static void Recovery(){
    D::State state;
    REQUIRE(!state.Waiting()&&!state.Exhausted());
    int requests=0;
    for(int frame=0;frame<1000;++frame){
        state.Block(); // callback rejects every potential route throughout the simulation
        if(state.Poll(.05)){++requests;state.Progress(.1);}
    }
    REQUIRE(requests==D::MaxAttempts&&state.Exhausted()&&!state.Waiting());
    REQUIRE(!state.Poll(1.));
    state.Reset();state.Block();
    REQUIRE(!state.Poll(0.)&&!state.Poll(std::numeric_limits<double>::quiet_NaN())&&state.Waiting());
    REQUIRE(!state.Poll(.1)&&state.Waiting());
    REQUIRE(state.Poll(.2)&&!state.Waiting());
    state.Progress(24.);REQUIRE(!state.Exhausted()&&!state.Waiting()&&state.Attempts==0);
    std::cout<<"PASS "<<requests<<" bounded recovery attempts with cooldown (no frame-by-frame route spam), genuine progress/new order reset\n";
}
static void Repair(const Crossing& f){
    Queue q;
    q.Items[q.Count++]={f.Inside,Pace::Move,false}; // obsolete unsafe internal waypoint
    q.Items[q.Count++]={f.Goal,Pace::Move,true};
    q.Items[q.Count++]={f.Start,Pace::March,true};
    q.Items[q.Count++]={f.Goal,Pace::Move,true};
    const auto before=q;
    REQUIRE(W::Repair(q,f.Start,Board));
    SameEnds(before,q);CheckRoute(q,f.Start,f.Goal);
    Walk(q,f.Start,f.Goal,PaceBalance::Cruise(0,6),.15);
    auto invalid=before;invalid.Items[invalid.Count-1].Pos=f.Inside;
    const auto original=invalid;
    REQUIRE(!W::Repair(invalid,f.Start,Board));REQUIRE(SameQueue(invalid,original));
    Queue rejected=before;
    REQUIRE(!W::Repair(rejected,f.Start,Board,1.,[](Point,Point){return false;}));
    REQUIRE(SameQueue(before,rejected));
    // Independent external-blocker contract: deny first leg of the straight bridge route.
    // Nearby legal lateral/shorter legs may recover, but the callback must authorize the actual first leg.
    Queue bridge;REQUIRE(W::Issue(bridge,BridgeA,BridgeB,Pace::Move,false,Board));
    const auto originalBridge=bridge;
    const auto shortLeg=[](Point a,Point b){return Length(Sub(a,b))<=48.000001;};
    REQUIRE(W::Repair(bridge,BridgeA,Board,1.,shortLeg));
    REQUIRE(bridge.Count>1&&shortLeg(BridgeA,bridge.Items[0].Pos));
    SameEnds(originalBridge,bridge);CheckRoute(bridge,BridgeA,BridgeB);
    std::cout<<"PASS repair skips obsolete intermediate point, preserves ordered command endpoints/paces, rolls back invalid suffix; external FirstLeg authorization honored\n";
}
// Exercise the real LAN server's movement tick with one controlled route and the common
// authored collision geometry. Neutral fixture guildmates remain idle; no client or socket.
static std::string ReadCatalog(const char* path){
    std::ifstream in(path,std::ios::binary);REQUIRE(in.good());
    return {std::istreambuf_iterator<char>(in),{}};
}
static void LanIntegration(const Crossing& f,const char* cardFile,const char* hqFile){
    namespace L=ShilnaLan;
    auto cards=FCCatalogData::Parse(ReadCatalog(cardFile),false),hq=FCCatalogData::Parse(ReadCatalog(hqFile),true);
    L::Game g;FCMatch::Config cfg;cfg.Map=FCMatch::World::Shilna;cfg.Minutes=30;cfg.Limit=3000;cfg.StartingReserve=1500;
    REQUIRE(g.configure(cfg,cards,hq)&&g.join(true)==0&&g.join(false)==1);
    g.ready=3;REQUIRE(g.begin(0));g.ready=3;REQUIRE(g.begin(0)&&g.running);
    for(auto& u:g.units)u.hold=true;
    L::Unit* u=nullptr;
    for(auto& actor:g.units)if(actor.active()&&actor.seat==0&&actor.vehicle()&&actor.type!=48){u=&actor;break;}
    REQUIRE(u);const int id=u->id;
    const auto set=[&](){u=g.find(id);u->pos=f.Start;u->yaw=0.;u->path.Clear();u->recovery.Reset();u->paceRamp.Reset();u->enter=-1;};
    set();
    // An actual queue accepted by game tick before a stale internal waypoint was obstructed.
    u->path.Items[u->path.Count++]={f.Inside,Pace::Move,false};
    u->path.Items[u->path.Count++]={f.Goal,Pace::Move,true};
    u->path.Items[u->path.Count++]={f.Start,Pace::March,true};
    const auto wanted=Ends(u->path);bool waited=false,attempted=false;
    for(int tick=0;tick<600&&u->path.Count;++tick){
        REQUIRE(!g.result);g.tick();
        if(u->recovery.Waiting()){
            waited=true;const auto before=u->path;const int attempts=u->recovery.Attempts;
            REQUIRE(!g.issue(0,id,L::Move,0,f.Inside,false));
            REQUIRE(SameQueue(before,u->path)&&u->recovery.Waiting()&&u->recovery.Attempts==attempts);
        }
        attempted|=u->recovery.Attempts>0;
        REQUIRE(W::CanStand(u->pos,u->clearance())&&!u->recovery.Exhausted());
        const auto remaining=Ends(u->path);REQUIRE(remaining.size()<=wanted.size());
        for(std::size_t i=0;i<remaining.size();++i){
            const auto& want=wanted[wanted.size()-remaining.size()+i];
            REQUIRE(SamePoint(remaining[i].Pos,want.Pos)&&remaining[i].Travel==want.Travel);
        }
    }
    REQUIRE(waited&&attempted&&!u->path.Count&&SamePoint(u->pos,f.Start));
    // When no route can exist, the server must halt and retain the goal, not clear it or spin.
    set();u->path.Items[u->path.Count++]={f.Inside,Pace::Move,true};
    bool exhausted=false;
    for(int tick=0;tick<150;++tick){
        REQUIRE(!g.result);g.tick();
        if(u->recovery.Exhausted()){exhausted=true;break;}
    }
    REQUIRE(exhausted&&u->path.Count==1&&SamePoint(u->path.Items[0].Pos,f.Inside));
    const auto at=u->pos;
    for(int tick=0;tick<20;++tick){g.tick();REQUIRE(u->path.Count==1&&SamePoint(u->pos,at));}
    REQUIRE(g.issue(0,id,L::Move,0,f.Goal,false));
    REQUIRE(!u->recovery.Exhausted()&&u->recovery.Attempts==0);
    for(int tick=0;u->path.Count&&tick<600;++tick)g.tick();
    REQUIRE(!u->path.Count&&SamePoint(u->pos,f.Goal));
    std::cout<<"PASS actual LAN Game movement tick recovers stale waypoint, rejects invalid re-order, preserves impossible goal at bounded stop, resumes on legitimate new order\n";
}
// Opt-in pending acceptance: separate commands and live positions, not just the
// formation-assignment optimization. Keep failure explicit until a real traffic solver exists.
static bool HeadOn(const char* cardFile,const char* hqFile){
    namespace L=ShilnaLan;
    auto cards=FCCatalogData::Parse(ReadCatalog(cardFile),false),hq=FCCatalogData::Parse(ReadCatalog(hqFile),true);
    L::Game g;FCMatch::Config cfg;cfg.Map=FCMatch::World::Shilna;cfg.Minutes=30;cfg.Limit=3000;
    REQUIRE(g.configure(cfg,cards,hq)&&g.join(true)==0&&g.join(false)==1);
    g.ready=3;REQUIRE(g.begin(0));g.ready=3;REQUIRE(g.begin(0)&&g.running);
    for(auto& u:g.units)u.hold=true;
    std::vector<L::Unit*> vehicles;
    for(auto& u:g.units)if(u.seat==0&&u.active()&&u.vehicle()&&u.type!=48)vehicles.push_back(&u);
    REQUIRE(vehicles.size()>=2);
    auto& a=*vehicles[0];auto& b=*vehicles[1];
    const auto delta=Sub(BridgeB,BridgeA);const auto unit=Scale(delta,1./Length(delta));
    // Goal points lie beyond the other start so neither initial target is occupied.
    const auto aStart=BridgeA,bStart=BridgeB, aGoal=Add(BridgeB,Scale(unit,10.)),bGoal=Add(BridgeA,Scale(unit,-10.));
    REQUIRE(W::CanStand(aStart,a.clearance())&&W::CanStand(bStart,b.clearance()));
    REQUIRE(W::CanStand(aGoal,a.clearance())&&W::CanStand(bGoal,b.clearance()));
    a.pos=aStart;b.pos=bStart;
    REQUIRE(g.issue(0,a.id,L::Move,0,aGoal,false)&&g.issue(0,b.id,L::Move,0,bGoal,false));
    // Relative positions between server ticks catch head-on tunnelling even if neither
    // sampled endpoint lands at exactly the same coordinate.
    double closest=Length(Sub(a.pos,b.pos));
    const auto gap=std::max(1.,a.clearance()+b.clearance());
    for(int tick=0;tick<600&&(a.path.Count||b.path.Count);++tick){
        REQUIRE(!g.result);
        const auto start=Sub(a.pos,b.pos);g.tick();
        REQUIRE(W::CanStand(a.pos,a.clearance())&&W::CanStand(b.pos,b.clearance()));
        const auto finish=Sub(a.pos,b.pos),step=Sub(finish,start);
        const double denom=step.X*step.X+step.Y*step.Y;
        const double t=denom>1.e-12?std::clamp(-(start.X*step.X+start.Y*step.Y)/denom,0.,1.):0.;
        closest=std::min(closest,Length(Add(start,Scale(step,t))));
    }
    const bool arrived=!a.path.Count&&!b.path.Count&&SamePoint(a.pos,aGoal)&&SamePoint(b.pos,bGoal);
    const bool clear=closest+1.e-5>=gap;
    std::cout<<(arrived&&clear?"PASS ":"PENDING/FAIL ")<<"independent head-on bridge commands: closest swept gap="<<closest
             <<", required="<<gap<<", both arrived="<<arrived<<"\n";
    // A real stationary unit at the destination must not be treated as an arrival.
    // Once it receives a separate move-away command, the original order should finish unaided.
    a.pos=aStart;b.pos=bStart;
    a.path.Clear();b.path.Clear();a.recovery.Reset();b.recovery.Reset();
    a.paceRamp.Reset();b.paceRamp.Reset();a.trafficRetry=b.trafficRetry=0.;a.trafficWaiting=b.trafficWaiting=false;
    REQUIRE(g.issue(0,a.id,L::Move,0,bStart,false));
    bool held=false;bool stationaryClear=true;
    for(int tick=0;tick<150;++tick){
        REQUIRE(!g.result);g.tick();
        held|=a.trafficWaiting;
        stationaryClear&=Length(Sub(a.pos,b.pos))+1.e-5>=gap;
    }
    const auto ends=Ends(a.path);
    const bool retained=held&&ends.size()==1&&SamePoint(ends[0].Pos,bStart)&&!SamePoint(a.pos,bStart)&&SamePoint(b.pos,bStart);
    REQUIRE(g.issue(0,b.id,L::Move,0,aGoal,false));
    for(int tick=0;tick<600&&(a.path.Count||b.path.Count);++tick){
        REQUIRE(!g.result);g.tick();stationaryClear&=Length(Sub(a.pos,b.pos))+1.e-5>=gap;
    }
    const bool resumed=!a.path.Count&&!b.path.Count&&SamePoint(a.pos,bStart)&&SamePoint(b.pos,aGoal);
    const bool valid=stationaryClear&&retained&&resumed;
    std::cout<<(valid?"PASS ":"PENDING/FAIL ")<<"stationary occupied destination: waiting/retained="<<retained
             <<", clearance="<<stationaryClear<<", arrived after blocker left="<<resumed<<"\n";
    return arrived&&clear&&valid;
}
static bool TightYield(){
    // Find a genuine clear patch of authored land. Then reproduce a near-contact symmetric
    // head-on case at 8.05 spacing: forward-biased lateral candidates previously clip the neighbour.
    Point base{};bool found=false;
    for(double y=-7000.;y<=7000.&&!found;y+=200.)for(double x=-10000.;x<=10000.;x+=200.){
        const Point c{x,y};
        const Point left{c.X-32,c.Y}, right{c.X+32,c.Y}, north{c.X,c.Y+20},south{c.X,c.Y-20};
        if(!W::CanStand(c,4.))continue;
        if(!Safe(left,right)||!Safe(north,south)||!Safe(left,north)||!Safe(north,right)||!Safe(right,south)||!Safe(south,left))continue;
        base=c;found=true;break;
    }
    REQUIRE(found);
    const Point a=base,b=Add(a,{8.05,0}),goal=Add(a,{50.,0});
    REQUIRE(W::CanStand(a,4.)&&W::CanStand(b,4.)&&W::CanStand(goal,4.));
    namespace T=FCShilnaDrivingTraffic;
    T::Grid grid;grid.Put(1,a);grid.Put(2,b);
    REQUIRE(!grid.Free(1,a,Add(a,{1.,0.})));
    Queue q;REQUIRE(W::Issue(q,a,goal,Pace::Move,false,Board,4.));
    const auto before=q;const auto Free=[&](Point p,Point z){return grid.Free(1,p,z);};
    const bool yield=W::Yield(q,a,Board,4.,Free);
    bool ok=yield&&q.Count>1&&Free(a,q.Items[0].Pos);
    if(ok){SameEnds(before,q);CheckRoute(q,a,goal);}else REQUIRE(SameQueue(before,q));
    std::cout<<(ok?"PASS ":"PENDING/FAIL ")<<"near-contact traffic yield at gap 8.05 (open patch "<<a.X<<","<<a.Y<<"): clear non-forward escape="<<ok<<"\n";
    return ok;
}
// Regression: in a clear street a single yield must pass a stationary queue,
// not steer back into it immediately and ask for another yield. Includes an
// occupied dead-end: keep the original destination and every queued order.
static void ParkedRowPass(){
    namespace T=FCShilnaDrivingTraffic;
    Point a{};bool found=false;constexpr double r=4.;
    for(double y=-7000.;y<=7000.&&!found;y+=200.)for(double x=-10000.;x<=10000.;x+=200.){
        bool clear=true;
        for(int yy=-20;yy<=20&&clear;yy+=2)for(int xx=-4;xx<=72&&clear;xx+=2)
            clear=W::CanStand({x+xx,y+yy},r);
        if(clear){a={x,y};found=true;break;}
    }
    REQUIRE(found); const auto pos=[&](double x,double y){return Add(a,{x,y});};
    T::Grid grid; grid.Put(9,a);
    for(int k=0;k<3;++k)grid.Put(k,pos(8.05+9.*k,0.));
    const auto free=[&](Point p,Point q){return grid.Free(9,p,q);};
    Queue cmd;REQUIRE(W::Issue(cmd,a,pos(64,0),Pace::Move,false,Board,r));
    REQUIRE(W::Issue(cmd,a,pos(70,0),Pace::March,true,Board,r));
    const Queue original=cmd;
    REQUIRE(!free(a,pos(1.,0.)) && W::Yield(cmd,a,Board,r,free));SameEnds(original,cmd);
    Point last=a;
    for(std::size_t k=0;k<cmd.Count;++k){
        REQUIRE(free(last,cmd.Items[k].Pos)); REQUIRE(B::ClearSegment(last,cmd.Items[k].Pos,r));last=cmd.Items[k].Pos;
    }
    auto held=Queue{};REQUIRE(W::Issue(held,a,pos(8.05,0),Pace::Move,false,Board,r));const auto before=held;
    REQUIRE(!W::Yield(held,a,Board,r,free));REQUIRE(SameQueue(held,before));
    std::cout<<"PASS one checked manoeuvre passes three parked units; occupied endpoint waits unchanged\n";
    // Grid accepts a direction predicate and uses the same swept separator as a real move.
    Queue away,approaching;const auto neighbor=pos(17.,0);
    REQUIRE(W::Issue(away,neighbor,pos(70,0),Pace::Move,false,Board,4.));
    REQUIRE(W::Issue(approaching,neighbor,a,Pace::Move,false,Board,4.));
    const auto dir=Sub(pos(30,0),a);
    REQUIRE(!T::Opposing(dir,neighbor,away)&&T::Following(dir,neighbor,away));
    REQUIRE(T::Opposing(dir,neighbor,approaching)&&!T::Following(dir,neighbor,approaching));
    auto lane=original;const auto allFree=[](Point,Point){return true;};
    REQUIRE(W::Lane(lane,a,Board,4.,allFree)&&lane.Count==original.Count+2&&lane.Items[0].IsTrafficVia);
    SameEnds(original,lane);
    REQUIRE(!W::Lane(lane,a,Board,4.,allFree));
    REQUIRE(W::Yield(lane,a,Board,4.,allFree));
    REQUIRE(SameQueue(lane,original));
    std::cout<<"PASS pre-emptive right lane is for oncoming not following; obsolete passing points removed without deleting player orders\n";

}
// Across-map regression; a failed planner must not install a partial/invalid queue.
static void LongRoutes(){
    unsigned rng=761279u;const auto draw=[&](){rng=1664525u*rng+1013904223u;return (double(rng)/4294967296.0);};
    const auto pick=[&](){for(int i=0;i<1000;++i){Point a{-11000.+22000.*draw(),-8100.+16200.*draw()};if(W::CanStand(a,4.))return a;}throw std::runtime_error("No clear sampled spot");};
    int successes=0,totalLegs=0;
    for(int i=0;i<96;++i){
        Point a=pick(),b=pick();
        while(Length(Sub(a,b))<6000.)b=pick();
        Queue q;
        if(!W::Issue(q,a,b,Pace::Move,false,Board,4.)){REQUIRE(q.Count==0);if(i<4)std::cout<<"unrouted fixture "<<i<<" "<<a.X<<","<<a.Y<<" -> "<<b.X<<","<<b.Y<<"\n";continue;}
        ++successes;totalLegs+=int(q.Count);Point cur=a;
        for(std::size_t j=0;j<q.Count;++j){const auto v=q.Items[j].Pos; REQUIRE(B::ClearSegment(cur,v,4.)&&W::ClearSegment(cur,v)&&W::CanStand(v,4.));cur=v;}
        REQUIRE(SamePoint(cur,b));
    }
    std::cout<<"LONG routes: "<<successes<<"/96, footprint-safe legs "<<totalLegs<<", authored solids "<<B::Detail::N<<"\n";
    REQUIRE(successes>=92);
}
#endif
int main(int argc,char** argv){
    try{
        const auto f=HouseFixture();
        Geometry(f);QueueAtomic(f);Formation();HalfPace();
#ifndef FC_DRIVING_GEOMETRY_BASELINE
        VehicleClearance(f); RepairedFormation(); Recovery(); Repair(f);
        REQUIRE(argc==3||argc==4);LanIntegration(f,argv[1],argv[2]);
        if(argc==4&&(std::string(argv[3])=="--long"||std::string(argv[3])=="--all")){LongRoutes();if(std::string(argv[3])=="--long")return 0;}
        if(argc==4){REQUIRE(std::string(argv[3])=="--traffic"||std::string(argv[3])=="--all");const bool headOn=HeadOn(argv[1],argv[2]);const bool tight=TightYield();ParkedRowPass();if(!headOn||!tight)return 2;}
#else
        std::cout<<"BASELINE ONLY (new route repair not tested)\n";
#endif
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}

