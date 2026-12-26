// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/loner.h"

namespace reluva::jedi {

/** Boba Fett, who flies about the player with a jet on his back (0x37dd8). */
class BobaFett : public Hunter {
public:
    BobaFett(Stage &stage, const Arms &arms, int number);

protected:
    Task act() override;
    Task suffer() override;

private:
    enum State : int { kAttacking = 1, kDying, kSearching };

    /** What he does in an attack: at first a time of one, and then more of it. */
    enum class Way { kDash, kAbove, kAround, kChoose };
    struct Attack {
        Way way = Way::kChoose;
        bool isNew = true;
        uint32_t until = 0;
        uint32_t nextFlip = 0;
        Fixed side = 0; // how hard he goes to the right
        Fixed height = 0;
        uint32_t nextHeight = 0;
        uint32_t nextShot = 0;
        uint32_t nextClose = 0;
    };

    Task sleep();
    Task attack();
    Task search();
    void follow(Attack &attack, int angle);
    void dash(int angle);
    void shoot(Attack &attack, int angle);
    void chooseHeight(Attack &attack);

    /** Flies towards his target for a frame, as high as there's room for on the way (0x38bc0). */
    void fly();
    void turnTo(int angle);
    /** Works out how hard the jet pushes, to be as high as his target (0x2572c). */
    void setThrust();
    void push();
    Shots::Flying &fire(int angle);

    Vector3 _target;
    int _tilt = 0;          // of the jet, forwards
    Fixed _mostTilt = kOne; // as a part of the most there is
    Fixed _thrust = 0;
    Fixed _sideways = 0;
    int _engine = 0; // the sounds' numbers
};

} // namespace reluva::jedi
