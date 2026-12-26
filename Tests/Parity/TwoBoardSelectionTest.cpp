// Independent portable two-board identity/selection/reserve test. No UE/OS network.
#include "FCShilnaLanRules.h"
#include "FCShilnaLanProtocol.h"
#include "FCVehicleWreckKnowledge.h"
#include <iostream>
#include <fstream>
#include <iterator>
#include <stdexcept>
using namespace ShilnaLan;
#define CHECK(C) do{++checks;if(!(C))throw std::runtime_error(std::string(__FILE__)+":"+std::to_string(__LINE__)+" " #C);}while(false)
int checks=0;
static std::string Read(const char* Path){std::ifstream f(Path,std::ios::binary);if(!f)throw std::runtime_error("Missing runtime catalog");return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){
 try{
   CHECK(argc==3);
   const auto Cards=FCCatalogData::Parse(Read(argv[1]),false),HQ=FCCatalogData::Parse(Read(argv[2]),true);
   CHECK(FCMatch::Index(FCMatch::World::Shilna)==4&&FCMatch::Index(FCMatch::World::Atnya)==5);
   CHECK((FCMatch::SelectableWorlds==std::array<FCMatch::World,2>{FCMatch::World::Shilna,FCMatch::World::Atnya}));
   CHECK(FCMatch::CyclePlayable(FCMatch::World::Shilna)==FCMatch::World::Atnya&&FCMatch::CyclePlayable(FCMatch::World::Atnya)==FCMatch::World::Shilna);
   const auto Hash=FCLanProtocol::Fingerprint(Cards,HQ);CHECK(Hash&&Hash->size()==16);
   CHECK(FCLanProtocol::Compatible("6",*Hash,*Hash)&&!FCLanProtocol::Compatible("5",*Hash,*Hash)&&!FCLanProtocol::Compatible("6","0123456789abcdef",*Hash));
   std::cout<<"Protocol 6 fingerprint="<<*Hash<<"\n";
   for(int i=0;i<4;++i){
      auto w=static_cast<FCMatch::World>(i);
      CHECK(!FCMatch::Playable(w)&&!FCMatch::PlayableWorldFromPackage(FCMatch::Worlds[i].Package)&&FCMatch::CyclePlayable(w)==FCMatch::World::Shilna);
      FCMatch::Config cfg;cfg.Map=w;Game x;CHECK(!x.configure(cfg,Cards,HQ));
   }
   CHECK(!FCMatch::PlayableWorldFromPackage("/Game/Wrong/AtnyaMatch")&&!FCMatch::PlayableWorldFromPackage("/Game/Frontline/Maps/FullPort/AtnyaMatchExtra"));
   for(auto w:FCMatch::SelectableWorlds){
      const bool atnya=w==FCMatch::World::Atnya;
      const auto peer=atnya?FCMatch::World::Shilna:FCMatch::World::Atnya;
      const auto& spec=FCMatch::Worlds[FCMatch::Index(w)];
      const auto& wrong=FCMatch::Worlds[FCMatch::Index(peer)];
      FCMatch::Config cfg;cfg.Map=w;cfg.Minutes=30;cfg.StartingReserve=1500;cfg.Limit=3000;
      const auto wire=FCMatch::Encode(cfg);
      CHECK(!wire.empty()&&FCMatch::Parse(wire,spec.Package)==cfg&&!FCMatch::Parse(wire,wrong.Package)&&!FCMatch::Parse(wire,"/Game/Invalid"));
      CHECK(FCMatch::WorldFromId(spec.Id)==w&&FCMatch::PlayableWorldFromPackage(spec.Package)==w);
      const auto before=FCAuthoredMap::Active();
      // Deliberately leave thread-local active map *opposite* of this Game to detect global lookup bugs.
      FCAuthoredMap::Scoped opposite(peer);
      Game g;CHECK(g.configure(cfg,Cards,HQ));CHECK(FCAuthoredMap::Active()==FCAuthoredMap::ForWorld(peer));
      const auto b=g.board();CHECK(b.Max.X==11800&&b.Max.Y==(atnya?5900:8850));CHECK(b.Min.X==-11800&&b.Min.Y==-b.Max.Y);
      CHECK(g.join(true)==0&&g.join(false)==1);
      g.ready=g.connected;CHECK(g.begin(0));CHECK(g.deployment&&!g.running);CHECK(!g.units.empty());
      for(auto& u:g.units)if(u.active()){
          const auto f=g.shape(g.selections[u.seat].Group,u.type);
          CHECK(FCDeployment::FitsFootprint(g.setupBounds(u.seat),u.pos,f.half)&&FCDeployment::FitsFootprint(b,u.pos,f.half));
          CHECK(g.terrainAllows(u.pos,f));
      }
      CHECK(FCAuthoredMap::Active()==FCAuthoredMap::ForWorld(peer));
      int owned=-1;for(auto& u:g.units){u.hold=true;if(u.active()&&u.seat==0&&owned<0)owned=u.id;}
      CHECK(owned>0&&!g.place(0,{owned},{0,b.Max.Y+1}));
      g.ready=g.connected;CHECK(g.begin(0)&&g.running&&!g.deployment);
      CHECK(!g.issue(0,owned,Move,0,{0,b.Max.Y+1},false));
      {
        const FCAuthoredMap::Scoped own(w);
        CHECK(Area::Valid());
        const int expected=atnya?15:11,entries=atnya?6:4;
        CHECK(Area::MapCount()==expected&&Area::MapEntryCount()==entries&&FCShilnaReserve::SlotCount()==entries);
        const double Scale=FCAuthoredMap::Scale();CHECK(atnya?(Scale>.27&&Scale<.28):Scale==1.);
        for(const auto& u:g.units)if(u.active())CHECK(std::abs(u.clearance()-Scale*(u.vehicle()?4.:1.))<1.e-9);
        CHECK(std::abs(FCShilnaDrivingTraffic::Spacing()-8.*Scale)<1.e-9);
        const auto& entrances=FCShilnaReserveSpawn::ForMap();CHECK(int(entrances.size())==entries);
        for(int i=0;i<entries;++i){
          const auto& e=entrances[i];CHECK(e.Area==FCShilnaReserve::AreaFor(i)&&Area::MapAreas()[e.Area].IsEntrance);
          int usable=0;
          for(const auto& site:e.Sites)if(Order::Finite({site.X,site.Y})){
              CHECK(Order::Fits({site.X,site.Y},b));CHECK(FCShilnaWater::CanStand({site.X,site.Y},1.));++usable;
          }
          CHECK(usable>0);
        }
        // Confirm no extra zones from the opposing source map on the same board.
        CHECK(!Area::ValidIndex(expected)&&!Area::Contains(expected,{0,0}));
      }
      for(int tick=0;tick<10;++tick)g.tick();
      CHECK(!g.result&&g.ledger.snapshot().elapsed==1&&FCAuthoredMap::Active()==FCAuthoredMap::ForWorld(peer));
      g.result=1;CHECK(g.voteRematch(0)&&g.voteRematch(1));
      CHECK(g.round==2&&g.deployment&&g.options.Map==cfg.Map&&g.board().Max.Y==b.Max.Y);
      CHECK(FCAuthoredMap::Active()==FCAuthoredMap::ForWorld(peer));
      std::cout<<"PASS "<<spec.Id<<" selected geometry, startup, scope isolation, out-of-bounds orders, independent entrances, rematch\n";
   }
   std::cout<<"PASS "<<checks<<" map/selection/compatibility checks\n";
   return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
