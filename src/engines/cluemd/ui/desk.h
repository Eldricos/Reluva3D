// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/ui/alert.h"
#include "engines/cluemd/ui/menu_bar.h"
#include "engines/cluemd/ui/stage.h"

#include <cstdint>
#include <string_view>

namespace reluva::cluemd {

/** How a wait, or a screen, ended. */
enum class Outcome : uint8_t {
    kPressed, ///< The button went down, for the screen to act on.
    kNewGame, ///< The player wants to start again, from the choice of players.
    kLeave,   ///< The player wants to stop.
};

/** What's at hand on every screen: the menus, and what they do. */
class Desk {
public:
    /** Both have to outlive it. */
    Desk(Stage &stage, const GameData &data);

    Stage &stage() { return _stage; }
    MenuBar &menus() { return _menus; }
    const GameData &data() const { return _data; }

    /** Clears the screen, but for the menus. */
    void clear();
    /** Waits for the player, doing what they choose from the menus until the screen has something to do. */
    Outcome wait();

private:
    /** Does what was chosen; kPressed if the screen goes on. */
    Outcome choose(Command command);
    Outcome showAbout();

    Stage &_stage;
    const GameData &_data;
    MenuBar _menus;
};

} // namespace reluva::cluemd
