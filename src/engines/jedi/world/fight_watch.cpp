// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/fight_watch.h"

namespace reluva::jedi {

namespace {

// In clock ticks. From the cold, the fourth notice starts a fight.
constexpr uint32_t kWarmth = 0x1b4; // of each notice, and how long a fight lasts after the last
constexpr uint32_t kColdest = 0x369;
constexpr uint32_t kForgotten = 0x48d; // after which it's as cold as that

} // namespace

void FightWatch::warm(uint32_t clock) {
    // When it's hot already, that's below 0, so the same holds: it starts over.
    if (clock - _coolAt > kForgotten)
        _coolAt = clock - kColdest;
    else
        _coolAt += kWarmth;
    if (_coolAt <= clock)
        return;
    _calmsAt = clock + kWarmth;
    if (!_isFight) {
        _isFight = true;
        _host.setMood(MissionMood::kFight);
    }
}

// 0x239ae
void FightWatch::run(uint32_t clock) {
    if (!_isFight || clock < _calmsAt)
        return;
    _isFight = false;
    _host.setMood(MissionMood::kStalk);
}

} // namespace reluva::jedi
