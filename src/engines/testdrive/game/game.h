// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The whole game, from one screen to the next:
// docs/engines/testdrive/systems/screens.md.

#include "common/types.h"
#include "engines/testdrive/formats/scores.h"
#include "engines/testdrive/game/car_pages.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/gas_station.h"
#include "engines/testdrive/game/intro.h"
#include "engines/testdrive/game/score_screens.h"
#include "engines/testdrive/game_data.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::testdrive {

/** A stage to be driven. */
struct StageStart {
    size_t car = 0;
    size_t stage = 0;
    bool isDemonstration = false;
    int carsLeft = 0;
};

/** How it went. */
struct StageEnd {
    enum class Way : uint8_t { kDone, kGameOver, kLeft };
    Way way = Way::kLeft;
    int stretches = 0; ///< Of road driven.
    int steps = 0;     ///< How long it took, by Driving's steps.
    int carsLeft = 0;
};

/** Who drives the game's stages: the player, or a test's or a tool's stand-in. */
class StageDriver {
public:
    virtual ~StageDriver() = default;
    /** Drives one, and leaves its last picture on the screen. Fails if there's something it can't draw. */
    virtual Error drive(const StageStart &start, StageEnd &end) = 0;
};

/** The game, from its intro until the player leaves it. */
class Game {
public:
    /** `display`, `data` and `driver` have to outlive this. The scores are kept in `saves`, or nowhere if it's empty. */
    Game(Display &display, const GameData &data, StageDriver &driver, std::filesystem::path saves);

    /** Fails if there's something that can't be drawn. */
    Error run();

    const std::vector<Score> &scores() const { return _scores; }

    /** What a stage driven to its end brings. */
    static int pointsFor(size_t stage, int seconds);

private:
    /** What comes next. */
    enum class Next : uint8_t { kIntro, kScores, kPlay, kLeave, kNothing };

    Error load();
    Next showIntro();
    Next showScores();
    Next play(Error &error);
    Next askToLeave();
    bool chooseCar();
    DosKey askSameCar(bool &isSame);
    StageEnd::Way driveStages(Error &error);
    void darken();
    void enterScore();

    Display &_display;
    const GameData &_data;
    StageDriver &_driver;
    std::filesystem::path _saves;
    Intro _intro;
    CarPages _carPages;
    GasStation _gasStation;
    ScoreScreens _scoreScreens;

    std::vector<Score> _scores;
    size_t _car = 0;
    size_t _carLastSeen = 0;   ///< On the cars' pages.
    bool _isCarChosen = false; ///< By the player, who can keep it for the next game.
    bool _isDemonstration = false;
    int _points = 0;
    uint32_t _seed = 1; ///< The original never sets its own, so the same things are said each time (0xa90e).
};

} // namespace reluva::testdrive
