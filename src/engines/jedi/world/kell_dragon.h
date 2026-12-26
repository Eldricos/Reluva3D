// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/loner.h"

namespace reluva::jedi {

/** A Kell dragon, which bites, and leaps at the player: the faster, the more it has been hurt (0x38cfc). */
class KellDragon : public Hunter {
public:
    KellDragon(Stage &stage, const Arms &arms, int number);

protected:
    Task act() override;
    Task suffer() override;

private:
    enum State : int { kChasing = 1, kRetreating, kJumping, kBiting, kDying, kSearching };

    Task sleep();
    Task chase();
    Task retreat();
    Task jump();
    Task bite();
    Task search();

    /** Goes the faster the further the player is, and the angrier and weaker it is. @param more Steps, of four. */
    void setPace(int more);
    Fixed speed() const;
    void approach();
    bool isPlayerInReach() const;

    Fixed _anger = 0; // up to 100
    int _pace = 0;
    uint32_t _asideTill = 0;
    bool _isAside = false;
    uint32_t _wasAside = 0;
};

} // namespace reluva::jedi
