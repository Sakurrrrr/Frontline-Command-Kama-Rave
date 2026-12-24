#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

// Pure resolution for abstract fictional game markers and already-removed tokens.
// No engine, coordinates, movement, collision, targeting, hit simulation, or I/O.
namespace fc::scoring_parity
{
using Id = std::uint32_t;
using Points = std::uint64_t;

enum class Mode : std::uint8_t { Capture, Destruction };
enum class Team : std::uint8_t { None, Amber, Teal };
enum class Phase : std::uint8_t { Ready, Running, Finished };
enum class Outcome : std::uint8_t { Pending, Amber, Teal, Draw };
enum class EndReason : std::uint8_t { None, ScoreLimit, TimeLimit };
enum class StepStatus : std::uint8_t { Applied, NotRunning, Paused, OutOfSequence, InvalidInput };

inline constexpr std::size_t MaxMarkers = 32;
inline constexpr std::size_t MaxTokens = 4096;
inline constexpr std::uint16_t MaxAward = 5000;

struct MatchOptions
{
    Mode mode = Mode::Capture;
    unsigned minutes = 0;
    unsigned scoreLimit = 0;
    constexpr bool valid() const noexcept
    {
        return (mode == Mode::Capture || mode == Mode::Destruction) &&
               (minutes == 15 || minutes == 30 || minutes == 45) &&
               (scoreLimit == 1500 || scoreLimit == 3000 || scoreLimit == 5000);
    }
};

struct MarkerAward
{
    Id id = 0;
    Team owner = Team::None;
    std::uint16_t pointsPerSecond = 0;
    bool contested = false;
    // Set only when the rules that own marker control say the point earns income.
    bool earnsPoints = false;
};

struct Token
{
    Id id = 0;
    Team team = Team::None;
    std::uint16_t pointsWhenRemoved = 0;
    bool scoresOnRemoval = true;
};

struct SecondInput
{
    // One-based logical time. Do not derive this from wall-clock time.
    unsigned ordinal = 0;
    std::vector<MarkerAward> markers;
    std::vector<Id> removedTokens;
};

struct Step
{
    StepStatus status = StepStatus::NotRunning;
    Points amberGain = 0;
    Points tealGain = 0;
    unsigned firstRemovals = 0;
    bool endedThisSecond = false;
};
struct Snapshot
{
    Phase phase = Phase::Ready;
    Outcome outcome = Outcome::Pending;
    EndReason reason = EndReason::None;
    unsigned elapsed = 0;
    unsigned remaining = 0;
    Points amberScore = 0;
    Points tealScore = 0;
    bool paused = false;
};

class Match
{
public:
    bool start(MatchOptions options) noexcept
    {
        if (state_.phase != Phase::Ready || !options.valid()) return false;
        options_ = options;
        state_.remaining = options.minutes * 60u;
        state_.phase = Phase::Running;
        return true;
    }

    void reset()
    {
        tokens_.clear();
        state_ = {};
        options_ = {};
    }

    bool set_paused(bool paused) noexcept
    {
        if (state_.phase != Phase::Running) return false;
        state_.paused = paused;
        return true;
    }

    // The game owns registration and IDs: replacement pieces need new IDs.
    bool register_token(Token token)
    {
        if (state_.phase != Phase::Running || state_.paused || !token.id ||
            !player(token.team) || token.pointsWhenRemoved > MaxAward ||
            tokens_.size() >= MaxTokens) return false;
        return tokens_.emplace(token.id, TokenState{token, true}).second;
    }

    bool token_is_present(Id id) const
    {
        const auto it = tokens_.find(id);
        return it != tokens_.end() && it->second.present;
    }

    const Snapshot& snapshot() const noexcept { return state_; }
    // Final ledger only. An absent roster is not evidence of zero losses.
    bool final_losses(unsigned& amber, unsigned& teal) const noexcept
    {
        if (state_.phase != Phase::Finished || options_.mode != Mode::Destruction) return false;
        unsigned lost[2]{};
        bool registered[2]{};
        for (const auto& entry : tokens_)
        {
            const auto& row = entry.second;
            if (!row.source.scoresOnRemoval) continue;
            const auto side = index(row.source.team);
            registered[side] = true;
            if (!row.present) ++lost[side];
        }
        if (!registered[0] || !registered[1]) return false;
        amber = lost[0];
        teal = lost[1];
        return true;
    }

    const MatchOptions& options() const noexcept { return options_; }

    // Validate the whole batch before state changes; duplicate removal messages are safe.
    Step advance(const SecondInput& input)
    {
        if (state_.phase != Phase::Running) return {StepStatus::NotRunning};
        if (state_.paused) return {StepStatus::Paused};
        if (input.ordinal != state_.elapsed + 1u) return {StepStatus::OutOfSequence};
        if (input.markers.size() > MaxMarkers || input.removedTokens.size() > MaxTokens)
            return {StepStatus::InvalidInput};

        std::set<Id> markerIds;
        std::array<Points, 2> gain{};
        for (const auto& marker : input.markers)
        {
            if (!marker.id || !valid_team(marker.owner) || marker.pointsPerSecond > MaxAward ||
                !markerIds.insert(marker.id).second)
                return {StepStatus::InvalidInput};

            if (options_.mode == Mode::Capture && marker.earnsPoints && !marker.contested && player(marker.owner))
                gain[index(marker.owner)] += marker.pointsPerSecond;
        }

        std::set<Id> uniqueRemoved;
        std::vector<TokenState*> freshRemoved;
        freshRemoved.reserve(input.removedTokens.size());
        for (const Id id : input.removedTokens)
        {
            const auto it = tokens_.find(id);
            if (!id || it == tokens_.end()) return {StepStatus::InvalidInput};
            auto& row = it->second;
            if (!uniqueRemoved.insert(id).second || !row.present) continue;

            freshRemoved.push_back(&row);
            if (options_.mode == Mode::Destruction && row.source.scoresOnRemoval)
                gain[index(other(row.source.team))] += row.source.pointsWhenRemoved;
        }

        for (auto* row : freshRemoved) row->present = false;
        state_.amberScore += gain[0];
        state_.tealScore += gain[1];
        ++state_.elapsed;
        --state_.remaining;

        // Both totals change together before winner selection. A score limit at the
        // final tick takes precedence for the reason; a tie still ends as a Draw.
        if (state_.amberScore >= options_.scoreLimit || state_.tealScore >= options_.scoreLimit)
            state_.reason = EndReason::ScoreLimit;
        else if (!state_.remaining)
            state_.reason = EndReason::TimeLimit;

        const bool finished = state_.reason != EndReason::None;
        if (finished)
        {
            state_.phase = Phase::Finished;
            state_.outcome = state_.amberScore == state_.tealScore ? Outcome::Draw :
                (state_.amberScore > state_.tealScore ? Outcome::Amber : Outcome::Teal);
        }
        return {StepStatus::Applied, gain[0], gain[1],
                static_cast<unsigned>(freshRemoved.size()), finished};
    }

private:
    struct TokenState { Token source; bool present; };
    MatchOptions options_{};
    Snapshot state_{};
    std::map<Id, TokenState> tokens_;

    static constexpr bool player(Team team) noexcept
    { return team == Team::Amber || team == Team::Teal; }

    static constexpr bool valid_team(Team team) noexcept
    { return team == Team::None || player(team); }

    static constexpr std::size_t index(Team team) noexcept
    { return team == Team::Teal ? 1u : 0u; }

    static constexpr Team other(Team team) noexcept
    { return team == Team::Amber ? Team::Teal : Team::Amber; }
};
} // namespace fc::scoring_parity
