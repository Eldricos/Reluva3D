// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/screen.h"

#include <array>

namespace reluva::carmen {

/**
 * The game's opening: its makers' three crowns, its name among the stars,
 * and the credits (docs/engines/carmen/systems/title.md).
 */
class Title {
public:
    /** Strews the stars, which stay where they are however often it's shown. */
    Title(Screen &screen, Sounds &sounds, Chance &chance);

    /** Shows it over and over, till the player does something. */
    void run();

private:
    struct Star {
        int x = 0;
        int y = 0;
        int state = 0;
    };

    Input watch();

    void crowns();
    void sparkle(const PictureBank &pictures);
    void name();
    void credits(const PictureBank &pictures);

    void twinkle();
    void glow(const PictureBank &pictures);

    Screen &_screen;
    Sounds &_sounds;
    Chance &_chance;
    std::array<Star, 500> _stars;
    int _glowAt = 0;
};

} // namespace reluva::carmen
