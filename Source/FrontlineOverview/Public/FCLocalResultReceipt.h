#pragma once
#include <cstdint>
#include <optional>

namespace fclocalresult {
struct Id {
 std::uint32_t a=0,b=0,c=0,d=0;
 bool valid()const noexcept{return (a|b|c|d)!=0;}
 bool operator==(const Id& r)const noexcept{return a==r.a&&b==r.b&&c==r.c&&d==r.d;}
};
enum class Seat : unsigned char { Amber, Teal };
enum class Side : unsigned char { Neither, Amber, Teal };
enum class End : unsigned char { Unknown, TimeLimit, ScoreGoal, Disconnect };
enum class Outcome : unsigned char { Win, Loss, Draw, Interrupted };
struct Observation {
 Id match{};
 bool finished=false;
 Seat seat=Seat::Amber;
 Side winner=Side::Neither;
 End end=End::Unknown;
 int amber=0,teal=0,secondsLeft=0;
};
struct Receipt {
 Id match{};
 Seat seat=Seat::Amber;
 Side winner=Side::Neither;
 End end=End::Unknown;
 Outcome outcome=Outcome::Interrupted;
 int amber=0,teal=0,secondsLeft=0;
 bool operator==(const Receipt& r)const noexcept{
  return match==r.match&&seat==r.seat&&winner==r.winner&&end==r.end&&outcome==r.outcome&&
         amber==r.amber&&teal==r.teal&&secondsLeft==r.secondsLeft;
 }
};
inline std::optional<Receipt> Summarize(const Observation& x)noexcept{
 // Bounds encompass the underlying standalone objective rules; no personal info or credentials.
 if(!x.finished||!x.match.valid()||x.amber<0||x.teal<0||
    x.amber>10000032||x.teal>10000032||x.secondsLeft<0||x.secondsLeft>86400||
    (x.seat!=Seat::Amber&&x.seat!=Seat::Teal))return std::nullopt;
 if(x.end==End::Disconnect){
  if(x.winner!=Side::Neither)return std::nullopt;
  return Receipt{x.match,x.seat,x.winner,x.end,Outcome::Interrupted,x.amber,x.teal,x.secondsLeft};
 }
 if(x.end!=End::TimeLimit&&x.end!=End::ScoreGoal)return std::nullopt;
 if(x.end==End::TimeLimit&&x.secondsLeft!=0)return std::nullopt;
 const Side scoreWinner=x.amber==x.teal?Side::Neither:x.amber>x.teal?Side::Amber:Side::Teal;
 if(x.winner!=scoreWinner)return std::nullopt;
 const bool localWon=(x.seat==Seat::Amber&&x.winner==Side::Amber)||(x.seat==Seat::Teal&&x.winner==Side::Teal);
 return Receipt{x.match,x.seat,x.winner,x.end,x.winner==Side::Neither?Outcome::Draw:localWon?Outcome::Win:Outcome::Loss,
                x.amber,x.teal,x.secondsLeft};
}
enum class Record : unsigned char { Added, Duplicate, Invalid, Conflict };
struct History {
 // Exactly one result is kept. Lifetime is the current process's local GameInstance.
 Record record(const Observation& x)noexcept{
  const auto next=Summarize(x);if(!next)return Record::Invalid;
  if(last_&&last_->match==next->match)return *last_==*next?Record::Duplicate:Record::Conflict;
  last_=next;return Record::Added;
 }
 const Receipt* latest()const noexcept{return last_?&*last_:nullptr;}
private:
 std::optional<Receipt> last_;
};
} // namespace fclocalresult

