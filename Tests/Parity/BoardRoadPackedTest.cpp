// Neutral symbolic binary resource fixture; no real map asset used.
#include "FCBoardRoadPacked.h"
#include <iostream>
#include <stdexcept>
#include <string>
namespace R=FCBoardRoadPacked;namespace M=FCBoardRoadMask;
using FCBoardEnvironment::Id;
int n=0;
#define FC_CHECK(e) do{++n;if(!(e))throw std::runtime_error(std::to_string(__LINE__)+": "+#e);}while(false)
void Put(std::string& B,std::uint64_t V,int N){for(int I=0;I<N;++I)B.push_back(char((V>>(8*I))&255));}
void Seal(std::string& S){Put(S,R::Digest(S),8);}
std::string Build(std::string Rev,bool Verified=true,bool Reciprocal=true){
    std::string S(reinterpret_cast<const char*>(R::Magic),8);
    Put(S,0,1);Put(S,Verified?2:0,1);Put(S,0,2);
    Put(S,4,4);Put(S,4,4);Put(S,1000,4);Put(S,3,4);S+=Rev;
    Put(S,0,4);Put(S,1,4);Put(S,M::East,1);
    Put(S,1,4);Put(S,1,4);Put(S,M::East|M::West,1);
    Put(S,2,4);Put(S,1,4);Put(S,Reciprocal?M::West:M::East,1);
    Seal(S);return S;
}
int main(){try{
 const std::string Rev(64,'a');
 auto Bytes=Build(Rev);
 auto G=R::Parse(Bytes,Id::Shilna,Rev);
 FC_CHECK(G&&G->Layer().Ready());
 FC_CHECK(!R::Parse(Bytes,Id::Atnya,Rev));
 FC_CHECK(!R::Parse(Bytes,Id::Shilna,std::string(64,'b')));
 FC_CHECK(!R::Parse(Build(Rev,false),Id::Shilna,Rev));
 auto Unknown=Build(Rev);Unknown.resize(Unknown.size()-8);Unknown[9]=1;Seal(Unknown);FC_CHECK(!R::Parse(Unknown,Id::Shilna,Rev));
 FC_CHECK(!R::Parse(Build(Rev,true,false),Id::Shilna,Rev));
 auto Corrupt=Bytes;Corrupt[92]^=1;FC_CHECK(!R::Parse(Corrupt,Id::Shilna,Rev));
 auto Extra=Bytes;Extra+='x';FC_CHECK(!R::Parse(Extra,Id::Shilna,Rev));
 FC_CHECK(!R::Parse(std::string_view(Bytes).substr(0,30),Id::Shilna,Rev));
 Bytes.clear(); // backing storage owned independently of input file
 std::vector<M::Point> Out;
 FC_CHECK(M::Path(G->Layer(),{.5,.5},{2.5,.5},{{0,0},{4,4}},[](auto,auto){return true;},Out));
 FC_CHECK(Out.size()==1&&Out[0].X==2.5);
 std::cout<<"PASS "<<n<<" packed structurally validated partial-hint resource, map/revision/structure/checksum and ownership checks\n";
 return 0;
}catch(std::exception const&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
