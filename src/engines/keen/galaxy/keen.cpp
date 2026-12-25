// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/keen.h"

#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/sound_numbers.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace reluva::keen::galaxy {

namespace {

// Speeds, in 16ths of a pixel for each tick; up is negative.
constexpr int kJumpSpeed = -0x28;
constexpr int kPogoSpeed = -0x30;
constexpr int kPoleJumpSpeed = -0x14;
constexpr int kMostSideways = 0x18;
// How many ticks each goes on for before Keen begins to fall.
constexpr int kJumpTicks = 18;
constexpr int kPogoTicks = 24;
constexpr int kPoleJumpTicks = 10;

// What front tiles do.
constexpr int kPole = 1;
constexpr int kDoor = 2;
constexpr int kDeadly = 3;
constexpr int kDrop = 4;
constexpr int kSwitchOff = 5;
constexpr int kSwitchOn = 6;
constexpr int kFirstHolder = 7;
constexpr int kBridgeSwitch = 15;
constexpr int kMoon = 16;
constexpr int kFirstItem = 21;
constexpr int kFirstItemNumber = 4;
constexpr int kLastItem = 28;
constexpr int kWideDoor = 32;

// Items by number: a key of each colour, points, a life, ammunition and episode 5's keycard.
constexpr int kLifeItem = 10;
constexpr int kAmmoItem = 11;
constexpr int kKeycardItem = 12;

// Episode 5's fuses.
constexpr int kFuse = 0x39;
// Ground that moves whoever stands on it.
constexpr int kSlidesRight = 0x29;
constexpr int kSlidesLeft = 0x31;
// A ceiling that's the bottom of a pole's hole.
constexpr int kPoleHole = 0x11;

// Whether what's under an object kills: a side of 8 to 15.
bool deadly(int ground) {
    return (ground & ~7) == 8;
}

const KeenStates &states(const World &world) {
    return world.game.episode.keen;
}

int behaviourAt(const World &world, int x, int y) {
    return Level::behaviour(world.level.frontTile(x, y));
}

void takeOff(World &world, Object &keen, int speed, int ticks) {
    keen.speedY = int16_t(speed);
    world.goY = 0;
    world.rise = ticks;
}

// Whether Keen takes a pole he's at, which he can't just after a jump off one.
bool takePole(World &world, Object &keen) {
    constexpr uint32_t kPause = 19;
    if (world.clock < world.poleClock)
        world.poleClock = 0;
    else if (world.clock - world.poleClock < kPause)
        return false;
    const int row = world.controls.y == -1 ? (keen.box.top + 0x60) >> 8 : keen.tiles.bottom + 1;
    if (behaviourAt(world, keen.tiles.middle, row) != kPole)
        return false;
    keen.x = uint16_t((keen.tiles.middle - 1) * kTile + kTile / 2);
    world.goX = 0;
    world.goY = world.controls.y * 0x20;
    keen.clipping = Clipping::kNone;
    keen.state = states(world).pole;
    return true;
}

// Whether Keen uses what's behind him: a switch or a door, once he has walked to it.
bool useBehind(World &world, Object &keen) {
    const int column = keen.tiles.middle;
    const int row = keen.tiles.top;
    const int what = behaviourAt(world, column, row);
    const auto goTo = [&](int x) {
        if (keen.x == x)
            return false;
        keen.own[0] = int16_t(x);
        keen.state = states(world).walkTo;
        return true;
    };
    if (what == kSwitchOff || what == kSwitchOn || what == kBridgeSwitch) {
        if (!goTo(column * kTile - 0x40))
            keen.state = states(world).useSwitch;
    } else if (what == kDoor || what == kWideDoor) {
        // Both are two tiles wide.
        const int before = behaviourAt(world, column - 1, row);
        const int x = column * kTile + 0x60 - (before == kDoor || before == kWideDoor ? kTile : 0);
        if (!goTo(x) && !world.game.episode.openDoor(world, keen, what == kWideDoor)) {
            world.buttons.upUsed = true;
            return false;
        }
    } else {
        return false;
    }
    world.buttons.upUsed = true;
    return true;
}

// What moves under him stands him another way.
void standCarried(const World &world, Object &keen) {
    if (states(world).carried && keen.ground == kCarried)
        keen.state = states(world).carried;
}

// What the buttons do as he stands.
void useButtons(World &world, Object &keen) {
    standCarried(world, keen);
    if (world.controls.x != 0) {
        keen.state = states(world).walk[0];
        keen_actions::walk(world, keen);
        world.goX = keen.facingX * world.stateAt(keen.state).moveX * world.ticks / 4;
        return;
    }
    if (world.buttons.shoot.take()) {
        keen.state = world.controls.y == -1 ? states(world).shootUp : states(world).shoot;
        return;
    }
    if (world.buttons.jump.take()) {
        world.sound(sound::kJump);
        keen.speedX = 0;
        takeOff(world, keen, kJumpSpeed, kJumpTicks);
        keen.state = states(world).jump;
        return;
    }
    if (world.buttons.pogo.take()) {
        world.sound(sound::kJump);
        keen.state = states(world).startPogo;
        keen.speedX = 0;
        takeOff(world, keen, kPogoSpeed, kPogoTicks);
        return;
    }
    if (world.controls.y == -1) {
        if (takePole(world, keen) || (!world.buttons.upUsed && useBehind(world, keen)))
            return;
        keen.state = states(world).lookUp;
    } else if (world.controls.y == 1) {
        if (!takePole(world, keen))
            keen.state = states(world).lookDown;
    }
}

// Has him fall from where he is.
void drop(World &world, Object &keen, int speedX) {
    world.sound(sound::kFall);
    keen.speedX = int16_t(speedX);
    keen.speedY = 0;
    world.changeState(keen, states(world).fall[0]);
    world.rise = 0;
}

// Shoots in the air, or on a pole: the first of two states, by the way he looks.
bool takeShot(World &world, Object &keen, uint16_t ahead, uint16_t up, uint16_t down) {
    if (!world.buttons.shoot.take())
        return false;
    keen.state = world.controls.y == -1 ? up : world.controls.y == 0 ? ahead : down;
    return true;
}

// What a rise and a fall do, once their speeds are.
void turnAtHole(World &world, Object &keen) {
    if (keen.ceiling == kPoleHole) {
        world.goX = 0;
        keen.speedX = 0;
    }
}

void usePole(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    if (world.controls.x)
        keen.facingX = int16_t(world.controls.x);
    takeShot(world, keen, states.poleShoot, states.poleShootUp, states.poleShootDown);
    if (world.buttons.jump.take()) {
        world.sound(sound::kJump);
        keen.speedX = int16_t(world.controls.x * 8);
        keen.speedY = kPoleJumpSpeed;
        keen.clipping = Clipping::kNormal;
        world.rise = kPoleJumpTicks;
        keen.state = states.jump;
        keen.facingY = 1;
        world.poleClock = world.clock;
    }
}

} // namespace

