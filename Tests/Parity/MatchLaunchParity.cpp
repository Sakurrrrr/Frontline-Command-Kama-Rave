// Public-facing selection/receipt parity; no renderer, sockets or assets required.
#include "FCMatchLaunch.h"
#include <iostream>
#include <stdexcept>
#define CHECK(e) do { if(!(e))throw std::runtime_error(#e);++checks; } while(false)
int main(){
    int checks=0;
    try {
        const auto profiles=FCMenu::Synthetic();
        FCMatch::Config c;
        for(auto map:FCMatch::SelectableWorlds)
        for(auto rule:{FCMatch::Mode::Capture, FCMatch::Mode::Destruction})
        for(auto side:{FCMatch::Side::Amber,FCMatch::Side::Teal})
        for(int ai=0;ai<3;++ai)for(int group=0;group<FCMenu::Groups;++group)
        for(int slot=0;slot<FCMenu::Slots;++slot){
            c.Map=map;c.Rule=rule;c.Human=side;c.AI=static_cast<FCMatch::Difficulty>(ai);
            c.DeckGroup=group;c.DeckSlot=slot;c.Rival=(group+ai)%8-1;
            c.Limit=FCMatch::LimitChoices[slot];c.Minutes=FCMatch::MinutesChoices[ai];c.StartingReserve=FCMatch::ReserveChoices[slot];
            FCMatch::DeckSnapshot deck{group,slot,profiles.Rows[group][slot]};
            const auto plan=FCMatchLaunch::Prepare(c,deck);
            CHECK(plan);
            const auto exact=plan->Environment.Package;
            CHECK(FCMatch::Parse(plan->Options,exact)==c);
            const auto envelope="?Name=Guest?listen?game=/Script/FrontlineOverview.FCLanMode?"+plan->Options+"?FCLanGroup=1?FCLan=6";
            CHECK(FCMatchLaunch::ReadHostOptions(envelope,exact)==c);
            CHECK(!FCMatchLaunch::ReadHostOptions(envelope,FCMatch::Worlds[FCMatch::Index(FCMatch::CyclePlayable(map))].Package));
            CHECK(!FCMatchLaunch::ReadHostOptions(envelope+"?FCMinutes=15",exact));
            CHECK(!FCMatchLaunch::ReadHostOptions(envelope+"?FCWorldId",exact));
            FCMatch::SessionState solo;
            CHECK(solo.Queue(c,deck)&&solo.Enter(plan->Options,exact)&&solo.RuntimeMatches(c,deck));
            deck.Slot=(slot+1)%FCMenu::Slots;
            CHECK(!FCMatchLaunch::Prepare(c,deck));
            deck.Slot=slot;deck.Items.clear();CHECK(!FCMatchLaunch::Prepare(c,deck));
        }
        FCMatch::DeckSnapshot d{c.DeckGroup,c.DeckSlot,profiles.Rows[c.DeckGroup][c.DeckSlot]};
        for(int i:{-1,0,1,2,3,6,999}){
            c.Map=static_cast<FCMatch::World>(i);CHECK(!FCMatchLaunch::Prepare(c,d));
        }
        c.Map=FCMatch::World::Shilna;c.Minutes=999;CHECK(!FCMatchLaunch::Prepare(c,d));
        std::cout<<"match launch parity: "<<checks<<" passed; 504 config combinations\n";
        return 0;
    } catch(const std::exception& e){std::cerr<<"failed after "<<checks<<": "<<e.what()<<"\n";return 1;}
}
