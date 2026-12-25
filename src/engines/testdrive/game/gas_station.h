// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The gas station: docs/engines/testdrive/systems/screens.md.

#include "common/types.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game_data.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** How a stage was driven. */
struct StageReport {
    size_t stage = 0;
    int averageSpeed = 0; ///< In miles an hour.
    int seconds = 0;
    int points = 0;

    /** Whether that's the end of the game. */
    bool isTooSlow() const;
};

/** Where a stage ends, but for the last, and what's said there. */
class GasStation {
public:
    /** `display` and `data` have to outlive this. */
    GasStation(Display &display, const GameData &data) : _display(display), _data(data) {}

    /** Finds its pictures. */
    Error load();
    /** Until a key's typed after all of it's been said. `seed` is of random::msvcRand. */
    void visit(size_t car, const StageReport &report, uint32_t &seed);

private:
    std::vector<std::string> remarks(const StageReport &report, uint32_t &seed) const;
    void dissolveTo(const Canvas &picture);
    void say(const std::vector<std::string> &lines);

    Display &_display;
    const GameData &_data;
    const Shape *_station = nullptr;
    std::array<const Shape *, Program::kStages - 1> _attendants{}; ///< By stage.
    std::vector<const Shape *> _cars;
};

} // namespace reluva::testdrive
