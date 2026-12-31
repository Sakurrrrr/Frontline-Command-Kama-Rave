#pragma once
#include "FCCombatCatalog.h"
#include "FCFieldOrders.h"
#include "FCFlight.h"
#include "FCBoardCombatRules.h"
#include "FCShilnaWater.h"
#include "FCShilnaForestRules.h"
#include "FCShilnaBoardPace.h"
#include "FCShilnaGroundVehiclePacing.h"
#include "FCBoardPieceTurn.h"
#include "FCShilnaDrivingRecovery.h"
#include "FCShilnaDrivingTraffic.h"
#include "FCShilnaLanWire.h"
#include "scoring_parity.hpp"
#include "FCMatchContract.h"
#include "FCObjectiveRules.h"
#include "FCDeploymentRules.h"
#include "FCShilnaSetupSurface.h"
#include <functional>
#include "FCSoloReserveCatalog.h"
#include "FCShilnaReserve.h"
#include "FCShilnaReserveSpawnData.h"
#include "FCInfantryTransportCatalog.h"

namespace ShilnaLan {
namespace Score = fc::scoring_parity;
struct Unit {
    int id,seat,type,cardId;
    Point pos;
    FCBoardCombat::Health hp{};
    Order::Queue path{};
    int focus=0,disabled=0,riderOf=0,house=-1,enter=-1,flash=0;
    bool depot=false,hold=false,attackMove=false,reverse=false,included=false;
    double yaw=0,cool[3]{};
    FCFlight::Orbit orbit{};
    int flashTarget=0;
    unsigned flashSerial=0;
    bool flashService=false;
    FCShilnaGroundVehiclePacing::Ramp paceRamp{};
    FCShilnaDrivingRecovery::State recovery{};double trafficRetry=0.,trafficLook=0.,trafficFollow=0.,convoyWait=0.;bool trafficWaiting=false;
    bool active()const{return hp.Active()&&!riderOf;}
    bool vehicle()const{return !card().bAir&&FCShilnaGroundVehiclePacing::VehicleRole(card().Role);}
    double clearance()const{return vehicle()?FCShilnaDrivingRecovery::Clearance():FCShilnaDrivingRecovery::FootClearance();}
    const FCCombatCatalog::FCard& card()const{return FCCombatCatalog::Cards[cardId];}
};
struct Game {
    static constexpr int slots=SeatCount;
    int host=0,connected=0,ready=0,result=0,step=0;
    int round=1,replayVotes=0;
    bool seatDeparted=false;
    bool destruction=false,running=false,deployment=false,configured=false;
    int zones[Area::MaximumCount]{}; // bitmask of effective control; 3 = contested
    FCMatch::Config options{};
    FCMatch::DeckSnapshot selections[slots]{};
    std::array<std::vector<FCSoloTreasury::Card>,FCMenu::Groups> shelves{};
    FCFieldOrders::Airfield hangars[slots]{};
    FCSoloTreasury::State wallets[slots]{};
    Point anchors[2]{};
    Order::Bounds board()const{return FCAuthoredMap::Bounds(FCAuthoredMap::ForWorld(options.Map));}
    struct FootShape {Point half; double height;};
    using FootReader=std::function<FootShape(int,int)>;
    using WorldCheck=std::function<bool(Point,FootShape)>;
    FootReader readFoot; WorldCheck worldClear;
    fc_rules::Match control;
    static constexpr auto WalletSide=FCSoloTreasury::Side::First;
    std::vector<Unit> units;
    Score::Match ledger;
    Score::SecondInput second;
    bool occupied(int s)const{return s>=0&&s<slots&&(connected&(1<<s));}
    int freeSeat(int side)const{
        for(int i=side;i<slots;i+=2)if(!occupied(i))return i;
        return -1;
    }
    int join(bool local){
        if(!configured||deployment||running||result||seatsFull())return -1;
        if(local?connected!=0:!occupied(host))return -1;
        const int side=local?int(options.Human):(TeamSize(connected,0)<=TeamSize(connected,1)?0:1);
        int seat=freeSeat(side);
        if(seat<0)return -1;
        connected|=1<<seat;
        ready&=~(1<<seat);
        if(local)host=seat;
        auto& d=selections[seat]; d.Group=local?options.DeckGroup:FCMatch::RivalGroup(options);
        d.Slot=local?options.DeckSlot:0;d.Items=FCMenu::Synthetic().Rows[d.Group][d.Slot];
        return seat;
    }
    bool relocate(int from,int to){
        if(deployment||running||result||!occupied(from)||to<0||to>=slots||occupied(to))return false;
        connected=(connected&~(1<<from))|(1<<to);
        ready&=~((1<<from)|(1<<to));
        std::swap(selections[from],selections[to]);
        if(host==from)host=to;
        return true;
    }
    bool seatsFull()const{return connected==(1<<slots)-1;}
    Unit* find(int id){return id>0&&id<=int(units.size())?&units[id-1]:nullptr;}
    static Score::Team team(int s){return (s&1)?Score::Team::Teal:Score::Team::Amber;}
    bool visible(int s,const Unit& u)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);
        if(!u.hp.Active())return false;
        if(team(s)==team(u.seat))return true;
        if(!running||u.riderOf)return false;
        const bool woods=!u.card().bAir&&FCShilnaForestRules::ForestAt(u.pos.X,u.pos.Y);
        for(auto& a:units)if(a.active()&&team(s)==team(a.seat)&&
            FCShilnaForestRules::VisibleFrom(u.pos.X,u.pos.Y,a.pos.X,a.pos.Y,a.card().LocalId,woods))return true;
        return false;
    }
