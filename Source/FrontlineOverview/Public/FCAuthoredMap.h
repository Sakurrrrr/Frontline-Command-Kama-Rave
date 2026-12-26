#pragma once
#include "FCBoardEnvironment.h"
#include "FCFullPortOrders.h"
#include "FCMatchContract.h"
// Pure fictional board map selection. Each dataset is queried in its own local map context.
namespace FCAuthoredMap{
using FCBoardEnvironment::Id;
inline constexpr std::string_view MapSetRevision="cd1c7ad743f052580d129286e80348759a066652bb8bf7aca19da5cf8d255ac1";
using FCBoardEnvironment::Descriptor;
using FCBoardEnvironment::Shilna;
using FCBoardEnvironment::Atnya;
inline constexpr bool IsAuthored(FCMatch::World W){return W==FCMatch::World::Shilna||W==FCMatch::World::Atnya;}
inline constexpr Id ForWorld(FCMatch::World W){return W==FCMatch::World::Atnya?Id::Atnya:Id::Shilna;}
inline constexpr const Descriptor& Desc(Id M){return M==Id::Atnya?Atnya:Shilna;}
inline constexpr FCFullPortOrder::Bounds Bounds(Id M){const auto& D=Desc(M);return {{-D.X,-D.Y},{D.X,D.Y}};}
inline thread_local Id Current=Id::Shilna;
inline Id Active(){return Current;}
// Same authored miniature ratio as the source terrain: 236/29484 instead
// of old Shilna 236/8064. Applies to art and collision size, never unit speed.
inline constexpr double Scale(Id M){return Desc(M).MiniatureScale;}
inline double Scale(){return Scale(Active());}
inline void Set(Id M){Current=M;}
inline const Descriptor& Desc(){return Desc(Active());}
inline FCFullPortOrder::Bounds Bounds(){return Bounds(Active());}
struct Scoped{
    const Id Before=Active();
    explicit Scoped(Id M){Set(M);}
    explicit Scoped(FCMatch::World W){Set(ForWorld(W));}
    ~Scoped(){Set(Before);}
    Scoped(const Scoped&)=delete;Scoped& operator=(const Scoped&)=delete;
};
}
