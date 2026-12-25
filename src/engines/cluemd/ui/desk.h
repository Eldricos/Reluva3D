// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/game/save_files.h"
#include "engines/cluemd/game/saved_game.h"
#include "engines/cluemd/ui/alert.h"
#include "engines/cluemd/ui/menu_bar.h"
#include "engines/cluemd/ui/stage.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace reluva::cluemd {

/** How a wait, a screen or a turn ended. */
enum class Outcome : uint8_t {
    kGoOn,    ///< As it should: there's more to do.
    kWrong,   ///< Whose turn it is accused, wrongly.
    kSolved,  ///< They accused, rightly.
    kNewGame, ///< The player wants to start again, from the choice of players.
    kLoaded,  ///< They want to go on with a saved game: Desk::takeLoaded.
    kLeave,   ///< The player wants to stop.
};

/** What's at hand on every screen: the menus, and what they do. */
class Desk {
public:
    /** Both have to outlive it. `saves` is the folder for saved games, which may not be there yet. */
    Desk(Stage &stage, const GameData &data, std::filesystem::path saves = {});

    Stage &stage() { return _stage; }
    MenuBar &menus() { return _menus; }
    const GameData &data() const { return _data; }

    /** Clears the screen, but for the menus. */
    void clear();
    /** Waits for the button to go down, doing what's chosen from the menus until then. */
    Outcome wait();
    /** Shows the screen for so many milliseconds, with the menus working. */
    Outcome hold(uint64_t ms);

    /** What does the commands of the Play menu, in a game; none before it. */
    void setPlay(std::function<Outcome(Command)> play) { _play = std::move(play); }
    /** What fills in the game to be saved, but for what's ticked in the menus. */
    void setState(std::function<void(SavedGame &)> state) { _state = std::move(state); }

    /** Writes the history of the game, or of the last one if none is on, as a text file, and says where. */
    void printGame();
    /** Keeps a match that's over, or left, for printing. */
    void keepLast(Match match) { _last = std::move(match); }

    /** Loads a saved game, with what it had ticked: kLoaded comes of it if a menu asked. */
    Error load(const std::string &name);
    /** The game loaded last. */
    SavedGame takeLoaded() { return std::move(_loaded); }

private:
    /** Opens the menu a release is on, if any, and does what's chosen; or what a command says. */
    Outcome heard(const Input &input);
    Outcome choose(Command command);
    Outcome showAbout();
    void askToSave();
    Outcome askToLoad();
    void print(const std::string &name, const std::string &text);

    Stage &_stage;
    const GameData &_data;
    MenuBar _menus;
    std::function<Outcome(Command)> _play;
    std::function<void(SavedGame &)> _state;
    std::filesystem::path _saves;
    std::string _saveName = kFirstSaveName;
    SavedGame _loaded;
    std::optional<Match> _last;
};

} // namespace reluva::cluemd
