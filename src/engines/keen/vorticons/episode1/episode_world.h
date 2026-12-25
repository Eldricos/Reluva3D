// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/world.h"

namespace reluva::keen::vorticons::episode1 {

/** A level of episode 1. */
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
    void touchOwnTile(int does, int x, int y) override;
    uint16_t tileLeft(int x, int y, int does) const override;
    Message message() const override;
    void loseFinds() override;

private:
    void yorpWalk(Object &o);
    void yorpLook(Object &o);
    void yorpStunned(Object &o);
    void gargWalk(Object &o);
    void gargLook(Object &o);
    void butlerWalk(Object &o);
    void butlerTurn(Object &o);
    void tankWalk(Object &o);
    void tankTurn(Object &o);
    void tankShoot(Object &o);
    void startTurn(Object &o, int speed) const;
    void iceFly(Object &o);
    void iceBitFly(Object &o);
    void throwIce(Thing &thing);
    void breakChain(Object &o);
    void dropStone(Thing &thing);
};

} // namespace reluva::keen::vorticons::episode1
