// Independent portable probe: HQ navigation and campaign reading; no engine/network.
#include "FCCampaignProgress.h"
#include "FCMenuShortcuts.h"
#include "FCViewMath.h"
#include "FCBoardEnvironment.h"
#include <iostream>
#include <string>
#include <vector>
#include <cmath>

int main() {
 using namespace FCMenuShortcuts;
 using namespace FCCampaignProgress;
 int n=0,fails=0;
 auto ck=[&](bool x){++n;if(!x)++fails;};
 ck(TabCount==4);
 for(int i=0;i<4;i++){
   const auto current=static_cast<Tab>(i);
   ck(FCMenuShortcuts::Valid(current));
   ck(Resolve({Key::Tab,true},current).Target==static_cast<Tab>((i+1)%4));
   ck(Resolve({Key::Tab,true,true},current).Target==static_cast<Tab>((i+3)%4));
   for(int k=0;k<4;k++){
     const Key key=static_cast<Key>(int(Key::One)+k);
     ck(Resolve({key,true},current).Target==static_cast<Tab>(k));
     ck(Resolve({key,false},current).Act==Action::None);
     ck(Resolve({key,true,false,false,false,true},current).Act==Action::Consume);
   }
   ck(Resolve({static_cast<Key>(int(Key::Four)+1),true},current).Act==Action::None);
 }
 ck(!FCMenuShortcuts::Valid(static_cast<Tab>(4)));
 ck(StageCount==12);
 for(int u=-2;u<=StageCount+2;u++)for(int x=-2;x<=StageCount+2;x++){
   ck(CanView(x,u)==(x>=0&&x<StageCount&&u>=0&&u<StageCount&&x<=u));
   ck(Advance(x,u)==(x==u&&u>=0&&u<StageCount-1?u+1:u));
 }
 for(int u=-2;u<=StageCount+2;u++){
   auto record=Encode(u);
   ck(Parse(std::string_view(record.data(),record.size()))==(u>=0&&u<StageCount?u:0));
 }
 std::string prefix(Prefix);
 std::vector<std::string> bad={"",prefix,prefix+"3",prefix+"03",prefix+"03\r\n",prefix+"12\n",prefix+"-1\n",prefix+"+1\n",prefix+"x3\n",prefix+"03\n\n","FC_CAMPAIGN_READING_V1:9\n","FC_CAMPAIGN_READING_V1:09\n"," "+prefix+"09\n",prefix+"09\n "};
 for(const auto& record:bad)ck(Parse(record)==0);
 for(int i=0;i<256;++i)for(int j=0;j<256;++j){
   std::string raw=prefix+char(i)+char(j)+'\n';
   const int x=(i-'0')*10+j-'0';
   const bool valid=i>='0'&&i<='9'&&j>='0'&&j<='9'&&x>=0&&x<StageCount;
   ck(Parse(raw)==(valid?x:0));
 }
 for(auto* b:FCBoardEnvironment::Boards)for(double a:{640./480,1920./1080}){
   const double t=62*std::acos(-1.)/180.,L=FCView::AuthoredBoardFit(b->X,b->Y,a,62,FCView::BoardFov)*1.23;
   const double tanx=std::tan(FCView::BoardFov*.5*std::acos(-1.)/180.);
   for(double x:{-b->X,b->X})for(double y:{-b->Y,b->Y})for(double z:{0.,150.}) {
     const double depth=L+std::cos(t)*y-std::sin(t)*(z-35.);
     const double imageX=x/(depth*tanx), imageY=a*(std::sin(t)*y+std::cos(t)*(z-35.))/(depth*tanx);
     ck(depth>0. && std::abs(imageX)<1.&&std::abs(imageY)<1.);
   }
 }
 std::cout<<n-fails<<"/"<<n<<" native shortcuts, progress transitions, strict save parser, and viewer fit cases\n";
 return fails?1:0;
}
