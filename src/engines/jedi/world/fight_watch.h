// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/mission_state.h"

#include <cstdint>

namespace reluva::jedi {

/**
 * Tells when a mission becomes a fight, and when it's calm again, for its
 * music (docs/engines/jedi/games/darkforces/systems/music.md). Every enemy that
 * wakes adds to the heat, which cools as time goes by.
 */
class FightWatch {
public:
    /** The host has to outlive it. */
    explicit FightWatch(MissionHost &host) : _host(host) {}

    /** An enemy has noticed the player (0x23910). */
    void warm(uint32_t clock);
    /** One that's awake looks for the player: that only keeps a fight going (0x2398b). */
    void keepWarm(uint32_t clock) {
        if (_isFight)
            warm(clock);
    }
    /** Ends a fight whose time is over; to be called in each frame. */
    void run(uint32_t clock);

private:
    MissionHost &_host;
    bool _isFight = false;
    uint32_t _coolAt = 0;  // the clock till which it's hot; it's as hot as that is far off
    uint32_t _calmsAt = 0; // for a fight, when it ends
};

} // namespace reluva::jedi
