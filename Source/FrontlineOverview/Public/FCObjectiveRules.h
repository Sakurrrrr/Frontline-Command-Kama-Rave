#pragma once
#include <array>
#include <cstdint>

namespace fc_rules {
enum class Team : unsigned char { None, Amber, Teal };
enum class Phase : unsigned char { Ready, Running, Finished };
enum class End : unsigned char { None, ScoreGoal, TimeLimit };
constexpr int MaxObjectives = 32;
struct Rules {
    int objectives = 3;
    int captureSeconds = 3;
    int timeLimitSeconds = 180;
    int scoreGoal = 100;
    bool requirePresenceToHold = false;
    bool valid() const noexcept {
        return objectives >= 1 && objectives <= MaxObjectives &&
               captureSeconds >= 1 && captureSeconds <= 3600 &&
               timeLimitSeconds >= 1 && timeLimitSeconds <= 86400 &&
               scoreGoal >= 1 && scoreGoal <= 10000000;
    }
};
struct Objective {
    Team owner = Team::None;
    Team challenger = Team::None;
    int captureElapsed = 0;
    bool amberPresent = false, tealPresent = false;
};
struct Delta {
    bool advanced = false, finished = false;
    std::uint32_t changedOwners = 0;
    int amberPoints = 0, tealPoints = 0;
};
class Match {
public:
    bool start(const Rules& r) noexcept {
        if (phase_ != Phase::Ready || !r.valid()) return false;
        rules_ = r; phase_ = Phase::Running; return true;
    }
    void reset() noexcept { *this = Match{}; }
    bool presence(int point, bool amber, bool teal) noexcept {
        if (phase_ != Phase::Running || !has(point)) return false;
        auto& q = points_[point]; q.amberPresent = amber; q.tealPresent = teal;
        return true;
    }
    Delta second() noexcept {
        Delta d;
        if (phase_ != Phase::Running) return d;
        d.advanced = true; ++elapsed_;
        for (int i=0; i<rules_.objectives; ++i) {
            auto& q = points_[i];
            const bool contested = q.amberPresent && q.tealPresent;
            const Team solo = contested ? Team::None :
                (q.amberPresent ? Team::Amber : (q.tealPresent ? Team::Teal : Team::None));
            if(rules_.requirePresenceToHold)
            {
                const bool present=q.owner==Team::Amber?q.amberPresent:q.owner==Team::Teal&&q.tealPresent;
                if(q.owner!=Team::None&&!present)
                {
                    q.owner=Team::None;
                    clearCapture(q);
                    d.changedOwners|=std::uint32_t(1)<<i;
                }
            }
            if (contested) { if(!rules_.requirePresenceToHold)clearCapture(q); continue; }
            if (solo != Team::None && solo != q.owner) {
                if (q.challenger != solo) { q.challenger = solo; q.captureElapsed = 0; }
                ++q.captureElapsed;
                if (q.captureElapsed >= rules_.captureSeconds) {
                    q.owner = solo; clearCapture(q); d.changedOwners |= std::uint32_t(1) << i;
                }
                // A captured point pays starting on the NEXT uncontested second.
                continue;
            }
            clearCapture(q);
            if (q.owner == Team::Amber) ++d.amberPoints;
            if (q.owner == Team::Teal) ++d.tealPoints;
        }
        // Updating both totals before deciding the result avoids point-order bias.
        amber_ += d.amberPoints; teal_ += d.tealPoints;
        if (amber_ >= rules_.scoreGoal || teal_ >= rules_.scoreGoal) end_ = End::ScoreGoal;
        else if (elapsed_ >= rules_.timeLimitSeconds) end_ = End::TimeLimit;
        if (end_ != End::None) {
            phase_ = Phase::Finished; d.finished = true;
            winner_ = amber_ == teal_ ? Team::None : (amber_ > teal_ ? Team::Amber : Team::Teal);
        }
        return d;
    }
    const Objective* point(int index) const noexcept {
        return phase_ != Phase::Ready && has(index) ? &points_[index] : nullptr;
    }
    Phase phase() const noexcept { return phase_; }
    End ending() const noexcept { return end_; }
    Team winner() const noexcept { return winner_; }
    int elapsed() const noexcept { return elapsed_; }
    int remaining() const noexcept { return phase_ == Phase::Ready ? 0 : rules_.timeLimitSeconds-elapsed_; }
    int amber() const noexcept { return amber_; }
    int teal() const noexcept { return teal_; }
private:
    bool has(int i) const noexcept { return i >= 0 && i < rules_.objectives; }
    static void clearCapture(Objective& q) noexcept { q.challenger = Team::None; q.captureElapsed = 0; }
    Rules rules_{};
    std::array<Objective,MaxObjectives> points_{};
    int elapsed_ = 0, amber_ = 0, teal_ = 0;
    Phase phase_ = Phase::Ready; End end_ = End::None; Team winner_ = Team::None;
};
} // namespace fc_rules

