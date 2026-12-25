// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 5's Shikadi, and their dogs.

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode5/creatures.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"

#include <array>

namespace reluva::keen::galaxy::episode5 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kNone;
using galaxy::kind::kShot;

// Those that take more than one shot: Object::own[1] has how many, and own[2]
// how many more times they're drawn white after one.

// Has a shot hit one; it lies in `stunned` after the last.
void hit(World &world, Object &creature, Object &shot, uint16_t stunned) {
    if (--creature.own[1] == 0) {
        creature.speedX = creature.speedY = 0;
        knockDown(world, creature, shot, stunned);
        return;
    }
    creature.own[2] = 2;
    creature.changed = true;
    burst(world, shot);
}

void drawHit(World &world, Object &creature) {
    const bool white = creature.own[2] != 0;
    creature.own[2] = int16_t(creature.own[2] - white);
    world.draw(creature.sprite, creature.x, creature.y, creature.picture, creature.layer, white);
}

// Shikadi send sparks along poles that Keen is on, or might be.

constexpr uint16_t kShikadiStands = 0x2d10;
constexpr uint16_t kShikadiTouchesPole = 0x2e00;
constexpr uint16_t kShikadiStunned = 0x2e3c;
constexpr uint16_t kPoleSpark = 0x2e5a;
constexpr int kPole = 1;
/** What Keen's states on a pole have for a contact. */
constexpr uint32_t kHangingContact = 0xc16f;

void shikadiWalk(World &world, Object &shikadi) {
    const Object &keen = world.keen;
    const auto ahead = [&] { return shikadi.facingX == 1 ? shikadi.tiles.right : shikadi.tiles.left; };
    const bool hangs = world.stateAt(keen.state).contact == kHangingContact;
    if (hangs || uint16_t(shikadi.box.bottom - keen.box.bottom + 0x100) <= 0x200) {
        if (shikadi.x > uint16_t(keen.x + 0x100))
            shikadi.facingX = -1;
        else if (shikadi.x < uint16_t(keen.x - 0x100))
            shikadi.facingX = 1;
        if (keen.tiles.middle != ahead())
            return;
    } else {
        if (world.random() < 0x10) {
            world.goX = 0;
            shikadi.state = kShikadiStands;
            return;
        }
        if ((shikadi.x & 0xff) != 0 || !world.inView(shikadi))
            return;
    }
    if (world.level.frontTile(ahead(), shikadi.tiles.top).behaviour != kPole)
        return;
    shikadi.own[0] = int16_t(ahead());
    shikadi.state = kShikadiTouchesPole;
    world.goX = 0;
    world.sound(sound::kPoleSparks);
}

void shikadiSpark(World &world, Object &shikadi) {
    shikadi.skips = 2;
    const int x = shikadi.facingX == 1 ? shikadi.tiles.right : shikadi.tiles.left;
    Object &spark = addPassing(world, kind::kEnemyShot, Layer::kBack, x * kTile, shikadi.y + 0x80);
    spark.clipping = Clipping::kNone;
    world.setState(spark, kPoleSpark);
    spark.facingY = shikadi.y < world.keen.y ? 1 : -1;
    world.sound(sound::kPoleSparks);
}

void sparkGo(World &world, Object &spark) {
    constexpr int kSpeed = 0x30;
    if (world.goY != 0)
        return;
    world.goY = spark.facingY * kSpeed;
    if (world.level.frontTile(spark.tiles.middle, spark.tiles.top).behaviour != kPole)
        spark.state = 0;
}

void shikadiTouch(World &world, Object &shikadi, Object &other) {
    if (other.kind == kKeen)
        kill(world);
    else if (other.kind == kShot)
        hit(world, shikadi, other, kShikadiStunned);
}

void drawShikadi(World &world, Object &shikadi) {
    if (atWall(shikadi) || shikadi.ground == 0)
        turnBack(world, shikadi, shikadi.moveX);
    drawHit(world, shikadi);
}

// Shikadi Masters throw sparks that run along the ground, and appear elsewhere near Keen. Shots only turn them.

constexpr uint16_t kMasterStands = 0x2af4;
constexpr uint16_t kMasterThrows = 0x2b6c;
constexpr uint16_t kMasterVanishes = 0x2ba8;
constexpr uint16_t kFlyingSpark = 0x2c20;
constexpr uint16_t kGroundSpark = 0x2c98;
constexpr int16_t kSparkSpeed = 0x30;

void masterFaceKeen(const World &world, Object &master) {
    master.facingX = world.keen.x > master.x ? 1 : -1;
}

void addGroundSpark(World &world, const Object &from, int16_t speedX) {
    Object &spark = addAt(world, kNone, Layer::kBack, from.x, from.y);
    spark.speedX = speedX;
    world.setState(spark, kGroundSpark);
}

