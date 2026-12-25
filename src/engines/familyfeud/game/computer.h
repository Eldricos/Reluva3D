// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/random.h"
#include "engines/familyfeud/game/round.h"

#include <cstddef>
#include <optional>

namespace reluva::familyfeud {

/**
 * What the computer's family does, all of it by chance: neither the question
 * nor the board matters. Each draw is from the clock, so a wait between two
 * of them counts.
 */
class ComputerFamily {
public:
    /** `random` has to outlive it. */
    explicit ComputerFamily(Random &random) : _random(random) {}

    /** Whether it gives a right answer this time: 3 times in 5. */
    bool knows() { return _random.byClock(5) < 3; }
    /** The answer it then gives, one of those not open; there has to be one. */
    size_t pick(const Round &round);
    /** Whether it plays rather than passes, 2 times in 5. */
    bool plays() { return _random.byClock(5) > 2; }

private:
    Random &_random;
};

/** Who rings first against the computer. The game looks at the keyboard at set times only. */
class RingRace {
public:
    static constexpr int kTicksPerLook = 24;

    /** The first key the player has pressed since the last look; those after it don't count. */
    enum class Key { kNone, kRing, kOther };

    /** Draws when the computer rings. */
    explicit RingRace(Random &random) : _computersLook(5 - random.byClock(5)) {}

    /** The next look; the family that rings at it, if one does. */
    std::optional<int> look(Key key);

private:
    int _computersLook;
    int _look = 0;
};

} // namespace reluva::familyfeud
