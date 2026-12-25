// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What every part of episodes 1 to 3 works with.

#include "engines/keen/vorticons/console.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/objects.h"
#include "engines/keen/vorticons/page.h"
#include "engines/keen/vorticons/progress.h"
#include "engines/keen/vorticons/random.h"
#include "engines/keen/vorticons/scene.h"
#include "engines/keen/vorticons/scores.h"
#include "engines/keen/vorticons/windows.h"

#include <cstdint>
#include <filesystem>

namespace reluva::keen::vorticons {

class World;

/** The game as it stands, whichever part of it is running. */
struct Game {
    /** @param savePath May be empty: then nothing is kept. */
    Game(const Data &gameData, Console &gameConsole, const Random &start, std::filesystem::path gamePath,
         std::filesystem::path savePath)
        : data(gameData), episode(episodeOf(gameData.episode)), console(gameConsole), random(start),
          dir(std::move(gamePath)), saves(std::move(savePath)), scene(gameData.graphics, gameData.program.tiles()),
          windows(gameData.graphics.glyphs, page, gameConsole) {}

    /** A level by its number; an empty one if there's none. */
    const Level &level(int number) const;
    /** A new player's progress. */
    void startNew();
    /** A picture that has the monitor to itself, by its name. */
    void showScreen(const std::string &name);
    /** Waits for the next step, as Console::step(), which begins with nothing but tiles in the scene. */
    int step();

    const Data &data;
    const Episode &episode;
    Console &console;
    Random random;
    std::filesystem::path dir;   ///< The game's own, which is only read.
    std::filesystem::path saves; ///< The folder for everything it writes.

    /** How long the title's and the map's tiles that move take for a picture, as Scene::draw has it. */
    static constexpr int kTilePace = 3;

    Page page;
    Scene scene;
    Windows windows;

    Progress progress;
    /** What a level leaves behind for the next, which starts with it. */
    ///@{
    Object keen;
    Controls lastControls;
    ///@}
    const World *world = nullptr; ///< The level being played, if there is one, for a record of what happens.
    int32_t lastExtraLife = 0;    ///< The score at which there was one.
    bool god = false;             ///< Nothing kills Keen.
    int16_t ankh = 0;             ///< The ticks left for which nothing kills him either, in episode 3.
    bool toTitle = false;         ///< The player has asked to leave for the title.
};

} // namespace reluva::keen::vorticons
