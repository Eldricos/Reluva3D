// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/demo.h"
#include "engines/platformer/game/world.h"

#include <cstdint>
#include <vector>

namespace reluva::platformer {

/** A tick's controls as a demo keeps them, and back. */
///@{
uint8_t demoPresses(const Controls &in);
Controls demoControls(uint8_t presses);
///@}

/** How long the engine's own demo plays, in ticks: twenty seconds. */
constexpr int kOwnDemoTicks = 20 * kTicksPerSecond;

/**
 * A demo playing on the title screen (docs/engines/platformer/systems/front-end.md#demos):
 * a recorded one's controls a tick at a time, or the engine's own player
 * running and jumping through the level. A life lost puts the player back
 * where the level was last started from, as the editor's try does, so
 * that a recording made there plays the same.
 */
class DemoPlay {
public:
    /**
     * @param world Its level, just made (and started at the demo's spot).
     * @param presses A recorded demo's, a tick each; empty for the engine's own player.
     */
    DemoPlay(World world, std::vector<uint8_t> presses);

    /** Moves it on a tick. @return false once it's over: its presses or its time run out, or the level left. */
    bool tick();
    /** The world it plays in. */
    ///@{
    const World &world() const { return _world; }
    World &world() { return _world; }
    ///@}

private:
    Controls ownControls();

    World _world;
    std::vector<uint8_t> _presses;
    bool _own;
    size_t _at = 0;
    int _jumpLeft = 0; // ticks the engine's player still holds a jump
    bool _jumped = false;
    int _shootWait = 0;
    int _lastX = 0;
    int _stuck = 0; // ticks the engine's player hasn't moved across
};

} // namespace reluva::platformer
