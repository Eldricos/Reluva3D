// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A solution as it's typed: the hidden letters alone, one gap after another.

#include "engines/wof/game/rules.h"

#include <cstddef>
#include <string>
#include <vector>

namespace reluva::wof {

/** What a player has typed to solve the puzzle. */
class Answer {
public:
    /** A square of the board. */
    struct Gap {
        int column = 0;
        int row = 0;
    };

    /** Nothing typed yet, for what's hidden of `letters`. */
    explicit Answer(const Letters &letters);

    /** The gaps in the order they're filled in, along the rows. */
    const std::vector<Gap> &gaps() const { return _gaps; }
    /** Whether every gap is filled in, or none is. */
    ///@{
    bool full() const { return _typed.size() == _gaps.size(); }
    bool empty() const { return _typed.empty(); }
    ///@}
    /** The gap to fill in next, unless it's full(). */
    Gap next() const { return _gaps[_typed.size()]; }
    /** The letter that's right there. */
    char nextLetter() const { return _letters[_typed.size()]; }

    /** Fills in the next gap, unless it's full(). */
    void type(char letter) { _typed += letter; }
    /** Empties the last one filled in, which is then next(), unless it's empty(). */
    void takeBack() { _typed.pop_back(); }

    /** Whether every gap has its letter. */
    bool right() const { return _typed == _letters; }
    /** What it should say. */
    const std::string &letters() const { return _letters; }

private:
    std::vector<Gap> _gaps;
    std::string _letters; // each gap's own
    std::string _typed;
};

} // namespace reluva::wof
