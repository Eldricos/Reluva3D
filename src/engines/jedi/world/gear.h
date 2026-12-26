// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/stage.h"
#include "engines/jedi/world/turns.h"

namespace reluva::jedi {

/**
 * What the player can put on, most of which runs down the battery, and the
 * shield that nothing gets through for a while
 * (docs/engines/jedi/games/darkforces/systems/fighting.md#gear).
 */
class Gear {
public:
    explicit Gear(Stage &stage) : _stage(stage), _breath(stage.clock), _shield(stage.clock) {}

    /** Puts one on or takes it off, if the player has it. */
    ///@{
    void switchHeadlight();
    void switchGoggles();
    void switchMask();
    void switchCleats();
    ///@}
    void takeOffMask();

    /** Uses up the battery for a frame (0x2e418). */
    void drain();
    /** Goes on with what takes its time. */
    void run();

    /** Lets nothing harm the player for a while (0x2a20c). */
    void protect();
    void endProtection();

private:
    Task breathe();
    Task keepShielded();
    /** Whether there's any left; the player is told if not. */
    bool hasPower();

    Stage &_stage;
    Turns _breath;
    Turns _shield;
};

} // namespace reluva::jedi
