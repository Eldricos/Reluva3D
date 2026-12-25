// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Chance decided by a test: a clock that gives the counts which make Family
// Feud's random numbers come out as the test wants them.

#include "engines/familyfeud/game/random.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace reluva::test {

/** A number drawn: which it is, of how many. */
struct Draw {
    int value = 0;
    int of = 1;
};

/** The clock for a Random whose draws are to come out as told. */
class Chance {
public:
    /** The next draw by the clock, and any that go on from it. */
    void next(std::initializer_list<Draw> draws) {
        for (int tick = 0; tick <= 0xFFFF; ++tick) {
            familyfeud::Random random([tick] { return uint16_t(tick); });
            bool first = true;
            bool right = true;
            for (const Draw &draw : draws) {
                right = right && (first ? random.byClock(draw.of) : random.next(draw.of)) == draw.value;
                first = false;
            }
            if (right) {
                _ticks.push_back(uint16_t(tick));
                return;
            }
        }
        _missing = true;
    }
    /** Whether every draw told has been made, and no other. */
    bool spent() const { return _used == _ticks.size() && !_missing; }

    familyfeud::Random random{[this] {
        if (_used == _ticks.size()) {
            _missing = true;
            return uint16_t(0);
        }
        return _ticks[_used++];
    }};

private:
    std::vector<uint16_t> _ticks;
    size_t _used = 0;
    bool _missing = false; // a draw nobody told, or one that can't be
};

} // namespace reluva::test
