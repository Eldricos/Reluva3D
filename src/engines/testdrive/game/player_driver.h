// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A stage as it's played, by the player or as the demonstration. See
// docs/engines/testdrive/systems/driving.md.

#include "common/types.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/driving_keys.h"
#include "engines/testdrive/game/driving_screen.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game/player_input.h"
#include "engines/testdrive/game_data.h"

#include <cstdint>

namespace reluva::testdrive {

/** Drives the stages by what the player does. */
class PlayerDriver : public StageDriver {
public:
    /**
     * `display` and `data` have to outlive this.
     * @param isSmooth The road is drawn at every tick, and not only at the steps.
     */
    PlayerDriver(Display &display, const GameData &data, bool isSmooth = false);

    Error drive(const StageStart &start, StageEnd &end) override;

    const DrivingState &state() const { return _driving.state(); }

private:
    StageEnd::Way driveOn();
    /** After a wreck. False if there are no cars left, or the game's been closed. */
    bool changeCar();
    void show();
    bool waitForTick();
    bool waitForStep();
    bool waitForKey();
    void takeInput(const Input &input);
    Controls controls();
    void setPaused(bool isPaused);

    Display &_display;
    const GameData &_data;
    Driving _driving;
    DrivingScreen _screen;
    DrivingKeys _keys;
    bool _isPaused = false;
    bool _isKeyTyped = false; ///< Since waitForKey last asked.
};

} // namespace reluva::testdrive
