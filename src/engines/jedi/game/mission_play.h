// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/agents.h"
#include "engines/jedi/game/cheat_codes.h"
#include "engines/jedi/game/mission_controls.h"
#include "engines/jedi/game/mission_music.h"
#include "engines/jedi/game/mission_sounds.h"
#include "engines/jedi/game/mission_view.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/menus/data_pad.h"
#include "engines/jedi/menus/menu_screen.h"
#include "engines/jedi/world/mission.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * A mission on the screen, by the player's keys and mouse, with its sounds,
 * its music, its messages and the menu
 * (docs/engines/jedi/games/darkforces/systems/moving.md).
 */
class MissionPlay : private MissionHost {
public:
    /** What came of it. */
    enum class Outcome { kDone, kDied, kGivenUp, kLeft, kOther };

    /**
     * What it's given has to outlive it, but for `bindings`, the launcher's settings for the game. Without
     * a mixer its sounds aren't heard.
     */
    MissionPlay(System &system, const GameFiles &files, MenuScreen &screen, audio::Mixer *mixer,
                audio::ImusePlayer &musicPlayer, PlayerFiles &player, Cheats &cheats,
                const std::map<std::string, std::string> &bindings = {});

    /**
     * Plays a level till the player is done with it. Fails if it can't be read.
     * @param number The mission's, from 1, for its music.
     * @param carried What they start with, and after it what they have then.
     */
    Error run(const std::string &level, int number, Difficulty difficulty, Belongings &carried, Outcome &outcome);
    /** After Outcome::kOther, the number of the mission to go to. */
    int other() const { return _other; }

private:
    int playSound(const std::string &sound) override { return _sounds.play(sound); }
    int playLoop(const std::string &sound) override { return _sounds.play(sound, true); }
    int playSoundAt(const std::string &sound, const Vector3 &place, bool loops) override {
        return _sounds.playAt(sound, place, loops);
    }
    void stopSound(int number) override { _sounds.stop(number); }
    void moveSound(int number, const Vector3 &place, Fixed part) override { _sounds.move(number, place, part); }
    void showMessage(int number) override { _view.words().show(number, _clock); }
    void setMood(MissionMood mood) override { _music->setMood(mood); }

    Outcome play(Mission &mission);
    /** Has the mission run for some ticks, up to `_clock`. */
    void runFrame(Mission &mission, int ticks);
    /** Has the mission go by the settings. */
    void applySettings(Mission &mission);
    void keepSettings();
    void takeScreen();
    /** Does a control that isn't held (0x120b2), but for the menu and the PDA. */
    void obey(Control control, Mission &mission);
    /** Does what a cheat says; where the mission ends by it, `_cheated` says how (0x12138). */
    void cheat(Cheat cheat, Mission &mission);
    /** Makes the picture smaller, or larger, by some steps. */
    void resize(int by);
    /** Turns one over, and says how it is now. */
    void turnOver(bool &setting, int onMessage, int offMessage);
    /** Stops the mission's sounds and music, and gives the mouse and the colours to the menus. */
    void beginMenu();
    void endMenu();
    void openDataPad(Mission &mission);
    /** The menu over the mission, which stands still. @return Whether it goes on; else, `outcome` says why not. */
    bool askMenu(Mission &mission, Outcome &outcome);

    System &_system;
    const GameFiles &_files;
    MenuScreen &_screen;
    audio::ImusePlayer &_musicPlayer;
    PlayerFiles &_player;
    Cheats &_cheats;
    MissionControls _controls;
    CheatCodes _codes;
    std::optional<Outcome> _cheated;
    int _other = 0;
    MissionSounds _sounds;
    std::optional<MissionMusic> _music; // while a mission runs
    MissionView _view;
    DataPadPictures _dataPad;
    bool _isSmooth;      // whether there are more pictures than frames
    uint32_t _clock = 0; // of the frame being made
    bool _changedSettings = false;
};

} // namespace reluva::jedi
