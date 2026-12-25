// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode5/creatures.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/sound_numbers.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::keen::galaxy::episode5 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kNone;
using galaxy::kind::kShot;

// Has one that has come to a wall or an edge go back, in a state of its turning.
void turnRound(World &world, Object &creature, uint16_t turns) {
    creature.x = uint16_t(creature.x - creature.moveX);
    creature.facingX = int16_t(-creature.facingX);
    world.changeState(creature, turns);
}

// Sparkies look both ways as they stop, and charge at Keen if he's about as high up.

constexpr uint16_t kSparkyWalks = 0x1f0c;
constexpr uint16_t kSparkyLooks = 0x1f84;
constexpr uint16_t kSparkyRuns = 0x2074; // on the spot
constexpr uint16_t kSparkyCharges = 0x20ec;
constexpr uint16_t kSparkyTurns = 0x2164;
constexpr uint16_t kSparkyStunned = 0x21be;

void sparkyWalk(World &world, Object &sparky) {
    if (world.random() < 0x40) {
        sparky.state = kSparkyLooks;
        world.goX = 0;
    }
}

template<int Way>
void sparkyLook(World &world, Object &sparky) {
    const int above = uint16_t(world.keen.box.bottom + 0x100 - sparky.box.bottom);
    const bool isThere = Way < 0 ? world.keen.x < sparky.x : world.keen.x > sparky.x;
    if (above > 0x200 || !isThere)
        return;
    sparky.facingX = Way;
    world.sound(sound::kSparkyCharges);
    sparky.state = kSparkyRuns;
    sparky.own[0] = 3;
}

void sparkyRun(World & /*world*/, Object &sparky) {
    if (--sparky.own[0] == 0)
        sparky.state = kSparkyCharges;
}

void sparkyStep(World &world, Object & /*sparky*/) {
    world.sound(galaxy::sound::kStep);
}

void sparkyTouch(World &world, Object &sparky, Object &other) {
    if (other.kind == kKeen)
        kill(world);
    else if (other.kind == kShot)
        knockDown(world, sparky, other, kSparkyStunned);
}

void drawSparky(World &world, Object &sparky) {
    if (atWall(sparky) || sparky.ground == 0) {
        sparky.state = kSparkyTurns;
        turnBack(world, sparky, sparky.moveX);
    }
    world.draw(sparky);
}

// Little Amptons see to the computers they come by, and go up and down poles.

constexpr uint16_t kAmptonWalks = 0x21dc;
constexpr uint16_t kAmptonWalksOn = 0x2218;
constexpr uint16_t kAmptonTurns = 0x2254;
constexpr uint16_t kAmptonTakesPole = 0x2272;
constexpr uint16_t kAmptonSlides = 0x22ae;
constexpr uint16_t kAmptonLeavesPole = 0x22cc;
constexpr uint16_t kAmptonWorks = 0x2308;
constexpr uint16_t kAmptonStunned = 0x239e;

constexpr int kComputer = 0x1f;
constexpr int kPole = 1;

int behaviourAt(const World &world, int x, int y) {
    return Level::behaviour(world.level.frontTile(x, y));
}

void amptonWalk(World &world, Object &ampton) {
    if (ampton.state == kAmptonWalks)
        world.sound(sound::kAmptonSteps);
    else if (ampton.state == kAmptonWalksOn)
        world.sound(sound::kAmptonStepsAgain);
    if ((ampton.x & 0xff) == 0)
        return;
    const int x = ampton.tiles.left + 1;
    const int y = ampton.tiles.top;
    const int what = behaviourAt(world, x, y);
    if (what == kComputer) {
        ampton.state = kAmptonWorks;
        return;
    }
    if (what != kPole || world.random() >= 0xc4)
        return;
    bool down = behaviourAt(world, x, y + 2) == kPole;
    bool up = behaviourAt(world, x, y - 2) == kPole;
    if (up && down) {
        const bool chosenUp = world.random() >= 0x80;
        up = chosenUp;
        down = !chosenUp;
    }
    if (!up && !down)
        return;
    ampton.facingY = up ? -1 : 1;
    ampton.state = kAmptonTakesPole;
    ampton.clipping = Clipping::kNone;
    ampton.skips = 6;
    world.goX = 0;
}

