#pragma once
#include "FCExpandedCards.h"
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

// Portable model shared by Slate and independent tests. IDs are opaque.
namespace FCMenu
{
    constexpr int Groups = 7, Slots = 3, Version = 1;
    enum class Reject { None, Count, UnknownID, Duplicate, Composition, Budget };
    using Items = std::vector<int>;
    struct Profile
    {
        std::array<std::array<Items, Slots>, Groups> Rows{};
        std::array<int, Groups> Selected{};
        bool operator==(const Profile& R) const { return Rows == R.Rows && Selected == R.Selected; }
    };
    inline bool Index(int V,int N) { return V >= 0 && V < N; }
    inline constexpr bool Known(int Id) { return FCExpanded::DeckLocal(Id); }
    inline constexpr int DeckPointLimit=60;
    inline int CardPoints(int Id){return Known(Id)?Id%3+1:0;}
    // Default single-player opening in Rust game.rs. Use absolute draft order, not visible-list index.
    inline constexpr int StandardOpeningSize=6;
    struct DraftRowFacts { int Number, LocalId, Points; bool InStandardOpening; };
    inline DraftRowFacts DescribeDraftRow(const Items& Cards,int AbsoluteIndex)
    {
        const auto Card=Cards.at(static_cast<std::size_t>(AbsoluteIndex));
        return {AbsoluteIndex+1,Card,CardPoints(Card),AbsoluteIndex<StandardOpeningSize};
    }
    inline int GetDeckPoints(const Items& Cards)
    {
        int Points=0;
        for(int Id:Cards)Points+=CardPoints(Id);
        return Points;
    }
    inline Reject Validate(const Items& An)
    {
        if (An.size()<6 || An.size()>40) return Reject::Count;
        std::array<bool,FCExpanded::Capacity> Seen{};
        int Budget=0;
        bool Grouping=false;
        for(int Id:An)
        {
            if(!Known(Id)) return Reject::UnknownID;
            if(Seen[Id]) return Reject::Duplicate;
            Seen[Id]=true;
            Budget+=CardPoints(Id);
            Grouping|=Id%24<18;
        }
        if(!Grouping) return Reject::Composition;
        if(Budget>DeckPointLimit) return Reject::Budget;
        return Reject::None;
    }
    inline bool Validate(const Profile& P)
    {
        for(int G=0;G<Groups;++G)
        {
            if(!Index(P.Selected[G],Slots)) return false;
            for(const Items& I:P.Rows[G]) if(Validate(I)!=Reject::None) return false;
        }
        return true;
    }
    inline Profile Synthetic()
    {
        const std::array<Items,Slots> Presets={Items{1,4,7,10,3,13},Items{24,2,4,15,20,12},Items{0,27,5,31,21,37}};
        Profile P{};
        for(int G=0;G<Groups;++G)
        {
            P.Selected[G]=G%Slots;
            for(int S=0;S<Slots;++S)
            {
                auto V=Presets[S];
                std::rotate(V.begin(),V.begin()+(G%V.size()),V.end());
                P.Rows[G][S]=std::move(V);
            }
        }
        return P;
    }
    struct Editor
    {
        Profile Data= Synthetic();
        int Group=0, Slot=0;
        Items Draft=Data.Rows[0][0];
        void Replace(Profile P)
        {
            Data=std::move(P);
            Group=0; Slot=Data.Selected[0]; Draft=Data.Rows[Group][Slot];
        }
        bool Focus(int G,int S)
        {
            if(!Index(G,Groups)||!Index(S,Slots)) return false;
            Group=G;Slot=S;Draft=Data.Rows[G][S];return true;
        }
        bool FocusGroup(int G){return Index(G,Groups)&&Focus(G,Data.Selected[G]);}
        bool Dirty() const { return Draft!=Data.Rows[Group][Slot]; }
        bool Add(int Id)
        {
            if(!Known(Id) || Draft.size()>=40 || std::find(Draft.begin(),Draft.end(),Id)!=Draft.end()) return false;
            Draft.push_back(Id);return true;
        }
        bool Move(int I,int Delta)
        {
            if(!Index(I,static_cast<int>(Draft.size())) || (Delta!=1 && Delta!=-1) ||
               !Index(I+Delta,static_cast<int>(Draft.size()))) return false;
            std::swap(Draft[I],Draft[I+Delta]); return true;
        }
        bool Remove(int I)
        {
            if(!Index(I,static_cast<int>(Draft.size()))) return false;
            Draft.erase(Draft.begin()+I);return true;
        }
        void UndoSlot(){Draft=Data.Rows[Group][Slot];}
        Reject Commit(Profile& Out) const
        {
            if(auto R=Validate(Draft);R!=Reject::None) return R;
            Out=Data;Out.Rows[Group][Slot]=Draft;Out.Selected[Group]=Slot;return Reject::None;
        }
    };
    struct Display { int W,H; };
    inline constexpr std::array<Display,5> Resolutions={Display{1280,720},Display{1440,810},Display{1600,900},Display{1920,1080},Display{2560,1440}};
    inline int FindResolution(int W,int H)
    {
        for(int I=0;I<static_cast<int>(Resolutions.size());++I) if(Resolutions[I].W==W&&Resolutions[I].H==H)return I;
        return -1; // Preserve display sizes not on our preset list.
    }
    inline constexpr std::array<int,3> RoundMinutes={15,30,45};
    inline int Cycle(int I,int Count) {return Index(I,Count)?(I+1)%Count:0;}
    inline bool FilterContains(int Id,std::string_view Filter)
    {
        return Filter.empty() || std::to_string(Id).find(Filter)!=std::string::npos;
    }
    inline bool ParseId(std::string_view Input,int& Out)
    {
        if(Input.empty()||Input.size()>3||(Input.size()==3&&Input.front()=='0')) return false;
        int Id=0;
        for(char C:Input){if(C<'0'||C>'9') return false;Id=Id*10+C-'0';}
        if(!Known(Id)) return false;
        Out=Id;return true;
    }
}