void masterStand(World &world, Object &master) {
    if (world.random() >= 0x40)
        return;
    int16_t &hasThrown = master.own[0];
    if (hasThrown) {
        master.state = kMasterVanishes;
        hasThrown = 0;
    } else {
        hasThrown = 1;
        masterFaceKeen(world, master);
        master.state = kMasterThrows;
    }
}

void masterThrow(World &world, Object &master) {
    const int x = master.facingX == 1 ? master.x + 0x100 : master.x;
    if (Object *spark = shootFrom(world, x, master.y + 0x80, kFlyingSpark)) {
        spark->speedX = int16_t(master.facingX * kSparkSpeed);
        spark->speedY = -0x10;
        world.sound(sound::kMasterShoots);
    }
}

// Whether a master has room at a tile, with one more around it.
bool isFree(const Level &level, const Box &tiles) {
    for (int y = tiles.top; y <= tiles.bottom; ++y)
        for (int x = tiles.left; x <= tiles.right; ++x) {
            const FrontTile &tile = level.frontTile(x, y);
            if ((tile.behaviour & 0x80) || tile.top || tile.right || tile.bottom || tile.left)
                return false;
        }
    return true;
}

void masterVanish(World &world, Object &master) {
    constexpr int kTries = 9;
    constexpr int kEdge = 5;
    const uint16_t fromX = master.x;
    const uint16_t fromY = master.y;
    addGroundSpark(world, master, kSparkSpeed);
    addGroundSpark(world, master, -kSparkSpeed);
    world.sound(sound::kMasterVanishes);
    world.goY = 0;
    for (int i = 0; i < kTries; ++i) {
        const int x = world.keen.tiles.middle - 0x10 + (world.random() >> 3);
        const int y = world.keen.tiles.bottom - 0x10 + (world.random() >> 3);
        if (x < 2 || y < 2 || x > world.level.width() - kEdge || y > world.level.height() - kEdge)
            continue;
        master.x = uint16_t(x * kTile);
        master.y = uint16_t(y * kTile);
        master.tiles.left = uint16_t(x - 1);
        master.tiles.right = uint16_t(x + 4);
        master.tiles.top = uint16_t(y - 1);
        master.tiles.bottom = uint16_t(y + 4);
        if (isFree(world.level, master.tiles)) {
            world.goX = 0;
            return;
        }
    }
    world.random();
    master.state = kMasterStands;
    master.x = uint16_t(fromX - 1);
    master.y = fromY;
    world.goX = 1;
}

void masterTouch(World &world, Object &master, Object &other) {
    if (other.kind == kShot) {
        burst(world, other);
        masterFaceKeen(world, master);
        master.own[0] = 1;
        world.changeState(master, kMasterThrows);
    } else if (other.kind == kKeen) {
        kill(world);
    }
}

void drawAppearing(World &world, Object &master) {
    if (master.wallLeft || master.wallRight)
        master.speedX = 0;
    if (master.ceiling)
        master.speedY = 0;
    if (master.ground) {
        master.speedY = 0;
        const uint16_t next = world.stateAt(master.state).next;
        if (!next) {
            world.remove(master);
            return;
        }
        world.changeState(master, next);
    }
    world.draw(master);
}

void sparkTouch(World &world, Object &spark, Object &other) {
    if (other.kind == kKeen)
        kill(world);
    else if (other.kind == kShot)
        burst(world, other);
    else
        return;
    world.remove(spark);
}

void drawFlyingSpark(World &world, Object &spark) {
    if (spark.wallLeft || spark.wallRight)
        spark.speedX = int16_t(-spark.speedX);
    if (spark.ceiling)
        spark.speedY = 0;
    if (spark.ground) {
        world.sound(sound::kMasterShoots);
        spark.speedX = kSparkSpeed;
        world.changeState(spark, kGroundSpark);
        addGroundSpark(world, spark, -kSparkSpeed);
    }
    world.draw(spark);
}

void drawGroundSpark(World &world, Object &spark) {
    if (spark.wallLeft || spark.wallRight)
        world.remove(spark);
    else
        world.draw(spark);
}

// Shockshunds, whose bark flies.

constexpr uint16_t kHoundSits = 0x2e96;
constexpr uint16_t kHoundBarks = 0x2ed2;
constexpr uint16_t kHoundRuns = 0x2f0e;
constexpr uint16_t kHoundJumps = 0x2f86;
constexpr uint16_t kBark = 0x2fa4;
constexpr uint16_t kBarkHits = 0x2fe0;
constexpr uint16_t kHoundStunned = 0x301c;

