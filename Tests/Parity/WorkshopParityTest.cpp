#include "FCDeckWorkshopRules.h"
#include "FCShilnaLanHudLayout.h"
#include <iostream>
#include <set>
#include <stdexcept>
#define TEST(v) do{if(!(v))throw std::runtime_error(std::string(__FILE__)+":"+std::to_string(__LINE__)+" " #v);}while(false)
int main(){try{
 namespace D=FCDeckWorkshopRules;using Status=D::AddState;namespace H=FCShilnaLanHudLayout;
 FCMenu::Editor e;std::set<int> ids;
 for(int g=0;g<7;++g)for(int l=0;l<FCExpanded::Capacity;++l){int id=D::GlobalId(g,l);if(l==48){TEST(id==336);}else if(FCMenu::Known(l)){
   if(l>=72){
    int donor=-1;for(int k=0;k<30;++k)if(FCExpanded::Locals[k]==l)donor=k;
    TEST(donor>=0&&id==358+g*30+donor);
   }else TEST(id==(l<48?g*48+l:337+3*g+(l==49?0:l==60?1:2)));}else{TEST(id<0);continue;}ids.insert(id);}
 TEST(ids.size()==568);TEST(e.Focus(4,1));e.Draft={3,4,5,6,7,8};
 TEST(D::CanAdd(e,4,48,true)==Status::Headquarters&&D::CanAdd(e,4,0,false)==Status::Locked);
 TEST(D::CanAdd(e,0,0,true)==Status::WrongGroup&&D::CanAdd(e,4,5,true)==Status::Already&&D::CanAdd(e,4,0,true)==Status::Ready);
 e.Draft.clear();for(int i=2;i<48;i+=3)e.Draft.push_back(i);for(int i=1;i<=16;i+=3)e.Draft.push_back(i);
 TEST(FCMenu::GetDeckPoints(e.Draft)==60&&D::CanAdd(e,4,0,true)==Status::OverBudget);e.Draft.clear();
 for(int i=0;i<40;i++)e.Draft.push_back(i);TEST(D::CanAdd(e,4,47,true)==Status::Full);
 // Sparse expanded local IDs and explicit 40/60 boundaries.
 e.Draft={3,4,5,6,7,8};
 TEST(D::CanAdd(e,4,112,true)==Status::Ready&&D::CanAdd(e,4,98,true)==Status::Locked);
 TEST(D::CanAdd(e,1,112,true)==Status::WrongGroup&&D::CanAdd(e,4,113,true)==Status::Locked);
 TEST(e.Add(112)&&!e.Add(112)&&!e.Add(98)&&D::CanAdd(e,4,112,true)==Status::Already);
 e.Draft.clear();
 for(int l=0;l<113;++l)if(FCMenu::Known(l)&&l%3==0)e.Draft.push_back(l);
 for(int l=1;e.Draft.size()<40&&l<113;l+=3)if(FCMenu::Known(l))e.Draft.push_back(l);
 TEST(e.Draft.size()==40&&FCMenu::GetDeckPoints(e.Draft)<=60&&FCMenu::Validate(e.Draft)==FCMenu::Reject::None);
 TEST(D::CanAdd(e,4,112,true)==Status::Full);auto tooMany=e.Draft;tooMany.push_back(112);
 TEST(FCMenu::Validate(tooMany)==FCMenu::Reject::Count);
 e.Draft.clear();
 for(int l=2;e.Draft.size()<20&&l<113;l+=3)if(FCMenu::Known(l))e.Draft.push_back(l);
 TEST(e.Draft.size()==20&&FCMenu::GetDeckPoints(e.Draft)==60&&FCMenu::Validate(e.Draft)==FCMenu::Reject::None);
 TEST(D::CanAdd(e,4,112,true)==Status::OverBudget);auto over=e.Draft;over.push_back(112);
 TEST(FCMenu::Validate(over)==FCMenu::Reject::Budget);
 const auto visible=[](H::Rect r,int w,int h){return r.w>0&&r.h>0&&r.x>=0&&r.y>=0&&r.x+r.w<=w&&r.y+r.h<=h;};
 const auto overlaps=[](H::Rect a,H::Rect b){return a.w>0&&b.w>0&&a.h>0&&b.h>0&&a.x<b.x+b.w&&a.x+a.w>b.x&&a.y<b.y+b.h&&a.y+a.h>b.y;};
 for(auto dims:{std::pair{640,480},{900,600},{1280,720},{1920,1080},{2560,1440}}){
  int w=dims.first,h=dims.second;const auto shop=H::Shop(w,h),mini=H::Mini(w,h);
  TEST(visible(shop,w,h));if(w<900){TEST(mini.w==0&&!H::Hit(mini,0,0));}else TEST(visible(mini,w,h));
  std::vector<H::Rect> inner{H::Page(shop,true),H::Page(shop,false),H::Entry(shop),H::Carrier(shop),H::Buy(shop)};
  for(int i=0;i<9;++i)inner.push_back(H::Category(shop,i));
  for(int i=0;i<H::PerPage;++i)inner.push_back(H::Card(shop,i));
  for(size_t i=0;i<inner.size();++i){auto c=inner[i];TEST(visible(c,w,h)&&H::Hit(shop,c.x,c.y)&&H::Hit(shop,c.x+c.w,c.y+c.h));
   TEST(H::Hit(c,c.x+c.w/2,c.y+c.h/2)&&!H::Hit(c,c.x-1,c.y+c.h/2));
   for(size_t j=0;j<i;++j)TEST(!overlaps(c,inner[j]));}
  const auto btn=H::ShopButton(w,h),help=H::HelpButton(w,h),ready=H::ReadyButton(w,h);
  std::vector<H::Rect> controls{btn,help,ready};
  for(size_t i=0;i<controls.size();++i){TEST(visible(controls[i],w,h)&&!overlaps(controls[i],shop)&&!overlaps(controls[i],mini));
   for(size_t j=0;j<i;++j)TEST(!overlaps(controls[i],controls[j]));}
 }
 std::cout<<"PASS workshop: 568 identities, including expanded v1 IDs, draft gates, non-overlapping HUD geometry 640x480 through 2560x1440\n";return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
