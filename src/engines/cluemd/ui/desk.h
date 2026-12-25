// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/ui/alert.h"
#include "engines/cluemd/ui/menu_bar.h"
#include "engines/cluemd/ui/stage.h"

#include <cstdint>
#include <functional>
#include <utility>

namespace reluva::cluemd {

/** How a wait, a screen or a turn ended. */
enum class Outcome : uint8_t {
    kGoOn,    ///< As it should: there's more to do.
    kWrong,   ///< Whose turn it is accused, wrongly.
    kSolved,  ///< They accused, rightly.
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
    /** Waits for the button to go down, doing what's chosen from the menus until then. */
    Outcome wait();
    /** Shows the screen for so many milliseconds, with the menus working. */
    Outcome hold(uint64_t ms);

    /** Says that Reluva can't do what was asked for yet. */
    void sayNotYet();

    /** What does the commands of the Play menu, in a game; none before it. */
    void setPlay(std::function<Outcome(Command)> play) { _play = std::move(play); }

private:
    /** Opens the menu a release at the pointer is on, if any, and does what's chosen. */
    Outcome released();
    Outcome choose(Command command);
    Outcome showAbout();

    Stage &_stage;
    const GameData &_data;
    MenuBar _menus;
    std::function<Outcome(Command)> _play;
};

} // namespace reluva::cluemd
