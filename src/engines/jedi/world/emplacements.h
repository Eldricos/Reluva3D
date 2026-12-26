// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/loner.h"

namespace reluva::jedi {

/** One that's fixed to its place and only turns, away from how it was put there and back again. */
class Emplacement : public LoneEnemy {
protected:
    struct Size {
        Fixed radius;
        Fixed height; // below 0 for one that hangs
    };
    Emplacement(Stage &stage, const Arms &arms, int number, Fixed health, const Size &size, int turnSpeed);

    Task suffer() override;
    virtual void beHurt() {}
    virtual int dying() const = 0;

    void turnTo(int pitch, int yaw);
    /** Goes off, and is gone. */
    void explode();

    int _homePitch;
    int _homeYaw;
};

/** A gun that turns to the player, and shoots (0x33fc4). */
class Turret : public Emplacement {
public:
    Turret(Stage &stage, const Arms &arms, int number);

protected:
    Task act() override;
    void beHurt() override;
    int dying() const override { return kExploding; }

private:
    enum State : int { kShooting = 1, kAiming, kGoingHome, kRaving, kExploding };

    Task sleep();
    Task aim();
    Task goHome();
    /** Nearly destroyed, it shoots all about. */
    Task rave();
    void aimAtPlayer();
    void shoot();
    Shots::Flying &fire();
    bool isAimed() const;
    /** Whether the player is about, however far. */
    bool isNoticing();

    uint32_t _givesUpAt = 0;
};

/** An arm that welds what's near it (0x3b184). */
class Welder : public Emplacement {
public:
    Welder(Stage &stage, const Arms &arms, int number);

protected:
    Task act() override;
    void beHurt() override;
    int dying() const override { return kDying; }

private:
    enum State : int { kWelding = 1, kGoingHome, kDying };

    Task sleep();
    Task weld();
    Task goHome();
    Task die();
    void spark();
    bool isPlayerNear();
    bool isTurned() const { return ((object().yaw ^ _drive.course().yaw) & (kFullTurn - 1)) == 0; }

    int _turning = 0; // the sounds' numbers
    int _crying = 0;
};

} // namespace reluva::jedi