// Standing.

namespace keen_actions {

void standUp(World &world, Object &keen) {
    useButtons(world, keen);
}

void stand(World &world, Object &keen) {
    standCarried(world, keen);
    int16_t &waited = keen.own[0];
    int16_t &stage = keen.own[1];
    if (world.controls.moving() || world.buttons.any()) {
        stage = 0;
        waited = 0;
        keen.state = states(world).stand;
        useButtons(world, keen);
        return;
    }
    if ((keen.ground & ~7) != 0x18)
        waited = int16_t(waited + world.ticks);
    constexpr std::array<int, 3> kPatience = {200, 300, 700};
    if (stage < 0 || size_t(stage) >= kPatience.size() || waited <= kPatience[size_t(stage)])
        return;
    waited = 0;
    switch (stage++) {
    case 0:
        keen.state = states(world).wait;
        break;
    case 1:
        if (states(world).moon && world.moon == 1) {
            world.moon = 2;
            keen.state = states(world).moon;
        } else {
            keen.state = states(world).shrug;
        }
        break;
    default:
        keen.state = states(world).read;
        break;
    }
}

void read(World &world, Object &keen) {
    if (world.controls.moving() || world.buttons.jump.held || world.buttons.pogo.held) {
        keen.own[0] = 0;
        keen.own[1] = 0;
        keen.state = states(world).stopRead;
    }
}

void lookUp(World &world, Object &keen) {
    const Buttons &buttons = world.buttons;
    const auto pressed = [](const Button &button) { return button.held && !button.used; };
    if (world.controls.y == -1 && world.controls.x == 0 && !pressed(buttons.jump) && !pressed(buttons.pogo) &&
        !buttons.shoot.held)
        return;
    keen.state = states(world).stand;
    useButtons(world, keen);
}

void lookDown(World &world, Object &keen) {
    Buttons &buttons = world.buttons;
    if (buttons.jump.held && !buttons.jump.used && (keen.ground & 7) == 1) {
        // Down through the ground, if that's all it is.
        buttons.jump.used = true;
        for (const int row : {int(keen.tiles.bottom), keen.tiles.bottom + 1}) {
            const FrontTile &tile = world.level.frontTile(keen.tiles.middle, row);
            if (tile.left || tile.right || tile.bottom)
                return;
        }
        constexpr int kLeast = 4;
        int by = std::max(world.ticks, kLeast) * 16;
        if (world.carrier)
            by += world.carrier->moveY;
        world.carrier = nullptr;
        keen.box.bottom = uint16_t(keen.box.bottom + by);
        keen.y = uint16_t(keen.y + by);
        world.goX = world.goY = 0;
        keen.state = states(world).fall[0];
        keen.speedX = keen.speedY = 0;
        world.sound(sound::kFall);
        return;
    }
    const auto pressed = [](const Button &button) { return button.held && !button.used; };
    if (world.controls.y != 1 || world.controls.x != 0 || pressed(buttons.jump) || pressed(buttons.pogo))
        keen.state = states(world).stopLookDown;
}

void walk(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    if (world.controls.x == 0) {
        keen.state = states.stand;
        useButtons(world, keen);
        return;
    }
    keen.facingX = int16_t(world.controls.x);
    if (world.controls.y == -1) {
        if (takePole(world, keen) || world.buttons.upUsed || useBehind(world, keen))
            return;
    } else if (world.controls.y == 1 && takePole(world, keen)) {
        return;
    }
    if (world.buttons.shoot.take()) {
        keen.state = world.controls.y == -1 ? states.shootUp : states.shoot;
        return;
    }
    constexpr int kSpeed = 0x10;
    if (world.buttons.jump.take()) {
        world.sound(sound::kJump);
        keen.speedX = int16_t(keen.facingX * kSpeed);
        world.goX = 0;
        takeOff(world, keen, kJumpSpeed, kJumpTicks);
        keen.state = states.jump;
    }
    if (world.buttons.pogo.take()) {
        keen.state = states.startPogo;
        world.sound(sound::kJump);
        keen.speedX = int16_t(keen.facingX * kSpeed);
        keen.speedY = kPogoSpeed;
        world.goX = 0;
        world.rise = kPogoTicks;
        return;
    }
    // Slopes carry him down.
    constexpr std::array<int, 8> kSlopeSpeeds = {0, 0, 4, 4, 8, -4, -4, -8};
    world.goX += kSlopeSpeeds[size_t(keen.ground & 7)] * world.ticks;
    int16_t &stepped = keen.own[2];
    if (keen.state == states.walk[0] || keen.state == states.walk[2]) {
        if (stepped == 0)
            world.sound(keen.state == states.walk[0] ? sound::kStep : sound::kOtherStep);
        stepped = 1;
    } else if (keen.state == states.walk[1] || keen.state == states.walk[3]) {
        stepped = 0;
    }
}

void walkTo(World &world, Object &keen) {
    const int left = int16_t(keen.own[0] - keen.x);
    const int by = world.ticks * 16;
    if (left < 0) {
        world.goX -= by;
        if (world.goX > left)
            return;
    } else if (left > 0) {
        world.goX += by;
        if (world.goX < left)
            return;
    }
    world.goX = left;
    keen.own[0] = 0;
    if (!useBehind(world, keen))
        keen.state = states(world).stand;
}

// Switches, keys and doors.

void useSwitch(World &world, Object &keen) {
    Level &level = world.level;
    const int column = keen.tiles.middle;
    const int row = keen.tiles.top;
    const int tile = level.front(column, row);
    const int info = level.info(column, row);
    const int toX = info >> 8;
    const int toY = info & 0xff;
    level.change(Plane::kFront, column, row, tile + level.tile(tile).next);
    world.sound(sound::kClick);
    if (Level::behaviour(level.tile(tile)) != kBridgeSwitch) {
        // The way of a platform's track, turned round, or a platform's block, on or off.
        constexpr int kFirstWay = 0x5b;
        constexpr int kWays = 8;
        const int to = level.info(toX, toY);
        const bool isWay = to >= kFirstWay && to < kFirstWay + kWays;
        level.set(Plane::kInfo, toX, toY, isWay ? ((to - kFirstWay) ^ 2) + kFirstWay : to ^ 0x1f);
        return;
    }
    for (int y = toY; y < toY + 2; ++y)
        for (int x = toX - (y == toY ? 0 : 1); x < level.width(); ++x) {
            const int part = level.front(x, y);
            const int next = level.tile(part).next;
            if (next == 0)
                break;
            level.change(Plane::kFront, x, y, part + next);
        }
}

void useKey(World &world, Object &keen) {
    // From a holder to the same with its key.
    constexpr int kFilled = 0x12;
    Level &level = world.level;
    const int column = keen.tiles.middle;
    const int row = keen.tiles.bottom;
    const int info = level.info(column, row);
    level.change(Plane::kFront, column, row, level.front(column, row) + kFilled);
    world.sound(world.game.episode.holderSound);
    Object &door = world.add();
    door.x = uint16_t(info >> 8);
    door.y = uint16_t(info & 0xff);
    const int tile = level.front(door.x, door.y);
    int height = 1;
    while (door.y + height < level.height() && level.front(door.x, door.y + height) == tile)
        ++height;
    door.own[0] = int16_t(height);
    door.activity = Activity::kAlways;
    door.clipping = Clipping::kNone;
    door.kind = kind::kScenery;
    world.setState(door, states(world).holder);
}

void openDoor(World &world, Object &holder) {
    std::vector<uint16_t> tiles;
    for (int y = 0; y < holder.own[0] + 2; ++y)
        tiles.push_back(uint16_t(world.level.front(holder.x, holder.y + y) + 1));
    world.level.change(Plane::kFront, {holder.x, holder.y, 1, int(tiles.size())}, tiles);
}

void stepIn(World &world, Object & /*keen*/) {
    world.sound(sound::kStep);
}

void otherStepIn(World &world, Object & /*keen*/) {
    world.sound(sound::kOtherStep);
}

void enter(World &world, Object &keen) {
    const int to = world.level.info(keen.tiles.left, keen.tiles.bottom);
    constexpr int kOut = 0;
    constexpr int kOutAndDone = 0xb1b1;
    if (states(world).gone && (to == kOut || to == kOutAndDone)) {
        world.leaving = to == kOut ? Leaving::kDoneBeyond : Leaving::kDone;
        keen.state = states(world).gone;
        return;
    }
    keen.y = uint16_t((to & 0xff) * kTile - kTile + 0xf);
    keen.x = uint16_t((to >> 8) * kTile);
    keen.layer = Layer::kMiddle;
    keen.clipping = Clipping::kNone;
    world.changeState(keen, world.stateAt(keen.state).next);
    keen.clipping = Clipping::kNormal;
    world.centreView();
}

// In the air.

void air(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    const bool easy = world.game.progress.difficulty == Difficulty::kEasy;
    const bool jumping = world.buttons.jump.held;
    if (world.freeJumps && jumping) {
        keen.speedY = kJumpSpeed;
        world.rise = kJumpTicks;
        world.buttons.jump.used = true;
    }
    const uint16_t next = world.stateAt(keen.state).next;
    if (world.rise != 0) {
        if (world.rise <= world.ticks) {
            world.goY = keen.speedY * world.rise;
            world.rise = 0;
        } else {
            world.goY = keen.speedY * world.ticks;
            if (!world.freeJumps)
                world.rise -= world.ticks;
        }
        if (!jumping)
            world.rise = 0;
        if (world.rise == 0 && next)
            keen.state = next;
    } else {
        if (easy)
            world.fallSlowly(keen);
        else
            world.fall(keen);
        if (keen.speedY > 0 && keen.state != states.fall[0] && keen.state != states.fall[1])
            keen.state = next;
    }
    if (world.controls.x) {
        keen.facingX = int16_t(world.controls.x);
        world.accelerateFacing(keen, world.controls.x * 2, kMostSideways);
    } else {
        world.slowDown(keen);
    }
    turnAtHole(world, keen);
    if (takeShot(world, keen, states.airShoot, states.airShootUp, states.airShootDown))
        return;
    if (world.buttons.pogo.take()) {
        keen.state = states.pogo;
        world.rise = 0;
        return;
    }
    if (world.controls.y == -1)
        takePole(world, keen);
}

void startPogo(World &world, Object &keen) {
    constexpr int kFirstTicks = 6;
    keen.speedY = kPogoSpeed;
    world.goY = kPogoSpeed * kFirstTicks;
    world.rise = kPogoTicks;
    world.sound(sound::kPogo);
}

void pogo(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    if (world.rise != 0) {
        // Held, a jump lifts him all the way; else he falls once the end's near.
        constexpr int kEnd = 9;
        if (world.buttons.jump.held || world.rise <= kEnd)
            world.glide(keen);
        else
            world.fall(keen);
        world.rise = std::max(world.rise - world.ticks, 0);
        const uint16_t next = world.stateAt(keen.state).next;
        if (world.rise == 0 && next)
            keen.state = next;
    } else if (world.game.progress.difficulty == Difficulty::kEasy) {
        world.fallSlowly(keen);
    } else {
        world.fall(keen);
    }
    if (world.controls.x) {
        if (keen.speedX == 0)
            keen.facingX = int16_t(world.controls.x);
        world.accelerateFacing(keen, world.controls.x, kMostSideways);
    } else {
        world.goX += keen.speedX * world.ticks;
        if (keen.speedX != 0)
            keen.facingX = keen.speedX > 0 ? 1 : -1;
    }
    turnAtHole(world, keen);
    if (takeShot(world, keen, states.airShoot, states.airShootUp, states.airShootDown))
        return;
    if (world.buttons.pogo.take())
        keen.state = states.fall[0];
}

void die(World &world, Object &keen) {
    world.fallSlowly(keen);
    world.goX = keen.speedX * world.ticks;
    if (!world.inView(keen))
        world.leaving = Leaving::kDied;
}

// On a pole.

void pole(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    if (world.controls.y == -1) {
        keen.state = states.climbPole;
        keen.facingY = -1;
        return;
    }
    if (world.controls.y == 1) {
        keen.state = states.slidePole;
        keen.facingY = 1;
        slidePole(world, keen);
        return;
    }
    if (world.controls.x && world.level.frontTile(keen.tiles.middle, keen.tiles.bottom + 1).top) {
        keen.speedX = keen.speedY = 0;
        keen.clipping = Clipping::kNormal;
        world.rise = 0;
        keen.state = states.fall[0];
        keen.facingY = 1;
        world.sound(sound::kFall);
        return;
    }
    usePole(world, keen);
}

void climbPole(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    if (behaviourAt(world, keen.tiles.middle, keen.tiles.top) != kPole) {
        world.goY = 0;
        keen.state = states.pole;
    } else if (world.controls.y == 0) {
        keen.state = states.pole;
        keen.facingY = 0;
    } else if (world.controls.y == 1) {
        keen.state = states.slidePole;
        keen.facingY = 1;
        slidePole(world, keen);
    }
    usePole(world, keen);
}

void slidePole(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    if (behaviourAt(world, keen.tiles.middle, uint16_t(keen.box.bottom - 0x40) >> 8) != kPole) {
        world.sound(sound::kFall);
        keen.state = states.fall[0];
        world.rise = 0;
        keen.speedX = int16_t(world.controls.x * 8);
        keen.speedY = 0;
        keen.clipping = Clipping::kNormal;
        --keen.tiles.bottom;
        return;
    }
    if (world.controls.y == -1) {
        keen.state = states.climbPole;
        keen.facingY = -1;
    } else if (world.controls.y == 0) {
        keen.state = states.pole;
        keen.facingY = 0;
    }
    usePole(world, keen);
}

void letGo(World & /*world*/, Object &keen) {
    keen.clipping = Clipping::kNormal;
}

// On a ledge.

void hang(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    if (world.controls.y == -1 || keen.facingX == world.controls.x) {
        const bool right = keen.facingX == 1;
        keen.state = states.climb[0];
        world.goY = right ? -0x100 : -0x80;
        // In front of the ledge, unless that hides what passes.
        const FrontTile &over = world.level.frontTile(right ? keen.tiles.right : keen.tiles.left, keen.tiles.top - 1);
        if ((over.behaviour & 0x80) == 0)
            keen.layer = Layer::kTop;
        return;
    }
    if (world.controls.y == 1 || (world.controls.x != 0 && keen.facingX != world.controls.x)) {
        keen.state = states.fall[0];
        keen.clipping = Clipping::kNormal;
    }
}

void climb1(World &world, Object &keen) {
    if (keen.facingX == 1)
        world.goX = 0x80;
    else
        world.goY = -0x80;
}

void climb2(World &world, Object &keen) {
    world.goX = keen.facingX == 1 ? 0x80 : -0x80;
    world.goY = -0x80;
}

void climb3(World &world, Object & /*keen*/) {
    world.goY = -0x80;
}

void climb4(World &world, Object &keen) {
    keen.clipping = Clipping::kNormal;
    keen.layer = Layer::kMiddle;
    world.goY = 0x80;
}

// How the steps end.

void drawStanding(World &world, Object &keen) {
    constexpr int kSlide = 8;
    if (keen.ground == 0) {
        drop(world, keen, keen.facingX * 8);
    } else if (deadly(keen.ground)) {
        kill(world);
    } else if (keen.ground == kSlidesRight || keen.ground == kSlidesLeft) {
        world.goX = keen.ground == kSlidesRight ? world.ticks * kSlide : -world.ticks * kSlide;
        world.goY = 0;
        keen.own[0] = 0;
        world.move(keen);
    }
    world.draw(keen);
}

void drawWalking(World &world, Object &keen) {
    constexpr int kSlide = 8;
    if (keen.ground == 0) {
        drop(world, keen, keen.facingX * 8);
    } else if (deadly(keen.ground)) {
        kill(world);
    } else if (keen.ground == kSlidesRight || keen.ground == kSlidesLeft) {
        world.goX = keen.ground == kSlidesRight ? world.ticks * kSlide : -world.ticks * kSlide;
        world.goY = 0;
        world.move(keen);
    } else if ((keen.wallLeft && keen.facingX == -1) || (keen.wallRight && keen.facingX == 1)) {
        keen.time = 0;
        keen.state = states(world).stand;
        world.show(keen);
    }
    world.draw(keen);
}

} // namespace keen_actions

