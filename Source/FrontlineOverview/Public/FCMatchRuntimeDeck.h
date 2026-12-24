#pragma once
#include "FCMatchContract.h"
#include <vector>
#include <optional>

namespace FCMatch
{
    // Game-mode-owned queue, independent of the menu and the travel receipt.
    // Taken cards are recorded only after the actual game actor has spawned.
    struct DeployBinding { int CardId, TokenId; };
    enum class TokenAppearance { Scout, Guard, Carrier };
    inline std::optional<TokenAppearance> AppearanceFor(int Id)
    {
        if(!FCMenu::Known(Id))return std::nullopt;
        // Neutral original art grouping only. Not a mapping to legacy unit capabilities.
        return static_cast<TokenAppearance>(Id%3);
    }
    class RuntimeDeck
    {
        int Group=-1, Slot=-1;
        FCMenu::Items Reserve;
        std::vector<DeployBinding> Deployed;
    public:
        bool Load(const Config& C,const DeckSnapshot& D)
        {
            if(!Cleared()||!Valid(C)||!Matches(C,D))return false;
            Group=D.Group;Slot=D.Slot;Reserve=D.Items;
            return true;
        }
        bool IsLoaded() const { return Group>=0 && Slot>=0; }
        int DeckGroup() const { return Group; }
        std::optional<int> Peek() const
        {
            return Reserve.empty()?std::nullopt:std::optional<int>(Reserve.front());
        }
        bool ConfirmSpawn(int ExpectedCard,int ActualToken)
        {
            if(ActualToken<=0||!Peek()||*Peek()!=ExpectedCard||FindToken(ActualToken))return false;
            Deployed.push_back({ExpectedCard,ActualToken});
            Reserve.erase(Reserve.begin());
            return true;
        }
        int NumDeployed() const{return static_cast<int>(Deployed.size());}
        int NumReserve() const{return static_cast<int>(Reserve.size());}
        std::optional<int> FindToken(int ActualToken) const
        {
            for(const auto& P:Deployed)if(P.TokenId==ActualToken)return P.CardId;
            return std::nullopt;
        }
        const std::vector<DeployBinding>& Bindings() const{return Deployed;}
        std::optional<DeckSnapshot> Observed() const
        {
            if(!IsLoaded())return std::nullopt;
            DeckSnapshot Data{Group,Slot,{}};
            Data.Items.reserve(Reserve.size()+Deployed.size());
            for(const auto& D:Deployed)Data.Items.push_back(D.CardId);
            Data.Items.insert(Data.Items.end(),Reserve.cbegin(),Reserve.cend());
            return Data;
        }
        void Clear()
        {
            Reserve.clear();Deployed.clear();Group=-1;Slot=-1;
        }
        bool Cleared() const{return !IsLoaded()&&Reserve.empty()&&Deployed.empty();}
    };
}
