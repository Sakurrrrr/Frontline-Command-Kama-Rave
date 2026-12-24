#pragma once

#include "FCMatchContract.h"
#include "skirmish_ai.hpp"

namespace fc::board_ai::ue_binding
{
struct Policy
{
    bool valid = false;
    Difficulty difficulty = Difficulty::Standard;
    WinRule rule = WinRule::MarkerPoints;
    unsigned maxActions = 0;
    double intervalSeconds = 0.0;
};
struct Presence { bool amber; bool teal; };

inline constexpr Policy Select(const FCMatch::Config& c) noexcept
{
    if (!FCMatch::Valid(c)) return {};
    const auto rule = c.Rule == FCMatch::Mode::Destruction ? WinRule::CollectionPoints : WinRule::MarkerPoints;
    switch (c.AI)
    {
        case FCMatch::Difficulty::Easy: return {true, Difficulty::Beginner, rule, 1u, 2.0};
        case FCMatch::Difficulty::Normal: return {true, Difficulty::Standard, rule, 2u, 1.25};
        case FCMatch::Difficulty::Hard: return {true, Difficulty::Expert, rule, 3u, 0.8};
    }
    return {};
}
inline constexpr Presence ToObjectivePresence(FCMatch::Side human, bool playerRole, bool opponentRole) noexcept
{
    return human == FCMatch::Side::Teal ? Presence{opponentRole, playerRole} : Presence{playerRole, opponentRole};
}
} // namespace fc::board_ai::ue_binding
