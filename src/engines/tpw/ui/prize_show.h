// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tpw/ui/advisor.h"

#include <cstddef>
#include <cstdint>
#include <deque>

namespace reluva::tpw {

/**
 * The prizes flown over the park as they're won, the advisor's props, as
 * the second recording shows them: an award's rosette, which he holds up
 * and throws to hang large at the top left (`ch012` 14:01 to 14:05), and a
 * challenge's golden ticket, which rises from the bottom right, waves in
 * the middle and breaks into sparkles (6:19 to 6:23). One at a time, each
 * after the last. See
 * docs/engines/tpw/games/simcoaster/systems/park-awards.md#won.
 */
class PrizeShow {
public:
    /** How long each lasts, from the advisor's hold to its last sparkle. */
    static constexpr uint32_t kAwardMillis = 4600;
    static constexpr uint32_t kTicketMillis = 4300;

    /** An award won, by its place in Park::Award. */
    void award(size_t award);
    /** A golden ticket won. */
    void ticket();
    /** Brings it on by `ms`; an award's start has the advisor hold its ribbon. */
    void advance(uint32_t ms, Advisor &advisor);
    bool showing() const { return !_queue.empty(); }
    void draw(Surface &screen, const Advisor &advisor) const;

private:
    struct Prize {
        bool ticket = false;
        size_t award = 0;
    };
    std::deque<Prize> _queue;
    uint32_t _elapsed = 0; // into the first
    bool _begun = false;   // the first's start seen by advance
};

} // namespace reluva::tpw