void stopInAir(World &world, Object &keen) {
    if ((keen.wallLeft && keen.facingX == -1) || (keen.wallRight && keen.facingX == 1))
        keen.speedX = 0;
    if (keen.ceiling == kPoleHole) {
        keen.y = uint16_t(keen.y - 0x20);
        keen.box.top = uint16_t(keen.box.top - 0x20);
        keen.speedX = 0;
        keen.x = uint16_t(keen.tiles.middle * kTile - 0x20);
    } else if (keen.ceiling && !world.freeJumps) {
        world.sound(sound::kHitHead);
        keen.speedY = keen.ceiling > 1 ? int16_t(std::max(keen.speedY + 0x10, 0)) : int16_t(0);
        world.rise = 0;
    }
}

namespace {

// Whether he takes hold of a ledge he falls past: the corner of a tile with nothing over it.
bool takeLedge(World &world, Object &keen) {
    if (keen.moveY <= 0 || world.controls.x == 0)
        return false;
    constexpr int kHands = 0x40;
    const int height = ((keen.box.top - kHands) & ~0xff) + kHands;
    if (uint16_t(keen.box.top - keen.moveY) >= height || keen.box.top < height)
        return false;
    const bool right = world.controls.x == 1;
    const int row = (height >> 8) - 1;
    const int column = right ? keen.tiles.right + (keen.wallRight ? 1 : 0) : keen.tiles.left - (keen.wallLeft ? 1 : 0);
    const FrontTile &over = world.level.frontTile(column, row);
    const FrontTile &ledge = world.level.frontTile(column, row + 1);
    if (over.right || over.left || over.top || over.bottom || !(right ? ledge.left : ledge.right) || !ledge.top)
        return false;
    keen.facingX = right ? 1 : -1;
    keen.clipping = Clipping::kNone;
    keen.x = uint16_t((keen.x & ~0xff) + (right ? 0x100 : 0x80));
    keen.y = uint16_t(height - kHands);
    keen.moveY = 0;
    keen.speedY = 0;
    world.changeState(keen, states(world).hang);
    return true;
}

} // namespace

