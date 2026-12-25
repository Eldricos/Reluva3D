// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A drive as it's played: its window, its clock and its keys. See
// docs/engines/testdrive/systems/driving.md.

#include "common/system.h"
#include "common/types.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/driving_keys.h"
#include "engines/testdrive/game/driving_screen.h"
#include "engines/testdrive/game_data.h"

#include <cstddef>
#include <cstdint>

namespace reluva::testdrive {

/** The five stages in one car, one after another. */
class Journey {
public:
    /** `system` and `data` have to outlive this. `car` is one of GameData::cars. */
    Journey(System &system, const GameData &data, size_t car);

    /** Until the last stage's end, the last car's, or the player leaves. Fails if there's something it can't draw. */
    Error run();

    const DrivingState &state() const { return _driving.state(); }

private:
    /** How a stage, or a wait for a key, ended. */
    enum class End : uint8_t { kDone, kOver };

    End drive();
    End changeCar();
    void show();
    End waitForTick();
    End waitForStep();
    End waitForKey();
    End waitWhilePaused();
    bool takeEvents();
    void takeKey(uint32_t key);

    System &_system;
    const GameData &_data;
    size_t _car;
    Driving _driving;
    DrivingScreen _screen;
    DrivingKeys _keys;
    uint64_t _nextTick = 0; ///< When it is, by the system's clock.
    bool _isPaused = false;
    bool _isKeyTyped = false; ///< Since waitForKey last asked.
    Surface _picture;
};

} // namespace reluva::testdrive
