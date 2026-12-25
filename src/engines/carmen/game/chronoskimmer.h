// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/screen.h"

#include <cstdint>
#include <string>

namespace reluva::carmen {

/** The machine that agents solve their cases with, over the whole screen. */
class Chronoskimmer {
public:
    Chronoskimmer(Screen &screen, Sounds &sounds, Chance &chance);

    /** Shows it closed, where Acme is, and opens it. @param year Today's. */
    void open(int year);

private:
    void drawPlace(Canvas &canvas, uint16_t set, const std::string &name);
    void drawYear(Canvas &canvas, int year) const;
    void drawNoHours(Canvas &canvas) const;
    void drawButtons(Canvas &canvas) const;
    void drawLamp(Canvas &canvas, int which, bool lit) const;

    /** Slides its lid off the works. */
    void slideLid(const PictureBank &panels);
    /** Slides its screen in over them. */
    void slideScreen(const PictureBank &panels);
    /** Lights four of its lamps one after another, whichever comes. */
    void blink();
    void click();

    Screen &_screen;
    Sounds &_sounds;
    Chance &_chance;
    PictureBank _parts;
};

} // namespace reluva::carmen
