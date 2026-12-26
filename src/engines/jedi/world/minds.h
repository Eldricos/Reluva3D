// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/actor.h"
#include "engines/jedi/world/blasts.h"
#include "engines/jedi/world/items.h"
#include "engines/jedi/world/shots.h"

#include <cstdint>

namespace reluva::jedi {

/** What the parts of actors use besides the stage. */
struct Arms {
    Animations &animations;
    Shots &shots;
    Blasts &blasts;
    Items &items;
};

/** Goes for the player, and about when they're out of sight (0x26aa0). */
class Chase : public Part {
public:
    struct Nature {
        Fixed speed = 4 * kOne;
        Fixed rise = 10 * kOne;
        int turnSpeed = 0;
        uint32_t wait = 0x123;     // before it goes elsewhere, once it has seen the player again
        Fixed distance = 3 * kOne; // from the player, that it goes to
        int spread = 0x1000;       // to either side of the way to them
    };

    Chase(Actor &actor, const Nature &nature);

    uint32_t run() override;

private:
    void goOn();
    void chooseWay();

    Nature _nature;
    bool _isGoing = false;
    uint32_t _wait = 0x2d8; // till it first loses them
    uint32_t _until = 0;
    uint32_t _isLostUntil = kNever; // till then it goes for where the player really is
    uint32_t _lastAside = 0;
};

/** Hits the player, or shoots at them (0x27144). */
class Attack : public Part {
public:
    struct Nature {
        bool hits = false; // near to
        bool shoots = true;
        bool shinesAsItHits = false;
        bool shinesAsItShoots = true;
        int shot = Shot::kRifle;
        const char *shotSound = nullptr;
        const char *hitSound = nullptr;
        uint32_t wait = 0xda;
        uint32_t waitUnseen = 0xda;
        uint32_t waitAfterHit = 0;
        uint32_t waitAfterShot = 0x123;
        Fixed spread = 30 * kOne; // of its shots; less with each
        Fixed reach = 0;          // of its hand
        Fixed nearest = 0;        // that it shoots from
        Fixed farthest = 160 * kOne;
        Fixed harm = 0;   // of its hand
        Fixed muzzle = 0; // down from its feet; 0 for just above its middle
    };

    Attack(Actor &actor, const Arms &arms, const Nature &nature);

    uint32_t run() override;
    uint32_t heed(const Notice &notice) override;
    void sleepAt(uint32_t clock) override { _asleepAt = clock; }

private:
    enum class State { kRest, kLook, kHit, kEndHit, kThrow, kEndThrow };

    uint32_t rest();
    uint32_t forgetPlayer();
    /** @return Whether it's to attack now. */
    bool look();
    void hit();
    void shoot(bool isThrown);

    Arms _arms;
    Nature _nature;
    State _state = State::kRest;
    uint32_t _wait;
    uint32_t _asleepAt;
    uint32_t _nextNarrower = 0;
};

/** Takes harm, and dies of it (0x27b60). */
class Damage : public Part {
public:
    struct Nature {
        Fixed health = 4 * kOne;
        int drops = Item::kNone;
        bool stops = true;        // when hurt
        int blast = Blast::kNone; // when dead
        const char *pain = nullptr;
        const char *death = nullptr;
    };

    Damage(Actor &actor, const Arms &arms, const Nature &nature);

    uint32_t run() override;
    uint32_t heed(const Notice &notice) override;

private:
    void suffer(Vector3 push, bool isPunched, bool isBlast);
    void die(Doing doing);
    void dropItem();
    void lieDead();
    void goOn();

    Arms _arms;
    Nature _nature;
    Fixed _health;
    int _painPlaying = 0;
};

/** Turns about, every so often, all the way or a little (0x26de4). */
class TurnAbout : public Part {
public:
    TurnAbout(Actor &actor, int turnSpeed, uint32_t wait) : Part(actor), _wait(int(wait)) {
        _course.turnSpeed = turnSpeed;
    }

    uint32_t run() override;

private:
    enum class State { kRest, kTurn, kChoose };

    int _wait;
    State _state = State::kChoose;
};

/** Flies higher and lower (0x26f08). */
class Climb : public Part {
public:
    struct Nature {
        Fixed speed = 0;
        Fixed rise = 0;
        int turnSpeed = 0;
        uint32_t wait = 0;
    };

    Climb(Actor &actor, const Nature &nature);

    uint32_t run() override;

private:
    enum class State { kRest, kClimb, kChoose };

    int _wait;
    State _state = State::kChoose;
};

/** How what lives in the sewers' water hits, and hides again (0x277ec). */
class SewerAttack : public Part {
public:
    struct Nature {
        const char *sound = nullptr;
        uint32_t wait = 0x48d;
        uint32_t waitAfterHit = 0x48d;
        Fixed reach = 0;
        Fixed harm = 0;
    };

    SewerAttack(Actor &actor, const Nature &nature);

    uint32_t run() override;
    uint32_t heed(const Notice &notice) override;
    void sleepAt(uint32_t clock) override { _asleepAt = clock; }

private:
    enum class State { kDive, kLook, kHit, kEndHit };

    Fixed distanceToPlayer() const;

    Nature _nature;
    State _state = State::kDive;
    uint32_t _wait = 0xda;
    uint32_t _asleepAt;
};

/** How it's hurt, only ever by what doesn't throw it (0x28154). */
class SewerDamage : public Part {
public:
    SewerDamage(Actor &actor, Fixed health, const char *pain, const char *death);

    uint32_t run() override;
    uint32_t heed(const Notice &notice) override;

private:
    Fixed _health;
    const char *_pain;
    const char *_death;
    int _painPlaying = 0;
};

/** Something that goes off when it has had enough (0x28464). */
class Barrel : public Part {
public:
    Barrel(Actor &actor, const Arms &arms, Fixed health);

    uint32_t run() override;
    uint32_t heed(const Notice &notice) override;

private:
    Shots::Flying &goOff();

    Arms _arms;
    Fixed _health;
};

/** Scenery that breaks (0x28714). */
class Fragile : public Part {
public:
    Fragile(Actor &actor, Fixed health);

    uint32_t run() override;
    uint32_t heed(const Notice &notice) override;

private:
    Fixed _health;
};

} // namespace reluva::jedi
