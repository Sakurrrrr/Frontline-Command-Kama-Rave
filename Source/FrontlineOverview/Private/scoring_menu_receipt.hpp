#pragma once

#include "FCMatchContract.h"
#include "scoring_parity.hpp"

#include <optional>

namespace fc::scoring_parity
{
// Same validated, frozen receipt is used by setup, deploy, runtime, and HUD.
inline std::optional<MatchOptions> match_options(const FCMatch::Receipt& receipt)
{
    if (!FCMatch::Valid(receipt.Options) || !FCMatch::Matches(receipt.Options, receipt.Deck))
        return std::nullopt;
    const auto& c = receipt.Options;
    const MatchOptions options{
        c.Rule == FCMatch::Mode::Capture ? Mode::Capture : Mode::Destruction,
        static_cast<unsigned>(c.Minutes), static_cast<unsigned>(c.Limit)
    };
    return options.valid() ? std::optional<MatchOptions>(options) : std::nullopt;
}
} // namespace fc::scoring_parity
