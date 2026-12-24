#pragma once
#include <algorithm>
#include <vector>

// Pure policy for the fictional Shilna housing UI; no world/actor mutations.
// The supplied route callback must not commit an order on failure.
namespace FCShilnaHomeEntry {
template<class MembersType,class Free,class DistanceSquared,class Route>
int SelectRoom(int Clicked,const MembersType& Members,Free&& Available,DistanceSquared&& Distance,Route&& TryRoute){
    struct Choice {int Id; double Cost;};
    std::vector<Choice> Candidates;
    // The target may be a representative chosen by the local region picker.
    for(const int I:Members){
        if(!Available(I))continue;
        if(I==Clicked){if(TryRoute(I))return I;continue;}
        Candidates.push_back({I,Distance(I)});
    }
    std::sort(Candidates.begin(),Candidates.end(),[](const Choice& A,const Choice& B){
        return A.Cost<B.Cost || (A.Cost==B.Cost && A.Id<B.Id);
    });
    for(const auto& C:Candidates)if(TryRoute(C.Id))return C.Id;
    return -1;
}
// Authoring has no door nodes: after the preferred entrance, test dry spots at
// the midpoint and flanks of all four actual walls. No free-grid snapping.
template<class Attempt>
bool VisitFacadeDoors(double HX,double HY,Attempt&& Visit){
    for(const double Offset:{0.,-.6,.6}){
        if(Visit(HX+4.,Offset*HY) || Visit(-HX-4.,Offset*HY) ||
           Visit(Offset*HX,HY+4.) || Visit(Offset*HX,-HY-4.))return true;
    }
    return false;
}
}
