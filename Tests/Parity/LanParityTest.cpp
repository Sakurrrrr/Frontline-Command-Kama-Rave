// Runs actual LAN Game/terrain/forest code; no UE transport, game client or sockets are simulated.
#include "FCShilnaLanRules.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#define TEST(v) do {if(!(v))throw std::runtime_error(std::string(__FILE__)+":"+std::to_string(__LINE__)+" " #v);} while(false)
namespace L=ShilnaLan;
using Game=L::Game;
using Area=FCShilnaObjectiveAreas::Area;
static std::string read(const char* p){std::ifstream f(p,std::ios::binary);TEST(f.good());return {std::istreambuf_iterator<char>(f),{}};}
static void seconds(Game& g,int n){for(int i=0;i<10*n;++i)g.tick();}
static int cash(const Game& g,int seat){return g.wallets[seat].BalanceMilli(Game::WalletSide);}
static int own(const Game& g,int seat,int local){for(const auto& u:g.units)if(u.seat==seat&&u.type==local&&!u.included)return u.id;return -1;}
static void scenario(const FCCatalogData::Table& cards,const FCCatalogData::Table& hq,bool destruction){
 Game g;FCMatch::Config cfg;cfg.Map=FCMatch::World::Shilna;cfg.Minutes=30;cfg.Limit=3000;cfg.StartingReserve=1500;cfg.Rule=destruction?FCMatch::Mode::Destruction:FCMatch::Mode::Capture;
 TEST(g.configure(cfg,cards,hq));TEST(g.join(true)==0&&!g.begin(0));TEST(g.join(false)==1);
 g.ready=3;TEST(g.relocate(1,3));TEST(g.ready==1&&g.relocate(3,1));TEST(g.occupied(1)&&!g.occupied(3));
 const FCMenu::Items deckA{3,1,7,10,13,16,60},deckB{27,24,7,20,10,63,49};
 TEST(g.setDeck(0,0,1,deckA)&&g.setDeck(1,6,2,deckB));g.ready=1;TEST(!g.begin(0));g.ready=3;TEST(!g.begin(1)&&g.begin(0));
 TEST(g.deployment&&!g.running&&g.ready==0&&g.result==0&&!g.begin(0));TEST(g.join(false)==-1&&!g.relocate(0,2));TEST(!g.setDeck(1,0,0,deckA));
 for(int seat:{0,1}){
  const auto group=seat?6:0;const auto& deck=seat?deckB:deckA;auto shelf=FCSoloTreasury::FullRosterFromCatalog(cards,hq,group);TEST(shelf);
  int seen=0;for(int l=0;l<FCExpanded::Capacity;++l){const auto cur=g.availability(seat,l);if(cur.Price>0)++seen;}
  TEST(seen==82&&cash(g,seat)==1500000);
  for(auto& c:*shelf){auto cur=g.availability(seat,c.Id);bool opening=std::find(deck.begin(),deck.begin()+6,c.Id)!=deck.begin()+6||c.Id==48;
   TEST(cur.Stock==c.Count-int(opening)&&cur.Price==c.Price);}
  for(auto& u:g.units)if(u.seat==seat){TEST(u.cardId==FCCombatCatalog::StableCardId(group,u.type));
   TEST(FCDeployment::FitsFootprint(g.setupBounds(seat),u.pos,{9,9}));}
 }
 int h0=own(g,0,48),h1=own(g,1,48);TEST(h0>0&&h1>0);
 const auto p0=g.find(h0)->pos;TEST(!g.issue(0,h0,L::Move,0,p0,false));
 TEST(!g.place(0,{h1},p0)&&!g.place(0,{h0},g.find(h1)->pos));TEST(g.find(h0)->pos.X==p0.X&&g.find(h0)->pos.Y==p0.Y);
 TEST(g.place(0,{h0},p0));seconds(g,2);TEST(g.result==0&&g.ledger.snapshot().elapsed==0);
 int oldCash=cash(g,0);auto oldCount=g.units.size();auto r0=g.availability(0,3);auto t0=g.availability(0,16);
 TEST(!g.spawn(0,3,48)&&cash(g,0)==oldCash&&g.units.size()==oldCount&&g.availability(0,3).Stock==r0.Stock);
 TEST(g.spawn(0,3,16));TEST(cash(g,0)==oldCash-r0.Price*1000&&g.availability(0,3).Stock==r0.Stock-1&&g.availability(0,16).Stock==t0.Stock);
 TEST(g.units.size()==oldCount+2&&g.units[oldCount].riderOf==g.units[oldCount+1].id&&g.units[oldCount+1].included);
 TEST(!g.visible(1,g.units[oldCount])&&g.visible(0,g.units[oldCount]));TEST(!g.visible(1,*g.find(h0)));
 g.ready=g.connected;TEST(g.begin(0)&&g.running&&!g.deployment&&g.ledger.snapshot().remaining==1800);
 TEST(!g.place(0,{h0},p0)&&!g.issue(1,h0,L::Move,0,p0,false));
 // No resimulation of movement: establish geometry fixture using the real authored entrance.
 const auto e=L::Area::Areas[0].Center;g.find(h0)->pos={e.X,e.Y};const auto enemyPos=g.find(h1)->pos;
 for(auto& u:g.units)u.hold=true;
 TEST(!g.entranceOpen(0,0));const auto before=cash(g,0);TEST(!g.spawn(0,1,-1,0)&&cash(g,0)==before);
 seconds(g,5);TEST(g.zones[0]==0&&g.ledger.snapshot().amberScore==0&&!g.entranceOpen(0,0));
 seconds(g,1);TEST(g.zones[0]==1&&g.ledger.snapshot().amberScore==0&&g.entranceOpen(0,0));
 seconds(g,1);TEST(g.ledger.snapshot().amberScore==unsigned(destruction?0:L::Area::Areas[0].Income));
 const int after=cash(g,0);auto a=g.availability(0,1);TEST(!g.spawn(0,1,-1,3)&&cash(g,0)==after&&g.availability(0,1).Stock==a.Stock);
 TEST(g.spawn(0,1,-1,0)&&cash(g,0)==after-1000*a.Price&&g.availability(0,1).Stock==a.Stock-1);
 g.find(h1)->pos=g.find(h0)->pos;TEST(!g.entranceOpen(0,0));auto points=g.ledger.snapshot().amberScore;seconds(g,1);
 TEST(g.zones[0]==3&&g.ledger.snapshot().amberScore==points);g.find(h0)->pos=p0;g.find(h1)->pos=enemyPos;seconds(g,1);
 TEST(g.zones[0]==0&&!g.entranceOpen(0,0));
 const auto elapsed=g.ledger.snapshot().elapsed;g.leave(1);TEST(g.result==4);seconds(g,3);TEST(g.ledger.snapshot().elapsed==elapsed);
}
static void teams(const FCCatalogData::Table& cards,const FCCatalogData::Table& hq){
 Game g; FCMatch::Config cfg;cfg.Human=FCMatch::Side::Teal;cfg.Map=FCMatch::World::Shilna;
 TEST(g.configure(cfg,cards,hq));TEST(g.join(true)==1&&g.host==1);
 for(int i=1;i<Game::slots;++i)TEST(g.join(false)>=0);
 TEST(g.seatsFull()&&g.connected==255&&L::TeamSize(g.connected,0)==4&&L::TeamSize(g.connected,1)==4&&g.join(false)==-1);
 g.ready=127;TEST(!g.begin(g.host));g.ready=255;TEST(!g.begin(0));TEST(g.begin(g.host)&&g.deployment&&g.ready==0);
 for(int s=0;s<Game::slots;++s){TEST(own(g,s,48)>0);for(auto& u:g.units)if(u.seat==s)TEST(FCDeployment::FitsFootprint(g.setupBounds(s),u.pos,{9,9}));}
 g.ready=g.connected;TEST(g.begin(g.host)&&g.running);const int amber=own(g,0,48),teal=own(g,1,48);
 TEST(amber>0&&teal>0&&!g.issue(1,amber,L::Move,0,g.find(teal)->pos,false));
 TEST(g.visible(0,*g.find(own(g,2,48)))&&g.visible(1,*g.find(own(g,3,48))));
 g.leave(3);TEST(g.result==4&&!g.occupied(3));
}
static void geometry(const FCCatalogData::Table& cards,const FCCatalogData::Table& hq){
 Game g;FCMatch::Config cfg;cfg.Map=FCMatch::World::Shilna;TEST(g.configure(cfg,cards,hq));
 // The receipt for the authored Shilna edge test records abs(X)=9200. Y here is
 // deliberately synthetic: this tests the adapter, not an Editor marker lookup.
 g.anchors[0]={-9200.,-380.};g.anchors[1]={9200.,380.};
 for(int side=0;side<2;++side){auto z=g.setupBounds(side), expected=FCDeployment::Zone(L::Board,g.anchors[side],g.anchors[1-side],FCDeployment::Depth::HalfAtRearEdge);
  TEST(z.Min.X==expected.Min.X&&z.Max.X==expected.Max.X&&z.Min.Y==expected.Min.Y&&z.Max.Y==expected.Max.Y);
  auto legacy=Game::deployZone(side);TEST(z.Min.X!=legacy.Min.X||z.Max.X!=legacy.Max.X);}
 for(auto& en:FCShilnaReserveSpawn::Entrances){
  auto center=FCShilnaObjectiveAreas::Areas[en.Area].Center;TEST(!FCShilnaSetupSurface::KeepsEntrancesFree({center.X,center.Y},{9,9}));
  for(const auto& site:en.Sites)TEST(!FCShilnaSetupSurface::KeepsEntrancesFree({site.X,site.Y},{9,9}));}
 // Find an authored house intersecting the interior of a rectangle even though
 // five old sample points (middle and four corners) are all traversable.
 bool found=false;for(const auto& f:FCShilnaBuildingData::Rows){if(found)break;
  for(double e:{20.,32.,56.}){L::Point p{f.X+e*.65,f.Y+e*.2},h{e,e};
   if(!FCShilnaWater::CanStand(p))continue;bool clear=true;
   for(int sx:{-1,1})for(int sy:{-1,1})if(!FCShilnaWater::CanStand({p.X+sx*e,p.Y+sy*e}))clear=false;
   if(clear&&!FCShilnaSetupSurface::ClearFootprint(p,h)){found=true;std::cout<<"PASS real footprint regression center="<<p.X<<","<<p.Y<<" half="<<e<<"\n";break;}
  }}
 TEST(found);TEST(g.join(true)==0&&g.join(false)==1);g.ready=3;
 int footCalls=0,worldCalls=0;g.readFoot=[&](int,int local){++footCalls;return Game::FootShape{{local==48?21.:12.,11.},7.};};
 g.worldClear=[&](L::Point,Game::FootShape){++worldCalls;return true;};
 TEST(g.begin(0)&&footCalls>0&&worldCalls>0);int id=own(g,0,48);auto p=g.find(id)->pos;
 bool received=false;g.worldClear=[&](L::Point,Game::FootShape f){received=(f.half.X==21&&f.half.Y==11&&f.height==7);return false;};
 TEST(!g.place(0,{id},p)&&received);TEST(g.find(id)->pos.X==p.X&&g.find(id)->pos.Y==p.Y);
}
static void ending(const FCCatalogData::Table& cards,const FCCatalogData::Table& hq,bool destruction){
 Game g;FCMatch::Config cfg;cfg.Map=FCMatch::World::Shilna;cfg.Minutes=15;cfg.Limit=1500;cfg.Human=FCMatch::Side::Teal;
 cfg.Rule=destruction?FCMatch::Mode::Destruction:FCMatch::Mode::Capture;
 TEST(g.configure(cfg,cards,hq)&&g.join(true)==1&&g.join(false)==0);
 const FCMenu::Items deck{27,24,7,20,10,63,49};TEST(g.setDeck(1,6,2,deck));g.ready=3;
 TEST(g.begin(1)&&g.deployment);const int amber=own(g,0,48),teal=own(g,1,48);TEST(amber>0&&teal>0);
 g.ready=3;TEST(!g.place(1,{amber},g.find(amber)->pos)&&g.ready==3);
 TEST(g.place(1,{teal},g.find(teal)->pos)&&g.ready==1);g.ready=3;
 TEST(!g.spawn(1,1)&&g.ready==3);TEST(g.spawn(1,7)&&g.ready==1);
 for(auto& u:g.units)if(u.seat==0)TEST(!g.visible(1,u));g.ready=3;TEST(g.begin(1));
 TEST(!g.canReplay()&&!g.voteRematch(0));for(auto& u:g.units)u.hold=true;
 // Fast-forward the real score ledger through the uninteresting middle; the last
 // second is advanced by the actual game tick, not by manually assigning result.
 for(unsigned t=1;t<900;++t){L::Score::SecondInput sec;sec.ordinal=t;TEST(g.ledger.advance(sec).status==L::Score::StepStatus::Applied);}
 seconds(g,1);TEST(g.result==3&&g.finishReason()==int(L::Score::EndReason::TimeLimit)&&g.ledger.snapshot().elapsed==900);
 int a=-1,b=-1;TEST(g.finishStats(a,b)&&a==0&&b==0&&g.canReplay());const auto prior=g.selections[1];
 TEST(!g.voteRematch(6)&&g.replayVotes==0);TEST(g.voteRematch(1)&&g.replayVotes==2&&g.round==1&&g.result==3);
 TEST(g.voteRematch(1)&&g.round==1&&g.replayVotes==2);TEST(g.voteRematch(0));
 TEST(g.round==2&&g.deployment&&!g.running&&g.ready==0&&g.result==0&&!g.replayVotes&&g.host==1);
 TEST(g.selections[1].Group==prior.Group&&g.selections[1].Slot==prior.Slot&&g.selections[1].Items==prior.Items&&g.options.Minutes==15&&g.destruction==destruction);
 TEST(!g.canReplay()&&g.ledger.snapshot().elapsed==0&&g.ledger.snapshot().amberScore==0&&cash(g,1)==cfg.StartingReserve*1000);
 g.leave(0);TEST(g.result==4&&g.finishReason()==3&&!g.canReplay()&&!g.voteRematch(1)&&!g.finishStats(a,b));
}
static void expanded(const FCCatalogData::Table& cards,const FCCatalogData::Table& hq){
 // Exercise the new upper-range deck IDs in actual shared wallet and LAN server fixtures.
 const FCMenu::Items deck{72,96,75,87,111,112,95};
 TEST(FCMenu::Validate(deck)==FCMenu::Reject::None);
 for(int group=0;group<7;++group){
  Game g;FCMatch::Config cfg;cfg.Map=FCMatch::World::Shilna;cfg.StartingReserve=1500;
  TEST(g.configure(cfg,cards,hq)&&g.join(true)==0&&g.join(false)==1);
  TEST(g.setDeck(0,group,1,deck));auto prior=g.selections[0];
  auto bad=deck;bad.back()=98;
  TEST(!g.setDeck(0,group,2,bad)&&g.selections[0].Items==prior.Items);
  g.ready=3;TEST(g.begin(0)&&g.deployment);
  auto shelf=FCSoloTreasury::FullRosterFromCatalog(cards,hq,group);TEST(shelf&&shelf->size()==82);
  int count=0;for(int l=0;l<113;++l){const auto cur=g.availability(0,l);if(cur.Price)++count;
   const auto it=std::find_if(shelf->begin(),shelf->end(),[&](const auto& row){return row.Id==l;});
   TEST(bool(cur.Price)==(it!=shelf->end()));
   if(it!=shelf->end())TEST(cur.Price==it->Price&&cur.Stock==it->Count-int(l==48||std::find(deck.begin(),deck.begin()+6,l)!=deck.begin()+6));}
  TEST(count==82);
  for(int l:std::vector<int>(deck.begin(),deck.begin()+6)){
   auto it=std::find_if(g.units.begin(),g.units.end(),[&](const auto& u){return u.seat==0&&u.type==l&&!u.included;});
   TEST(it!=g.units.end()&&it->cardId==FCExpanded::Global(group,l));
  }
  const int c=cash(g,0);const auto n=g.units.size();const auto offer=g.availability(0,95);
  TEST(!g.spawn(0,98)&&!g.spawn(0,113)&&cash(g,0)==c&&g.units.size()==n);
  TEST(g.spawn(0,95)&&g.units.size()==n+1&&cash(g,0)==c-offer.Price*1000);
  TEST(g.availability(0,95).Stock==offer.Stock-1&&g.units.back().cardId==FCExpanded::Global(group,95));
  // Every new stable local identity can also be materialized through Game::makeUnit.
  for(int l:FCExpanded::Locals){
   const auto first=g.units.size();
   TEST(g.makeUnit(0,l,-1,g.units.front().pos));
   TEST(g.units[first].cardId==FCExpanded::Global(group,l)&&g.units[first].type==l);
  }
  TEST(cash(g,0)==c-offer.Price*1000);
 }
 std::cout<<"PASS 210 expanded LAN fixture identities, seven real new-id opening decks, maximum sparse IDs, rejected gaps, price/stock parity with solo\n";
}
int main(int argc,char** argv){try{TEST(argc==3);auto cards=FCCatalogData::Parse(read(argv[1]),false),hq=FCCatalogData::Parse(read(argv[2]),true);
 for(bool d:{false,true}){scenario(cards,hq,d);ending(cards,hq,d);}teams(cards,hq);geometry(cards,hq);expanded(cards,hq);std::cout<<"PASS actual LAN Game: both phases/modes, eight seats, teal host, non-default deck, 82-card shelf, atomic purchases, privacy/ownership, terrain, capture/contest/clear, final reason/stats, unanimous clean rematch, disconnect\n";return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