void setHoundJump(Object &hound) {
    constexpr int kSpeed = 0x28;
    hound.speedX = hound.facingX == 1 ? kSpeed : -kSpeed;
    hound.speedY = -kSpeed;
}

void houndRun(World &world, Object &hound) {
    hound.facingX = hound.x > world.keen.x ? -1 : 1;
    if (world.random() < 0x10) {
        world.goX = 0;
        hound.state = kHoundSits;
        hound.own[0] = 10;
        return;
    }
    if (hound.box.bottom != world.keen.box.bottom) {
        hound.state = kHoundJumps;
        setHoundJump(hound);
    }
    if (world.random() < 0x80) {
        world.goX = 0;
        hound.state = kHoundBarks;
    }
}

void houndSit(World & /*world*/, Object &hound) {
    if (--hound.own[0] == 0)
        hound.state = kHoundRuns;
}

void houndBark(World &world, Object &hound) {
    constexpr int kSpeed = 0x3c;
    const int x = hound.facingX == 1 ? hound.x + 0x70 : hound.x;
    if (Object *bark = shootFrom(world, x, hound.y + 0x40, kBark)) {
        bark->speedX = int16_t(hound.facingX * kSpeed);
        bark->facingX = hound.facingX;
        world.sound(sound::kBark);
    }
}

void houndTouch(World &world, Object &hound, Object &other) {
    if (other.kind == kKeen)
        kill(world);
    else if (other.kind == kShot)
        hit(world, hound, other, kHoundStunned);
}

void drawHound(World &world, Object &hound) {
    if (atWall(hound)) {
        turnBack(world, hound, hound.moveX);
    } else if (hound.ground == 0) {
        const bool towardsKeen = hound.facingX == 1 ? world.keen.x > hound.x : world.keen.x < hound.x;
        if (towardsKeen) {
            world.changeState(hound, kHoundJumps);
            setHoundJump(hound);
        } else {
            turnBack(world, hound, hound.moveX * 2);
        }
    }
    drawHit(world, hound);
}

void drawJumpingHound(World &world, Object &hound) {
    if (hound.ground) {
        hound.skips = int16_t(world.random() >> 5);
        world.changeState(hound, kHoundRuns);
    }
    drawHit(world, hound);
}

void barkTouch(World &world, Object &bark, Object &other) {
    if (other.kind == kKeen)
        kill(world);
    else if (other.kind == kShot)
        burst(world, other);
    else
        return;
    world.changeState(bark, kBarkHits);
}

void drawBark(World &world, Object &bark) {
    if (hitsAnything(bark)) {
        world.sound(sound::kBarkHits);
        world.changeState(bark, kBarkHits);
    }
    world.draw(bark);
}

} // namespace

void addShikadi(World &world, int x, int y) {
    Object &shikadi = addAt(world, kind::kShikadi, Layer::kBack, x * kTile, y * kTile - 0x100);
    shikadi.own[1] = 4;
    shikadi.facingX = eitherWay(world);
    world.setState(shikadi, kShikadiStands);
}

void addShockshund(World &world, int x, int y) {
    Object &hound = addAt(world, kind::kShockshund, Layer::kBack, x * kTile, y * kTile - 0x80);
    hound.own[1] = 2;
    hound.facingX = 1;
    hound.facingY = 1;
    world.setState(hound, kHoundRuns);
}

void addMaster(World &world, int x, int y) {
    world.setState(addAt(world, kind::kMaster, Layer::kBack, x * kTile, y * kTile - 0x180), kMasterStands);
}

std::span<const Function<Action>> shikadiActions() {
    static constexpr std::array<Function<Action>, 16> kActions = {{{0x12f2c, shikadiWalk},
                                                                   {0x13095, shikadiSpark},
                                                                   {0x13123, sparkGo},
                                                                   {0x13178, drawShikadi},
                                                                   {0x12ac6, masterStand},
                                                                   {0x12b1a, masterThrow},
                                                                   {0x12bc6, masterVanish},
                                                                   {0xf9c8, drawAppearing},
                                                                   {0x12df0, drawFlyingSpark},
                                                                   {0x12e88, drawGroundSpark},
                                                                   {0x132a4, houndRun},
                                                                   {0x13320, houndSit},
                                                                   {0x13334, houndBark},
                                                                   {0x133df, drawHound},
                                                                   {0x1350b, drawJumpingHound},
                                                                   {0x135c0, drawBark}}};
    return kActions;
}

std::span<const Function<Contact>> shikadiContacts() {
    static constexpr std::array<Function<Contact>, 5> kContacts = {{{0x13043, shikadiTouch},
                                                                    {0x12b72, masterTouch},
                                                                    {0x12db3, sparkTouch},
                                                                    {0x1338d, houndTouch},
                                                                    {0x1357b, barkTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode5
