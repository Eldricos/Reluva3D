// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/record_files.h"
#include "engines/familyfeud/ui/stage.h"

namespace reluva::familyfeud {

/**
 * Family Feud as it's seen and heard: the credits, the title, and one game
 * after another, till the player wants no more or leaves.
 */
class Show {
public:
    /**
     * All but `options` have to outlive it.
     * @param files Where `records` are written each time they change.
     */
    Show(Host &host, const GameData &data, const ShowOptions &options, Records &records, const RecordFiles &files);

    /** Fails if there are no questions to ask. */
    Error run();

private:
    void credits();
    void title();
    void playRounds(Game &game);

    Stage _stage;
    Host &_host;
    const GameData &_data;
    Records &_records;
    const RecordFiles &_files;
    Random _random;
};

} // namespace reluva::familyfeud
