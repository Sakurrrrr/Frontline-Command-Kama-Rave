#pragma once
#include "FCMenuModel.h"
#include "FCSettingsOptions.h"
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace FCProfile
{
    enum class Kind { Missing, Legacy, Current, Corrupt };
    struct DiskRecord
    {
        int Version=FCMenu::Version, LastGroup=0;
        std::vector<FCMenu::Items> Rows;
        std::vector<int> Selected;
        std::string ProfileId;
    };
    struct DeckPick
    {
        int Group=0, Slot=0;
        bool operator==(const DeckPick& D)const{return Group==D.Group&&Slot==D.Slot;}
    };
    struct Recovery
    {
        FCMenu::Profile Data;
        Kind Status;
        int LastGroup=0;
        std::string ProfileId;
        bool CanWrite() const{return Status!=Kind::Corrupt;}
        bool CanObserve() const{return Status==Kind::Current&&!ProfileId.empty();}
    };
    inline bool PickValid(const DeckPick& D)
    {
        return FCMenu::Index(D.Group,FCMenu::Groups)&&FCMenu::Index(D.Slot,FCMenu::Slots);
    }
    inline std::optional<FCMenu::Profile> DecodePayload(const DiskRecord& Record)
    {
        if(Record.Version!=FCMenu::Version||
            Record.Rows.size()!=FCMenu::Groups*FCMenu::Slots||
            Record.Selected.size()!=FCMenu::Groups)return std::nullopt;
        FCMenu::Profile P;
        for(int G=0;G<FCMenu::Groups;++G)
        {
            P.Selected[G]=Record.Selected[G];
            for(int S=0;S<FCMenu::Slots;++S)P.Rows[G][S]=Record.Rows[G*FCMenu::Slots+S];
        }
        if(!FCMenu::Validate(P))return std::nullopt;
        return P;
    }
    inline Recovery Recover(bool SlotExists,const DiskRecord* Record,const FCMenu::Profile& RawFallback)
    {
        const auto Fallback=FCMenu::Validate(RawFallback)?RawFallback:FCMenu::Synthetic();
        if(!SlotExists)return {Fallback,Kind::Missing,0,{}};
        if(!Record)return {Fallback,Kind::Corrupt,0,{}};
        const auto Payload=DecodePayload(*Record);
        if(!Payload)return {Fallback,Kind::Corrupt,0,{}};
        // Legacy version 1 defaults (these fields did not exist). Do not manufacture evidence.
        if(Record->LastGroup==0&&Record->ProfileId.empty())return {*Payload,Kind::Legacy,0,{}};
        if(FCMenu::Index(Record->LastGroup,FCMenu::Groups)&&FCSettings::EstablishedProfile(Record->ProfileId))
            return {*Payload,Kind::Current,Record->LastGroup,Record->ProfileId};
        // Untrusted metadata invalidates the slot for this run. Preserve its bytes externally.
        return {Fallback,Kind::Corrupt,0,{}};
    }
    inline DeckPick ResolveHQ(const Recovery& R,std::optional<DeckPick> LastLaunch)
    {
        if(LastLaunch&&PickValid(*LastLaunch))return *LastLaunch;
        const int G=FCMenu::Index(R.LastGroup,FCMenu::Groups)?R.LastGroup:0;
        const int S=R.Data.Selected[G];
        return {G,FCMenu::Index(S,FCMenu::Slots)?S:0};
    }
    inline bool SelectGroup(const FCMenu::Profile& P,int G,DeckPick& InOut)
    {
        if(!FCMenu::Index(G,FCMenu::Groups))return false;
        const DeckPick D{G,P.Selected[G]};
        if(!PickValid(D))return false;
        InOut=D;
        return true;
    }
    inline const FCMenu::Items* SelectedItems(const FCMenu::Profile& P,const DeckPick& D)
    {
        if(!PickValid(D))return nullptr;
        const auto& Items=P.Rows[D.Group][D.Slot];
        return FCMenu::Validate(Items)==FCMenu::Reject::None?&Items:nullptr;
    }
    // A one-match choice does not rewrite the saved group default or ordered cards.
    inline bool SelectMatchSlot(const FCMenu::Profile& P,int S,DeckPick& InOut)
    {
        const DeckPick Candidate{InOut.Group,S};
        const auto* Items=SelectedItems(P,Candidate);
        if(!Items||Items->empty())return false;
        InOut=Candidate;
        return true;
    }
    inline std::optional<DeckPick> ObservableDeck(const Recovery& R)
    {
        if(!R.CanObserve())return std::nullopt;
        const DeckPick D=ResolveHQ(R,std::nullopt);
        return SelectedItems(R.Data,D)?std::optional<DeckPick>(D):std::nullopt;
    }
}