namespace keen_actions {

void drawInAir(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    stopInAir(world, keen);
    if (keen.ground == 0) {
        takeLedge(world, keen);
    } else {
        keen.moveY = 0;
        if (keen.ground == kFuse && world.game.episode.breakFuse)
            world.sound(sound::kFuseHolds);
        if (deadly(keen.ground)) {
            kill(world);
        } else if (keen.ground != kCarried || world.rise == 0) {
            keen.own[0] = 0;
            keen.own[1] = 0;
            world.changeState(keen, keen.state == states.airShoot     ? states.shoot
                                    : keen.state == states.airShootUp ? states.shootUp
                                    : world.controls.x                ? states.walk[0]
                                                                      : states.stand);
            world.sound(sound::kLand);
        }
    }
    world.draw(keen);
}

void drawPogo(World &world, Object &keen) {
    stopInAir(world, keen);
    if (keen.ground) {
        keen.moveY = 0;
        if (keen.ground == kFuse && world.game.episode.breakFuse) {
            constexpr int kHard = 0x30;
            if (keen.speedY >= kHard) {
                world.game.episode.breakFuse(world, keen);
                world.draw(keen);
                return;
            }
            world.sound(sound::kFuseHolds);
        }
        if (deadly(keen.ground)) {
            kill(world);
        } else if (keen.ground != kCarried || world.rise == 0) {
            keen.speedY = kPogoSpeed;
            world.rise = kPogoTicks;
            world.sound(sound::kPogo);
            world.changeState(keen, states(world).pogo);
        }
    }
    world.draw(keen);
}

void drawSliding(World &world, Object &keen) {
    if (world.level.frontTile(keen.tiles.middle, keen.tiles.bottom).top == 1) {
        const int by = (keen.box.bottom & 0xff) + 1;
        keen.y = uint16_t(keen.y - by);
        keen.box.bottom = uint16_t(keen.box.bottom - by);
        --keen.tiles.bottom;
        keen.clipping = Clipping::kNormal;
        world.changeState(keen, states(world).lookDown);
    }
    world.draw(keen);
}

// Shots.

void shoot(World &world, Object &keen) {
    const KeenStates &states = galaxy::states(world);
    const bool right = keen.facingX == 1;
    const auto from = [&](int x, int y, int wayX, int wayY) {
        Progress &progress = world.game.progress;
        if (progress.shots == 0) {
            world.sound(sound::kClick);
            return;
        }
        --progress.shots;
        Object &shot = world.add();
        shot.x = uint16_t(keen.x + x);
        shot.y = uint16_t(keen.y + y);
        shot.layer = Layer::kBack;
        shot.kind = kind::kShot;
        shot.activity = Activity::kAlways;
        world.sound(sound::kShoot);
        shot.facingX = int16_t(wayX);
        shot.facingY = int16_t(wayY);
        world.setState(shot, states.shot);
    };
    const uint16_t state = keen.state;
    if (state == states.shoot || state == states.poleShoot)
        from(right ? 0x100 : -0x80, 0x40, keen.facingX, 0);
    else if (state == states.airShoot + kStateSize)
        from(right ? 0x100 : 0, 0x20, keen.facingX, 0);
    else if (state == states.airShootDown + kStateSize)
        from(0x80, 0x120, 0, 1);
    else if (state == states.airShootUp + kStateSize || state == states.shootUp)
        from(0x50, -0xa0, 0, -1);
    else if (state == states.poleShootUp)
        from(right ? 0x60 : 0xc0, 0x40, 0, -1);
    else if (state == states.poleShootDown)
        from(right ? 0x60 : 0xc0, 0x180, 0, 1);
}

} // namespace keen_actions