// Has one step off a pole onto the ground there, `by` from where it is.
void leavePole(World &world, Object &ampton, int by) {
    ampton.y = uint16_t(ampton.y + by);
    ampton.box.bottom = uint16_t(ampton.box.bottom + by);
    ampton.clipping = Clipping::kNormal;
    ampton.state = kAmptonLeavesPole;
    world.goY = 0x10;
    if (by < 0)
        ampton.facingY = 1;
    world.move(ampton);
    ampton.skips = 4;
}

void amptonSlide(World &world, Object &ampton) {
    const int row = uint16_t(ampton.box.bottom + world.goY) >> 8;
    if (row == ampton.tiles.bottom)
        return;
    const int x = ampton.tiles.left + 1;
    const auto isGround = [&](int y) { return world.level.frontTile(x, y).top != 0; };
    const auto isPole = [&](int y) { return behaviourAt(world, x, y) == kPole; };
    const int within = ampton.box.bottom & 0xff;
    // At each floor it may get off, and it has to where the pole ends.
    if (ampton.facingY == -1) {
        if (!isGround(row) && isGround(row + 1)) {
            if (isPole(row - 4) && world.random() < 0x80)
                return;
            leavePole(world, ampton, -(within + 1));
        } else if (!isPole(row - 1)) {
            world.goY = 0;
            ampton.facingY = 1;
        }
    } else {
        if (isGround(row) && !isGround(row - 1)) {
            if (isPole(row + 2) && world.random() < 0x80)
                return;
            leavePole(world, ampton, 0xff - within);
        } else if (!isPole(row)) {
            world.goY = 0;
            ampton.facingY = -1;
        }
    }
}

void amptonStandUp(World & /*world*/, Object &ampton) {
    ampton.skips = 4;
}

void amptonTouch(World &world, Object &ampton, Object &other) {
    if (other.kind == kKeen) {
        if (ampton.state == kAmptonSlides)
            kill(world);
        else
            world.pushAside(other, ampton);
    } else if (other.kind == kShot) {
        ampton.clipping = Clipping::kNormal;
        ampton.facingY = 1;
        ampton.speedY = 0;
        world.sound(sound::kAmptonStunned);
        knockDown(world, ampton, other, kAmptonStunned);
    }
}

void drawAmpton(World &world, Object &ampton) {
    if (atWall(ampton) || ampton.ground == 0)
        turnRound(world, ampton, kAmptonTurns);
    world.draw(ampton);
}

// Shelleys jump at Keen from the edges they come to, and break.

constexpr uint16_t kShelleyWalks = 0x2416;
constexpr uint16_t kShelleyAtEdge = 0x248e;
constexpr uint16_t kShelleyJumps = 0x24ca;
constexpr uint16_t kShelleyBroken = 0x2506;
constexpr uint16_t kShelleyBrokenOnGround = 0x2524;
constexpr uint16_t kShelleySmoke = 0x2542;
constexpr uint16_t kShellRight = 0x25ba;
constexpr uint16_t kShellLeft = 0x25d8;

void shelleyLookDown(World &world, Object &shelley) {
    if (world.keen.box.top < shelley.box.bottom)
        return;
    const int ahead = int16_t(world.keen.box.middle - shelley.box.middle) * (shelley.facingX == 1 ? 1 : -1);
    if (ahead <= 0x100 || ahead >= 0x300)
        return;
    shelley.speedX = shelley.facingX == 1 ? 0x10 : -0x10;
    shelley.speedY = -0x18;
    shelley.state = kShelleyJumps;
    world.goX = world.goY = 0;
}

void shelleyTurn(World & /*world*/, Object &shelley) {
    shelley.facingX = int16_t(-shelley.facingX);
}

