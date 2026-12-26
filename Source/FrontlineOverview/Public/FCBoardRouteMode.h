#pragma once
#include <utility>

// Transport-neutral selection of an already authored route in the fictional
// game board, not a pathfinder. Coordinates, graph construction, and legal
// waypoints belong to the game environment. No authored graph means explicit
// fallback to the ordinary existing game route; never infer one from artwork.
namespace FCBoardRouteMode {
enum class Request { Ordinary, AuthoredRoadPreferred };
enum class Outcome { Rejected, Ordinary, AuthoredRoad, RoadUnavailableFallback, RoadRejectedFallback };
inline constexpr bool Accepted(Outcome R){return R!=Outcome::Rejected;}
struct NoAuthoredRoad {
    constexpr bool Available()const{return false;}
    template<class State> constexpr bool operator()(State&)const{return false;}
};
template<class Function> struct OptionalProvider {
    bool Present; Function Evaluate;
    bool Available()const{return Present;}
    template<class State> bool operator()(State& Candidate)const{return Evaluate(Candidate);}
};
template<class Function> OptionalProvider<Function> MakeProvider(bool Present,Function F){
    return {Present,std::move(F)};
}
// RoadProvider::Available() means that this board has an explicitly authored
// route provider. operator()(candidate) returns true only for a complete,
// already valid game route. OrdinaryProvider owns the existing direct-first
// behavior. Each receives a disposable copy so rejection cannot change state.
template<class State,class RoadProvider,class OrdinaryProvider>
Outcome Choose(State& StateValue,Request Mode,const RoadProvider& Roads,const OrdinaryProvider& Ordinary){
    Outcome Source=Outcome::Ordinary;
    if(Mode==Request::AuthoredRoadPreferred){
        Source=Outcome::RoadUnavailableFallback;
        if(Roads.Available()){
            auto Candidate=StateValue;
            if(Roads(Candidate)){StateValue=std::move(Candidate);return Outcome::AuthoredRoad;}
            Source=Outcome::RoadRejectedFallback;
        }
    }
    auto Candidate=StateValue;
    if(!Ordinary(Candidate))return Outcome::Rejected;
    StateValue=std::move(Candidate);return Source;
}
}
