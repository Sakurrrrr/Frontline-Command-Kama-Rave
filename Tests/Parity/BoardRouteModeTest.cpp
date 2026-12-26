// Generic symbolic fictional-board regression. No real locations or geometry.
#include "FCBoardRouteMode.h"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
#include <array>
namespace R=FCBoardRouteMode;
using State=std::vector<int>;
int checks=0;
#define FC_CHECK(e) do{++checks;if(!(e))throw std::runtime_error(std::to_string(__LINE__)+": "+#e);}while(false)
struct RoadProvider {
    bool Present=true,AllowLast=true;
    int& Calls;
    bool Available()const{return Present;}
    bool operator()(State& Q)const{
        ++Calls;
        // A designer-authored demonstration path over abstract nodes 0,1,2.
        // Provider supplies a complete sequence, never a partial answer.
        Q.push_back(1);
        if(!AllowLast)return false;
        Q.push_back(2);return true;
    }
};
int main(){try{
 int ordinaryCalls=0,roadCalls=0;
 const auto Ordinary=[&](State& Q){++ordinaryCalls;Q.push_back(2);return true;};
 const auto Reject=[](State& Q){Q.push_back(-1);return false;};
 State Q{0};
 FC_CHECK(R::Choose(Q,R::Request::Ordinary,RoadProvider{true,true,roadCalls},Ordinary)==R::Outcome::Ordinary);
 FC_CHECK(Q==State({0,2})&&roadCalls==0&&ordinaryCalls==1);
 Q={0};
 FC_CHECK(R::Choose(Q,R::Request::AuthoredRoadPreferred,RoadProvider{true,true,roadCalls},Ordinary)==R::Outcome::AuthoredRoad);
 FC_CHECK(Q==State({0,1,2})&&roadCalls==1&&ordinaryCalls==1);
 Q={0};
 FC_CHECK(R::Choose(Q,R::Request::AuthoredRoadPreferred,RoadProvider{false,true,roadCalls},Ordinary)==R::Outcome::RoadUnavailableFallback);
 FC_CHECK(Q==State({0,2})&&roadCalls==1&&ordinaryCalls==2);
 Q={0};
 FC_CHECK(R::Choose(Q,R::Request::AuthoredRoadPreferred,RoadProvider{true,false,roadCalls},Ordinary)==R::Outcome::RoadRejectedFallback);
 FC_CHECK(Q==State({0,2})&&roadCalls==2&&ordinaryCalls==3);
 Q={0};
 FC_CHECK(R::Choose(Q,R::Request::AuthoredRoadPreferred,RoadProvider{true,false,roadCalls},Reject)==R::Outcome::Rejected);
 FC_CHECK(Q==State({0})&&roadCalls==3);
 FC_CHECK(R::Choose(Q,R::Request::Ordinary,R::NoAuthoredRoad{},Reject)==R::Outcome::Rejected&&Q==State({0}));
 FC_CHECK(R::Choose(Q,R::Request::AuthoredRoadPreferred,R::NoAuthoredRoad{},Ordinary)==R::Outcome::RoadUnavailableFallback&&Q==State({0,2}));
 FC_CHECK(!R::Accepted(R::Outcome::Rejected)&&R::Accepted(R::Outcome::RoadRejectedFallback));
 std::cout<<"PASS "<<checks<<" symbolic route-mode and transactional fallback checks\n";return 0;
}catch(std::exception const&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