void burst(World &world, Object &shot) {
    shot.kind = kind::kScenery;
    world.changeState(shot, states(world).burst);
    world.sound(sound::kShotHit);
}

void flyShot(World &world, Object &shot) {
    if (world.inView(shot))
        return;
    // Past the view it still hits what's near, whether that's awake or not.
    constexpr int kAcross = 10;
    constexpr int kDown = 6;
    const Level &level = world.level;
    const Box &tiles = shot.tiles;
    // Less than none is a great deal: by the level's top and left edge a shot ends sooner.
    if (tiles.right + kAcross < level.viewLeft() || uint16_t(tiles.left - kAcross) > level.viewRight() ||
        tiles.bottom + kDown < level.viewTop() || uint16_t(tiles.top - kDown) > level.viewBottom()) {
        world.remove(shot);
        return;
    }
    world.touchAsleep(shot);
}

void drawShot(World &world, Object &shot) {
    // At a pole's hole it goes on through.
    const auto lineUp = [&](int16_t &side, int row, uint8_t FrontTile::*face) {
        const bool wide = shot.tiles.left != shot.tiles.right;
        if (side == 1 && wide) {
            if (world.level.frontTile(shot.tiles.right, row).*face == kPoleHole) {
                side = kPoleHole;
                shot.x = uint16_t(shot.x + kTile - (shot.x & 0xff));
            }
        } else if (side == kPoleHole && wide) {
            shot.x = uint16_t(shot.x & ~0xff);
        }
    };
    lineUp(shot.ground, shot.tiles.top - 1, &FrontTile::top);
    lineUp(shot.ceiling, shot.tiles.bottom + 1, &FrontTile::bottom);
    if (shot.ground == kPoleHole || shot.ceiling == kPoleHole) {
        const int by = world.stateAt(shot.state).moveY * world.ticks * shot.facingY;
        world.goY = by;
        shot.y = uint16_t(shot.y + by);
        shot.box.top = uint16_t(shot.box.top + by);
        shot.box.bottom = uint16_t(shot.box.bottom + by);
        shot.tiles.top = shot.box.top >> 8;
        shot.tiles.bottom = shot.box.bottom >> 8;
    } else if (shot.ground || shot.ceiling || shot.wallLeft || shot.wallRight) {
        burst(world, shot);
    }
    world.draw(shot);
}

