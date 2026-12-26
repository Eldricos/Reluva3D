// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5 as they stand, whichever part of them is running.

#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/graphics.h"
#include "engines/keen/galaxy/progress.h"
#include "engines/keen/galaxy/random.h"
#include "engines/keen/galaxy/saves.h"
#include "engines/keen/galaxy/scores.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace reluva::keen::galaxy {

class ControlPanel;

/** What the player chose in the control panel, besides keys and sound. */
struct Options {
    bool scoreBox = true;
    bool twoButtons = false; ///< Both buttons together shoot.
    // Of no use here: they're only kept.
    bool smooth = false;
    bool svga = false;
};

/** What the player asked for in the control panel, until it's done. */
struct Request {
    Difficulty newGame = Difficulty::kNone;
    std::optional<SavedGame> load;
    bool toTitle = false;
    std::optional<int> record; ///< The level to record a demo in.

    /** Whether one is to be played. */
    bool isGame() const { return newGame != Difficulty::kNone || load.has_value(); }
};

/** A demo as it plays. */
struct DemoPlayer {
    const Demo *demo = nullptr; ///< None if none plays.
    size_t next = 0;
    int steps = 0;
    bool over = false;
    uint8_t keys = 0; ///< The last held.

    /** What's held in the next step. */
    uint8_t held();
};

/** The game. */
struct Game {
    /**
     * @param gameDir   The game's folder.
     * @param gameSaves Where Reluva keeps its files; empty to keep none.
     */
    Game(const Data &gameData, Console &gameConsole, std::filesystem::path gameDir = {},
         std::filesystem::path gameSaves = {});
    ~Game();
    Game(const Game &) = delete;
    Game &operator=(const Game &) = delete;

    /** Whether there's a level of a number; they have gaps. */
    bool hasLevel(int number) const;
    /** A level by its number, which it has. */
    const Map &map(int number) const;
    /** A picture of what moves, by its chunk. */
    const Sprite &sprite(int picture) const { return data.graphics.sprites[size_t(picture - firstSprite)]; }

    /** The words of a text of the file's, by its chunk. */
    const Extra *extra(size_t chunk) const;
    /** Plays a demo of the file's, to its end or until a key's pressed; how it ended. */
    Leaving playDemo(int number);

    /** Where the random numbers of a level start, if not by the clock. */
    std::optional<uint8_t> seed;
    /** Whether a demo is played or recorded, so that every step is alike. */
    bool isDemo() const { return demo.demo || recording; }
    /** Starts the random numbers of a level: the same ones each time in a demo. */
    void startRandom();

    /** The words at a place in the program's data. */
    std::string words(uint16_t at) const { return data.program.text(at); }

    const Data &data;
    const Episode &episode;
    const std::filesystem::path dir;
    const std::filesystem::path saves;
    Console &console;
    Random random;
    Page page;
    int firstSprite; ///< Its chunk.
    Progress progress;
    DemoPlayer demo;
    std::optional<Demo> recording; ///< The demo being recorded.
    bool god = false;              ///< A cheat: nothing hurts him.
    bool cheats = false;           ///< F10 with other keys does things.
    bool slow = false;             ///< A cheat.
    int extraFrames = 0;           ///< A cheat: how many pictures of the monitor's each step takes longer.
    Options options;
    Request request;
    Scores scores;
    bool showsScores = false; ///< They're written over the level.
    int lastDone = -1;        ///< The level whose flag flies to its place on the map.
    size_t helpLine = 0;      ///< The one last chosen in the help's menu.
    std::unique_ptr<ControlPanel> panel;
    World *world = nullptr; ///< The level being played, if there is one.
};

} // namespace reluva::keen::galaxy
