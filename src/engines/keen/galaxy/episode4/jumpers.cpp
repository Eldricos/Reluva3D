// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 4's creatures that jump.

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/creatures.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/sound_numbers.h"

#include <array>
#include <cstdlib>

namespace reluva::keen::galaxy::episode4 {

namespace {

using galaxy::kind::kItem;
using galaxy::kind::kKeen;
using galaxy::kind::kScenery;
using galaxy::kind::kShot;

// Mad mushrooms: every third jump is a high one.

constexpr uint16_t kMushroomJumps = 0x20e4;

void mushroomJump(World &world, Object &mushroom) {
    mushroom.facingX = world.keen.x < mushroom.x ? -1 : 1;
    world.fallSlowly(mushroom);
}

void mushroomTouch(World &world, Object & /*mushroom*/, Object &other) {
    if (other.kind == kShot)
        burst(world, other);
    else if (other.kind == kKeen)
        kill(world);
}

void drawMushroom(World &world, Object &mushroom) {
    if (mushroom.ceiling)
        mushroom.speedY = 0;
    if (mushroom.ground) {
        constexpr int kHigh = 3;
        const bool high = ++mushroom.own[0] == kHigh;
        if (high)
            mushroom.own[0] = 0;
        mushroom.speedY = high ? -0x44 : -0x28;
        world.sound(high ? sound::kHighBounce : sound::kLowBounce);
    }
    world.draw(mushroom);
}

// Bounders: they jump about until Keen is on one, and then the way he leans.

constexpr uint16_t kBounderUp = 0x2f12;
constexpr uint16_t kBounderAcross = 0x2f4e;
constexpr uint16_t kBounderStunned = 0x2f8a;

void bounderTouch(World &world, Object &bounder, Object &other) {
    if (other.kind != kShot)
        return;
    stun(world, bounder, other, kBounderStunned);
    bounder.speedY = int16_t(bounder.speedY - 0x20);
}

void bounce(World &world, Object &bounder) {
    int16_t &still = bounder.own[0];
    int16_t &bounces = bounder.own[1];
    constexpr int kSpeed = 0x18;
    ++bounces;
    if (world.inView(bounder))
        world.sound(sound::kHighBounce);
    bounder.speedY = -0x32;
    if (world.carrier == &bounder) {
        bounces = 0;
        const Box &keen = world.keen.box;
        bounder.facingX = keen.left < uint16_t(bounder.box.left - 0x40)     ? -1
                          : keen.right > uint16_t(bounder.box.right + 0x40) ? 1
                                                                            : 0;
        bounder.speedX = int16_t(bounder.facingX * kSpeed);
    } else if (bounces <= 2 || still == 0) {
        still = 1;
        bounder.speedX = 0;
        bounder.facingX = 0;
        world.changeState(bounder, kBounderUp);
    } else {
        still = 0;
        const int chance = world.random();
        bounder.facingX = chance < 100 ? -1 : chance < 200 ? 1 : 0;
        bounder.speedX = int16_t(bounder.facingX * kSpeed);
    }
    world.changeState(bounder, bounder.facingX ? kBounderAcross : kBounderUp);
}

void drawBounder(World &world, Object &bounder) {
    if (bounder.ceiling)
        bounder.speedY = 0;
    if (bounder.ground)
        bounce(world, bounder);
    if (bounder.wallLeft || bounder.wallRight) {
        bounder.facingX = int16_t(-bounder.facingX);
        bounder.speedX = int16_t(-bounder.speedX);
    }
    world.draw(bounder);
}

// Licks: they jump at Keen and spit fire when they're there.

constexpr uint16_t kLickFalls = 0x3002;
constexpr uint16_t kLickLands = 0x3020;
constexpr uint16_t kLickSpits = 0x303e;
constexpr uint16_t kLickStunned = 0x312e;

void lickJump(World &world, Object &lick) {
    lick.facingX = lick.x > world.keen.x ? -1 : 1;
    const int below = int16_t(world.keen.y - lick.y);
    const int away = int16_t(world.keen.x - lick.x);
    if (below >= -0x100 && below <= 0x100 &&
        ((lick.facingX == 1 && away > -0x20 && away < 0x180) || (lick.facingX == -1 && away < 0x20 && away > -0x200))) {
        world.sound(sound::kLick);
        lick.state = kLickSpits;
        return;
    }
    const bool far = std::abs(away) > 0x300;
    lick.speedX = int16_t(lick.facingX * (far ? 0x20 : 0x10));
    lick.speedY = far ? -0x20 : -0x10;
}

void lickTouch(World &world, Object &lick, Object &other) {
    if (other.kind != kShot)
        return;
    stun(world, lick, other, kLickStunned);
    lick.speedY = int16_t(lick.speedY - 0x10);
}

void spittingLickTouch(World &world, Object &lick, Object &other) {
    if (other.kind != kKeen) {
        lickTouch(world, lick, other);
        return;
    }
    if ((lick.facingX == 1 && world.keen.x > lick.x) || (lick.facingX == -1 && world.keen.x < lick.x))
        kill(world);
}

void drawLick(World &world, Object &lick) {
    if (lick.ground)
        world.changeState(lick, kLickLands);
    world.draw(lick);
}

// Treasure eaters: they jump at what Keen would pick up, and go elsewhere once there's none about.

constexpr uint16_t kEaterStands = 0x31e2;
constexpr uint16_t kEaterVanishes = 0x321e;
constexpr uint16_t kEaterAppears = 0x3296;
constexpr uint16_t kEaterJumps = 0x330e;
constexpr uint16_t kEaterStunned = 0x3386;
constexpr uint16_t kEatenItem = 0x33c2;

// Whether a tile's behaviour makes it something to eat: a drop, or an item.
bool edible(int behaviour) {
    return behaviour == 4 || (behaviour >= 0x15 && behaviour <= 0x1c);
}

void eaterJump(World &world, Object &eater) {
    const Level &level = world.level;
    int16_t &turns = eater.own[0];
    eater.state = kEaterJumps;
    const auto jump = [&](int speedX, int speedY) {
        eater.speedX = int16_t(speedX);
        eater.speedY = int16_t(speedY);
    };
    for (const Object *o = world.keen.next; o; o = o->next)
        if (o->kind == kItem && o->activity == Activity::kAwake && o->box.right > eater.box.left &&
            o->box.left < eater.box.right && o->box.bottom < eater.box.top &&
            uint16_t(o->box.bottom + 0x300) > eater.box.top) {
            jump(0, -0x30);
            return;
        }
    for (int row = eater.tiles.top - 3; row < eater.tiles.top; ++row)
        for (int column = eater.tiles.left; column <= eater.tiles.right; ++column)
            if (edible(level.frontTile(column, row).behaviour)) {
                jump(0, -0x30);
                return;
            }
    constexpr int kTurns = 2;
    if (turns >= kTurns) {
        eater.state = kEaterVanishes;
        return;
    }
    // Somewhere to land ahead.
    for (int row = eater.tiles.bottom - 2; row < eater.tiles.bottom + 2; ++row)
        if (level.frontTile(eater.tiles.middle + eater.facingX * 4, row).top) {
            jump(eater.facingX * 0x14, -0x18);
            return;
        }
    if (++turns == kTurns) {
        world.sound(sound::kEaterVanishes);
        eater.state = kEaterVanishes;
        return;
    }
    eater.facingX = int16_t(-eater.facingX);
    jump(eater.facingX * 0x14, -0x18);
}

void eaterGo(World &world, Object &eater) {
    eater.own[0] = 0;
    for (const Object *o = world.keen.next; o; o = o->next)
        if (o->kind == kItem) {
            eater.x = uint16_t(o->x - 0x80);
            eater.y = o->y;
            world.setState(eater, kEaterAppears);
            return;
        }
    world.remove(eater);
}

void eaterTouch(World &world, Object &eater, Object &other) {
    if (other.kind == kItem) {
        other.kind = kScenery;
        other.layer = Layer::kTop;
        world.changeState(other, kEatenItem);
        world.sound(sound::kItemEaten);
    } else if (other.kind == kShot) {
        stun(world, eater, other, kEaterStunned);
        eater.speedY = int16_t(eater.speedY - 0x10);
    }
}

void eatTiles(World &world, const Object &eater) {
    const Box area = eater.tiles;
    // Where it looks falls behind once it has eaten in a row, which it leaves then (0x11d0a).
    int behind = 0;
    for (int row = area.top; row <= area.bottom; ++row)
        for (int column = area.left; column <= area.right; ++column) {
            if (!edible(Level::behaviour(world.level.frontTile(column - behind, row))))
                continue;
            world.level.change(Plane::kFront, column, row, 0);
            Object &eaten = addPassing(world, kScenery, Layer::kTop, column * kTile, row * kTile);
            eaten.clipping = Clipping::kNone;
            world.changeState(eaten, kEatenItem);
            behind += area.right - column + 1;
            break;
        }
}

void drawEater(World &world, Object &eater) {
    eatTiles(world, eater);
    if (eater.ground)
        world.changeState(eater, kEaterStands);
    if (eater.wallLeft || eater.wallRight) {
        ++eater.own[0];
        eater.facingX = int16_t(-eater.facingX);
        eater.speedX = 0;
    }
    if (eater.ground)
        eater.speedY = 0;
    world.draw(eater);
}

// Mimrocks: they only move while Keen looks the other way.

constexpr uint16_t kMimrockWaits = 0x343a;
constexpr uint16_t kMimrockWalks = 0x3458;
constexpr uint16_t kMimrockJumps = 0x350c;
constexpr uint16_t kMimrockFalls = 0x3566;
constexpr uint16_t kMimrockStunned = 0x3584;

bool aboutLevel(const World &world, const Object &object) {
    return std::abs(int16_t(object.box.bottom - world.keen.box.bottom)) <= 0x500;
}

void mimrockWait(World &world, Object &mimrock) {
    const Object &keen = world.keen;
    if (!aboutLevel(world, mimrock) || std::abs(int16_t(mimrock.x - keen.x)) <= 0x300)
        return;
    const int16_t way = keen.x < mimrock.x ? -1 : 1;
    if (keen.facingX != way)
        return;
    mimrock.facingX = way;
    mimrock.state = kMimrockWalks;
}

void mimrockWalk(World &world, Object &mimrock) {
    const Object &keen = world.keen;
    if (!aboutLevel(world, mimrock) || mimrock.facingX != keen.facingX) {
        mimrock.state = kMimrockWaits;
        return;
    }
    if (std::abs(int16_t(mimrock.x - keen.x)) >= 0x400)
        return;
    mimrock.speedX = int16_t(mimrock.facingX * 0x14);
    mimrock.speedY = -0x28;
    world.goY = mimrock.speedY * world.ticks;
    mimrock.state = kMimrockJumps;
}

void mimrockTouch(World &world, Object &mimrock, Object &other) {
    if (other.kind != kShot)
        return;
    stun(world, mimrock, other, kMimrockStunned);
    mimrock.speedY = int16_t(mimrock.speedY - 0x10);
}

void jumpingMimrockTouch(World &world, Object &mimrock, Object &other) {
    if (other.kind == kKeen)
        kill(world);
    else
        mimrockTouch(world, mimrock, other);
}

void drawJumpingMimrock(World &world, Object &mimrock) {
    if (mimrock.ground) {
        world.sound(sound::kMimrock);
        mimrock.speedY = -0x14;
        world.changeState(mimrock, kMimrockFalls);
    }
    if (mimrock.wallLeft || mimrock.wallRight)
        mimrock.speedX = 0;
    if (mimrock.ground || mimrock.ceiling)
        mimrock.speedY = 0;
    world.draw(mimrock);
}

void drawLandingMimrock(World &world, Object &mimrock) {
    if (mimrock.ground) {
        world.sound(sound::kMimrock);
        world.changeState(mimrock, kMimrockWaits);
    }
    if (mimrock.wallLeft || mimrock.wallRight)
        mimrock.speedX = 0;
    if (mimrock.ground)
        mimrock.speedY = 0;
    world.draw(mimrock);
}

} // namespace

void addMushroom(World &world, int x, int y) {
    Object &mushroom = addAt(world, kind::kMushroom, Layer::kBack, x * kTile, y * kTile - 0xf1);
    mushroom.facingX = 1;
    mushroom.facingY = 1;
    world.setState(mushroom, kMushroomJumps);
}

void addBounder(World &world, int x, int y) {
    Object &bounder = addAt(world, kind::kBounder, Layer::kBack, x * kTile, y * kTile - 0x80);
    bounder.facingY = 1;
    world.setState(bounder, kBounderUp);
}

void addLick(World &world, int x, int y) {
    Object &lick = addAt(world, kind::kLick, Layer::kFront, x * kTile, y * kTile);
    lick.facingX = eitherWay(world);
    lick.facingY = 1;
    lick.skips = int16_t(world.random() / 0x40);
    world.setState(lick, kLickFalls);
}

void addTreasureEater(World &world, int x, int y) {
    Object &eater = addAt(world, kind::kTreasureEater, Layer::kTop, x * kTile, y * kTile - 0x180);
    eater.facingX = eitherWay(world);
    eater.facingY = 1;
    world.setState(eater, kEaterStands);
}

void addMimrock(World &world, int x, int y) {
    Object &mimrock = addAt(world, kind::kMimrock, Layer::kTop, x * kTile, y * kTile - 0xd0);
    mimrock.facingX = 1;
    mimrock.facingY = 1;
    world.setState(mimrock, kMimrockWaits);
}

std::span<const Function<Action>> jumperActions() {
    static constexpr std::array<Function<Action>, 12> kActions = {{{0xff13, mushroomJump},
                                                                   {0xff6c, drawMushroom},
                                                                   {0x1117e, drawBounder},
                                                                   {0x11342, lickJump},
                                                                   {0x11471, drawLick},
                                                                   {0x11a99, eaterJump},
                                                                   {0x11c4a, eaterGo},
                                                                   {0x11dfe, drawEater},
                                                                   {0x11eb4, mimrockWait},
                                                                   {0x11f18, mimrockWalk},
                                                                   {0x11fe1, drawJumpingMimrock},
                                                                   {0x1204e, drawLandingMimrock}}};
    return kActions;
}

std::span<const Function<Contact>> jumperContacts() {
    static constexpr std::array<Function<Contact>, 7> kContacts = {{{0xff3e, mushroomTouch},
                                                                    {0x11138, bounderTouch},
                                                                    {0x113fd, lickTouch},
                                                                    {0x11423, spittingLickTouch},
                                                                    {0x11c99, eaterTouch},
                                                                    {0x11f79, mimrockTouch},
                                                                    {0x11fbf, jumpingMimrockTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode4
