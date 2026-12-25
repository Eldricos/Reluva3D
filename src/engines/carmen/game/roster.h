// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game/agency.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/ui/windows.h"

#include <cstddef>
#include <string>

namespace reluva::carmen {

/** The window with all of Acme's agents, a page at a time, where they can be let go. */
class RosterWindow {
public:
    RosterWindow(Screen &screen, Sounds &sounds, Windows &windows, Agency &agency);

    /** Shows it till the player is done with it. */
    void run();

private:
    void draw();
    void drawRow(int row, const Agent &agent);
    void showEmpty();
    /** Does what a key or a click asks for, and gives whether the window stays. */
    bool answer(Input input);
    void click();
    void press(int button);
    void turn(int by);
    void dismiss();
    void choose(int row);

    /** How many agents this page shows. */
    int rows() const;
    int pages() const;
    size_t place() const;

    Screen &_screen;
    Sounds &_sounds;
    Windows &_windows;
    Agency &_agency;
    int _page = 0;
    int _row = 0;
    int _button; // the one the pointer goes on from
    bool _done = false;
};

} // namespace reluva::carmen
