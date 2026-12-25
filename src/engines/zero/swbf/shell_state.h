// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the shell's functions for the scripts share: shell_*.cpp each add
// some of them.

#pragma once

#include "common/events.h"
#include "engines/zero/interface/screens.h"
#include "engines/zero/media/film_player.h"
#include "engines/zero/media/sound_player.h"
#include "engines/zero/script/host.h"
#include "engines/zero/swbf/profile.h"

#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero::swbf {

/** An error that the menus show with a button to close it, and stay where they are. */
constexpr int kNoticeError = 4;

/** A map to play, as the menus chose it. */
struct Mission {
    std::string map;                  ///< Its script's name: "nab1c".
    int side = 1;                     ///< The player's.
    std::array<std::string, 2> teams; ///< Their names' keys, if not the map's own.
};

/** What the screens in a battle ask of it, and show of it. */
struct ShellBattle {
    /** How one of the soldiers has done (CharacterRecord has what each number is). */
    struct Row {
        /** What they had the longest, or whom they met the most; without a name if nothing or nobody. */
        struct Most {
            std::u16string name;
            int count = 0; ///< Times, or seconds.
        };
        std::u16string name;
        int team = 0;
        bool player = false;
        int kills = 0;
        int deaths = 0;
        int captures = 0;
        int teamKills = 0;
        int headShots = 0;
        int vehicles = 0;
        int weakKills = 0;
        int bestStreak = 0;
        int bestSpree = 0;
        int escapes = 0;
        int longestLife = 0; ///< Seconds.
        int longestStay = 0; ///< Seconds.
        Most unit{};
        Most weapon{};
        Most vehicle{};
        Most nemesis{};
        Most bait{};
    };
    /** Whether there is one: the screens are the menus' otherwise. */
    bool on = false;
    /** What the player asked for, until it's done. */
    ///@{
    bool resuming = false;
    bool dying = false;
    bool restarting = false;
    bool leaving = false;
    ///@}
    std::vector<Row> rows;
    std::array<std::string, 2> icons;       ///< The sides' models,
    std::array<InterfaceColor, 2> colors{}; ///< and colours,
    std::array<int, 2> left{};              ///< and reinforcements.
};

/** The menus' state behind the scripts. */
struct ShellState {
    /** From the folder the scripts' file names are below, and the player's own. */
    ShellState(std::filesystem::path dataPath, const std::filesystem::path &savePath)
        : data(std::move(dataPath)), profiles(savePath, ".profile"), conquests(savePath, ".conquest") {}

    std::filesystem::path data;
    SavedFiles profiles;
    SavedFiles conquests; ///< Saved games of the galactic conquest.

    std::map<uint32_t, std::string> texts; ///< The game's texts, UTF-8, by hashed key.
    std::string language;

    std::array<Profile, 2> players;
    int profile = 0;     ///< Which of them the options are of.
    int controlMode = 0; ///< Whose controls are being set: Profile::keys.
    Profile marked;      ///< One to go back to.
    bool splitScreen = false;
    int side = 1;                            ///< The player's in the first mission.
    std::vector<std::function<void()>> soon; ///< What's to be done once the scripts are back.

    std::vector<Mission> missions;
    std::array<std::string, 2> teamNames;
    std::string filmBus; ///< The films' sound goes through it.
    bool randomOrder = false;
    bool entering = false; ///< The missions are to be played.
    int quitPlayer = 1;    ///< Whose the game is that's being left.
    bool quitting = false;
    bool legalShown = false;
    bool cursor = false;

    ScriptValue conquest; ///< The galactic conquest's state, kept over a battle.
    ScriptValue campaign; ///< Where a campaign was, the same.
    std::string conquestName;
    ScriptValue conquestPlayers; ///< And which side each player there is.
    int lastWinner = -1;         ///< The team that won the last battle; -1 when that doesn't count.
    /** What the missions are played by. */
    ///@{
    bool conquestRules = false;
    bool historicalRules = false; ///< A campaign's.
    bool canSwitchSides = true;
    std::array<uint8_t, 2> bonuses{}; ///< The sides', from their planets (TeamSetup::bonuses).
    ///@}
    ShellBattle battle;

    int error = 0; ///< The last that went wrong; 0 for nothing.
    std::u16string errorText;
    int errorTold = 0; ///< The last the menus were told of.

    std::vector<ControlCode> pressed; ///< The controls held down, for setting keys.
    std::map<std::pair<int, int>, bool> lastSlot;
    std::array<int, 2> mouseMark{-1, -1};
    std::array<int, 2> pointer{};
    double seconds = 0; ///< Since it began.
    float width = 0;
    float height = 0;

    /** The player whose options they are. */
    Profile &player() { return players[size_t(profile)]; }
    /** A text by its key; the key itself without one. */
    std::u16string localize(const std::string &key) const;
    /** A text by its key, or none. */
    std::optional<std::u16string> find(const std::string &key) const;
};

/** Adds functions about texts and time. */
void addTextFunctions(ScriptHost &host, ShellState &state);
/** Adds functions about players' profiles and saved games. */
void addSaveFunctions(ScriptHost &host, ShellState &state);
/** Adds functions about a player's options. */
void addOptionFunctions(ScriptHost &host, ShellState &state);
/** Adds functions about controls. */
void addControlFunctions(ScriptHost &host, ShellState &state);
/** Adds functions about the missions chosen. */
void addMissionFunctions(ScriptHost &host, ShellState &state);
/** Adds functions the screens in a battle call (docs/engines/zero/games/swbf/systems/hud.md). */
void addBattleFunctions(ScriptHost &host, ShellState &state, InterfaceScreens &screens);
/** Adds functions about playing with others, which can't be done yet. */
void addNetworkFunctions(ScriptHost &host, ShellState &state);
/** Adds functions about sounds and films. */
void addMediaFunctions(ScriptHost &host, ShellState &state, SoundPlayer &sounds, FilmPlayer &films);

/** Adds a function that only gives back the same thing. */
void addAnswer(ScriptHost &host, const char *name, const ScriptValue &answer);
/** A key's code (common/events.h) as the game's code for it; kNoControl without one. */
ControlCode controlOfKey(uint32_t key);
/** The same of the mouse's buttons, and of its wheel turned up or down. */
///@{
ControlCode controlOfButton(MouseButton button);
ControlCode controlOfWheel(bool up);
///@}

} // namespace reluva::zero::swbf
