// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/render/canvas.h"

#include <string>
#include <string_view>
#include <vector>

// The game's alerts: a box over the screen with a few lines and a button or
// two, written as "[icon][line|line][button|button]"
// (docs/engines/cluemd/systems/interface.md).

namespace reluva::cluemd {

class Stage;

/** An alert, laid out. */
struct Alert {
    struct Button {
        std::string text;
        Cells cells;
    };
    std::vector<std::string> lines;
    std::vector<Button> buttons;
    Cells box; ///< Inside its frame.

    /** Reads one as the game writes it; whatever is missing is left empty. */
    explicit Alert(std::string_view written);

    void draw(Canvas &canvas) const;
    /** The number of the button at a pixel, from 1; 0 if none is. */
    int buttonAt(Point pixel) const;
};

/**
 * Shows an alert until it's answered, then the screen as it was: a button's
 * number from 1, which Enter makes 1, or 0 for Escape or on leaving. If the
 * stage has someone to answer for the player, nothing is shown.
 */
int ask(Stage &stage, std::string_view written);

} // namespace reluva::cluemd