// What befalls him.

void goThroughDoor(World &world, Object &keen) {
    constexpr int kSafe = 110;
    world.safeTicks = kSafe;
    keen.state = states(world).enter;
    keen.layer = Layer::kBack;
}

void spawnKeen(World &world, int x, int y, int facing) {
    Object &keen = world.keen;
    keen.kind = kind::kKeen;
    keen.activity = Activity::kAlways;
    keen.layer = Layer::kMiddle;
    keen.x = uint16_t(x * kTile);
    keen.y = uint16_t(y * kTile - 0xf1);
    keen.facingX = int16_t(facing);
    keen.facingY = 1;
    world.setState(keen, states(world).stand);
}

void kill(World &world) {
    Object &keen = world.keen;
    if (world.safeTicks != 0 || world.game.god || keen.state == states(world).frozen)
        return;
    constexpr int kSafe = 30;
    world.moon = 0;
    world.safeTicks = kSafe;
    world.viewHeld = true;
    keen.clipping = Clipping::kNone;
    keen.layer = Layer::kTop;
    const bool swims = world.level.number() == world.game.episode.waterLevel;
    const auto &ways = swims ? states(world).dieInWater : states(world).die;
    world.changeState(keen, ways[world.random() < 0x80 ? 0 : 1]);
    world.sound(sound::kDie);
    keen.speedY = -0x28;
    keen.speedX = 0x10;
}

