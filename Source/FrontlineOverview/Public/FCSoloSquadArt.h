#pragma once
#include "FCExpandedCards.h"
#include <cmath>

namespace FCSoloSquadArt {
constexpr int Min=8, Max=15;
// Rust rust/src/data.rs::squad, restricted to the actual six foot card variants.
// 0 is an intentional non-infantry sentinel, never automatically raised to 8.
constexpr int Count(int group,int local) {
    local=FCExpanded::Art(local);
    return group>=0 && group<7 && local>=0 && local<48 && (local%24)/3==1
        ? 10+local%3+3*(local/24) : 0;
}
constexpr bool ValidCount(int n) { return n>=Min && n<=Max; }
constexpr double FigureScale=0.50; // keep the squad inside roughly one visible board token
struct Offset {double X=0, Y=0, Yaw=0;};
inline Offset Place(int i,int n,unsigned id) {
    if(!ValidCount(n)||i<=0||i>=n)return {};
    // Decorative silhouette only. Positions are local render offsets, never targets or paths.
    constexpr double Golden=2.39996322972865332, Tau=6.28318530717958648;
    const auto seed=id*2654435761u;
    const double a=i*Golden+(seed%101u)*(Tau/101.);
    const double radius=18.4*std::sqrt(static_cast<double>(i));
    const double yaw=0.10*std::sin((i+1)*1.71+static_cast<double>(seed%17u));
    return {radius*std::cos(a),radius*std::sin(a),yaw};
}
inline bool UseSplit(double height,double distance,bool previous,bool reduced) {
    if(!(height>0.)||!(distance>=0.)||!std::isfinite(height)||!std::isfinite(distance))return false;
    return distance<height*(reduced?(previous?58.:45.):(previous?125.:101.));
}
static_assert(Count(0,3)==10&&Count(6,29)==15&&Count(4,48)==0,"Original Rust sizes");
} // namespace FCSoloSquadArt
