#include "FCAuthoredMap.h"
#include "FCShilnaWater.h"
#include "FCShilnaBuildingCollision.h"
#include "FCShilnaLocalRoute.h"
#include <queue>
#include <vector>
#include <utility>
#include <iterator>
#include <functional>

namespace FCShilnaWater {
namespace Impl {
constexpr int Block=64;
constexpr double X=-11800.;
struct Span{ unsigned short Lo, Hi; };
struct Node{ double X,Y; };
namespace ShilnaData{
#include "FCShilnaWaterData.inl"
}
namespace AtnyaData{
#include "FCAtnyaWaterData.inl"
}
struct MapData {
    const unsigned int* Row;
    const Span* Spans;
    const unsigned char* Coarse;
    const Node* Nodes;
    const unsigned int* AdjRow;
    const unsigned short* Adj;
    int N,Width,Height,Cols;
    double Step,OriginY;
};
constexpr int RowsS=int(std::size(ShilnaData::Row)-1),RowsA=int(std::size(AtnyaData::Row)-1);
constexpr double StepS=17700./RowsS,StepA=11800./RowsA;
constexpr int WidthS=int(23600./StepS+.5),WidthA=int(23600./StepA+.5);
constexpr MapData Shilna{ShilnaData::Row,ShilnaData::Spans,ShilnaData::Coarse,ShilnaData::Nodes,ShilnaData::AdjRow,ShilnaData::Adj,int(std::size(ShilnaData::Nodes)),WidthS,RowsS,(WidthS+Block-1)/Block,StepS,-8850.};
constexpr MapData Atnya{AtnyaData::Row,AtnyaData::Spans,AtnyaData::Coarse,AtnyaData::Nodes,AtnyaData::AdjRow,AtnyaData::Adj,int(std::size(AtnyaData::Nodes)),WidthA,RowsA,(WidthA+Block-1)/Block,StepA,-5900.};
inline const MapData& Map(){return FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya?Atnya:Shilna;}
// Resolve raster resolution from emitted row table. This also makes stale
// 2-cm dev data safe to load while regenerating the new 1-cm dataset.
inline int H(){return Map().Height;}
inline double Cell(){return Map().Step;}
inline int W(){return Map().Width;}
inline int Wide(){return Map().Cols;}
inline double Y(){return Map().OriginY;}
inline int N(){return Map().N;}
// Cache immutable graph checks by map and clearance, never by dynamic traffic.
// Geometry never changes in a match, so repeated orders by a formation don't
// trace the same large A* graph through the water raster each time.
struct AtnyaEdges {
    std::array<std::vector<signed char>,4> Checks;
    signed char* Lookup(unsigned Edge,bool Homes,double R){
        if(R!=FCAuthoredMap::Scale(FCAuthoredMap::Id::Atnya)&&R!=4.*FCAuthoredMap::Scale(FCAuthoredMap::Id::Atnya))return nullptr;
        const int Kind=(Homes?2:0)+(R==FCAuthoredMap::Scale(FCAuthoredMap::Id::Atnya)?0:1);
        auto& C=Checks[Kind];if(C.empty())C.resize(Atnya.AdjRow[Atnya.N],-1);
        return Edge<C.size()?&C[Edge]:nullptr;
    }
};
inline thread_local AtnyaEdges EdgeCache;
inline FCFullPortOrder::Bounds Board(){return FCAuthoredMap::Bounds();}
inline Point Vertex(int I){return {Map().Nodes[I].X,Map().Nodes[I].Y};}
inline bool Populated(int Column,int R){int K=R*Wide()+Column;return (Map().Coarse[K>>3]&(1u<<(K&7)))!=0;}
inline bool Wet(int C,int R){
    if(C<0||C>=W()||R<0||R>=H())return true;
    if(!Populated(C/Block,R/Block))return false;
    unsigned A=Map().Row[R],B=Map().Row[R+1],E=B;
    while(A<B){const unsigned M=A+(B-A)/2;if(Map().Spans[M].Hi<=C)A=M+1;else B=M;}
    return A<E && Map().Spans[A].Lo<=C;
}
inline int Column(double x){return std::clamp(static_cast<int>(std::floor((x-X)/Cell())),0,W()-1);}
inline int Line(double y){return std::clamp(static_cast<int>(std::floor((y-Y())/Cell())),0,H()-1);}
inline double Distance(Point a,Point b){return std::hypot(a.X-b.X,a.Y-b.Y);}
inline double D2(Point a,Point b){const double dx=a.X-b.X,dy=a.Y-b.Y;return dx*dx+dy*dy;}
bool ValidClearance(double R){return std::isfinite(R)&&R>=FCAuthoredMap::Scale()&&R<=8.;}
// Sweep the *resting* axis-aligned footprint as well. A directionally sampled
// corridor alone can approve a diagonal whose stationary footprint touches a
// flooded cell halfway through, producing an endless stop -> identical repair.
bool DryStandingSweep(Point A,Point B,double R){
    const double LoX=std::min(A.X,B.X)-R,HiX=std::max(A.X,B.X)+R;
    const double LoY=std::min(A.Y,B.Y)-R,HiY=std::max(A.Y,B.Y)+R;
    if(LoX<X||LoY<Y()||HiX>-X||HiY>-Y())return false;
    const int C0=Column(LoX),C1=Column(HiX),R0=Line(LoY),R1=Line(HiY);
    if((C1/Block-C0/Block+1)*(R1/Block-R0/Block+1)<=16){
        bool Any=false;
        for(int J=R0/Block;J<=R1/Block&&!Any;++J)for(int I=C0/Block;I<=C1/Block&&!Any;++I)Any=Populated(I,J);
        if(!Any)return true;
    }
    const double DX=B.X-A.X,DY=B.Y-A.Y;
    for(int J=R0;J<=R1;++J){
        if(Map().Row[J]==Map().Row[J+1])continue;
        double T0=0.,T1=1.;
        if(std::abs(DY)>1.e-12){
            const double TLo=(Y()+J*Cell()-R-A.Y)/DY,THi=(Y()+(J+1)*Cell()+R-A.Y)/DY;
            T0=std::max(0.,std::min(TLo,THi));T1=std::min(1.,std::max(TLo,THi));
            if(T0>T1)continue;
        }
        const double X0=A.X+T0*DX,X1=A.X+T1*DX;
        const int Left=Column(std::min(X0,X1)-R),Right=Column(std::max(X0,X1)+R);
        unsigned Lo=Map().Row[J],Hi=Map().Row[J+1],End=Hi;
        while(Lo<Hi){const unsigned M=Lo+(Hi-Lo)/2; if(Map().Spans[M].Hi<=Left)Lo=M+1;else Hi=M;}
        if(Lo<End&&Map().Spans[Lo].Lo<=Right)return false;
    }
    return true;
}
bool WideWater(Point A,Point B,double R){
    if(!ClearSegment(A,B))return false;
    if(R<=1.&&FCAuthoredMap::Active()==FCAuthoredMap::Id::Shilna)return true; // preserve old Shilna foot convention
    if(!DryStandingSweep(A,B,R))return false;
    const double L=Distance(A,B);
    if(L<1.e-8){
        const int Rows=std::max(1,int(std::ceil(2.*R)));
        for(int I=0;I<=Rows;++I){const double SampleY=A.Y-R+2.*R*I/Rows;
            if(!ClearSegment({A.X-R,SampleY},{A.X+R,SampleY}))return false;}
        return true;
    }
    const double x=(B.X-A.X)/L,y=(B.Y-A.Y)/L;
    // Square end caps and both edges of the miniature model's narrow travel corridor.
    const int Lines=std::max(1,int(std::ceil(2.*R)));
    for(int I=0;I<=Lines;++I){
        const double J=-R+2.*R*I/Lines;
        const Point P{A.X-R*x-J*y,A.Y-R*y+J*x},Q{B.X+R*x-J*y,B.Y+R*y+J*x};
        if(!ClearSegment(P,Q))return false;
    }
    return true;
}
bool Straight(Point A,Point B,bool CheckHomes,double R){return WideWater(A,B,R) && (!CheckHomes || FCShilnaBuildingCollision::ClearSegment(A,B,R));}
inline bool GraphEdge(unsigned Edge,Point A,Point B,bool Strict,double R){
    signed char* Cache=FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya?EdgeCache.Lookup(Edge,Strict,R):nullptr;
    if(Cache&&*Cache>=0)return *Cache!=0;
    const bool OK=((R<=1.&&FCAuthoredMap::Active()==FCAuthoredMap::Id::Shilna)||WideWater(A,B,R))&&(!Strict||FCShilnaBuildingCollision::ClearSegment(A,B,R));
    if(Cache)*Cache=OK?1:0;
    return OK;
}
std::vector<int> Connect(Point P,bool CheckHomes,FCFullPortOrder::Bounds Limits,double R) {
    std::vector<std::pair<double,int>> ByDistance; ByDistance.reserve(64);
    for(int I=0;I<N();++I){const double D=D2(P,Vertex(I));if(D<=1350.*1350.)ByDistance.emplace_back(D,I);}
    std::sort(ByDistance.begin(),ByDistance.end());
    std::vector<int> Links;Links.reserve(16);
    for(const auto& KV:ByDistance){if(FCFullPortOrder::Fits(Vertex(KV.second),Limits) && Straight(P,Vertex(KV.second),CheckHomes,R))Links.push_back(KV.second);if(Links.size()>=16)break;}
    return Links;
}
} // namespace Impl

bool OnDryLand(Point P){
    return FCFullPortOrder::Fits(P,Impl::Board()) && !Impl::Wet(Impl::Column(P.X),Impl::Line(P.Y));
}
bool ClearSegment(Point A,Point B){
    using namespace Impl;
    if(!FCFullPortOrder::Fits(A,Board())||!FCFullPortOrder::Fits(B,Board()))return false;
    int I=Column(A.X),J=Line(A.Y);
    const int E=Column(B.X),F=Line(B.Y);
    // Most simulation steps lie wholly in 1-4 dry broad-phase tiles.
    const int I0=std::min(I,E)/Block,I1=std::max(I,E)/Block,J0=std::min(J,F)/Block,J1=std::max(J,F)/Block;
    if((I1-I0+1)*(J1-J0+1)<=16){
        bool Any=false;for(int RowIdx=J0;RowIdx<=J1&&!Any;++RowIdx)for(int Col=I0;Col<=I1&&!Any;++Col)Any=Populated(Col,RowIdx);
        if(!Any)return true;
    }
    const double P=(A.X-X)/Cell(),Q=(A.Y-Y())/Cell(),Dx=(B.X-A.X)/Cell(),Dy=(B.Y-A.Y)/Cell();
    const int Sx=Dx>0.?1:-1,Sy=Dy>0.?1:-1;
    constexpr double Inf=1.e30;
    double Tx=Dx!=0.?((I+(Sx>0?1:0))-P)/Dx:Inf,Ty=Dy!=0.?((J+(Sy>0?1:0))-Q)/Dy:Inf;
    const double Ax=Dx!=0.?std::abs(1./Dx):Inf,Ay=Dy!=0.?std::abs(1./Dy):Inf;
    for(int Guard=0;Guard<W()+H()+5;++Guard){
        if(Wet(I,J))return false;
        if(I==E&&J==F)return true;
        const double xx=I==E?Inf:Tx, yy=J==F?Inf:Ty;
        if(std::abs(xx-yy)<=1.e-12){if(Wet(I+Sx,J)||Wet(I,J+Sy))return false;I+=Sx;J+=Sy;Tx+=Ax;Ty+=Ay;}
        else if(xx<yy){I+=Sx;Tx+=Ax;}else{J+=Sy;Ty+=Ay;}
    }
    return false;
}
bool CanStand(Point P,double Clearance){return Impl::ValidClearance(Clearance)&&Impl::Straight(P,P,true,Clearance);}
bool NearestDry(Point P,Point& Out){
    using namespace Impl;
    if(!FCFullPortOrder::Fits(P,Board()))return false;
    if(CanStand(P)){Out=P;return true;}
    const int cx=Column(P.X),cy=Line(P.Y);
    for(int r=1;r<=int(1024./Cell());++r){
        double Best=1.e30;Point Found{};
        auto Test=[&](int i,int j){if(i<0||i>=W()||j<0||j>=H()||Wet(i,j))return;
            const Point F{X+(i+.5)*Cell(),Y()+(j+.5)*Cell()};if(FCShilnaBuildingCollision::BlocksPoint(F))return;const double D=D2(P,F);if(D<Best){Best=D;Found=F;}};
        for(int i=cx-r;i<=cx+r;++i){Test(i,cy-r);Test(i,cy+r);}
        for(int j=cy-r+1;j<cy+r;++j){Test(cx-r,j);Test(cx+r,j);}
        if(Best<1.e29){Out=Found;return true;}
    }
    return false;
}
static bool PlanBase(FCFullPortOrder::Queue& Queue,Point Current,Point Target,FCFullPortOrder::Pace Pace,bool Append,FCFullPortOrder::Bounds Bounds,bool Strict,double R){
    using namespace Impl;
    if(!FCFullPortOrder::Fits(Target,Bounds)||!OnDryLand(Target))return false;
    const Point Start=Append && Queue.Count?Queue.Items[Queue.Count-1].Pos:Current;
    if(!OnDryLand(Start))return false;
    if(Append && Queue.Count && Distance(Start,Target)<=.1 && Queue.Items[Queue.Count-1].Travel==Pace)return true;
    if(Append && std::count_if(Queue.Items.begin(),Queue.Items.begin()+Queue.Count,[](const auto& W){return W.IsCommandEnd;})>=static_cast<int>(FCFullPortOrder::Queue::Capacity))return false;
    FCFullPortOrder::Queue Try=Queue;
    if(!Append)Try.Clear();
    const auto Store=[&](Point P,bool Final){
        if(!FCFullPortOrder::Fits(P,Bounds)||Try.Count>=FCFullPortOrder::Queue::RoutedCapacity)return false;
        Try.Items[Try.Count++]={P,Pace,Final};return true;
    };
    if(Straight(Start,Target,Strict,R)){
        if(!Store(Target,true))return false;
        Queue=Try;return true;
    }
    const auto Starts=Connect(Start,Strict,Bounds,R),Goals=Connect(Target,Strict,Bounds,R);
    if(Starts.empty()||Goals.empty())return false;
    constexpr double Infinity=std::numeric_limits<double>::infinity();
    std::vector<double> Best(N()+1,Infinity),EndEdge(N(),Infinity);
    std::vector<int> Prev(N()+1,-1);
    using Entry=std::pair<double,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> Open;
    for(auto I:Starts){Best[I]=Distance(Start,Vertex(I));Open.emplace(Best[I]+Distance(Vertex(I),Target),I);}
    for(auto I:Goals)EndEdge[I]=Distance(Target,Vertex(I));
    while(!Open.empty()){
        const auto [Key,I]=Open.top();Open.pop();
        if(I==N())break;
        const Point V=Vertex(I);
        if(Key>Best[I]+Distance(V,Target)+1.e-8)continue;
        if(Best[I]+EndEdge[I]<Best[N()]){Best[N()]=Best[I]+EndEdge[I];Prev[N()]=I;Open.emplace(Best[N()],N());}
        for(unsigned K=Map().AdjRow[I];K<Map().AdjRow[I+1];++K){
            const int J=Map().Adj[K];const Point Z=Vertex(J);const double G=Best[I]+Distance(V,Z);
            if(G+1.e-8>=Best[J]||!FCFullPortOrder::Fits(Z,Bounds))continue;
            // Water graph edges were baked dry. In the alternate search, reject solid buildings too.
            if(!GraphEdge(K,V,Z,Strict,R))continue;
            if(G+1.e-8<Best[J]){Best[J]=G;Prev[J]=I;Open.emplace(G+Distance(Z,Target),J);}
        }
    }
    if(Prev[N()]<0)return false;
    std::vector<Point> Path{Target};
    for(int I=Prev[N()];I>=0;I=Prev[I])Path.push_back(Vertex(I));
    Path.push_back(Start);std::reverse(Path.begin(),Path.end());
    for(std::size_t I=0;I+1<Path.size();){
        std::size_t J=Path.size()-1;
        while(J>I && !Straight(Path[I],Path[J],Strict,R))--J;
        if(J<=I || !Store(Path[J],J+1==Path.size()))return false;
        I=J;
    }
    Queue=Try;return true;
}
static bool DirectIssue(FCFullPortOrder::Queue& Orders,Point Current,Point Target,FCFullPortOrder::Pace Pace,bool Append,FCFullPortOrder::Bounds Bounds,double R){
    using namespace Impl;
    using Queue=FCFullPortOrder::Queue;
    if(!ValidClearance(R)||Orders.Count>Queue::RoutedCapacity)return false;
    const Point Start=Append && Orders.Count?Orders.Items[Orders.Count-1].Pos:Current;
    if(!FCFullPortOrder::Fits(Start,Bounds)||!FCFullPortOrder::Fits(Target,Bounds)||
       !CanStand(Start,R)||!CanStand(Target,R))return false;
    if(Append && Orders.Count && Distance(Start,Target)<=.1 && Orders.Items[Orders.Count-1].Travel==Pace)return true;
    if(Append && std::count_if(Orders.Items.begin(),Orders.Items.begin()+Orders.Count,[](const auto& W){return W.IsCommandEnd;})>=static_cast<int>(Queue::Capacity))return false;
    Queue Result=Append?Orders:Queue{};
    const auto Save=[&](Point P,bool Final){if(Result.Count>=Queue::RoutedCapacity)return false;Result.Items[Result.Count++]={P,Pace,Final};return true;};
    if(Straight(Start,Target,true,R)){if(!Save(Target,true))return false;Orders=Result;return true;}
    const auto Hit=[R](Point A,Point B){return FCShilnaBuildingCollision::FirstHit(A,B,R);};
    const auto Corners=[R](int Id){return FCShilnaBuildingCollision::Corners(Id,R+2.);};
    const auto Dry=[R](Point A,Point B){return WideWater(A,B,R);};
    // First keep the known bridge skeleton and repair each blocked land leg using oriented walls.
    // If a former graph waypoint/edge is inside a building, retry against the stricter graph.
    for(int Pass=0;Pass<2;++Pass){
        Queue Skeleton{};
        // Atnya's newer graph has dense local connections. Try the graph that
        // already knows about solid buildings first, rather than a huge unbounded chord.
        const bool Strict=FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya?Pass==0:Pass!=0;
        if(!PlanBase(Skeleton,Start,Target,Pace,false,Bounds,Strict,R))continue;
        Result.Count=Append?Orders.Count:0;
        Point From=Start;bool Ok=true;
        for(std::size_t I=0;Ok&&I<Skeleton.Count;++I){
            const auto To=Skeleton.Items[I].Pos;
            if(!CanStand(To,R)){Ok=false;break;}
            if(Straight(From,To,true,R)){Ok=Save(To,I+1==Skeleton.Count);}
            else{
                std::vector<Point> Legs;
                Ok=FCShilnaLocalRoute::Detour(From,To,Bounds,Dry,Hit,Corners,Legs);
                for(std::size_t K=0;Ok&&K<Legs.size();++K)Ok=Save(Legs[K],I+1==Skeleton.Count&&K+1==Legs.size());
            }
            From=To;
        }
        if(Ok){Orders=Result;return true;}
    }
    return false;
}
bool Issue(FCFullPortOrder::Queue& Orders,Point Current,Point Target,FCFullPortOrder::Pace Pace,bool Append,FCFullPortOrder::Bounds Bounds,double R){
    using namespace FCFullPortOrder;
    if(DirectIssue(Orders,Current,Target,Pace,Append,Bounds,R))return true;
    if(!Impl::ValidClearance(R)||Orders.Count>Queue::RoutedCapacity)return false;
    const auto Begin=Append&&Orders.Count?Orders.Items[Orders.Count-1].Pos:Current;
    const auto D=Sub(Target,Begin);const double L=Length(D);
    if(L<1500.||!Fits(Begin,Bounds)||!Fits(Target,Bounds)||!CanStand(Begin,R)||!CanStand(Target,R))return false;
    if(Append&&(Orders.Count>=Queue::RoutedCapacity||
        std::count_if(Orders.Items.begin(),Orders.Items.begin()+Orders.Count,[](const auto& W){return W.IsCommandEnd;})>=int(Queue::Capacity)))return false;
    // Visibility queries are symmetric but the bounded A* expands from one
    // end. If the opposite search succeeds, reverse its interior corners after
    // verifying every segment in the actual direction and preserve the true goal.
    Queue Back{};
    if(DirectIssue(Back,Target,Begin,Pace,false,Bounds,R)&&Back.Count){
        Queue Try=Append?Orders:Queue{};Point At=Begin;bool Good=true;
        const auto Store=[&](Point P,bool Final){
            if(Try.Count>=Queue::RoutedCapacity||!Impl::Straight(At,P,true,R))return false;
            Try.Items[Try.Count++]={P,Pace,Final};At=P;return true;
        };
        for(std::size_t I=Back.Count-1;Good&&I>0;--I)Good=Store(Back.Items[I-1].Pos,false);
        if(Good&&Store(Target,true)){Orders=Try;return true;}
    }
    // A dense settlement can disconnect the old water-only waypoint skeleton.
    // Retry a bounded number of alternate corridors, without touching solid walls.
    // Use real dry route vertices near each midpoint, not randomly chosen destinations.
    const Point Right{D.Y/L,-D.X/L};const double Span=std::min(1200.,L*.12);
    std::array<int,3> Used{};int Count=0;
    for(const double Side:{0.,1.,-1.}){
        const auto Wanted=Add(Add(Begin,Scale(D,.5)),Scale(Right,Span*Side));
        std::vector<std::pair<double,int>> Near;
        for(int I=0;I<Impl::N();++I){const auto V=Impl::Vertex(I);const double D2=Impl::D2(V,Wanted);if(D2<1600.*1600.)Near.emplace_back(D2,I);}
        std::sort(Near.begin(),Near.end());Point Via{};bool Found=false;
        for(const auto& K:Near){
            if(std::find(Used.begin(),Used.begin()+Count,K.second)!=Used.begin()+Count)continue;
            const auto V=Impl::Vertex(K.second);if(!Fits(V,Bounds)||!CanStand(V,R))continue;
            Via=V;Used[Count++]=K.second;Found=true;break;
        }
        if(!Found)continue;
        Queue A{},B{};
        if(!DirectIssue(A,Begin,Via,Pace,false,Bounds,R)||!DirectIssue(B,Via,Target,Pace,false,Bounds,R))continue;
        // The intermediate anchor is never a user order. Compress only this new
        // leg; the old shift queue is immutable. Every shortcut checks full geometry.
        std::vector<Point> Src;Src.reserve(A.Count+B.Count);
        for(std::size_t I=0;I<A.Count;++I)Src.push_back(A.Items[I].Pos);
        for(std::size_t I=0;I<B.Count;++I)Src.push_back(B.Items[I].Pos);
        Queue Try=Append?Orders:Queue{};Point At=Begin;std::size_t I=0;
        while(I<Src.size()&&Try.Count<Queue::RoutedCapacity){
            auto J=std::min(Src.size()-1,I+8);while(J>I&&!Impl::Straight(At,Src[J],true,R))--J;
            At=Src[J];Try.Items[Try.Count++]={At,Pace,J+1==Src.size()};I=J+1;
        }
        if(I==Src.size()){Orders=Try;return true;}
    }
    return false;
}
bool Repair(FCFullPortOrder::Queue& Orders,Point Current,FCFullPortOrder::Bounds Bounds,double R,const std::function<bool(Point,Point)>& FirstLeg){
    using namespace Impl;
    using namespace FCFullPortOrder;
    if(!ValidClearance(R)||!Orders.Count||Orders.Count>Queue::RoutedCapacity||!CanStand(Current,R))return false;
    std::vector<Waypoint> Remaining;
    for(std::size_t I=0;I<Orders.Count;++I)if(Orders.Items[I].IsCommandEnd)Remaining.push_back(Orders.Items[I]);
    if(Remaining.empty()||Remaining.size()>Queue::Capacity)return false;
    auto Rebuild=[&](Point Start,Queue& Q){
        for(const auto& End:Remaining){
            // Preserve an explicitly queued destination even when the previous command ended there.
            const auto Old=Q.Count;
            const Point From=Old?Q.Items[Old-1].Pos:Start;
            Queue Leg;if(!Issue(Leg,From,End.Pos,End.Travel,false,Bounds,R)||Old+Leg.Count>Queue::RoutedCapacity)return false;
            for(std::size_t I=0;I<Leg.Count;++I)Q.Items[Q.Count++]=Leg.Items[I];
        }
        return Q.Count>0;
    };
    Queue Candidate;
    if(Rebuild(Current,Candidate)&&(!FirstLeg||FirstLeg(Current,Candidate.Items[0].Pos))){Orders=Candidate;return true;}
    // An external collision may not exist in authored board geometry. Try short legal bypasses,
    // then rejoin the very same queued ends. Never teleport or replace the player's goal.
    if(!FirstLeg)return false;
    const auto Delta=Sub(Remaining[0].Pos,Current);const double Angle=std::atan2(Delta.Y,Delta.X);
    for(const double D:{12.,24.,48.})for(const int Turn:{2,-2,3,-3,1,-1,4,0}){
        const double A=Angle+Turn*3.14159265358979323846/4.;
        const Point Via{Current.X+D*std::cos(A),Current.Y+D*std::sin(A)};
        if(!Fits(Via,Bounds)||!Straight(Current,Via,true,R)||!FirstLeg(Current,Via))continue;
        Candidate.Clear();Candidate.Items[Candidate.Count++]={Via,Remaining[0].Travel,false};
        if(Rebuild(Via,Candidate)){Orders=Candidate;return true;}
    }
    return false;
}
bool IssueFormation(FCFullPortOrder::Queue& Orders,Point Current,Point Slot,Point Center,FCFullPortOrder::Pace Pace,bool Append,FCFullPortOrder::Bounds Bounds,double R,const std::function<bool(Point)>& Free){
    using namespace FCFullPortOrder;
    if(!Impl::ValidClearance(R)||!Fits(Slot,Bounds)||!Fits(Center,Bounds)||!OnDryLand(Center))return false;
    const auto Try=[&](Point Target){return Fits(Target,Bounds)&&(!Free||Free(Target))&&Issue(Orders,Current,Target,Pace,Append,Bounds,R);};
    if(CanStand(Slot,R)&&Try(Slot))return true;
    int Attempts=0;
    // Small slot repair only: don't exchange slots or drive an entire formation into a wet goal.
    const double Angle=std::atan2(Center.Y-Slot.Y,Center.X-Slot.X);
    for(const double D:{12.,24.})for(const int Side:{0,1,-1,2,-2,4,3,-3}){
        const double A=Angle+Side*3.14159265358979323846/4.;
        const Point P{Slot.X+D*std::cos(A),Slot.Y+D*std::sin(A)};
        if(CanStand(P,R)&&(!Free||Free(P))){if(++Attempts>3)return false;if(Try(P))return true;}
    }
    return false;
}
bool Lane(FCFullPortOrder::Queue& Q,Point Cur,FCFullPortOrder::Bounds Bounds,double R,const std::function<bool(Point,Point)>& Free){
    using namespace FCFullPortOrder;
    if(!Q.Count||Q.Count+2>Queue::RoutedCapacity||Q.Items[0].IsTrafficVia||!Free||!Impl::ValidClearance(R))return false;
    const auto Goal=Q.Items[0].Pos,V=Sub(Goal,Cur);const double L=Length(V),S=FCAuthoredMap::Scale();if(L<32.*S)return false;
    const auto F=Scale(V,1./L);const Point Right{F.Y,-F.X};
    // A moving corridor rotates with heading; at a stop the canonical footprint
    // is axis aligned. Cover both on an optional passing lane alongside river water.
    const auto LaneClear=[&](Point A,Point B){return Impl::WideWater(A,B,R)&&FCShilnaBuildingCollision::ClearSegment(A,B,R);};
    const double Run=std::min(L-10.*S,100.*S);
    for(const double Width:{9.*S,7.*S,5.*S})for(const double Lead:{12.*S,6.*S,2.*S}){
        const auto Offset=Scale(Right,Width);
        const auto A=Add(Cur,Add(Scale(F,Lead),Offset)),B=Add(Cur,Add(Scale(F,Run),Offset));
        if(!Fits(A,Bounds)||!Fits(B,Bounds)||!Free(Cur,A)||
           !Free(A,Add(A,Scale(F,std::min(4.*S,Run-Lead))))||!LaneClear(Cur,A)||
           !LaneClear(A,B)||!LaneClear(B,Goal))continue;
        // The entire lane is checked against terrain; still sweep live traffic on every movement step.
        const auto Pace0=Q.Items[0].Travel;
        for(std::size_t I=Q.Count;I>0;--I)Q.Items[I+1]=Q.Items[I-1];
        Q.Items[0]={A,Pace0,false,true};Q.Items[1]={B,Pace0,false,true};Q.Count+=2;return true;
    }
    return false;
}
static bool PlanYield(FCFullPortOrder::Queue& Orders,Point Current,FCFullPortOrder::Bounds Bounds,double R,const std::function<bool(Point,Point)>& Free){
    using namespace FCFullPortOrder;
    if(!Free||!Impl::ValidClearance(R)||!Orders.Count||Orders.Count>=Queue::RoutedCapacity)return false;
    const Point Next=Orders.Items[0].Pos;const auto D=Sub(Next,Current);const double L=Length(D),S=FCAuthoredMap::Scale();
    if(L<.001)return false;
    const auto F=Scale(D,1./L);
    // A side-step alone often steers straight back into the same stationary queue.
    // Probe the re-entry too; if necessary hold the passing lane for a second leg.
    // The local horizon bounds dynamic queries; the original terrain check is still full-length.
    const auto ReentryFree=[&](Point Via){
        const auto V=Sub(Next,Via);const double Len=Length(V);
        return Len<1.e-6||Free(Via,Add(Via,Scale(V,std::min(1.,48.*S/Len))));
    };
    const auto Insert=[&](Point First,Point* Second){
        const std::size_t N=Second?2:1;
        const auto Travel=Orders.Items[0].Travel;
        for(std::size_t I=Orders.Count;I>0;--I)Orders.Items[I-1+N]=Orders.Items[I-1];
        Orders.Items[0]={First,Travel,false,true};
        if(Second)Orders.Items[1]={*Second,Travel,false,true};
        Orders.Count+=N;return true;
    };
    // Right-hand preference in the vehicle's own frame gives opposing traffic
    // complementary lanes. Keep the first safe short side-step only as a last
    // resort on long routes, where oncoming traffic may need to yield as well.
    Point Fallback{};bool HasFallback=false;
    for(const double Dst:{6.*S,10.*S,16.*S})for(const double Forward:{.2,0.,-.25})for(const double Side:{1.,-1.}){
        const Point Via=Add(Current,{Dst*(Forward*F.X+Side*F.Y),Dst*(Forward*F.Y-Side*F.X)});
        if(!Fits(Via,Bounds)||!Free(Current,Via)||!Impl::Straight(Current,Via,true,R))continue;
        if(ReentryFree(Via)&&Impl::Straight(Via,Next,true,R))return Insert(Via,nullptr);
        if(Orders.Count+2<=Queue::RoutedCapacity){
            for(const double Run:{16.*S,32.*S,48.*S}){
                if(Run>L-2.*R)break;
                Point Exit=Add(Via,Scale(F,Run));
                if(!Fits(Exit,Bounds)||!Free(Via,Exit)||!ReentryFree(Exit)||
                   !Impl::Straight(Via,Exit,true,R)||!Impl::Straight(Exit,Next,true,R))continue;
                return Insert(Via,&Exit);
            }
        }
        if(!HasFallback&&L>32.*S&&Impl::Straight(Via,Next,true,R)){Fallback=Via;HasFallback=true;}
    }
    // Escalate only if the cheap lane candidates fail. A small traffic-aware
    // search can back out of a cul-de-sac and use a side street. Never run a
    // full map search per neighbour, and never return a partial path as success.
    if(L>2.*R+2.&&Orders.Count+2<=Queue::RoutedCapacity){
        constexpr int Half=5,Width=2*Half+1,Total=Width*Width,Start=Half*Width+Half;
        const double Step=4.*S;
        const Point Right{F.Y,-F.X};
        const auto Position=[&](int Id){return Add(Current,Add(Scale(F,Step*(Id%Width-Half)),Scale(Right,Step*(Id/Width-Half))));};
        const auto Segment=[&](Point A,Point B){return Fits(B,Bounds)&&Free(A,B)&&Impl::Straight(A,B,true,R);};
        std::array<int,Total> Prev;Prev.fill(-1);Prev[Start]=Start;
        std::array<int,Total> Open{};int Head=0,Tail=1,Found=-1;Open[0]=Start;
        const int Move[8][2]={{1,1},{0,1},{1,0},{-1,1},{1,-1},{0,-1},{-1,-1},{-1,0}};
        while(Head<Tail&&Head<64&&Found<0){
            const int Id=Open[Head++],X=Id%Width,Y=Id/Width;const Point A=Position(Id);
            for(const auto& M:Move){
                const int X1=X+M[0],Y1=Y+M[1];
                if(X1<0||Y1<0||X1>=Width||Y1>=Width)continue;
                const int New=Y1*Width+X1;if(Prev[New]>=0)continue;
                const Point B=Position(New);if(!Segment(A,B))continue;
                Prev[New]=Id;
                if(ReentryFree(B)&&Impl::Straight(B,Next,true,R)){Found=New;break;}
                Open[Tail++]=New;
            }
        }
        if(Found>=0){
            std::vector<Point> Back;
            for(int At=Found;At!=Start;At=Prev[At])Back.push_back(Position(At));
            std::reverse(Back.begin(),Back.end());
            std::vector<Point> Via;Point At=Current;
            for(std::size_t I=0;I<Back.size();){
                std::size_t J=Back.size()-1;
                while(J>I&&!Segment(At,Back[J]))--J;
                At=Back[J];Via.push_back(At);I=J+1;
            }
            if(Orders.Count+Via.size()<=Queue::RoutedCapacity){
                const auto P=Orders.Items[0].Travel;
                for(std::size_t I=Orders.Count;I>0;--I)Orders.Items[I-1+Via.size()]=Orders.Items[I-1];
                for(std::size_t I=0;I<Via.size();++I)Orders.Items[I]={Via[I],P,false,true};
                Orders.Count+=Via.size();return true;
            }
        }
    }
    if(HasFallback)return Insert(Fallback,nullptr);
    return false;
}
bool Yield(FCFullPortOrder::Queue& Orders,Point Current,FCFullPortOrder::Bounds Bounds,double R,const std::function<bool(Point,Point)>& Free){
    using namespace FCFullPortOrder;
    if(!Free||!Impl::ValidClearance(R)||!Orders.Count||Orders.Count>Queue::RoutedCapacity)return false;
    if(!Orders.Items[0].IsTrafficVia)return PlanYield(Orders,Current,Bounds,R,Free);
    // A passing point is a suggestion, not a player command. In dense traffic the
    // old side lane may be occupied by the time we get there. Replace its prefix
    // atomically; don't accumulate blind detours or skip any real routed corner.
    Queue Fresh=Orders;
    while(Fresh.Count&&Fresh.Items[0].IsTrafficVia&&!Fresh.Items[0].IsCommandEnd)Fresh.Pop();
    if(!Fresh.Count)return false;
    const auto Goal=Fresh.Items[0].Pos,D=Sub(Goal,Current);const double L=Length(D);
    if((L<.001||Free(Current,Add(Current,Scale(D,std::min(1.,48.*FCAuthoredMap::Scale()/L)))))&&Impl::Straight(Current,Goal,true,R)){
        Orders=Fresh;return true;
    }
    if(PlanYield(Fresh,Current,Bounds,R,Free)){Orders=Fresh;return true;}
    return false;
}
bool Advance(FCFullPortOrder::Queue& Orders,Point Current,double Seconds,double Speed,Point& Next,double R){
    using namespace FCFullPortOrder;
    if(!Impl::ValidClearance(R)||Orders.Count>Queue::RoutedCapacity){Next=Current;return false;}
    Queue Try=Orders;
    const Point Desired=FCFullPortOrder::Advance(Try,Current,Seconds,Speed);
    const auto Passed=Orders.Count-Try.Count;
    bool CommandBend=false;
    for(std::size_t I=0;I<Passed&&I+1<Orders.Count;++I)if(Orders.Items[I].IsCommandEnd){CommandBend=true;break;}
    if(!CommandBend&&((R<=1.&&FCAuthoredMap::Active()==FCAuthoredMap::Id::Shilna)||CanStand(Desired,R))&&Impl::Straight(Current,Desired,true,R)){Orders=Try;Next=Desired;return true;}
    // Crossing several bends may make the final chord illegal despite individual dry legs.
    // Carry a safe part of the unspent time onto the next leg, bounded by the same budget.
    if(Orders.Count>Try.Count&&((R<=1.&&FCAuthoredMap::Active()==FCAuthoredMap::Id::Shilna)||CanStand(Orders.Items[0].Pos,R))&&Impl::Straight(Current,Orders.Items[0].Pos,true,R)){
        const auto W=Orders.Items[0];
        const double Rate=Speed*(W.Travel==Pace::March?1.35:1.);
        const double Left=std::max(0.,Seconds-Impl::Distance(Current,W.Pos)/Rate);
        Orders.Pop();Next=W.Pos;
        if(Left>1.e-8&&Orders.Count&&!W.IsCommandEnd){
            Queue Tail=Orders;
            const Point P=FCFullPortOrder::Advance(Tail,W.Pos,Left,Speed);
            bool CommandEnd=false;
            for(std::size_t I=0;I<Orders.Count-Tail.Count;++I)if(Orders.Items[I].IsCommandEnd){CommandEnd=true;break;}
            if(!CommandEnd&&((R<=1.&&FCAuthoredMap::Active()==FCAuthoredMap::Id::Shilna)||CanStand(P,R))&&Impl::Straight(Current,P,true,R)){Orders=Tail;Next=P;}
        }
        return true;
    }
    Next=Current;return false;
}
} // namespace FCShilnaWater
