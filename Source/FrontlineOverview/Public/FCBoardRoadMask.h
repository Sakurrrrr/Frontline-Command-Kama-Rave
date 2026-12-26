#pragma once
#include "FCFullPortOrders.h"
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <utility>
#include <limits>

// Navigation layer for the fictional game board only. The offline authoring
// resource must supply reciprocal links supported by a continuous authored
// scene surface. A color image / visual presence mask is not this resource.
// No inferred diagonal, junction, crossing or bridge links.
namespace FCBoardRoadMask {
using Point=FCFullPortOrder::Point;
enum Link : std::uint8_t { North=1, East=2, South=4, West=8 };
inline constexpr Link Directions[]={North,East,South,West};
inline constexpr int MaxCells=100000000; // sparse representation; no allocation of MaxCells.
struct Run {
    int First,Count; // flattened row-major indices, one row per run
    std::uint8_t Links;
};
struct View {
    bool VerifiedLinks=false;
    int Width=0,Height=0;
    double ConnectorCells=0.; // Game-local connector radius in cell widths.
    const Run* Runs=nullptr;
    std::size_t RunCount=0;
};
inline int Neighbor(View M,int I,Link D){
    const int X=I%M.Width,Y=I/M.Width;
    switch(D){
        case North:return Y>0?I-M.Width:-1;
        case East:return X+1<M.Width?I+1:-1;
        case South:return Y+1<M.Height?I+M.Width:-1;
        case West:return X>0?I-1:-1;
        default:return -1;
    }
}
inline constexpr Link Opposite(Link D){
    return D==North?South:D==East?West:D==South?North:East;
}
// First sorted run whose exclusive end is greater than I.
inline std::size_t Lower(View M,int I){
    std::size_t L=0,R=M.RunCount;
    while(L<R){auto Mid=L+(R-L)/2;const auto& K=M.Runs[Mid];
        if(K.First+K.Count<=I)L=Mid+1;else R=Mid;}
    return L;
}
inline std::uint8_t Bits(View M,int I){
    auto J=Lower(M,I);
    return J<M.RunCount&&M.Runs[J].First<=I?M.Runs[J].Links:0;
}
inline bool Covers(View M,int First,int Count,Link Need){
    const auto End=First+Count;
    auto I=Lower(M,First);
    while(First<End){
        if(I==M.RunCount)return false;
        const auto& R=M.Runs[I++];
        if(R.First>First||!(R.Links&Need))return false;
        First=std::min(End,R.First+R.Count);
    }
    return true;
}
inline bool Valid(View M){
    if(!M.VerifiedLinks||!M.Runs||!M.RunCount||M.Width<1||M.Height<1||
       M.Width>MaxCells||M.Height>MaxCells/M.Width||
       M.RunCount>std::size_t(M.Width)*std::size_t(M.Height)||
       !std::isfinite(M.ConnectorCells)||M.ConnectorCells<=0.||M.ConnectorCells>64.)return false;
    const int Total=M.Width*M.Height;
    int PreviousEnd=0;
    for(std::size_t I=0;I<M.RunCount;++I){
        const auto R=M.Runs[I];
        if(R.First<PreviousEnd||R.Count<=0||R.First>=Total||R.Count>Total-R.First||
           !R.Links||(R.Links&~15u)||R.Count>M.Width-R.First%M.Width)return false;
        PreviousEnd=R.First+R.Count;
    }
    // Validate reciprocal intervals without expanding the whole grid.
    for(std::size_t I=0;I<M.RunCount;++I){
        const auto R=M.Runs[I];
        for(auto D:Directions)if(R.Links&D){
            const auto A=Neighbor(M,R.First,D),B=Neighbor(M,R.First+R.Count-1,D);
            if(A<0||B<0||B-A!=R.Count-1||!Covers(M,A,R.Count,Opposite(D)))return false;
        }
    }
    return true;
}
// Immutable validated game asset. The caller retains the backing run array
// (compiled reviewed resource or owned local data) throughout its lifetime.
class Prepared {
    View Value;
    bool ReadyValue;
public:
    explicit Prepared(View M):Value(M),ReadyValue(Valid(M)){}
    bool Ready()const{return ReadyValue;}
    View Data()const{return ReadyValue?Value:View{};}
};
inline Point Center(View M,int I,FCFullPortOrder::Bounds Board){
    return {Board.Min.X+(I%M.Width+.5)*(Board.Max.X-Board.Min.X)/M.Width,
            Board.Min.Y+(I/M.Width+.5)*(Board.Max.Y-Board.Min.Y)/M.Height};
}
inline Link Step(View M,int A,int B){
    for(auto D:Directions)if(Neighbor(M,A,D)==B)return D;
    return static_cast<Link>(0);
}
template<class CanConnect>
int Closest(View M,Point P,bool Entry,FCFullPortOrder::Bounds Board,const CanConnect& Clear,double ConnectorBound){
    using namespace FCFullPortOrder;
    const auto DX=(Board.Max.X-Board.Min.X)/M.Width,DY=(Board.Max.Y-Board.Min.Y)/M.Height;
    const auto Distance=std::min(M.ConnectorCells*std::min(DX,DY),ConnectorBound);
    const int X=std::clamp(int((P.X-Board.Min.X)/DX),0,M.Width-1);
    const int Y=std::clamp(int((P.Y-Board.Min.Y)/DY),0,M.Height-1);
    const int Reach=static_cast<int>(std::ceil(M.ConnectorCells))+1;
    int Best=-1;double Near=Distance;
    for(int R=std::max(0,Y-Reach);R<=std::min(M.Height-1,Y+Reach);++R){
        const int F=R*M.Width+std::max(0,X-Reach),End=R*M.Width+std::min(M.Width-1,X+Reach)+1;
        for(auto K=Lower(M,F);K<M.RunCount&&M.Runs[K].First<End;++K){
            const auto Run=M.Runs[K];
            for(int I=std::max(F,Run.First);I<std::min(End,Run.First+Run.Count);++I){
                auto Q=Center(M,I,Board);auto Gap=Length(Sub(P,Q));
                if(Gap<=Near&&(Best<0||Gap<Near||I<Best)&&
                   (Entry?Clear(P,Q):Clear(Q,P))){Best=I;Near=Gap;}
            }
        }
    }
    return Best;
}
// Follow only explicitly connected reciprocal game cells. Combine straight
// runs of already-linked cells to avoid filling the existing waypoint queue.
// No shortcuts through a turn; every resulting leg (including both connectors)
// must pass the caller's existing game-board geometry acceptance.
// Visitation is sparse and capped; a giant map allocates no dense search grid.
template<class CanConnect>
bool Path(const Prepared& Layer,Point Start,Point End,FCFullPortOrder::Bounds Board,
          const CanConnect& Clear,std::vector<Point>& Out,double ConnectorBound=std::numeric_limits<double>::infinity()){
    using namespace FCFullPortOrder;
    if(!Layer.Ready()||!Fits(Start,Board)||!Fits(End,Board)||!(ConnectorBound>0.))return false;
    const View M=Layer.Data();
    const int A=Closest(M,Start,true,Board,Clear,ConnectorBound),B=Closest(M,End,false,Board,Clear,ConnectorBound);
    if(A<0||B<0||A==B)return false;
    // The topologically shortest branch is not necessarily wide enough for a
    // token. If its real sweep fails, avoid that directed board link and try a
    // different *authored* branch instead of abandoning every road at once.
    // Total graph/test work across all attempts is bounded, not per attempt.
    constexpr std::size_t MaxVisited=65536, MaxProbe=384;
    std::size_t Expanded=0,Probed=0;
    std::vector<std::pair<int,int>> Rejected;
    for(int Attempt=0;Attempt<4&&Expanded<MaxVisited;++Attempt){
        std::unordered_map<int,int> Parent;Parent.reserve(128);Parent.emplace(A,A);
        std::vector<int> Open;Open.reserve(128);Open.push_back(A);
        for(std::size_t Head=0;Head<Open.size()&&Expanded<MaxVisited&&Parent.find(B)==Parent.end();++Head){
            ++Expanded;
            const int U=Open[Head];const auto UBits=Bits(M,U);
            for(auto D:Directions)if(UBits&D){
                const int V=Neighbor(M,U,D);
                if(V<0||!(Bits(M,V)&Opposite(D))||Open.size()>=MaxVisited||
                   std::find(Rejected.begin(),Rejected.end(),std::make_pair(U,V))!=Rejected.end())continue;
                if(Parent.emplace(V,U).second)Open.push_back(V);
            }
        }
        if(Parent.find(B)==Parent.end())return false;
        std::vector<int> Cells;
        for(int I=B;;I=Parent.at(I)){Cells.push_back(I);if(I==A)break;}
        std::reverse(Cells.begin(),Cells.end());
        std::vector<Point> Way;
        Point Prev=Start;
        const auto Push=[&](Point P){
            if(P.X==Prev.X&&P.Y==Prev.Y)return true;
            if(Way.size()>=Queue::RoutedCapacity||!Clear(Prev,P))return false;
            Way.push_back(P);Prev=P;return true;
        };
        if(!Push(Center(M,A,Board)))return false;
        bool Retry=false;
        for(std::size_t I=1,First=0;I<Cells.size();++I){
            if(I+1<Cells.size()&&Step(M,Cells[I-1],Cells[I])==Step(M,Cells[I],Cells[I+1]))continue;
            if(!Push(Center(M,Cells[I],Board))){
                if(Way.size()>=Queue::RoutedCapacity)return false;
                for(std::size_t K=First+1;K<=I&&Probed<MaxProbe;++K){
                    ++Probed;
                    if(!Clear(Center(M,Cells[K-1],Board),Center(M,Cells[K],Board))){
                        Rejected.emplace_back(Cells[K-1],Cells[K]);Retry=true;break;
                    }
                }
                // A failed long sweep with no identified bad step is NOT proof
                // of a traversable shortcut. Let the normal board planner run.
                if(!Retry)return false;
                break;
            }
            First=I;
        }
        if(Retry)continue;
        if(!Push(End)||Way.empty())return false;
        Out=std::move(Way);return true;
    }
    return false;
}
template<class CanConnect>
bool Issue(const Prepared& Layer,FCFullPortOrder::Queue& Orders,Point Current,Point Target,
           FCFullPortOrder::Pace Pace,bool Append,FCFullPortOrder::Bounds Board,const CanConnect& Clear,double ConnectorBound=std::numeric_limits<double>::infinity()){
    using namespace FCFullPortOrder;
    if(!Layer.Ready()||Orders.Count>Queue::RoutedCapacity)return false;
    const auto Start=Append&&Orders.Count?Orders.Items[Orders.Count-1].Pos:Current;
    if(!Fits(Start,Board)||!Fits(Target,Board))return false;
    if(Append&&Orders.Count&&Length(Sub(Start,Target))<=.1&&Orders.Items[Orders.Count-1].Travel==Pace)return false;
    if(Append&&std::count_if(Orders.Items.begin(),Orders.Items.begin()+Orders.Count,
        [](auto const& W){return W.IsCommandEnd;})>=static_cast<int>(Queue::Capacity))return false;
    std::vector<Point> Way;
    if(!Path(Layer,Start,Target,Board,Clear,Way,ConnectorBound))return false;
    Queue Result=Append?Orders:Queue{};
    if(Way.size()>Queue::RoutedCapacity-Result.Count)return false;
    for(std::size_t I=0;I<Way.size();++I)Result.Items[Result.Count++]={Way[I],Pace,I+1==Way.size()};
    Orders=Result;return true;
}
}
