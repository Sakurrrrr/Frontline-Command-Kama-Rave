#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// Fictional turn-based board-game decisions. No engine, locations or external state.
namespace fc::board_ai {

using Id = std::uint32_t;
using Group = std::uint16_t;
inline constexpr std::size_t SnapshotLimit = 512;

enum class Difficulty : std::uint8_t { Beginner, Standard, Expert };
enum class WinRule : std::uint8_t { MarkerPoints, CollectionPoints };
enum class MarkerState : std::uint8_t { Open, Reserved, Claimed, Disabled };
enum class ActionKind : std::uint8_t { AssignMarker, ArriveToken, Pass };
enum class PlanStatus : std::uint8_t { Ok, InvalidSnapshot };

// IDs are stable, nonzero, and unique within each collection, not globally.
// Group 0 is the wildcard. Other group values are just matching symbol classes.
struct Marker {
    Id id = 0;
    Group group = 0;
    MarkerState state = MarkerState::Open;
    std::uint8_t pointValue = 0;
    bool patternStep = false;
};
struct Token {
    Id id = 0;
    Group group = 0;
    Id assignedMarkerId = 0;
    bool ready = true;
};
struct Lane {
    Id id = 0;
    Group group = 0;
    std::uint8_t vacancies = 0;
    bool open = true;
};
struct ArrivalOption {
    Id id = 0;
    Group group = 0;
    std::uint16_t cost = 0;
    bool enabled = true;
};

struct TurnInput {
    std::uint64_t seed = 0;
    std::uint32_t turn = 0;
    Difficulty difficulty = Difficulty::Standard;
    WinRule rule = WinRule::MarkerPoints;
    std::uint32_t budget = 0;
    std::uint8_t maxActions = 2;
    std::vector<Marker> markers;
    std::vector<Token> tokens; // Only the controller's eligible fictional tokens.
    std::vector<Lane> lanes;
    std::vector<ArrivalOption> options;
};

struct Action {
    ActionKind kind = ActionKind::Pass;
    Id tokenId = 0;
    Id markerId = 0;
    Id laneId = 0;
    Id optionId = 0;
};
struct TurnPlan {
    PlanStatus status = PlanStatus::Ok;
    std::vector<Action> actions;
    std::uint32_t budgetLeft = 0;
};

namespace detail {

inline bool Compatible(Group a, Group b) noexcept {
    return !a || !b || a == b;
}

template<class T>
inline bool ValidIds(const std::vector<T>& rows) {
    if (rows.size() > SnapshotLimit) return false;
    std::vector<Id> ids;
    ids.reserve(rows.size());
    for (const auto& row : rows) {
        if (!row.id) return false;
        ids.push_back(row.id);
    }
    std::sort(ids.begin(), ids.end());
    return std::adjacent_find(ids.begin(), ids.end()) == ids.end();
}

inline bool Valid(const TurnInput& in) {
    if (in.difficulty != Difficulty::Beginner && in.difficulty != Difficulty::Standard &&
        in.difficulty != Difficulty::Expert) return false;
    if (in.rule != WinRule::MarkerPoints && in.rule != WinRule::CollectionPoints) return false;
    if (!ValidIds(in.markers) || !ValidIds(in.tokens) || !ValidIds(in.lanes) || !ValidIds(in.options)) return false;
    return std::all_of(in.markers.begin(), in.markers.end(), [](const Marker& m) {
        return m.state == MarkerState::Open || m.state == MarkerState::Reserved ||
               m.state == MarkerState::Claimed || m.state == MarkerState::Disabled;
    });
}

inline unsigned DifficultyCap(Difficulty d) noexcept {
    return d == Difficulty::Beginner ? 1u : (d == Difficulty::Standard ? 2u : 3u);
}

// Fixed unsigned bit mixing for stable ties, not a security random generator.
inline std::uint64_t Mix(std::uint64_t x) noexcept {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
inline std::uint64_t Tie(const TurnInput& in, std::size_t slot, std::uint64_t tag,
                         Id first, Id second) noexcept {
    const auto pair = (static_cast<std::uint64_t>(first) << 32) | second;
    return Mix(pair ^ Mix(in.seed) ^ Mix((static_cast<std::uint64_t>(in.turn) << 32) | slot) ^ tag);
}

struct Choice {
    bool found = false;
    int score = 0;
    std::uint64_t tie = 0;
    Id first = 0;
    Id second = 0;
    std::size_t firstIndex = 0;
    std::size_t secondIndex = 0;
};
inline bool Better(const Choice& a, const Choice& b) noexcept {
    if (!b.found) return true;
    if (a.score != b.score) return a.score > b.score;
    if (a.tie != b.tie) return a.tie < b.tie;
    if (a.first != b.first) return a.first < b.first;
    return a.second < b.second;
}

inline int MarkerScore(const TurnInput& in, const Token& t, const Marker& m) noexcept {
    if (in.difficulty == Difficulty::Beginner) return 0;
    const int points = static_cast<int>(m.pointValue);
    const int pattern = (in.rule == WinRule::CollectionPoints && m.patternStep) ? 1024 : 0;
    const int exactSymbol = (in.difficulty == Difficulty::Expert && t.group && t.group == m.group) ? 1 : 0;
    return pattern + points * 2 + exactSymbol;
}
inline int ArrivalScore(const TurnInput& in, const Lane& lane, const ArrivalOption& option) noexcept {
    if (in.difficulty == Difficulty::Beginner) return 0;
    const int exactSymbol = (in.difficulty == Difficulty::Expert && lane.group && lane.group == option.group) ? 1 : 0;
    return exactSymbol - 2 * static_cast<int>(option.cost);
}

} // namespace detail

// Produces intents only. The adapter must recheck availability before applying each
// intent against current game state. Repeated calls do not mutate input or spend anything.
inline TurnPlan PlanTurn(const TurnInput& in) {
    TurnPlan out;
    out.budgetLeft = in.budget;
    if (!detail::Valid(in)) {
        out.status = PlanStatus::InvalidSnapshot;
        return out;
    }

    const unsigned limit = std::min<unsigned>(in.maxActions, detail::DifficultyCap(in.difficulty));
    std::vector<bool> spentTokens(in.tokens.size(), false);
    std::vector<bool> usedOptions(in.options.size(), false);
    std::vector<bool> marked(in.markers.size(), false);
    std::vector<unsigned> laneUsed(in.lanes.size(), 0);
    for (const auto& token : in.tokens) {
        if (!token.assignedMarkerId) continue;
        for (std::size_t m = 0; m < in.markers.size(); ++m) {
            if (in.markers[m].id == token.assignedMarkerId) marked[m] = true;
        }
    }
    out.actions.reserve(limit ? limit : 1u);

    // Place already-available tokens before requesting new entries.
    while (out.actions.size() < limit) {
        detail::Choice best;
        for (std::size_t i = 0; i < in.tokens.size(); ++i) {
            const auto& token = in.tokens[i];
            if (!token.ready || token.assignedMarkerId || spentTokens[i]) continue;
            for (std::size_t j = 0; j < in.markers.size(); ++j) {
                const auto& marker = in.markers[j];
                if (marked[j] || marker.state != MarkerState::Open ||
                    !detail::Compatible(token.group, marker.group)) continue;
                const detail::Choice c{true, detail::MarkerScore(in, token, marker),
                    detail::Tie(in, out.actions.size(), 0x4d41524bULL, token.id, marker.id),
                    token.id, marker.id, i, j};
                if (detail::Better(c, best)) best = c;
            }
        }
        if (!best.found) break;
        out.actions.push_back({ActionKind::AssignMarker, best.first, best.second, 0, 0});
        spentTokens[best.firstIndex] = true;
        marked[best.secondIndex] = true;
    }

    // Every arrival uses a symbolic entry slot. No spatial route is calculated.
    while (out.actions.size() < limit) {
        detail::Choice best;
        for (std::size_t i = 0; i < in.lanes.size(); ++i) {
            const auto& lane = in.lanes[i];
            if (!lane.open || laneUsed[i] >= lane.vacancies) continue;
            for (std::size_t j = 0; j < in.options.size(); ++j) {
                const auto& option = in.options[j];
                if (!option.enabled || usedOptions[j] || option.cost > out.budgetLeft ||
                    !detail::Compatible(lane.group, option.group)) continue;
                const detail::Choice c{true, detail::ArrivalScore(in, lane, option),
                    detail::Tie(in, out.actions.size(), 0x4c414e45ULL, lane.id, option.id),
                    lane.id, option.id, i, j};
                if (detail::Better(c, best)) best = c;
            }
        }
        if (!best.found) break;
        out.actions.push_back({ActionKind::ArriveToken, 0, 0, best.first, best.second});
        ++laneUsed[best.firstIndex];
        usedOptions[best.secondIndex] = true;
        out.budgetLeft -= in.options[best.secondIndex].cost;
    }

    if (out.actions.empty()) out.actions.push_back({});
    return out;
}

} // namespace fc::board_ai

