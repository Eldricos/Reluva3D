// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/players.h"
#include "engines/cluemd/ui/desk.h"

namespace reluva::cluemd {

/** Who plays which suspect: chosen before each game, by mouse and keyboard. */
class SetupScreen {
public:
    /** Both have to outlive it; `players` starts as it's given. */
    SetupScreen(Desk &desk, Players &players) : _desk(desk), _players(players) {}

    /** Shows it until [ Start ] is pressed with enough players (kPressed), or a menu ends it. */
    Outcome run();

private:
    void draw();
    void drawPlayer(int suspect);
    void drawName(int suspect, const std::string &name);
    /** Acts on the button at the pointer: true to start the game. */
    bool press();
    void typeName(int suspect);

    Desk &_desk;
    Players &_players;
};

} // namespace reluva::cluemd
