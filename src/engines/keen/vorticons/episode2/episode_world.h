// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/world.h"

namespace reluva::keen::vorticons::episode2 {

/** A level of episode 2. */
class EpisodeWorld : public World {
public:
    /** `game` has to outlive it. */
    EpisodeWorld(Game &game, int number);

protected:
    void addCreature(int number, int x, int y) override;
    void actOwn(Object &o) override;
    void meetOwn(Object &o, const Object &other) override;
    void keenMeets(Object &o, Object &other) override;
    void actOwnThing(Thing &thing) override { breakUp(thing); }
    bool neverSleeps(const Object &o) const override { return o.kind == Kind::kPlatform; }
    uint16_t tileLeft(int x, int y, int does) const override;
    Message message() const override;
    void loseFinds() override;

private:
    void eliteWalk(Object &o);
    void eliteJump(Object &o);
    void eliteShoot(Object &o);
    void scrubWalk(Object &o);
    void scrubFall(Object &o);
    void guardWalk(Object &o);
    void guardTurn(Object &o);
    void guardShoot(Object &o);
    void platformFly(Object &o);
    void platformWait(Object &o);
    void sparkFly(Object &o);
    void breakSpark(Object &o);
    void breakUp(Thing &thing);
    void burstTile(int x, int y, uint16_t tile);
    void setCity(bool saved);
};

} // namespace reluva::keen::vorticons::episode2
