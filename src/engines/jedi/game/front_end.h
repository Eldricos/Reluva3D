// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/lists.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/game/mission_play.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/menus/menu_screen.h"

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * The game around its missions: the opening, the agents, and each mission's
 * cut scenes and briefing (docs/engines/jedi/games/darkforces/systems/menus.md).
 */
class FrontEnd {
public:
    /** What it's given has to outlive it. Without a mixer the missions' sounds aren't heard. */
    FrontEnd(System &system, const GameFiles &files, CutScenes &scenes, PlayerFiles &player, audio::Mixer *mixer,
             std::map<std::string, std::string> bindings = {});

    /** Reads the lists and the menus' pictures. */
    Error open();
    /** Plays until the player leaves. @param resumed The agent, by their place, to begin with at once, if any. */
    void run(std::optional<size_t> resumed = std::nullopt);

private:
    // What came of an agent's missions.
    enum class Outcome { kBackToAgents, kLeft };

    /** From the one they're at, one after another. */
    Outcome playMissions(Agent &agent);
    /** The one they're at, or go to by a cheat. */
    MissionPlay::Outcome playMission(Agent &agent, Belongings &carried);
    bool brief(Agent &agent);
    bool playScene(int number);
    void keep(const Error &err);

    System &_system;
    const GameFiles &_files;
    CutScenes &_scenes;
    PlayerFiles &_player;
    audio::Mixer *_mixer;
    std::map<std::string, std::string> _bindings; // the launcher's settings for the game
    MenuScreen _screen;
    Cheats _cheats;
    int _highestWeapon = 0; // of all agents since the program started, as in the game
    std::vector<LevelEntry> _missions;
    std::vector<Briefing> _briefings;
};

} // namespace reluva::jedi
