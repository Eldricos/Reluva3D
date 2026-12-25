// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/record_files.h"
#include "engines/familyfeud/ui/stage.h"

#include <cstddef>
#include <optional>

namespace reluva::familyfeud {

/**
 * What follows the fourth round: who goes on, Fast Money or the computer's
 * excuse, what's won, and the champions, written to their file
 * (docs/engines/familyfeud/systems/screens.md).
 */
class Ending {
public:
    /** All of them have to outlive it, and `game`'s rounds have to be over. */
    Ending(Stage &stage, Game &game, Records &records, const RecordFiles &files)
        : _stage(stage), _screen(stage.screen), _game(game), _records(records), _files(files) {}

    /**
     * Plays the game to its end, or till the player leaves.
     * Fails if there are no questions to ask.
     */
    Error play();
    /** Whether the player then wanted another. */
    bool another() const { return _another; }

private:
    void sayWhoGoesOn();
    void excuse();
    void showTotal();
    void showChampions(std::optional<size_t> winner);

    Stage &_stage;
    Screen &_screen;
    Game &_game;
    Records &_records;
    const RecordFiles &_files;
    bool _another = false;
};

} // namespace reluva::familyfeud
