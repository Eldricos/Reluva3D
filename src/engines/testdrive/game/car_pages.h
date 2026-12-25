// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Choosing a car: docs/engines/testdrive/systems/screens.md.

#include "common/types.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/leaving_car.h"
#include "engines/testdrive/game_data.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::testdrive {

/** A page for each car, one of which is chosen, by the player or in the end by itself. */
class CarPages {
public:
    /** `display` and `data` have to outlive this. */
    CarPages(Display &display, const GameData &data) : _display(display), _data(data) {}

    /** Finds the pages' pictures. */
    Error load();

    struct Choice {
        size_t car = 0;
        DosKey key = doskey::kNone; ///< Enter, Esc if none was chosen, or kNone if the player did nothing.
    };
    /** From the first car. A demonstration turns the pages, until a key is typed; `seed` is of random::msvcRand. */
    Choice choose(bool isDemonstration, uint32_t &seed);

private:
    struct Page {
        const Shape *name = nullptr;
        const Shape *figures = nullptr;
        LeavingCar car;
    };
    /** Which way the next page comes from. */
    enum class From : uint8_t { kNowhere, kBelow, kAbove };

    DosKey turnPages(size_t &car, uint32_t &seed);
    void show(size_t car, From from);
    void move(From from, const Canvas *in);

    Display &_display;
    const GameData &_data;
    std::vector<Page> _pages;
};

} // namespace reluva::testdrive
