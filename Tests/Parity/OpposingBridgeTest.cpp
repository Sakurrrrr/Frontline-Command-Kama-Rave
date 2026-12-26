// Real LAN movement tick, opposed virtual convoys on the authored Shilna bridge.
// Real endpoint separation and dry footprints are hard gates; the straight-chord interpolation is diagnostic only.
#define main standard_suite_main
#include "DrivingParityTest.cpp"
#undef main
int main(int argc,char** argv){
namespace L=ShilnaLan;
auto cards=FCCatalogData::Parse(ReadCatalog(argv[1]),false),hq=FCCatalogData::Parse(ReadCatalog(argv[2]),true);
Point d=Scale(Sub(BridgeB,BridgeA),1./Length(Sub(BridgeB,BridgeA)));
double length=Length(Sub(BridgeB,BridgeA)); int issues=0;
for(int n:{2,3,4,6,8})for(int rotate=0;rotate<2;++rotate){
  L::Game g;FCMatch::Config cfg;cfg.Map=FCMatch::World::Shilna;cfg.Minutes=30;cfg.Limit=3000;
  REQUIRE(g.configure(cfg,cards,hq)&&g.join(true)==0&&g.join(false)==1);
  g.ready=3; REQUIRE(g.begin(0));g.ready=3;REQUIRE(g.begin(0));
  for(auto& u:g.units)u.hold=true;
  auto it=std::find_if(g.units.begin(),g.units.end(),[](auto& u){return u.seat==0&&u.active()&&u.vehicle()&&u.type!=48;});REQUIRE(it!=g.units.end()); auto original=*it;
  std::vector<int> ids;std::vector<Point> goals;
  for(int j=0;j<n;++j){
    int i=rotate?n-j-1:j;int k=i/2;
    double near= (i%2)?length-14*k:14*k;
    double far= (i%2)?12-14*k:length-12+14*k;
    auto u=original; u.id=int(g.units.size())+1;u.pos=Add(BridgeA,Scale(d,near));
    // Each side lies in a separated outward destination slots.
    auto goal=Add(BridgeA,Scale(d,far)); bool dry=W::CanStand(goal,4)&&W::CanStand(u.pos,4);
    if(!dry){std::cout<<"FIXTURE_NOT_DRY n="<<n<<"\n";return 2;}
    g.units.push_back(u);ids.push_back(u.id);goals.push_back(goal);
  }
  for(int i=0;i<n;++i){if(!g.issue(0,ids[i],L::Move,0,goals[i],false)){std::cout<<"FIXTURE_REJECTED n="<<n<<"\n";return 2;}}
  double closest=1e9,endpointClosest=1e9;int delivered=0,invalidStand=0;int t=0;
  for(;t<1200&&!g.result;++t){
    std::vector<Point> previous;for(int id:ids)previous.push_back(g.find(id)->pos);g.tick();
    for(int i=0;i<n;++i)if(!W::CanStand(g.find(ids[i])->pos,4.))++invalidStand;
    for(int i=0;i<n;++i)for(int j=0;j<i;++j){
      auto a=Sub(previous[i],previous[j]);auto b=Sub(g.find(ids[i])->pos,g.find(ids[j])->pos);auto delta=Sub(b,a);endpointClosest=std::min(endpointClosest,Length(b));
      double denom=delta.X*delta.X+delta.Y*delta.Y;double f=denom>1e-12?std::clamp(-(a.X*delta.X+a.Y*delta.Y)/denom,0.,1.):0.;
      closest=std::min(closest,Length(Add(a,Scale(delta,f))));
    }
    delivered=0;for(int i=0;i<n;++i){auto u=g.find(ids[i]); if(!u->path.Count&&SamePoint(u->pos,goals[i]))++delivered;}
    if(delivered==n)break;
  }
  bool ok=delivered==n&&endpointClosest>=8.-1.e-5&&invalidStand==0; if(!ok)++issues;
  std::cout<<"REVIEW n="<<n<<" reverseOrdering="<<rotate<<" reached="<<delivered<<" ticks="<<t<<" min_endpoint_gap="<<endpointClosest<<" unsafe_endpoints="<<invalidStand<<" chord_estimate="<<closest<<" verdict="<<(ok?"PASS":"FAIL")<<"\n"<<std::flush;
}
return issues?1:0;}
