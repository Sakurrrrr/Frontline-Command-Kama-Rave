#pragma once
#include "FCBoardRoadMask.h"
#include "FCBoardEnvironment.h"
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

// Compact local game asset; not a geographic format. Parsed only for the
// current canonical fictional board and exact authored map revision.
namespace FCBoardRoadPacked {
inline constexpr std::size_t HeaderBytes=92, RecordBytes=9, TrailerBytes=8;
inline constexpr std::size_t MaxFileBytes=32u*1024u*1024u;
inline constexpr unsigned char Magic[8]={'F','C','N','A','V','R','1',0};
inline unsigned char Byte(std::string_view B,std::size_t I){return static_cast<unsigned char>(B[I]);}
inline std::uint32_t U32(std::string_view B,std::size_t I){
    std::uint32_t V=0;for(int J=0;J<4;++J)V|=std::uint32_t(Byte(B,I+J))<<(8*J);return V;
}
inline std::uint64_t U64(std::string_view B,std::size_t I){
    std::uint64_t V=0;for(int J=0;J<8;++J)V|=std::uint64_t(Byte(B,I+J))<<(8*J);return V;
}
inline std::uint64_t Digest(std::string_view B){
    std::uint64_t H=14695981039346656037ull;
    for(unsigned char C:B){H^=C;H*=1099511628211ull;}return H;
}
inline int BoardIndex(FCBoardEnvironment::Id Map){
    switch(Map){case FCBoardEnvironment::Id::Shilna:return 0;case FCBoardEnvironment::Id::Atnya:return 1;default:return -1;}
}
class Owned {
    const std::vector<FCBoardRoadMask::Run> Runs;
    const FCBoardRoadMask::Prepared LayerValue;
public:
    Owned(std::vector<FCBoardRoadMask::Run> In,int W,int H,double Connector):
        Runs(std::move(In)),LayerValue({true,W,H,Connector,Runs.data(),Runs.size()}){}
    Owned(const Owned&)=delete;Owned& operator=(const Owned&)=delete;
    const FCBoardRoadMask::Prepared& Layer()const{return LayerValue;}
};
inline std::shared_ptr<const Owned> Parse(std::string_view B,FCBoardEnvironment::Id Expected,std::string_view Revision){
    const int Id=BoardIndex(Expected);
    if(Id<0||Revision.size()!=64||B.size()<HeaderBytes+TrailerBytes||B.size()>MaxFileBytes)return {};
    for(int I=0;I<8;++I)if(Byte(B,I)!=Magic[I])return {};
    // 2 = structurally validated partial game-surface hints, not a fully
    // reviewed road network. 0/draft is never active. Future reviewed status
    // is not accepted by this version without an explicit policy change.
    if(Byte(B,8)!=Id||Byte(B,9)!=2||Byte(B,10)||Byte(B,11)||B.substr(28,64)!=Revision)return {};
    const auto W=U32(B,12),H=U32(B,16),C=U32(B,20),N=U32(B,24);
    if(!W||!H||W>FCBoardRoadMask::MaxCells||H>FCBoardRoadMask::MaxCells/W||
       !C||C>64000||!N||N>W*H||N>(MaxFileBytes-HeaderBytes-TrailerBytes)/RecordBytes||
       B.size()!=HeaderBytes+std::size_t(N)*RecordBytes+TrailerBytes)return {};
    const auto Payload=B.size()-TrailerBytes;
    if(Digest(B.substr(0,Payload))!=U64(B,Payload))return {};
    std::vector<FCBoardRoadMask::Run> Runs;Runs.reserve(N);
    for(std::size_t I=0;I<N;++I){
        const auto At=HeaderBytes+I*RecordBytes;const auto F=U32(B,At),Count=U32(B,At+4);
        if(F>=W*H||!Count||Count>W*H-F)return {};
        Runs.push_back({int(F),int(Count),Byte(B,At+8)});
    }
    auto Result=std::make_shared<const Owned>(std::move(Runs),int(W),int(H),double(C)/1000.);
    return Result->Layer().Ready()?Result:std::shared_ptr<const Owned>{};
}
}
