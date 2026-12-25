// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's two makers of random numbers. See
// docs/engines/keen/systems/vorticons-steps.md.

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::keen::vorticons {

/** Both makers, which go on from level to level. */
class Random {
public:
    /** What each program has for them. */
    struct Tables {
        std::array<uint8_t, 256> numbers = {};
        std::array<uint16_t, 17> addends = {}; ///< What the adding one starts from.
    };

    /**
     * Starts them as the program does.
     * @param place Where in the table; the program takes the hundredths of a second of the time of day.
     */
    Random(const Tables &tables, uint8_t place);
    /** The same, with the time of day in the adding one's numbers too, as the program has it. */
    Random(const Tables &tables, int hour, int minute, int second, int hundredth);

    /** The table's next number, 0 to 255. */
    int next();
    /** The adding one's next, from 0 to `most`, which isn't 0; smaller ones come up more often. */
    int upTo(int most);

    /** Where the table is. */
    uint8_t place() const { return _place; }
    /** The adding one's memory in the program's order: two places in bytes, the sum, the numbers. */
    std::array<uint16_t, 20> sums() const;

private:
    Random(const Tables &tables, uint8_t place, uint16_t fifth, uint16_t last);

    std::array<uint8_t, 256> _numbers;
    uint8_t _place;
    std::array<uint16_t, 17> _addends;
    uint16_t _sum = 0;
    // The two that are added next.
    size_t _first = 16;
    size_t _second = 4;
};

} // namespace reluva::keen::vorticons
