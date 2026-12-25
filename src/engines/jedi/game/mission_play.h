// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/agents.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/game/mission_controls.h"
#include "engines/jedi/game/mission_sounds.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/menus/menu_screen.h"
#include "engines/jedi/world/mission.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

/** The words at the top of the screen in a mission (TEXT.MSG). */
class MissionWords {
public:
    Error open(const GameFiles &files);
    /** Shows a message, unless one that matters more is there. @param clock In ticks. */
    void show(int number, uint32_t clock);
    /** Draws what is shown now, if anything. */
    void draw(Surface &screen, uint32_t clock);

private:
    static constexpr int kLeastPriority = 9;

    std::vector<Message> _messages;
    Font _font;
    const Message *_shown = nullptr;
    uint32_t _until = 0;
};

/**
 * A mission on the screen, by the player's keys and mouse, with its sounds,
 * its messages and the menu
 * (docs/engines/jedi/games/darkforces/systems/moving.md).
 */
class MissionPlay : private MissionHost {
public:
    /** What came of it. */
    enum class Outcome { kDone, kDied, kGivenUp, kLeft };

    /** What it's given has to outlive it. Without a mixer nothing is heard. */
    MissionPlay(System &system, const GameFiles &files, MenuScreen &screen, audio::Mixer *mixer, PlayerFiles &player);

    /** Plays a level till the player is done with it. Fails if it can't be read. */
    Error run(const std::string &level, Difficulty difficulty, Outcome &outcome);

private:
    int playSound(const std::string &sound) override { return _sounds.play(sound); }
    int playSoundAt(const std::string &sound, const Vector3 &place, bool loops) override {
        return _sounds.playAt(sound, place, loops);
    }
    void stopSound(int number) override { _sounds.stop(number); }
    void showMessage(int number) override { _words.show(number, _clock); }

    Outcome play(Mission &mission);
    void takeScreen(const Scene &scene);
    /** The menu over the mission, which stands still. @return Whether it goes on; else, `outcome` says why not. */
    bool askMenu(const Mission &mission, Outcome &outcome);

    System &_system;
    const GameFiles &_files;
    MenuScreen &_screen;
    PlayerFiles &_player;
    MissionControls _controls;
    MissionSounds _sounds;
    MissionWords _words;
    Surface _picture;
    uint32_t _clock = 0; // of the frame being made
};

} // namespace reluva::jedi
