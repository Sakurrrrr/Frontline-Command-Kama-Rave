#pragma once
#include <array>
#include <cstdint>

namespace fclobby {
using U32=std::uint32_t;
using U64=std::uint64_t;
constexpr U32 ProtocolVersion=1;
enum class Slot:unsigned char { Host, Guest };
enum class Phase:unsigned char { Lobby, Match, Finished };
enum class End:unsigned char { None, MatchComplete, GuestTimeout };
enum class Result:unsigned char { Ok, BadVersion, Conflict, Unavailable, BadToken, BadLease, NotReady };
struct Token {
 U64 high=0, low=0;
 bool valid() const noexcept {return high!=0||low!=0;}
 bool equals(Token r) const noexcept {return ((high^r.high)|(low^r.low))==0;}
};
struct Lease { Slot slot=Slot::Host; U64 generation=0; };
struct Join { Result result=Result::Unavailable; Lease lease{}; };
struct View {
 Phase phase=Phase::Lobby;
 End end=End::None;
 U64 revision=0;
 bool hostReady=false, guestConnected=false, guestReady=false, guestReserved=false;
 U32 graceRemaining=0;
};
class Lobby {
public:
 explicit Lobby(U32 grace=20) noexcept : grace_(grace>=1&&grace<=120?grace:20) {}
 Lease host() const noexcept { return {Slot::Host,1}; }
 View view() const noexcept {return {phase_,end_,rev_,hostReady_,guestUp_,guestReady_,token_.valid(),remain_};}
 Result canJoin(U32 version,Token previous={}) const noexcept {
   if(version!=ProtocolVersion) return Result::BadVersion;
   if(phase_==Phase::Finished) return Result::Unavailable;
   if(guestUp_) return Result::Conflict;
   if(previous.valid()) return remain_ && token_.equals(previous) ? Result::Ok : Result::BadToken;
   return phase_==Phase::Lobby && !token_.valid() ? Result::Ok : Result::Unavailable;
 }
 Join join(U32 version,Token next,Token previous={}) noexcept {
   auto r=canJoin(version,previous);
   if(r!=Result::Ok) return {r,{}};
   // The server rotates the reconnect credential; never expose it in View.
   if(!next.valid() || (token_.valid() && next.equals(token_))) return {Result::BadToken,{}};
   token_=next; guestUp_=true;guestReady_=false;remain_=0;++guestGeneration_;++rev_;
   return {Result::Ok,{Slot::Guest,guestGeneration_}};
 }
 Result ready(Lease lease,bool value) noexcept {
   if(!valid(lease))return Result::BadLease;
   if(phase_!=Phase::Lobby)return Result::Unavailable;
   bool& b=lease.slot==Slot::Host?hostReady_:guestReady_;
   if(b!=value){b=value;++rev_;}
   return Result::Ok;
 }
 Result canStart(Lease lease) const noexcept {
   if(lease.slot!=Slot::Host || !valid(lease))return Result::BadLease;
   if(phase_!=Phase::Lobby)return Result::Unavailable;
   if(!hostReady_ || !guestUp_ || !guestReady_)return Result::NotReady;
   return Result::Ok;
 }
 Result start(Lease lease) noexcept {
   const auto r=canStart(lease);if(r!=Result::Ok)return r;
   phase_=Phase::Match;++rev_;return Result::Ok;
 }
 Result disconnected(Lease lease) noexcept {
   if(lease.slot!=Slot::Guest || !valid(lease))return Result::BadLease;
   guestUp_=false;guestReady_=false;
   // Rejoins are meaningful in lobby or in match, not after completion.
   if(phase_==Phase::Finished){token_={};remain_=0;}
   else remain_=grace_;
   ++rev_;return Result::Ok;
 }
 void advance(U32 seconds) noexcept {
   if(seconds==0 || !remain_)return;
   if(seconds<remain_)remain_-=seconds;
   else {
     remain_=0;token_={};
     if(phase_==Phase::Match){phase_=Phase::Finished;end_=End::GuestTimeout;}
   }
   ++rev_;
 }
 Result finish(Lease lease) noexcept {
   if(lease.slot!=Slot::Host||!valid(lease))return Result::BadLease;
   if(phase_!=Phase::Match)return Result::Unavailable;
   phase_=Phase::Finished;end_=End::MatchComplete;remain_=0;token_={};++rev_;
   return Result::Ok;
 }
private:
 bool valid(Lease l) const noexcept {
   return l.slot==Slot::Host ? l.generation==1 :
          l.slot==Slot::Guest && guestUp_ && l.generation!=0 && l.generation==guestGeneration_;
 }
 U32 grace_,remain_=0;
 U64 guestGeneration_=0,rev_=0;
 Phase phase_=Phase::Lobby;
 End end_=End::None;
 Token token_{};
 bool hostReady_=false, guestReady_=false, guestUp_=false;
};
}

