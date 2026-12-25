// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/noid/formats/picture.h"

#include <array>
#include <cstddef>

namespace reluva::noid {

/**
 * The game's screens in the EGA's memory: two, one of which is shown while
 * the other is drawn on, and a clean one of the floor without anybody
 * (03be:0782). What is only drawn on one of the two flickers, as a ringing
 * phone does.
 */
class Screens {
public:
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

private:
    std::array<Picture, 2> _pages = {Picture::blank(kScreenW, kScreenH), Picture::blank(kScreenW, kScreenH)};
    Picture _clean = Picture::blank(kScreenW, kScreenH);
    size_t _shown = 0;
};

} // namespace reluva::noid
