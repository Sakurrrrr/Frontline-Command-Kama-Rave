#pragma once
#include "FCMenuModel.h"
#include "FCBoardEnvironment.h"
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace FCMatch
{
    enum class World { AlderQuay, OrchardRise, KilnFields, PortVillage, Shilna, Atnya };
    enum class Side { Amber, Teal };
    enum class Difficulty { Easy, Normal, Hard };
    enum class Mode { Capture, Destruction };
    struct WorldSpec { std::string_view Id, Package; };
    inline constexpr std::array<WorldSpec,6> Worlds={{
        {"alder_quay","/Game/Frontline/Maps/FullPort/AlderQuay"},
        {"orchard_rise","/Game/Frontline/Maps/FullPort/OrchardRise"},
        {"kiln_fields","/Game/Frontline/Maps/FullPort/KilnFields"},
        {"port_village","/Game/Frontline/Maps/PortVillage"},
        {"shilna",FCBoardEnvironment::Shilna.Package},
        {"atnya",FCBoardEnvironment::Atnya.Package}
    }};
    inline constexpr std::array<World,2> SelectableWorlds={World::Shilna,World::Atnya};
    inline constexpr bool Playable(World W){return W==World::Shilna||W==World::Atnya;}
    inline constexpr World CyclePlayable(World W){return W==World::Shilna?World::Atnya:World::Shilna;}
    inline constexpr std::string_view HQ="/Game/Frontline/Maps/FullPort/FrontlineMainMenu";
    inline constexpr std::array<std::string_view,2> SideNames={"0","1"};
    inline constexpr std::array<std::string_view,2> SideLabels={"amber","teal"};
    inline constexpr std::array<std::string_view,3> DifficultyNames={"Easy","Normal","Hard"};
    inline constexpr std::array<std::string_view,3> DifficultyLabels={"easy","normal","hard"};
    inline constexpr std::array<std::string_view,2> ModeNames={"capture","destruction"};
    inline constexpr std::array<std::string_view,3> MinutesWire={"15","30","45"};
    inline constexpr std::array<std::string_view,3> LimitWire={"1500","3000","5000"};
    inline constexpr std::array<int,3> MinutesChoices={15,30,45};
    inline constexpr std::array<int,3> LimitChoices={1500,3000,5000};
    inline constexpr std::array<std::string_view,3> ReserveWire={"450","1500","2000"};
    inline constexpr std::array<int,3> ReserveChoices={450,1500,2000};
    inline constexpr std::array<std::string_view,7> RivalWire={"1","2","3","4","5","6","7"};
    inline constexpr std::array<std::string_view,9> Keys={
        "FCWorldId","FCHumanSide","FCMatchDifficulty","FCMode","FCMinutes","FCScoreLimit","FCDeck","FCStartingReserve","FCRivalGroup"};

    template<typename E> inline constexpr int Index(E Enum) { return static_cast<int>(Enum); }
    template<typename E> inline constexpr bool In(E Enum,int Count) {return Index(Enum)>=0 && Index(Enum)<Count;}
    template<class Item,std::size_t N> constexpr int Find(const std::array<Item,N>& List,Item Value)
    {
        for(int I=0;I<static_cast<int>(N);++I) if(List[I]==Value)return I;
        return -1;
    }
    template<class Item,std::size_t N> constexpr Item Cycle(const std::array<Item,N>& List,Item Value)
    {
        const int I=Find(List,Value);
        return List[(I+1)%N];
    }
    inline constexpr Side Opposite(Side S) { return S==Side::Amber?Side::Teal:Side::Amber; }
    inline constexpr int AIDifficultyIndex(Difficulty D) { return Index(D); }

    struct Config
    {
        World Map=World::AlderQuay; // Legacy internal fixtures; the actual menu explicitly selects a playable map.
        Side Human=Side::Amber;
        Difficulty AI=Difficulty::Normal;
        Mode Rule=Mode::Capture;
        int Minutes=15, Limit=1500, DeckGroup=0, DeckSlot=0, StartingReserve=450, Rival=-1;
        bool operator==(const Config& R) const
        {
            return Map==R.Map&&Human==R.Human&&AI==R.AI&&Rule==R.Rule&&
                Minutes==R.Minutes&&Limit==R.Limit&&DeckGroup==R.DeckGroup&&DeckSlot==R.DeckSlot&&StartingReserve==R.StartingReserve&&Rival==R.Rival;
        }
    };
    inline constexpr bool Valid(const Config& C)
    {
        return In(C.Map,static_cast<int>(Worlds.size()))&&In(C.Human,2)&&In(C.AI,3)&&In(C.Rule,2)
            &&Find(MinutesChoices,C.Minutes)>=0&&Find(LimitChoices,C.Limit)>=0&&Find(ReserveChoices,C.StartingReserve)>=0
            &&C.Rival>=-1&&C.Rival<FCMenu::Groups
            &&FCMenu::Groups>C.DeckGroup&&C.DeckGroup>=0&&FCMenu::Slots>C.DeckSlot&&C.DeckSlot>=0;
    }
    inline constexpr int RivalGroup(const Config& C)
    {
        return C.Rival>=0?C.Rival:(C.DeckGroup+1)%FCMenu::Groups;
    }
    struct DeckSnapshot
    {
        int Group=0, Slot=0;
        FCMenu::Items Items;
        bool operator==(const DeckSnapshot& R) const{return Group==R.Group&&Slot==R.Slot&&Items==R.Items;}
    };
    inline bool Matches(const Config& C,const DeckSnapshot& D)
    {
        return C.DeckGroup==D.Group&&C.DeckSlot==D.Slot&&FCMenu::Validate(D.Items)==FCMenu::Reject::None;
    }
    inline std::string DeckId(const Config& C)
    {
        return Valid(C)?("g"+std::to_string(C.DeckGroup+1)+"-s"+std::to_string(C.DeckSlot+1)):std::string{};
    }
    inline std::optional<World> WorldFromId(std::string_view S)
    {
        for(int I=0;I<static_cast<int>(Worlds.size());++I) if(S==Worlds[I].Id)return static_cast<World>(I);
        return std::nullopt;
    }
    inline std::optional<World> WorldFromPackage(std::string_view Package)
    {
        for(int I=0;I<static_cast<int>(Worlds.size());++I)if(Worlds[I].Package==Package)return static_cast<World>(I);
        return std::nullopt;
    }
    inline std::optional<World> PlayableWorldFromPackage(std::string_view Package)
    {
        const auto W=WorldFromPackage(Package);return W&&Playable(*W)?W:std::nullopt;
    }
    inline std::string Encode(const Config& C)
    {
        if(!Valid(C))return {};
        std::string S;
        const std::string Deck=DeckId(C);
        const std::array<std::string_view,9> Vals={Worlds[Index(C.Map)].Id,SideNames[Index(C.Human)],DifficultyNames[Index(C.AI)],
            ModeNames[Index(C.Rule)],MinutesWire[Find(MinutesChoices,C.Minutes)],LimitWire[Find(LimitChoices,C.Limit)],Deck,ReserveWire[Find(ReserveChoices,C.StartingReserve)],C.Rival>=0?RivalWire[C.Rival]:std::string_view{}};
        for(int I=0;I<static_cast<int>(Keys.size());++I){if(Vals[I].empty())continue;if(!S.empty())S+='?';S+=Keys[I];S+='=';S+=Vals[I];}
        return S;
    }
    inline std::optional<Config> Parse(std::string_view Options,std::string_view ActualMap)
    {
        if(Options.size()>256||Options.empty())return std::nullopt;
        if(Options.front()=='?')Options.remove_prefix(1);
        std::array<std::string_view,9> Values{};
        while(!Options.empty())
        {
            const auto Stop=Options.find('?');
            const std::string_view Part=Options.substr(0,Stop);
            const auto At=Part.find('=');
            if(At==std::string_view::npos||At+1==Part.size())return std::nullopt;
            const int Field=Find(Keys,Part.substr(0,At));
            if(Field<0||!Values[Field].empty())return std::nullopt;
            Values[Field]=Part.substr(At+1);
            if(Stop==std::string_view::npos)break;
            if(Stop+1==Options.size())return std::nullopt;
            Options.remove_prefix(Stop+1);
        }
        const auto W=WorldFromId(Values[0]);
        if(!W||Worlds[Index(*W)].Package!=ActualMap)return std::nullopt;
        const int M=Find(MinutesWire,Values[4]), L=Find(LimitWire,Values[5]);
        const auto Deck=Values[6];
        const int R=Values[7].empty()?0:Find(ReserveWire,Values[7]);
        const int Rival=Values[8].empty()?-1:Find(RivalWire,Values[8]);
        if(!Values[8].empty()&&Rival<0)return std::nullopt;
        if(M<0||L<0||R<0||Deck.size()!=5||Deck[0]!='g'||Deck[2]!='-'||Deck[3]!='s')return std::nullopt;
        Config C{*W,static_cast<Side>(Find(SideNames,Values[1])),static_cast<Difficulty>(Find(DifficultyNames,Values[2])),
            static_cast<Mode>(Find(ModeNames,Values[3])),MinutesChoices[M], LimitChoices[L],Deck[1]-'1',Deck[4]-'1',ReserveChoices[R],Rival};
        return Valid(C)?std::optional<Config>(C):std::nullopt;
    }
    struct RulePreset { bool PassiveZoneScore; int ClaimSeconds, ScoreTarget, TimeLimit; };
    inline constexpr RulePreset Rules(const Config& C)
    {
        return { C.Rule==Mode::Capture, 6, C.Limit, C.Minutes*60 };
    }

    struct Receipt { Config Options; DeckSnapshot Deck; };
    class SessionState
    {
        Config PreferredValue;
        bool bHasPreferredFromLaunch=false;
        std::optional<Receipt> PendingValue, ActiveValue;
    public:
        const Config& Preferred() const{return PreferredValue;}
        bool HasPreferredFromLaunch() const{return bHasPreferredFromLaunch;}
        const Receipt* Active()const{return ActiveValue?&*ActiveValue:nullptr;}
        std::optional<Receipt> CopyForReplay()const{return ActiveValue;}
        bool Queue(const Config& C,const DeckSnapshot& D)
        {
            if(!Valid(C)||!Matches(C,D))return false;
            PreferredValue=C;
            bHasPreferredFromLaunch=true;
            PendingValue=Receipt{C,D};
            ActiveValue.reset();
            return true;
        }
        bool Enter(std::string_view Wire,std::string_view ActualMap)
        {
            ActiveValue.reset();
            auto P=std::exchange(PendingValue,std::nullopt);
            const auto C=Parse(Wire,ActualMap);
            if(!P||!C||!(P->Options==*C)||!Matches(*C,P->Deck))return false;
            ActiveValue=std::move(P);
            return true;
        }
        void Clear(){ActiveValue.reset();PendingValue.reset();}
        bool Cleared() const{return !ActiveValue&&!PendingValue;}
        bool RuntimeMatches(const Config& ObservedOptions,const DeckSnapshot& ObservedDeck) const
        {
            return ActiveValue&&ActiveValue->Options==ObservedOptions&&ActiveValue->Deck==ObservedDeck;
        }
    };
    inline std::string OptionFieldsJson(const Config& C)
    {
        if(!Valid(C))return {};
        const auto Append=[](std::string& J,std::string_view K,std::string_view V)
        {
            if(J.size()>1)J+=',';
            J+='"';J+=K;J+="\":\"";J+=V;J+='"';
        };
        std::string J="{";
        Append(J,"map",Worlds[Index(C.Map)].Id);Append(J,"deck",DeckId(C));Append(J,"side",SideLabels[Index(C.Human)]);
        const auto A=std::string(SideLabels[Index(Opposite(C.Human))])+"-ai-"+std::string(DifficultyLabels[Index(C.AI)]);
        Append(J,"opponent",A);Append(J,"mode",ModeNames[Index(C.Rule)]);Append(J,"minutes",std::to_string(C.Minutes));Append(J,"limit",std::to_string(C.Limit));Append(J,"startingReserve",std::to_string(C.StartingReserve));Append(J,"rivalGroup",std::to_string(RivalGroup(C)+1));
        return J+'}';
    }
}
