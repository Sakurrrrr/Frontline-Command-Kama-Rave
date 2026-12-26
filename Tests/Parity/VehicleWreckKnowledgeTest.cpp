#include "FCShilnaLanRules.h"
#include "FCShilnaLanProtocol.h"
#include "FCVehicleWreckKnowledge.h"
#include <iostream>
#include <fstream>
#include <iterator>
using namespace ShilnaLan;
int main(int argc,char** argv){
    Game G;G.running=true;G.connected=0x7;
    Unit T{};T.id=1;T.seat=0;T.type=1;T.cardId=FCCombatCatalog::StableCardId(0,1);T.pos={0,0};T.hp.Initialize(100,0);
    Unit O=T;O.id=2;O.seat=1;O.pos={11000,8000};G.units={T,O};
    auto& V=G.units[0];auto& Watch=G.units[1];int N=0;
    auto Want=[&](bool B,const char* S){if(!B){std::cerr<<"FAIL "<<S<<"\n";std::exit(1);}++N;};
    auto See=[&](int S){return FCVehicleWreckKnowledge::CanSend(G,S,V);};
    Want(!G.visible(1,V)&&!See(1),"unseen live vehicle is not a wreck");
    Watch.pos={5,5};Want(G.visible(1,V)&&!See(1),"visible live vehicle is not a wreck");
    Watch.pos={11000,8000};Want(!G.visible(1,V)&&!See(1),"losing live unit to fog does not create wreck");
    V.hp.Current100=0;Want(!See(1),"actual hidden death cannot be published");Want(See(0)&&See(2),"owner and connected teammate receive their wreck");
    Want(!See(4)&&!See(-1),"invalid/disconnected viewer filtered");
    Watch.pos={5,5};Want(See(1)&&!G.visible(1,V),"discovered wreck only, never selectable gameplay piece");
    Watch.riderOf=3;Want(!See(1),"seated observer does not reveal");Watch.riderOf=0;
    V.riderOf=9;Want(!See(0),"no transport visual for embarked token");V.riderOf=0;
    V.house=9;Want(!See(0),"no secret garrison disclosures");V.house=-1;
    V.type=3;V.cardId=FCCombatCatalog::StableCardId(0,3);Want(!See(0),"no infantry wreck");
    V.type=18;V.cardId=FCCombatCatalog::StableCardId(0,18);Want(See(1),"aircraft can leave grounded model");
    G.running=false;Want(!See(0),"no stale scenery in setup");
    G.running=true;V.hp={};Want(!See(0),"uninitialized slots are not casualties");
    constexpr auto fp="0123456789abcdef";Want(FCLanProtocol::Compatible("6",fp,fp)&&!FCLanProtocol::Compatible("5",fp,fp),"incompatible old clients refused");
    if(argc==3){
        const auto read=[](const char* path){std::ifstream f(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});};
        const auto h=FCLanProtocol::Fingerprint(FCCatalogData::Parse(read(argv[1]),false),FCCatalogData::Parse(read(argv[2]),true));
        Want(h.has_value()&&h->size()==16,"real 568 card catalog digest");
        Want(FCLanProtocol::Compatible("6",*h,*h)&&!FCLanProtocol::Compatible("5",*h,*h)&&
             !FCLanProtocol::Compatible("6","4311048693cc3270",*h),"loaded catalogs accept v6; reject v5 and stale digest");
        std::cout<<"LAN v6 catalog fingerprint="<<*h<<"\n";
    }
    std::cout<<"PASS "<<N<<" wreck-visibility / protocol checks using real Shilna LAN state\n";
}
