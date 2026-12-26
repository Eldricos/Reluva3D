// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The whole screen of a drive: docs/engines/testdrive/systems/road-drawing.md.

#include "common/types.h"
#include "engines/testdrive/game/canvas.h"
#include "engines/testdrive/game/dashboard.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/road_picture.h"
#include "engines/testdrive/game_data.h"

#include <cstddef>

namespace reluva::testdrive {

/** Draws a drive, step by step. What it draws depends only on the states it's given. */
class DrivingScreen {
public:
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 200;

    /**
     * `data` has to outlive this.
     * @param isSmooth The road goes on between two steps: then drawBetween has to be called there.
     */
    explicit DrivingScreen(const GameData &data, bool isSmooth = false);

    /** A stage's start, in one of GameData::cars. Fails if the car or the road lacks a picture. */
    Error start(size_t car, const DrivingState &state);
    /** After Driving::nextCar. */
    void startCar(const DrivingState &state);
    /** After a step; none can be left out. */
    void draw(const DrivingState &state);
    /** So many ticks after a step, from 1 to Driving::kTicksPerStep - 1. Does nothing if it isn't smooth. */
    void drawBetween(int ticks);
    /** The windscreen after a wreck, at each moment from 0 to Program::kCracks - 1 in turn. */
    void drawCracks(const DrivingState &state, size_t moment);
    /** What's said when there are no cars left. */
    void drawGameOver();
    /** The dealership, where the last stage ends, and then the note there. */
    ///@{
    void drawDealership();
    void drawNote();
    ///@}

    /** Colours 0 to 15 (GameData::color). */
    const Canvas &canvas() const { return _canvas; }

private:
    void drawRoad(int part);
    void showRoad();

    const bool _isSmooth;
    DrivingState _before; ///< The step before the last one.
    DrivingState _last;
    Canvas _canvas;
    RoadPicture _road;
    Dashboard _dashboard;
    const GameData &_data;
    OutlinedShape _gameOver;
    const Shape *_dealership = nullptr;
    const Shape *_note = nullptr;
};

} // namespace reluva::testdrive
