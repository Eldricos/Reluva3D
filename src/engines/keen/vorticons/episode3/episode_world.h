// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/episode3/words.h"
#include "engines/keen/vorticons/world.h"

namespace reluva::keen::vorticons::episode3 {

/** A level of episode 3. */
class EpisodeWorld : public World {
public:
    /** `game` has to outlive it. */
    EpisodeWorld(Game &game, int number);

protected:
    void addCreature(int number, int x, int y) override;
    void actOwn(Object &o) override;
    void meetOwn(Object &o, const Object &other) override;
    void keenMeets(Object &o, Object &other) override;
    void actOwnThing(Thing &thing) override;
    void wake(Object &o) override;
    bool neverSleeps(const Object &o) const override { return o.kind == Kind::kPlatform; }
    void touchOwnTile(int does, int x, int y) override;
    uint16_t tileLeft(int x, int y, int does) const override;
    uint16_t doorLeft(int x, int y) const override { return tileAt(x - 1, y); }
    void afterSprites() override;
    void afterStep() override;

private:
    void addThing(int number, int x, int y);

    // Creatures (episode_creatures.cpp).
    void motherWalk(Object &o);
    void motherShoot(Object &o);
    void breatheFire(const Object &o);
    void fireFly(Object &o);
    void meepWalk(Object &o);
    void meepSing(Object &o);
    void startSinging(Object &o) const;
    void waveFly(Object &o) const;
    void ninjaStand(Object &o);
    void ninjaJump(Object &o);
    void foobWalk(Object &o);
    void foobScared(Object &o);
    void foobRun(Object &o);
    void bounce(Object &o) const;
    void platformFly(Object &o);
    void platformWait(Object &o);
    void shoveKeen(Object &o, const Object &other);
    void shootCannon(Thing &cannon);

    // Mortimer and his machine (mortimer.cpp).
    void talk();
    // Gives whether the player cut it short.
    bool say(const words::Speech &speech);
    bool cutShort();
    void breakSpark(Object &o);
    void breakHeart(Object &o);
    void moveLeg(Thing &leg);
    void putLeg(int x, int y, bool there);
    void moveArm(Thing &arm);
    void putArm(int x, int y, int side, bool there);
    void holdArm(Thing &arm) const;
    void loseLegs(Thing &thing);
    void loseRest(Thing &thing);
    /** Of a row, the columns from one to another, those with something in them. */
    void burstRow(int y, int first, int last);

    static constexpr int16_t kMotherSpeed = 50;
    static constexpr int16_t kMeepSpeed = 65;
    static constexpr int16_t kFoobSpeed = 50;
    static constexpr int16_t kBallSpeed = 400;
    static constexpr int16_t kPlatformSpeed = 75;
    static constexpr int16_t kLegDownTicks = 15; // to a tile

    int _sparks = 0;      // broken so far
    bool _talked = false; // to Mortimer
};

} // namespace reluva::keen::vorticons::episode3