namespace {

// What an item does, besides its look.
void giveItem(World &world, int item) {
    constexpr std::array<int, kItemCount> kSounds = {sound::kKey,    sound::kKey,    sound::kKey,       sound::kKey,
                                                     sound::kPoints, sound::kPoints, sound::kPoints,    sound::kPoints,
                                                     sound::kPoints, sound::kPoints, sound::kExtraLife, sound::kAmmo,
                                                     sound::kKeycard};
    constexpr std::array<int, kItemCount> kPoints = {0, 0, 0, 0, 100, 200, 500, 1000, 2000, 5000, 0, 0, 0};
    constexpr std::array<int, 4> kAmmo = {0, 8, 5, 5};
    Progress &progress = world.game.progress;
    world.sound(kSounds[size_t(item)]);
    world.addScore(kPoints[size_t(item)]);
    if (size_t(item) < progress.keys.size())
        ++progress.keys[size_t(item)];
    else if (item == kLifeItem)
        ++progress.lives;
    else if (item == kAmmoItem)
        progress.shots += kAmmo[size_t(progress.difficulty)];
    else if (item == kKeycardItem)
        progress.gear = true;
}

// Has something go up from a place, to show what it was worth.
void raise(World &world, int column, int row, int16_t picture) {
    Object &worth = world.add();
    worth.kind = kind::kScenery;
    worth.layer = Layer::kTop;
    worth.x = uint16_t(column * kTile);
    worth.y = uint16_t(row * kTile);
    worth.facingY = -1;
    worth.picture = picture;
    worth.own[1] = picture;
    world.setState(worth, world.game.episode.items.rising);
    worth.clipping = Clipping::kNone;
}

void takeTileItem(World &world, int column, int row, int item) {
    world.level.change(Plane::kFront, column, row, 0);
    giveItem(world, item);
    raise(world, column, row, world.game.episode.items.worth[size_t(item)]);
}

void takeDrop(World &world, int column, int row) {
    world.level.change(Plane::kFront, column, row, 0);
    world.sound(sound::kDrop);
    Object &splash = world.add();
    splash.clipping = Clipping::kNone;
    splash.layer = Layer::kTop;
    splash.kind = kind::kScenery;
    splash.x = uint16_t(column * kTile);
    splash.y = uint16_t(row * kTile);
    world.setState(splash, world.game.episode.items.splash);
    constexpr int kForLife = 100;
    Progress &progress = world.game.progress;
    if (++progress.drops != kForLife)
        return;
    progress.drops = 0;
    world.sound(sound::kExtraLife);
    ++progress.lives;
    raise(world, column, row - 1, world.game.episode.items.life);
}

} // namespace