void shelleyThrowShells(World &world, Object &shelley) {
    const auto shell = [&](int16_t speedX, uint16_t state) {
        Object &half = addAt(world, kNone, Layer::kBack, shelley.x, shelley.y);
        half.speedX = speedX;
        half.speedY = -0x18;
        world.setState(half, state);
    };
    shell(0x20, kShellRight);
    shell(-0x20, kShellLeft);
}

void breakShelley(World &world, Object &shelley, uint16_t broken) {
    world.sound(sound::kShelleyBreaks);
    world.changeState(shelley, broken);
    world.setState(addAt(world, kNone, Layer::kBack, shelley.x, shelley.y), kShelleySmoke);
}

void shelleyTouch(World &world, Object &shelley, Object &other) {
    if (other.kind == kKeen) {
        world.pushAside(other, shelley);
        const int middle = world.keen.box.middle;
        if (middle < shelley.box.left || middle > shelley.box.right)
            return;
    } else if (other.kind == kShot) {
        burst(world, other);
    } else if (other.kind == kind::kEnemyShot) {
        world.remove(other);
    } else {
        return;
    }
    breakShelley(world, shelley, shelley.ground ? kShelleyBrokenOnGround : kShelleyBroken);
}

void drawShelley(World &world, Object &shelley) {
    if (atWall(shelley)) {
        shelley.x = uint16_t(shelley.x - shelley.moveX);
        shelley.facingX = int16_t(-shelley.facingX);
    } else if (shelley.ground == 0) {
        shelley.x = uint16_t(shelley.x - shelley.moveX);
        world.changeState(shelley, kShelleyAtEdge);
    }
    world.draw(shelley);
}

void drawJumpingShelley(World &world, Object &shelley) {
    if (shelley.wallLeft || shelley.wallRight)
        shelley.speedX = 0;
    if (shelley.ground)
        breakShelley(world, shelley, kShelleyBroken);
    world.draw(shelley);
}

// Something thrown that bounces off the ground, by its slope, until it's slow (0xfa39).
void drawBouncing(World &world, Object &object) {
    world.draw(object);
    if (object.wallLeft || object.wallRight)
        object.speedX = int16_t(-object.speedX / 2);
    if (object.ceiling) {
        object.speedY = int16_t(-object.speedY / 2);
        return;
    }
    if (object.ground == 0)
        return;
    if (object.speedY < 0)
        object.speedY = 0;
    const int across = std::abs(int(object.speedX));
    const int down = object.speedY;
    // How it came, in eight ways from the left on round, and its speed along that in 256ths.
    constexpr int kStraight = 0x100;
    constexpr int kSteep = 0x11e;
    constexpr int kAslant = 0x16a;
    int from = 0;
    int speed = 0;
    if (across > down) {
        from = down * 2 >= across ? 1 : 0;
        speed = across * (from == 1 ? kAslant : kSteep);
    } else {
        from = across * 2 >= down ? 2 : 3;
        speed = down * (from == 2 ? kSteep : kStraight);
    }
    if (object.speedX > 0)
        from = 7 - from;
    speed /= 2;
    // A half of the speed is left, the way it's thrown back.
    const auto steep = int16_t(speed / kSteep);
    const auto aslant = int16_t(speed / kAslant);
    const auto straight = int16_t(speed / kStraight);
    const auto go = [&](int x, int y) {
        object.speedX = int16_t(x);
        object.speedY = int16_t(y);
    };
    // The program's table has the way it goes, of 16, for each kind of ground and way it came. It's only as long
    // as there are slopes: other ground takes what follows it, which is mostly no way.
    constexpr size_t kWays = 0x7f8;
    switch (world.game.data.program.unsignedWord(kWays + size_t(object.ground) * 16 + size_t(from) * 2)) {
    case 0:
        go(steep, -steep / 2);
        break;
    case 1:
        go(aslant, -aslant);
        break;
    case 2:
        go(steep / 2, -steep);
        break;
    case 5:
        go(-steep / 2, -steep);
        break;
    case 6:
        go(-aslant, -aslant);
        break;
    case 7:
    case 8:
        go(-steep, -steep / 2);
        break;
    case 9:
        go(-aslant, aslant);
        break;
    case 10:
        go(-steep / 2, steep);
        break;
    case 13:
        go(steep / 2, steep);
        break;
    case 14:
        go(aslant, aslant);
        break;
    case 15:
        go(steep, steep / 2);
        break;
    case 3:
    case 4:
    case 11:
    case 12:
        go(0, -straight);
        break;
    default:
        break;
    }
    constexpr int kSlow = 0x1000;
    if (speed < kSlow)
        world.changeState(object, world.stateAt(object.state).next);
}

