// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The bar along the bottom of the screen (docs/engines/noid/systems/screens.md).

#pragma once

#include "engines/noid/formats/picture.h"

namespace reluva::noid {

struct GameData;

/** What the status bar tells, as a game starts (0069:0359). */
struct Status {
    int score = 0;
    int lives = 5; ///< Pizzas. The bar shows those left after this one, up to 4.
    int avoiders = 5;
    int keys = 0;
    int minutes = 30;
    int seconds = 0;
};

/** Draws the bar, all but the score. */
void drawStatusBar(Picture &screen, const GameData &data, const Status &status);
/** Parts of it by themselves, over the ones before: the score, the pizzas, Noid Avoiders and keys, and the time. */
///@{
void drawScore(Picture &screen, const GameData &data, const Status &status);
void drawPossessions(Picture &screen, const GameData &data, const Status &status);
void drawTime(Picture &screen, const GameData &data, const Status &status);
///@}

} // namespace reluva::noid