void takeItem(World &world, Object &item) {
    const int16_t number = item.own[0];
    const auto &worth = world.game.episode.items.worth;
    if (number < 0 || size_t(number) >= worth.size() || worth[size_t(number)] == 0)
        return;
    item.kind = kind::kScenery;
    item.layer = Layer::kTop;
    item.picture = worth[size_t(number)];
    giveItem(world, number);
    world.changeState(item, world.game.episode.items.rising);
}

void touchTiles(World &world, Object &keen) {
    if (world.moon == 1)
        world.moon = 0;
    // A deadly tile changes his box, which this goes on by; but the tiles
    // looked at are still the ones in line with the box he had (0xd0e9).
    const int width = world.level.width();
    const int toNextRow = width - (keen.tiles.right - keen.tiles.left + 1);
    int at = keen.tiles.top * width + keen.tiles.left;
    for (int row = keen.tiles.top; row <= keen.tiles.bottom; ++row, at += toNextRow)
        for (int column = keen.tiles.left; column <= keen.tiles.right; ++column, ++at) {
            const int what = behaviourAt(world, at % width, at / width);
            if (what == kDeadly) {
                kill(world);
            } else if (what == kDrop) {
                takeDrop(world, column, row);
            } else if (what >= kFirstHolder && what < kFirstHolder + 4) {
                int &keys = world.game.progress.keys[size_t(what - kFirstHolder)];
                if (keen.tiles.bottom != row || keen.ground == 0 || keen.state == states(world).useKey || keys == 0)
                    return;
                const int x = column * kTile - 0x40;
                if (keen.x != x) {
                    keen.own[0] = int16_t(x);
                    keen.state = states(world).walkTo;
                    return;
                }
                --keys;
                world.changeState(keen, states(world).useKey);
            } else if (what == kMoon) {
                if (world.moon == 0)
                    world.moon = 1;
            } else if (what >= kFirstItem && what <= kLastItem) {
                takeTileItem(world, column, row, what - kFirstItem + kFirstItemNumber);
            }
        }
}

} // namespace reluva::keen::galaxy
