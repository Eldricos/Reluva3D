// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/lists.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/menus/menu_screen.h"

#include <cstddef>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * The game around its missions: the opening, the agents, and each mission's
 * cut scene and briefing (docs/engines/jedi/games/darkforces/systems/menus.md).
 * The missions themselves can't be played yet, only seen from where they start.
 */
class FrontEnd {
public:
    /** What it's given has to outlive it. */
    FrontEnd(System &system, const GameFiles &files, CutScenes &scenes, PlayerFiles &player);

    /** Reads the lists and the menus' pictures. */
    Error open();
    /** Plays until the player leaves. */
    void run();

private:
    // What came of a mission.
    enum class Outcome { kBackToAgents, kLeft };

    Outcome playMission(Agent &agent);
    bool brief(Agent &agent);
    Outcome inMission(const Agent &agent);
    bool playScene(int number);
    void keep(const Error &err);

    System &_system;
    const GameFiles &_files;
    CutScenes &_scenes;
    PlayerFiles &_player;
    MenuScreen _screen;
    std::vector<LevelEntry> _missions;
    std::vector<Briefing> _briefings;
};

} // namespace reluva::jedi
