// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The score table, the name that goes in it, and the credits:
// docs/engines/testdrive/systems/screens.md.

#include "common/types.h"
#include "engines/testdrive/formats/scores.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/name_entry.h"
#include "engines/testdrive/game_data.h"

#include <cstddef>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** The screens a game ends with. */
class ScoreScreens {
public:
    /** `display` and `data` have to outlive this. */
    ScoreScreens(Display &display, const GameData &data) : _display(display), _data(data) {}

    /** Finds their pictures. */
    Error load();
    /** Has the player, who drove that car, type a name. */
    std::string askName(size_t car);
    /** The best scores, and the player's `points` unless there are none, or what a demonstration has there instead. */
    DosKey showTable(const std::vector<Score> &scores, int points, bool isDemonstration);
    DosKey showCredits();

    /** A car's name in the table. */
    static std::string nameInTable(const GameData::Car &car);

private:
    void drawName(const NameEntry &name);

    Display &_display;
    const GameData &_data;
    std::vector<const Shape *> _bigLogos;
    std::vector<const Shape *> _smallLogos;
};

} // namespace reluva::testdrive