// People of Korath, who only get in the way.

constexpr uint16_t kKorathWalks = 0x30d2;
constexpr uint16_t kKorathStops = 0x314a;
constexpr uint16_t kKorathStunned = 0x3168;

void korathWalk(World &world, Object &korath) {
    if (world.random() >= 0x10)
        return;
    world.goX = 0;
    korath.facingX = eitherWay(world);
    korath.state = kKorathStops;
}

void korathTouch(World &world, Object &korath, Object &other) {
    if (other.kind == kKeen) {
        if (world.stateAt(other.state).contact != 0)
            world.pushAside(other, korath);
    } else if (other.kind == kShot) {
        knockDown(world, korath, other, kKorathStunned);
    }
}

// One that walks, put on the ground at a tile.
void addWalker(World &world, int16_t kind, int x, int y, uint16_t state) {
    Object &walker = addAt(world, kind, Layer::kBack, x * kTile, y);
    walker.facingX = eitherWay(world);
    walker.facingY = 1;
    world.setState(walker, state);
}

} // namespace

void knockDown(World &world, Object &creature, Object &shot, uint16_t state) {
    constexpr int kUp = -0x18;
    constexpr int kMostUp = -0x30;
    stun(world, creature, shot, state);
    creature.speedY = int16_t(std::max(creature.speedY + kUp, kMostUp));
}

void addSparky(World &world, int x, int y) {
    addWalker(world, kind::kSparky, x, y * kTile - 0x100, kSparkyWalks);
}

void addAmpton(World &world, int x, int y) {
    addWalker(world, kind::kAmpton, x, y * kTile - 0x80, kAmptonWalks);
}

void addShelley(World &world, int x, int y) {
    addWalker(world, kind::kSparky, x, y * kTile, kShelleyWalks);
}

void addKorath(World &world, int x, int y) {
    Object &korath = addAt(world, kind::kKorath, Layer::kBack, x * kTile, y * kTile - 0x80);
    korath.facingX = eitherWay(world);
    world.setState(korath, kKorathWalks);
}

std::span<const Function<Action>> walkerActions() {
    static constexpr std::array<Function<Action>, 18> kActions = {{{0x13921, korathWalk},
                                                                   {0x1108f, sparkyWalk},
                                                                   {0x110ae, sparkyRun},
                                                                   {0x110c2, sparkyLook<-1>},
                                                                   {0x1110f, sparkyLook<1>},
                                                                   {0x1115c, sparkyStep},
                                                                   {0x1116c, sparkyStep},
                                                                   {0x111a8, drawSparky},
                                                                   {0x112cb, amptonWalk},
                                                                   {0x11425, amptonSlide},
                                                                   {0x11626, amptonStandUp},
                                                                   {0x11699, drawAmpton},
                                                                   {0x119a6, shelleyLookDown},
                                                                   {0x11a1a, shelleyTurn},
                                                                   {0x11a2c, shelleyThrowShells},
                                                                   {0x11b4f, drawShelley},
                                                                   {0x11bc1, drawJumpingShelley},
                                                                   {0xfa39, drawBouncing}}};
    return kActions;
}

std::span<const Function<Contact>> walkerContacts() {
    static constexpr std::array<Function<Contact>, 4> kContacts = {
        {{0x1117c, sparkyTouch}, {0x11635, amptonTouch}, {0x11a9c, shelleyTouch}, {0x13956, korathTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode5
