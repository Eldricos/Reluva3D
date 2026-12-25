// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5's random numbers. See
// docs/engines/keen/systems/galaxy-steps.md#random-numbers.

#include <cstdint>
#include <span>

namespace reluva::keen::galaxy {

/** The program's table of numbers, read in order from a place that each level chooses. */
class Random {
public:
    /** @param numbers All 256; they have to outlive it. */
    explicit Random(std::span<const uint8_t> numbers) : _numbers(numbers) {}

    /** The next number, 0 to 255. */
    int next() { return _numbers[++_place]; }
    /** Where the table is. */
    ///@{
    uint8_t place() const { return _place; }
    void setPlace(uint8_t place) { _place = place; }
    ///@}

private:
    std::span<const uint8_t> _numbers;
    uint8_t _place = 0;
};

} // namespace reluva::keen::galaxy
