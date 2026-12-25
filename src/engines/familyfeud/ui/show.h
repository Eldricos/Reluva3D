// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/ui/stage.h"

#include <functional>

namespace reluva::familyfeud {

/**
 * Family Feud as it's seen and heard: the credits, the title, and one game
 * after another, till the player leaves.
 */
class Show {
public:
    /**
     * `host`, `data` and `records` have to outlive it.
     * @param asked Called when `records.asked` has changed, for it to be written.
     */
    Show(Host &host, const GameData &data, const ShowOptions &options, Records &records, std::function<void()> asked);

    /** Fails if there are no questions to ask. */
    Error run();

private:
    void credits();
    void title();
    void play(Game &game);

    Stage _stage;
    Host &_host;
    const GameData &_data;
    Records &_records;
    const std::function<void()> _asked;
    Random _random;
};

} // namespace reluva::familyfeud
