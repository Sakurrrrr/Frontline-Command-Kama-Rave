// Behavior tests for the actual shared headers and production CSVs. No UE runtime or substitutes.
#include "FCCatalogData.h"
#include "FCDeploymentRules.h"
#include "FCMatchContract.h"
#include "FCObjectiveRules.h"
#include "FCProfileRecovery.h"
#include "FCShilnaForestRules.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaReserveSpawnData.h"
#include "FCSoloReserveCatalog.h"
#include "scoring_parity.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>

#define CHECK(x) do {if(!(x))throw std::runtime_error(std::string(__FILE__)+":"+std::to_string(__LINE__)+" " #x);} while(false)
namespace S=fc::scoring_parity; namespace T=FCSoloTreasury; namespace O=fc_rules;
static std::string read(const char* path){std::ifstream f(path,std::ios::binary);CHECK(f.good());return {std::istreambuf_iterator<char>(f),{}};}
static void rosters(const FCCatalogData::Table& cards,const FCCatalogData::Table& hq){
 CHECK(cards&&hq&&cards.Rows.size()==567&&hq.Rows.size()==1);
 std::set<int> unique;
 for(int g=0;g<7;++g){
  auto shelf=T::FullRosterFromCatalog(cards,hq,g);CHECK(shelf&&shelf->size()==82);std::set<int> locals;
  for(const auto& item:*shelf){
   int l=item.Id;CHECK(locals.insert(l).second);int gid=l==48?336:T::CatalogId(g,l);unique.insert(gid);
   const auto& rows=l==48?hq.Rows:cards.Rows;
   auto f=std::find_if(rows.begin(),rows.end(),[gid](const auto& r){return r.Id==gid;});
   CHECK(f!=rows.end()&&f->Local==l&&f->Price==item.Price&&f->Stock==item.Count);
  }
  for(int l=0;l<FCExpanded::Capacity;++l)CHECK(bool(locals.count(l))==(FCMenu::Known(l)||l==48));
 }
 CHECK(unique.size()==568&&*unique.begin()==0&&*unique.rbegin()==567);
}
static void phasesAndScore(){
 for(const auto minutes:FCMatch::MinutesChoices)for(const auto limit:FCMatch::LimitChoices)for(auto mode:{S::Mode::Capture,S::Mode::Destruction}){
  S::Match m;CHECK(m.start({mode,unsigned(minutes),unsigned(limit)}));
  CHECK(m.snapshot().remaining==unsigned(minutes*60)&&m.snapshot().elapsed==0);
  S::SecondInput sec;for(int n=1;n<=minutes*60;++n){sec.ordinal=n;CHECK(m.advance(sec).status==S::StepStatus::Applied);}
  CHECK(m.snapshot().outcome==S::Outcome::Draw&&m.snapshot().reason==S::EndReason::TimeLimit);
  CHECK(m.advance(sec).status==S::StepStatus::NotRunning);
 }
 O::Match control;CHECK(control.start({1,6,86400,10000000,true}));S::Match score;CHECK(score.start({S::Mode::Capture,15,1500}));
 auto step=[&](int n,bool a,bool b){CHECK(control.presence(0,a,b));auto d=control.second();const auto* q=control.point(0);
  const auto team=q->owner==O::Team::Amber?S::Team::Amber:q->owner==O::Team::Teal?S::Team::Teal:S::Team::None;
  S::SecondInput input;input.ordinal=n;input.markers.push_back({1,team,4,a&&b,!(d.changedOwners&1)&&((a&&team==S::Team::Amber)||(b&&team==S::Team::Teal))});
  CHECK(score.advance(input).status==S::StepStatus::Applied);};
 for(int n=1;n<=5;++n){step(n,true,false);CHECK(control.point(0)->owner==O::Team::None);}
 step(6,true,false);CHECK(control.point(0)->owner==O::Team::Amber&&score.snapshot().amberScore==0);
 step(7,true,false);CHECK(score.snapshot().amberScore==4);
 step(8,true,true);CHECK(score.snapshot().amberScore==4&&score.snapshot().tealScore==0);
 step(9,false,false);CHECK(control.point(0)->owner==O::Team::None&&score.snapshot().amberScore==4);
 S::Match kills;CHECK(kills.start({S::Mode::Destruction,15,1500}));
 CHECK(kills.register_token({7,S::Team::Teal,1500,true}));
 S::SecondInput awards;awards.ordinal=1;awards.removedTokens={7};awards.markers={{1,S::Team::Teal,4,false,true}};
 CHECK(kills.advance(awards).status==S::StepStatus::Applied);
 CHECK(kills.snapshot().amberScore==1500&&kills.snapshot().tealScore==0&&kills.snapshot().outcome==S::Outcome::Amber&&kills.snapshot().reason==S::EndReason::ScoreLimit);
}
static void economy(const FCCatalogData::Table& cards,const FCCatalogData::Table& hq){
 const auto a=T::FullRosterFromCatalog(cards,hq,0),b=T::FullRosterFromCatalog(cards,hq,6);CHECK(a&&b);
 const auto side=T::Side::First,other=T::Side::Second;
 for(auto start:T::StartChoices){
  T::State st;CHECK(st.SetUp(start,*a,*b,true));const auto old=st.Get(side,0);CHECK(old.Stock>0&&old.Price>0);
  CHECK(!st.Purchase(side,0,[]{return false;}));CHECK(st.BalanceMilli(side)==start*1000&&st.Get(side,0).Stock==old.Stock);
  CHECK(st.Purchase(side,0,[]{return true;}));CHECK(st.Get(side,0).Stock==old.Stock-1&&st.BalanceMilli(side)==(start-old.Price)*1000);
  CHECK(st.Begin());const int cash=st.BalanceMilli(side);
  CHECK(st.Advance(1000,{{1,0,false,4},{2,1,true,3},{3,-1,false,2}}));
  CHECK(st.BalanceMilli(side)==cash+7000&&st.BalanceMilli(other)==(start+3)*1000);
  CHECK(st.Pause());CHECK(!st.Purchase(side,0,[]{return true;})&&!st.Advance(1000,{}));
  CHECK(st.Resume());st.Finish();CHECK(!st.CanBuy(side,0)&&!st.Advance(1000,{}));
 }
}
static void deploymentAndVisibility(){
 namespace D=FCDeployment;namespace F=FCShilnaForestRules;namespace A=FCShilnaObjectiveAreas;
 FCFullPortOrder::Bounds board{{-11800,-8850},{11800,8850}};
 const FCFullPortOrder::Point left{-8500,0},right{8500,0},half{20,20};
 const auto a=D::Zone(board,left,right,D::Depth::HalfAtRearEdge),b=D::Zone(board,right,left,D::Depth::HalfAtRearEdge);
 CHECK(a.Min.X==board.Min.X&&b.Max.X==board.Max.X&&a.Max.X<b.Min.X);
 CHECK(a.Max.X-a.Min.X==b.Max.X-b.Min.X&&a.Min.Y==board.Min.Y&&a.Max.Y==board.Max.Y);
 CHECK(D::FitsFootprint(a,{a.Min.X+21,0},half)&&!D::FitsFootprint(a,{a.Min.X+19,0},half));
 CHECK(!D::FitsFootprint(b,{0,0},half));CHECK(!D::FitsFootprint(a,{right.X,right.Y},half));
 CHECK(A::Valid()&&A::Count==11&&A::TotalIncome==21&&A::EntryCount==4);std::set<int> entryIds;
 for(auto& e:FCShilnaReserveSpawn::Entrances){CHECK(A::ValidIndex(e.Area)&&A::Areas[e.Area].IsEntrance);entryIds.insert(e.Area);} CHECK(entryIds.size()==4);
 CHECK(F::VisibleFrom(0,0,200,0,3,false)&&!F::VisibleFrom(0,0,2500,0,3,false));
 CHECK(!F::VisibleFrom(0,0,200,0,3,true)&&F::VisibleFrom(0,0,200,0,0,true));
 CHECK(!F::CanObserve(true,false)&&F::CanObserve(true,true));
}
static void decks(){
 FCMenu::Editor e;const auto initial=e.Data;CHECK(e.Focus(4,2));
 std::reverse(e.Draft.begin(),e.Draft.end());FCMenu::Profile saved;CHECK(e.Commit(saved)==FCMenu::Reject::None);
 CHECK(saved.Rows[4][2]==e.Draft&&saved.Selected[4]==2&&e.Data==initial);
 for(int g=0;g<7;++g)for(int slot=0;slot<3;++slot)if(g!=4||slot!=2)CHECK(saved.Rows[g][slot]==initial.Rows[g][slot]);
 FCProfile::DiskRecord record;record.Selected.assign(saved.Selected.begin(),saved.Selected.end());
 for(const auto& group:saved.Rows)for(const auto& deck:group)record.Rows.push_back(deck);
 const auto decoded=FCProfile::DecodePayload(record);CHECK(decoded&&*decoded==saved);
 auto pick=FCProfile::DeckPick{4,2};CHECK(FCProfile::SelectMatchSlot(saved,1,pick)&&pick.Group==4&&pick.Slot==1&&saved.Selected[4]==2);
 CHECK(record.Version==1);
 // Check both old version-1 payloads and expanded ordered saves using the actual recovery.
 const auto legacy=FCProfile::Recover(true,&record,initial);
 CHECK(legacy.Status==FCProfile::Kind::Legacy&&legacy.Data==saved);
 for(int group=0;group<FCMenu::Groups;++group){
  auto& row=record.Rows[group*FCMenu::Slots];
  row={112,111,96,72,93,95};
 }
 const auto expanded=FCProfile::DecodePayload(record);CHECK(expanded&&FCMenu::Validate(*expanded));
 for(int group=0;group<FCMenu::Groups;++group)CHECK(expanded->Rows[group][0]==record.Rows[group*FCMenu::Slots]);
 CHECK(FCProfile::Recover(true,&record,initial).Data==*expanded);
 record.Rows.front()={112,111,96,72,93,98};CHECK(!FCProfile::DecodePayload(record));
 record.Rows.front()={112,111,96,72,93,112};CHECK(!FCProfile::DecodePayload(record));
 record.Rows.front()={112,111,96,72,93,48};CHECK(!FCProfile::DecodePayload(record));
 record.Rows.front()={112,111,96,72,93,113};CHECK(!FCProfile::DecodePayload(record));
 record.Rows.front()={48};CHECK(!FCProfile::DecodePayload(record));
}
int main(int argc,char** argv){
 try{CHECK(argc==3);const auto cards=FCCatalogData::Parse(read(argv[1]),false),hq=FCCatalogData::Parse(read(argv[2]),true);
 rosters(cards,hq);std::cout<<"PASS 7 factions x 82 real card entries / 568 unique global ids\n";
 phasesAndScore();std::cout<<"PASS 18 match settings + timed claim/contest/clear + destruction/tie\n";
 economy(cards,hq);std::cout<<"PASS 3 reserves + rollback + income + phase guards\n";
 deploymentAndVisibility();std::cout<<"PASS edge geometry + 11/4 authored zones + visibility rules\n";
 decks();std::cout<<"PASS ordered legacy and expanded v1 profile recovery + non-destructive match deck choice\n";
 return 0;}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
