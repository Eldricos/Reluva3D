// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/loner.h"

namespace reluva::jedi {

/** A Dark Trooper of the first phase, with a sword, that throws shots back (0x3be2c). */
class SwordTrooper : public Hunter {
public:
    SwordTrooper(Stage &stage, const Arms &arms, int number);

    std::optional<int> heed(const Notice &notice) override;

protected:
    Task act() override;
    Task suffer() override;

private:
    enum State : int { kChasing = 1, kDodging, kSlashing, kDying, kSearching };

    Task sleep();
    Task chase();
    Task dodge();
    Task slash();
    Task search();
    Task throwBack();
    /** Stops for an action, in which harm is all that anything does to it. */
    Task holdStill(int action);

    int _reflecting = 0; // the sound's number
};

/** One of the second or the third phase, which flies, with rockets and a plasma cannon (0x3d804, 0x3f5b4). */
class FlyingTrooper : public Hunter {
public:
    /** What makes the two different. */
    struct Nature {
        Fixed health;
        Fixed speed;
        Fixed flightSpeed;
        /** Its actions. */
        ///@{
        int sleeps;
        int flinches;
        ///@}
        /** Frames of the flight: rising up to the first, on in the second, and coming down in the third. */
        ///@{
        int lastRising;
        int flying;
        int landing;
        ///@}
        bool hasSeekers;
        const char *alert;
        const char *pain;
        const char *death;
    };
    static const Nature kSecondPhase;
    static const Nature kThirdPhase;

    FlyingTrooper(Stage &stage, const Arms &arms, int number, const Nature &nature);

protected:
    Task act() override;
    Task suffer() override;

private:
    enum State : int { kAttacking = 1, kStrafing, kFiringRockets, kFiringPlasma, kDying, kSearching };

    Task sleep();
    Task attack();
    Task strafe();
    Task fireRockets();
    Task fireSeekers();
    Task firePlasma();
    Task search();
    Task die();
    void stand();
    void beginFlight(int first, int last, bool isOnce);
    Task takeOff();
    Task land();
    /** One of its two ways to fire. */
    void chooseWeapon();
    bool isInRange() const;
    Shots::Flying &fire(int kind, Fixed muzzle);
    /** Leaves what it carried. */
    void dropItems();

    const Nature &_nature;
    int _engine = 0; // the sound's number
};

} // namespace reluva::jedi
