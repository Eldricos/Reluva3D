// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/loner.h"

#include <cstdint>

namespace reluva::jedi {

/** A little robot that dashes about once it has seen the player, and does no harm (0x3a6e4). */
class Mousebot : public Loner {
public:
    Mousebot(Stage &stage, const Arms &arms, int number);

    void think() override;
    void move() override { _drive.runLoose(); }
    std::optional<int> heed(const Notice &notice) override;

private:
    enum class State { kNew, kAsleep, kDashing, kDying };

    void startDash();
    void dash();
    void chooseWay();
    void die();

    Drive _drive;
    Fixed _health;
    State _state = State::kNew;
    uint32_t _next = 0;       // when it's to do anything
    bool _isHeld = false;     // by a cheat, which it has to look after its wait
    bool _isWoken = false;    // by being hurt
    bool _isStartled = false; // and till its next turn deaf to more
    uint32_t _seenAt = 0;
    bool _turnsRight = false;
    bool _isReversing = false;
    bool _hasCried = false; // as it dies
};

} // namespace reluva::jedi
