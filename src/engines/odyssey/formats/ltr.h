// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::odyssey {

/**
 * A name's letters' odds (LTR), as
 * docs/engines/odyssey/games/kotor/formats/ltr.md describes: for a letter
 * alone, after a letter, and after a pair, a running total of each next
 * letter's odds, at a name's start, in its middle and at its end.
 */
class LetterTable {
public:
    /** Where in a name a row is for, in the order each set's rows are copied (0x70b01d). */
    enum class Place { kStart, kMiddle, kEnd };

    /** Reads a file; fails if it isn't `LTR V1.0` or is cut short. */
    Error read(const std::vector<uint8_t> &bytes);

    /** How many letters a row has values for: 28 in the game's. */
    int letters() const { return _letters; }

    /**
     * A row of letters() values: for a name's first letter, for the letter
     * after `a`, or for the one after `a` then `b`.
     */
    ///@{
    const float *single(Place p) const;
    const float *after(int a, Place p) const;
    const float *after(int a, int b, Place p) const;
    ///@}

private:
    int _letters = 0;
    std::vector<float> _values; // the file's tables, one after another
};

} // namespace reluva::odyssey
