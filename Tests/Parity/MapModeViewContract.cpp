// Portable regression tests: view geometry, lobby/deck snapshot and visual clocks.
// No actual UE, GPU, sockets or gameplay simulation are invoked.
#include "FCAuthoredMap.h"
#include "FCOverviewMap.h"
#include "FCShilnaLanHudLayout.h"
#include "FCShilnaLanProtocol.h"
#include "FCMatchSetupChoices.h"
#include "FCShilnaFootMotion.h"
#include "FCShilnaWheelMotion.h"
#include <iostream>
#include <stdexcept>
#include <string>
static int n=0, setups=0, maps=0, layouts=0;
#define FC_CHECK(e) do{++n;if(!(e)) throw std::runtime_error(std::to_string(__LINE__)+": "+#e);}while(false)
static bool eq(double a,double b){return std::abs(a-b)<1e-8;}
int main(){try{
 namespace A=FCAuthoredMap; namespace M=FCMatch; namespace V=FCOverviewMap;
 namespace H=FCShilnaLanHudLayout; namespace S=FCMatchSetupChoices;
 const auto profile=FCMenu::Synthetic();
 for(auto world:M::SelectableWorlds){
   ++maps; const auto peer=M::CyclePlayable(world); const auto map=A::ForWorld(world);
   const auto before=A::Active(); {
     A::Scoped outer(peer);
     { A::Scoped inner(world); FC_CHECK(A::Active()==map);
       const auto board=A::Bounds();
       const auto d=A::Desc();
       const auto spec=M::Worlds[M::Index(world)]; FC_CHECK(d.Package==spec.Package);
       FC_CHECK(M::PlayableWorldFromPackage(d.Package)==world);
       FC_CHECK(d.Label==(world==M::World::Atnya?"Atnya":"Shilna"));
       FC_CHECK(eq(d.X,11800)&&eq(d.Y,world==M::World::Atnya?5900:8850));
       FC_CHECK(eq(board.Max.X,d.X)&&eq(board.Min.X,-d.X)&&eq(board.Max.Y,d.Y)&&eq(board.Min.Y,-d.Y));
       V::Extents ext{d.X,d.Y};
       for(auto wh:{std::pair{640,480},{899,600},{900,600},{1280,720},{1920,1080},{2560,1440}}){
         ++layouts;auto [w,h]=wh; const auto mini=H::Mini(w,h,ext);
         const auto soloRect=V::Layout(w,h,ext);
         FC_CHECK(eq(mini.x,soloRect.x)&&eq(mini.y,soloRect.y)&&eq(mini.w,soloRect.w)&&eq(mini.h,soloRect.h));
         if(mini.w<=0){FC_CHECK(!H::Hit(mini,0,0));continue;}
         FC_CHECK(eq(mini.y+mini.h,h-70.)); // match multiplayer reference clearance above action rail
         FC_CHECK(mini.h>0&&eq(mini.h/mini.w,d.Y/d.X));
         for(double fx:{-1.,-.66,0.,.39,1.})for(double fy:{-1.,-.23,0.,.8,1.}){
           const auto pixel=V::ToPanel(mini,fx*d.X,fy*d.Y,ext); double x=0,y=0;
           FC_CHECK(V::ToWorld(mini,pixel.x,pixel.y,x,y,ext)&&eq(x,fx*d.X)&&eq(y,fy*d.Y));
         }
         const auto home=V::CameraButton(mini,true), over=V::CameraButton(mini,false);
         FC_CHECK(V::PickCamera(mini,home.x+home.w*.5,home.y+home.h*.5)==V::CameraPick::Home);
         FC_CHECK(V::PickCamera(mini,over.x+over.w*.5,over.y+over.h*.5)==V::CameraPick::Overview);
         double x=0,y=0;FC_CHECK(!V::ToWorld(mini,mini.x-1,mini.y,x,y,ext));
       }
       // Both the rate integral and the final visual phase agree despite different presentation sample rates.
       FCShilnaFootMotion::Clock c30,c120; double s=A::Scale();
       for(int i=1;i<=30;++i)c30.Step(i*s/30,2*s,1./30,true);
       for(int i=1;i<=120;++i)c120.Step(i*s/120,2*s,1./120,true);
       FC_CHECK(c30.Phase>0&&eq(c30.Phase,c120.Phase)&&eq(c30.RateHz,c120.RateHz));
       const double one=FCShilnaWheelMotion::Spin(s*2,s*3,1),increment=FCShilnaWheelMotion::Spin(s/60,s*3,1);
       FC_CHECK(eq(one,increment*120)&&eq(one,2./3));
     } FC_CHECK(A::Active()==A::ForWorld(peer));
   } FC_CHECK(A::Active()==before);
   for(auto rule:{M::Mode::Capture,M::Mode::Destruction})for(auto human:{M::Side::Amber,M::Side::Teal})
     for(int g=0;g<FCMenu::Groups;++g)for(int slot=0;slot<FCMenu::Slots;++slot){
       ++setups; M::Config cfg;cfg.Map=world;cfg.Rule=rule;cfg.Human=human;cfg.DeckGroup=g;cfg.DeckSlot=slot;
       cfg.Minutes=30;cfg.StartingReserve=1500; const M::DeckSnapshot deck{g,slot,profile.Rows[g][slot]};
       std::string wireDeck;for(auto id:deck.Items){if(!wireDeck.empty())wireDeck+='-';wireDeck+=std::to_string(id);}
       M::DeckSnapshot lan;FC_CHECK(FCLanProtocol::ParseDeck(g,slot,wireDeck,lan)&&lan==deck);
       M::SessionState solo; FC_CHECK(solo.Queue(cfg,deck)); const auto opts=M::Encode(cfg);
       FC_CHECK(solo.Enter(opts,M::Worlds[M::Index(world)].Package)&&solo.RuntimeMatches(cfg,lan));
       auto repeat=solo.CopyForReplay();FC_CHECK(repeat&&repeat->Deck==deck&&repeat->Options==cfg);
       for(auto f:S::Fields){auto copy=cfg;const auto choice=S::Selected(copy,f);FC_CHECK(S::Select(copy,f,choice)&&copy==cfg);}
       solo.Clear();FC_CHECK(solo.Cleared()&&!solo.Active());
       FC_CHECK(solo.Queue(repeat->Options,repeat->Deck)&&!solo.Enter(opts,M::Worlds[M::Index(peer)].Package)&&solo.Cleared());
     }
 }
 std::cout<<"PASS "<<n<<" assertions; "<<maps<<" authored maps, "<<layouts<<" viewport cases, "<<setups<<" map/rule/side/deck/slot combinations (solo snapshot vs LAN deck parser). Pure C++ only.\n";
 return 0;
}catch(std::exception const&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}