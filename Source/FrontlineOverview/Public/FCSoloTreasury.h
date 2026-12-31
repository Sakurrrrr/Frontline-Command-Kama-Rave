#pragma once
#include "FCMenuModel.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace FCSoloTreasury {
inline constexpr std::array<int,3> StartChoices{450,1500,2000};
inline constexpr int MaxCash=3000;
inline constexpr int MaxStock=99;
inline constexpr int Scale=1000;
inline constexpr bool RosterCard(int Id){return Id==48||FCMenu::Known(Id);}
struct Card { int Id,Price,Count; };
struct Availability { int Price=0,Stock=0,InitialStock=0; };
enum class Side { First,Second };
enum class Phase { Setup,Play,Paused,Finished };
inline constexpr int MaxAuthoredZoneIncome=4;
struct Zone { int Label; int Owner; bool Contested; int AuthoredIncome=0; };
// Rust baseline: 3 points/s, plus 2 per held non-contested marker (3 for labels 2 and 3).
inline constexpr int ZoneIncome(int Label) { return Label==2||Label==3?3:2; }

class State {
    using Shelf=std::array<Availability,FCExpanded::Capacity>;
    std::array<int,2> Cash{};
    std::array<int,2> IncomeRate{3,3};
    std::array<Shelf,2> Stock{};
    bool Configured=false, OpeningPlaced=false, Spending=false;
    Phase Current=Phase::Setup;
    static constexpr int Usable(Side S) {
        return S==Side::First?0:S==Side::Second?1:-1;
    }
    static bool Fill(const std::vector<Card>& Cards,Shelf& Out,bool CompleteRoster=false) {
        FCMenu::Items Ids;
        for(const auto& C:Cards) {
            if(!(CompleteRoster?RosterCard(C.Id):FCMenu::Known(C.Id))||C.Price<=0||C.Price>MaxCash||C.Count<1||C.Count>MaxStock||
               Out[C.Id].Price!=0)return false;
            Out[C.Id]={C.Price,C.Count,C.Count};
            Ids.push_back(C.Id);
        }
        if(!CompleteRoster)return FCMenu::Validate(Ids)==FCMenu::Reject::None;
        for(int I=0;I<FCExpanded::Capacity;++I) {
            if(RosterCard(I)!=(Out[I].Price>0))return false;
        }
        return true;
    }
public:
    bool SetUp(int Start,const std::vector<Card>& A,const std::vector<Card>& B,bool CompleteRoster=false) {
        if(Configured||std::find(StartChoices.begin(),StartChoices.end(),Start)==StartChoices.end())return false;
        std::array<Shelf,2> Candidate{};
        if(!Fill(A,Candidate[0],CompleteRoster)||!Fill(B,Candidate[1],CompleteRoster))return false;
        Stock=Candidate;
        Cash.fill(Start*Scale);Configured=true;return true;
    }
    // The Rust opening places its first six cards for each side without a cash charge.
    // Success is reported only after those actors were actually created; a failed setup leaves both shelves unchanged.
    template<class Spawn>
    bool Opening(const std::array<int,6>& First,const std::array<int,6>& Second,Spawn&& SpawnOpening,bool HasHQ=false) {
        return OpeningPlacedOrders(std::vector<int>(First.begin(),First.end()),
            std::vector<int>(Second.begin(),Second.end()),std::forward<Spawn>(SpawnOpening),HasHQ);
    }
    // An imported custom deck may have fewer cards than the authored opening slot count.
    // Charge stock for exactly the cards that the match actually places, never spare slots.
    template<class Spawn>
    bool OpeningPlacedOrders(const std::vector<int>& First,const std::vector<int>& Second,
                             Spawn&& SpawnOpening,bool HasHQ=false) {
        if(!Configured||Current!=Phase::Setup||OpeningPlaced||((First.empty()||Second.empty())&&!(HasHQ&&First.empty()&&Second.empty()))||
           First.size()>24||Second.size()>24)return false;
        auto Candidate=Stock;
        const std::array<const std::vector<int>*,2> Orders{&First,&Second};
        for(int I=0;I<2;++I) {
            for(const auto Id:*Orders[I]) {
                if(!FCMenu::Known(Id)||Candidate[I][Id].Stock<1)return false;
                --Candidate[I][Id].Stock;
            }
        }
        if(HasHQ)for(auto& SideStock:Candidate) {
            if(SideStock[48].Stock<1)return false;
            --SideStock[48].Stock;
        }
        if(!SpawnOpening())return false;
        Stock=Candidate;
        OpeningPlaced=true;
        return true;
    }
    bool Begin() { if(!Configured||Current!=Phase::Setup)return false;Current=Phase::Play;return true; }
    bool Pause() { if(Current!=Phase::Play)return false;Current=Phase::Paused;return true; }
    bool Resume() { if(Current!=Phase::Paused)return false;Current=Phase::Play;return true; }
    void Finish() { if(Configured)Current=Phase::Finished; }
    int BalanceMilli(Side S) const { const auto T=Usable(S);return T<0?0:Cash[T]; }
    int IncomePerSecond(Side S) const {
        const auto T=Usable(S);return T<0||!Configured||Current!=Phase::Play?0:IncomeRate[T];
    }
    Availability Get(Side S,int Id) const {
        const auto T=Usable(S);
        if(T<0||!RosterCard(Id))return {};
        return Stock[T][Id];
    }
    bool CanBuy(Side S,int Id) const {
        if(!Configured||Spending||(Current!=Phase::Setup&&Current!=Phase::Play))return false;
        const auto A=Get(S,Id);
        return A.Price>0 && A.Stock>0 && BalanceMilli(S)>=A.Price*Scale;
    }
    template<class Spawn>
    bool Purchase(Side S,int Id,Spawn&& SpawnToken) {
        if(!CanBuy(S,Id))return false;
        const auto T=Usable(S);
        const auto A=Stock[T][Id];
        // Debit only when the caller can prove that a new game token was actually placed.
        struct SpendingGuard {
            bool& Flag;
            explicit SpendingGuard(bool& b):Flag(b){Flag=true;}
            ~SpendingGuard(){Flag=false;}
        } guard{Spending};
        if(!SpawnToken())return false;
        Cash[T]-=A.Price*Scale;
        --Stock[T][Id].Stock;
        return true;
    }
    bool Advance(int Millis,const std::vector<Zone>& Zones) {
        if(Current!=Phase::Play||Millis<1||Millis>1000||Zones.size()>32)return false;
        std::array<int,2> Rate{3,3};
        std::array<bool,32> Seen{};
        for(const auto& Z:Zones) {
            if(Z.Label<0||Z.Label>=32||Z.Owner< -1||Z.Owner>1||Seen[Z.Label]
               ||Z.AuthoredIncome<0||Z.AuthoredIncome>MaxAuthoredZoneIncome)return false;
            Seen[Z.Label]=true;
            if(Z.Owner>=0&&!Z.Contested)Rate[Z.Owner]+=Z.AuthoredIncome?Z.AuthoredIncome:ZoneIncome(Z.Label);
        }
        IncomeRate=Rate;
        for(int I=0;I<2;++I)Cash[I]=std::min(Cash[I]+Rate[I]*Millis,MaxCash*Scale);
        return true;
    }
};
}