#include "FCShilnaLanEconomy.inl"
    void leave(int s){
        if(!occupied(s))return;
        connected&=~(1<<s);ready&=~(1<<s);
        if(running||deployment||result){seatDeparted=true;replayVotes=0;if(!result)result=4;}
    }
    bool canReplay()const{return result>=1&&result<=3&&!seatDeparted&&occupied(host)&&CanLaunch(connected,connected);}
    bool voteRematch(int s){
        if(!canReplay()||!occupied(s))return false;
        int voted=replayVotes|(1<<s);
        if(voted!=connected){replayVotes=voted;return true;}
        // No solo restart: preserve the session and teams only after unanimous consent.
        Game next;next.configured=true;next.host=host;next.connected=next.ready=connected;
        next.destruction=destruction;next.options=options;next.shelves=shelves;next.round=round+1;
        next.readFoot=readFoot;next.worldClear=worldClear;
        std::copy(anchors,anchors+2,next.anchors);std::copy(selections,selections+slots,next.selections);
        if(!next.begin(host))return false;
        *this=std::move(next);return true;
    }
    int finishReason()const{return !result?0:(result==4?(seatDeparted?3:4):int(ledger.snapshot().reason));}
    bool finishStats(int& amber,int& teal)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);
        amber=teal=-1;if(result<1||result>3)return false;
        if(destruction){unsigned a=0,t=0;if(!ledger.final_losses(a,t))return false;amber=int(a);teal=int(t);return true;}
        amber=teal=0;for(int i=0;i<Area::MapCount();++i)if(const auto* z=control.point(i)){
            if(int(z->owner)==1)++amber;else if(int(z->owner)==2)++teal;
        }
        return true;
    }
    void release(Unit& u){
        const FCAuthoredMap::Scoped MapScope(options.Map);
        for(auto& a:units)if(a.riderOf==u.id){
            a.riderOf=0;a.pos=u.pos;
            Point dry;
            if(FCShilnaWater::NearestDry({u.pos.X,u.pos.Y+38.*FCAuthoredMap::Scale()},dry))a.pos=dry;
        }
    }
    bool issue(int s,int id,int cmd,int target,Point p,bool append,int home=-1,const Point* formation=nullptr,const std::function<bool(Point)>& free={}){
        const FCAuthoredMap::Scoped MapScope(options.Map);
        auto* a=find(id);
        if(!running||result||!a||a->seat!=s||!a->active())return false;
        Unit& u=*a;
        if(u.depot&&cmd!=Fire&&cmd!=Stop&&cmd!=Slot1)return false;
        auto* b=find(target);
        switch(cmd){
        case Fire:u.hold=!u.hold;return true;
        case Slot1:case Slot2:case Slot3:
            if(cmd-Slot1>=int(u.card().SlotCount))return false;
            u.disabled^=1<<(cmd-Slot1);return true;
        case Stop:u.path.Clear();u.recovery.Reset();u.trafficRetry=u.trafficLook=0.;u.trafficWaiting=false;u.focus=0;u.enter=-1;return true;
        case Focus:
            if(!b||!b->active()||team(s)==team(b->seat)||!visible(s,*b))return false;
            if(u.card().Slots[0].Action==FCCombatCatalog::EAction::Repair)return false;
            u.focus=b->id;u.hold=false;u.path.Clear();u.recovery.Reset();u.enter=-1;
            u.attackMove=false;u.reverse=false;return true;
        case Load:
            if(!b||b->seat!=s||!FCInfantryTransportCatalog::IsCarrierAllowedForRider(u.type,b->type)||!b->active()||Order::Length(Order::Sub(u.pos,b->pos))>150)return false;
            for(auto& r:units)if(r.riderOf==target)return false;
            u.riderOf=target;u.path.Clear();u.recovery.Reset();u.focus=0;u.house=u.enter=-1;return true;
        case Unload:release(u);return true;
        case ExitHome:
            if(u.house<0||!FCShilnaWater::OnDryLand(u.pos))return false;
            for(const auto& o:units)if(o.id!=u.id&&o.active()&&o.house<0&&
               Order::Length(Order::Sub(u.pos,o.pos))<12.*FCAuthoredMap::Scale())return false;
            u.house=u.enter=-1;u.path.Clear();return true;
        case Enter:if(!FCInfantryTransportCatalog::IsRiderLocal(u.type)||home<0)return false;append=false;break;
        case Move:case March:case AttackMove:case Reverse:break;
        default:return false;
        }
        if(!Order::Fits(p,board()))return false;
        auto pace=cmd==March?Order::Pace::March:Order::Pace::Move;
        if(!(u.card().bAir?Order::Issue(u.path,p,pace,append,board()):
             (formation?FCShilnaWater::IssueFormation(u.path,u.pos,p,*formation,pace,append,board(),u.clearance(),free):FCShilnaWater::Issue(u.path,u.pos,p,pace,append,board(),u.clearance()))))return false;
        u.recovery.Reset();u.convoyWait=u.trafficFollow=u.trafficRetry=u.trafficLook=0.;u.trafficWaiting=false;
        u.house=-1;u.enter=cmd==Enter?home:-1;u.focus=0;
        u.orbit.Reset();u.reverse=cmd==Reverse&&!u.card().bAir;u.attackMove=cmd==AttackMove;
        return true;
    }
    void tick(){
        const FCAuthoredMap::Scoped MapScope(options.Map);
        if(!running||result)return;
        constexpr double dt=.1;
        FCShilnaDrivingTraffic::Grid traffic;
        for(const auto& u:units)if(u.active()&&u.vehicle())traffic.Put(u.id,u.pos);
        for(auto& u:units)if(u.active()){
            if(u.flash)--u.flash;
            if(u.focus){
                auto* enemy=find(u.focus);
                if(!enemy||!visible(u.seat,*enemy)||u.hold){
                    u.focus=0;u.path.Clear();
                }else if(u.house<0){
                    double range=0;
                    for(int j=0;j<int(u.card().SlotCount);++j)if(!(u.disabled&(1<<j)))
                        range=std::max(range,double(u.card().Slots[j].BoardRange));
                    auto delta=Order::Sub(enemy->pos,u.pos);
                    if(!range||FCBoardCombat::WithinBoardReach(delta.X,delta.Y,range))u.path.Clear();
                    else if(!u.path.Count||step%10==0){
                        if(u.card().bAir)Order::Issue(u.path,enemy->pos,Order::Pace::Move,false,board());
                        else if(!u.recovery.Waiting()&&!u.recovery.Exhausted())FCShilnaWater::Issue(u.path,u.pos,enemy->pos,Order::Pace::Move,false,board(),u.clearance());
                    }
                }
            }
            bool engaged=false;
            for(int j=0;j<int(u.card().SlotCount);++j){
                auto& w=u.card().Slots[j];
                u.cool[j]=std::max(0.,u.cool[j]-dt);
                if(u.hold||(u.disabled&(1<<j)))continue;
                bool repair=w.Action==FCCombatCatalog::EAction::Repair;
                Unit* victim=nullptr;
                double best=w.BoardRange*w.BoardRange;
                for(auto& v:units){
                    if(!v.active()||v.id==u.id||(team(u.seat)==team(v.seat))!=repair)continue;
                    if(repair&&v.hp.Current100==v.hp.Maximum100)continue;
                    double dist=FCBoardCombat::BoardDistanceSquared(u.pos.X-v.pos.X,u.pos.Y-v.pos.Y);
                    if(dist>w.BoardRange*w.BoardRange||(dist>best&&v.id!=u.focus)||!visible(u.seat,v))continue;
                    best=dist;victim=&v;if(v.id==u.focus)break;
                }
                if(!victim)continue;
                engaged=true;
                if(u.cool[j]>0)continue;
                u.cool[j]=w.DelaySeconds;
                const auto changed=repair?FCBoardCombat::ApplyRepair(victim->hp,int(w.Power*100)):
                    FCBoardCombat::ApplyDamage(victim->hp,int(w.Power*100),victim->house>=0);
                if(changed>0){
                    ++u.flashSerial;u.flash=2;u.flashService=repair;u.flashTarget=victim->id;
                }
                if(!victim->hp.Active()){second.removedTokens.push_back(victim->id);release(*victim);}
            }
            // Only the authority flies the holding pattern. Snapshots carry ordinary position and heading.
            if(u.card().Role==FCFlight::Jet){
                double heading=u.yaw*FCFlight::Radians;
                if(u.orbit.Step(u.card().Role,u.id,u.path.Count!=0,board(),dt,FCShilnaBoardPace::CruiseById(u.cardId),u.pos,heading))
                    u.yaw=heading/FCFlight::Radians;
            }
            if(u.path.Count&&!u.recovery.Exhausted()&&!(engaged&&u.attackMove&&u.card().Role!=FCFlight::Jet)){
                namespace Pace=FCShilnaGroundVehiclePacing;
                constexpr double Deg=180./3.14159265358979323846;
                const bool vehicle=Pace::VehicleRole(u.card().Role)&&!u.card().bAir;
                const int n=vehicle?int(std::ceil(dt/Pace::SliceSeconds)):1;
                const double slice=dt/n;
                for(int st=0;st<n&&u.path.Count;++st){
                    if(u.recovery.Waiting()){
                        if(u.recovery.Poll(slice)&&!FCShilnaWater::Repair(u.path,u.pos,board(),u.clearance()))u.recovery.Block();
                        if(u.recovery.Exhausted()){u.enter=-1;break;}
                        continue;
                    }
                    auto p=u.pos;double speed=FCShilnaBoardPace::CruiseById(u.cardId)*(u.reverse?.65:1.);
                    const double oldRad=u.yaw/Deg;
                    if(vehicle){
                        const auto Turn=FCBoardPieceTurn::Solve(oldRad,FCBoardPieceTurn::Aim(u.path,p.X,p.Y,oldRad,u.reverse),slice);
                        u.yaw=Deg*Turn.Heading;
                        if(Turn.TravelScale<=0.){u.paceRamp.Reset();continue;}
                        speed*=u.paceRamp.Average(slice)*Pace::Surface(FCShilnaForestRules::ForestAt(p.X,p.Y))*Turn.TravelScale;
                    }
                    Order::Queue Candidate=u.path;
                    if(u.card().bAir)p=Order::Advance(Candidate,p,slice,speed);
                    else if(!FCShilnaWater::Advance(Candidate,u.pos,slice,speed,p,u.clearance())){u.paceRamp.Reset();u.recovery.Block();if(u.recovery.Exhausted())u.enter=-1;continue;}
                    if(vehicle){
                        const auto Free=[&](Point A,Point B){return traffic.Free(u.id,A,B);};
                        u.trafficRetry=std::max(0.,u.trafficRetry-slice);
                        if(!Free(u.pos,p)){
                            u.trafficWaiting=true;u.paceRamp.Reset();
                            u.convoyWait+=slice;
                            if(u.convoyWait<=1.2&&!traffic.FreeIf(u.id,u.pos,p,[&](int Id){
                                const auto* Car=find(Id);return Car&&FCShilnaDrivingTraffic::Following(Order::Sub(p,u.pos),Car->pos,Car->path);}))continue;
                            if(u.trafficRetry<=0.){FCShilnaWater::Yield(u.path,u.pos,board(),u.clearance(),Free);u.trafficRetry=.35;}
                            continue;
                        }
                        if(u.trafficFollow>0.){u.trafficFollow-=slice;continue;}
                        Point Probe;
                        if(FCShilnaDrivingTraffic::LookAhead(slice,u.trafficLook,u.pos,u.path,Probe)){
                            const auto D=Order::Sub(Probe,u.pos);
                            if(!traffic.FreeIf(u.id,u.pos,Probe,[&](int Id){const auto* Other=find(Id);
                                return Other&&FCShilnaDrivingTraffic::Opposing(D,Other->pos,Other->path);})){
                                // Yield to the lead car before changing lanes, rather than boxing
                                // it into the oncoming convoy. Short timer, no change of order.
                                if(!traffic.FreeIf(u.id,u.pos,FCShilnaDrivingTraffic::LeadProbe(u.pos,Probe),[&](int Id){
                                    const auto* Other=find(Id);return Other&&FCShilnaDrivingTraffic::Following(D,Other->pos,Other->path);})){
                                    u.trafficFollow=.18;u.trafficWaiting=true;continue;
                                }
                                if(FCShilnaWater::Lane(u.path,u.pos,board(),u.clearance(),Free))continue;
                            }
                        }
                        u.trafficWaiting=false;u.convoyWait=0.;traffic.Put(u.id,p);
                    }
                    u.path=Candidate;
                    if(!vehicle&&Order::Length(Order::Sub(p,u.pos))>.000001){
                        const double target=std::atan2(p.Y-u.pos.Y,p.X-u.pos.X)+(u.reverse?3.14159265358979323846:0.);
                        u.yaw=Deg*Pace::Angle(target);
                    }
                    u.recovery.Progress(Order::Length(Order::Sub(p,u.pos)));u.pos=p;
                }
                if(!u.path.Count){u.paceRamp.Reset();u.recovery.Reset();}
                if(!u.path.Count&&u.enter>=0){
                    bool vacant=true;
                    for(auto& v:units)if(v.active()&&v.house==u.enter)vacant=false;
                    if(vacant)u.house=u.enter;
                    u.enter=-1;
                }
            }else u.paceRamp.Reset();
        }
        if(++step%10)return;
        second.ordinal=ledger.snapshot().elapsed+1;
        for(int i=0;i<Area::MapCount();++i){
            const int bits=presence(i);control.presence(i,!!(bits&1),!!(bits&2));
        }
        const auto delta=control.second();std::vector<FCSoloTreasury::Zone> income;
        for(int i=0;i<Area::MapCount();++i){
            const auto* z=control.point(i);if(!z){result=4;return;}
            const int owner=int(z->owner);const bool contested=z->amberPresent&&z->tealPresent;
            zones[i]=contested?3:owner;
            const bool ownPresent=(owner==1&&z->amberPresent)||(owner==2&&z->tealPresent);
            const auto gain=std::uint16_t(Area::MapAreas()[i].Income);
            second.markers.push_back({unsigned(i+1),destruction?Score::Team::None:Score::Team(owner),gain,contested,
                                      ownPresent&&!(delta.changedOwners&(std::uint32_t(1)<<i))});
            income.push_back({i+1,owner?owner-1:-1,contested, gain});
        }
        for(int s=0;s<slots;++s)if(occupied(s)){
            auto localIncome=income;
            if(s&1)for(auto& z:localIncome)if(z.Owner>=0)z.Owner=1-z.Owner;
            wallets[s].Advance(1000,localIncome);
        }
        if(ledger.advance(second).status!=Score::StepStatus::Applied)result=4;
        else result=int(ledger.snapshot().outcome);
        second={};
    }
};
}
