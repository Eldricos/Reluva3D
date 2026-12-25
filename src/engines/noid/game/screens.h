// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/noid/formats/picture.h"

#include <array>
#include <cstddef>

namespace reluva::noid {

/**
 * The game's screens: one shown, one drawn on, and a clean one of the floor
 * without anybody (03be:0782). The EGA has room for them all, and shows the
 * first two by turns; what is only drawn on one of them flickers, as a
 * ringing phone does. The CGA has one, on which the game copies what has
 * changed.
 */
class Screens {
public:
    explicit Screens(Card card)
        : _pages{Picture::blank(kScreenW, kScreenH, card), Picture::blank(kScreenW, kScreenH, card)},
          _clean(Picture::blank(kScreenW, kScreenH, card)) {}

    /** Whether the one drawn on is shown next, in place of the other. */
    bool takeTurns() const { return _clean.card == Card::kEga; }
    ///@{
    Picture &shown() { return _pages[_shown]; }
    const Picture &shown() const { return _pages[_shown]; }
    Picture &hidden() { return _pages[1 - _shown]; }
    Picture &clean() { return _clean; }
    ///@}
    /** Shows the one that was hidden, and hides the other (0069:1e76). */
    void flip() { _shown = 1 - _shown; }

    /** Calls `draw` with each of the three. */
    template<typename Draw>
    void onAll(Draw draw) {
        draw(shown());
        draw(hidden());
        draw(_clean);
    }
    /** The same with each that has the status bar kept up to date, for only the one shown needs it on the CGA. */
    template<typename Draw>
    void onBars(Draw draw) {
        if (takeTurns())
            onAll(draw);
        else
            draw(shown());
    }

private:
    std::array<Picture, 2> _pages;
    Picture _clean;
    size_t _shown = 0;
};

} // namespace reluva::noid
