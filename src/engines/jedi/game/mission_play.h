// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/agents.h"
#include "engines/jedi/game/mission_controls.h"
#include "engines/jedi/game/mission_sounds.h"
#include "engines/jedi/game/mission_view.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/menus/data_pad.h"
#include "engines/jedi/menus/menu_screen.h"
#include "engines/jedi/world/mission.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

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

    /**
     * Plays a level till the player is done with it. Fails if it can't be read.
     * @param carried What they start with, and after it what they have then.
     */
    Error run(const std::string &level, Difficulty difficulty, Belongings &carried, Outcome &outcome);

private:
    int playSound(const std::string &sound) override { return _sounds.play(sound); }
    int playLoop(const std::string &sound) override { return _sounds.play(sound, true); }
    int playSoundAt(const std::string &sound, const Vector3 &place, bool loops) override {
        return _sounds.playAt(sound, place, loops);
    }
    void stopSound(int number) override { _sounds.stop(number); }
    void moveSound(int number, const Vector3 &place) override { _sounds.move(number, place); }
    void showMessage(int number) override { _view.words().show(number, _clock); }

    Outcome play(Mission &mission);
    /** Has the mission go by the settings. */
    void applySettings(Mission &mission);
    void keepSettings();
    void takeScreen();
    /** What a key does that isn't held (0x120b2). */
    void obey(const Event &event, Mission &mission);
    /** The same for those with Alt. */
    void obeyWithAlt(uint32_t key, Mission &mission);
    /** Turns one over, and says how it is now. */
    void turnOver(bool &setting, int onMessage, int offMessage);
    /** Stops the mission's sounds and gives the mouse and the colours to the menus. */
    void beginMenu();
    void endMenu();
    void openDataPad(Mission &mission);
    /** The menu over the mission, which stands still. @return Whether it goes on; else, `outcome` says why not. */
    bool askMenu(Mission &mission, Outcome &outcome);

    System &_system;
    const GameFiles &_files;
    MenuScreen &_screen;
    PlayerFiles &_player;
    MissionControls _controls;
    MissionSounds _sounds;
    MissionView _view;
    DataPadPictures _dataPad;
    uint32_t _clock = 0; // of the frame being made
    bool _changedSettings = false;
};

} // namespace reluva::jedi
