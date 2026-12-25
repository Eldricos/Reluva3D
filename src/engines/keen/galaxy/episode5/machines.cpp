// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 5's machines, but for those that only fly to and fro.

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode5/creatures.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/episode5/things.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::keen::galaxy::episode5 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kNone;
using galaxy::kind::kShot;

// Whether Keen is near one, in 16ths of a pixel from its place.
struct Reach {
    int left;
    int right;
    int above;
    int below;
};
bool isKeenNear(const World &world, const Object &object, const Reach &reach) {
    const int x = int16_t(world.keen.x - object.x);
    const int y = int16_t(world.keen.y - object.y);
    return x >= -reach.left && x <= reach.right && y >= -reach.above && y <= reach.below;
}

// What most of them do: they kill Keen, and take no harm from his shots.
void hardTouch(World &world, Object & /*object*/, Object &other) {
    if (other.kind == kShot)
        burst(world, other);
    else if (other.kind == kKeen)
        kill(world);
}

// Volte-Faces, which a shot only stops for a while.

constexpr uint16_t kVolteFaceGoes = 0x1ccc;
constexpr uint16_t kVolteFaceStopped = 0x1d44;

void volteFaceGo(World &world, Object &volteFace) {
    constexpr int kSpeed = 0x20;
    followTrack(world, volteFace, kSpeed, 0);
}

void volteFaceTouch(World &world, Object &volteFace, Object &other) {
    if (other.kind == kKeen) {
        kill(world);
    } else if (other.kind == kShot) {
        burst(world, other);
        world.changeState(volteFace, kVolteFaceStopped);
    }
}

// Shikadi Mines go after Keen from tile to tile, and burst close to him. In
// Object::own are, after an unused one, where its eye is in it, and in speedX
// how far it still has to go to the next tile.

constexpr uint16_t kMineGoes = 0x2608;
constexpr uint16_t kMineLooks = 0x2626;
constexpr uint16_t kMineTurnsEye = 0x2644;
constexpr uint16_t kMineBursts = 0x2662;
constexpr uint16_t kMinePiece = 0x2716;
constexpr int16_t kEyeX = 0x100;
constexpr int16_t kEyeY = 0xd0;

// The four ways are up, right, down and left, from 0.
constexpr int kWays = 4;
constexpr int kNoWay = 8;

// Has one face a way if there's room for it.
bool faceIfFree(const World &world, Object &mine, int way) {
    constexpr int kWidth = 3;
    constexpr int kHeight = 2;
    constexpr std::array<std::array<int16_t, 2>, kWays> kTo = {{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
    const auto [toX, toY] = kTo[size_t(way)];
    const int left = (uint16_t(mine.x + world.goX) >> 8) + toX;
    const int top = (uint16_t(mine.y + world.goY) >> 8) + toY;
    for (int y = top; y < top + kHeight; ++y)
        for (int x = left; x < left + kWidth; ++x) {
            const FrontTile &tile = world.level.frontTile(x, y);
            if (tile.top || tile.right || tile.bottom || tile.left)
                return false;
        }
    mine.facingX = toX;
    mine.facingY = toY;
    return true;
}

// Chooses the next way: towards Keen, first the way in which he's nearer, and back only if there's no other.
void chooseWay(World &world, Object &mine) {
    const int now = mine.facingX == 1 ? 1 : mine.facingX == -1 ? 3 : mine.facingY == -1 ? 0 : 2;
    const int back = (now + 2) % kWays;
    const int x = int16_t(world.keen.x - (mine.x + world.goX));
    const int y = int16_t(world.keen.y - (mine.y + world.goY));
    int first = y > 0 ? 2 : y < 0 ? 0 : kNoWay;
    int second = x > 0 ? 1 : x < 0 ? 3 : kNoWay;
    if (std::abs(y) > std::abs(x))
        std::swap(first, second);
    for (const int way : {first, second})
        if (way != back && way != kNoWay && faceIfFree(world, mine, way))
            return;
    if (faceIfFree(world, mine, now))
        return;
    const bool upwards = world.random() > 0x80;
    for (int i = 0; i < kWays; ++i) {
        const int way = upwards ? i : kWays - 1 - i;
        if (way != back && faceIfFree(world, mine, way))
            return;
    }
    faceIfFree(world, mine, back);
}

void burstMine(World &world, Object &mine) {
    mine.state = kMineBursts;
    world.sprites.erase(mine.extras[0]);
}

void mineGo(World &world, Object &mine) {
    constexpr int kSpeed = 10;
    if (isKeenNear(world, mine, {.left = 0x200, .right = 0x500, .above = 0x300, .below = 0x50})) {
        world.sound(sound::kMineBursts);
        burstMine(world, mine);
        return;
    }
    const auto go = [&](int by) {
        world.goX += mine.facingX * by;
        world.goY += mine.facingY * by;
    };
    int by = world.ticks * kSpeed;
    if (mine.speedX <= by) {
        world.goX = world.goY = 0;
        go(mine.speedX);
        const int wayX = mine.facingX;
        const int wayY = mine.facingY;
        chooseWay(world, mine);
        by -= mine.speedX;
        mine.speedX = kTile;
        if (mine.facingX != wayX || mine.facingY != wayY) {
            mine.state = kMineLooks;
            return;
        }
    }
    mine.speedX = int16_t(mine.speedX - by);
    go(by);
}

// Moves its eye towards a place in it, and goes on to the next state for each of the two that's reached.
void moveEye(World &world, Object &mine, int toX, int toY) {
    constexpr Reach kNear = {.left = 0x200, .right = 0x300, .above = 0x300, .below = 0x300};
    if (isKeenNear(world, mine, kNear)) {
        burstMine(world, mine);
        return;
    }
    mine.changed = true;
    const auto move = [&](int16_t &at, int to) {
        if (at == to)
            return;
        const int by = world.ticks * 4;
        at = int16_t(at < to ? std::min(at + by, to) : std::max(at - by, to));
        if (at == to)
            mine.state = world.stateAt(mine.state).next;
    };
    move(mine.own[1], toX);
    move(mine.own[2], toY);
}

void mineLook(World &world, Object &mine) {
    moveEye(world, mine, kEyeX, kEyeY);
}

void mineTurnEye(World &world, Object &mine) {
    moveEye(world, mine, kEyeX + mine.facingX * 0x80, kEyeY + mine.facingY * 0x80);
}

void mineBurst(World &world, Object &mine) {
    world.sound(sound::kMineBursts);
    const auto throwPiece = [&](int x, int speedX, int speedY) {
        Object &piece = addAt(world, kNone, Layer::kBack, mine.x + x, mine.y);
        piece.speedX = int16_t(speedX);
        piece.speedY = int16_t(speedY);
        world.setState(piece, kMinePiece);
    };
    const int first = world.random();
    throwPiece(0, -(first >> 3), -0x30);
    const int second = world.random();
    throwPiece(0x100, second >> 3, -0x30);
    const int third = world.random();
    throwPiece(0, (third >> 4) + 0x28, -0x18);
    const int fourth = world.random();
    throwPiece(0x100, -0x28 - (fourth >> 4), -0x18);
    throwPiece(0, 0x18, 0x10);
    throwPiece(0x100, 0x18, 0x10);
}

void mineTouch(World &world, Object & /*mine*/, Object &other) {
    if (other.kind == kShot)
        burst(world, other);
}

void pieceTouch(World &world, Object & /*piece*/, Object &other) {
    if (other.kind == kShot)
        burst(world, other);
    else if (other.kind == kKeen)
        kill(world);
    else if (other.kind == kind::kMachine)
        breakMachine(world, other);
}

void drawMine(World &world, Object &mine) {
    constexpr int kEye = 379;
    world.draw(mine);
    world.draw(mine.extras[0], mine.x + mine.own[1], mine.y + mine.own[2], kEye, Layer::kFront);
}

// Robo Reds shoot ten times once they see Keen, or are shot at.

constexpr uint16_t kRobotGoes = 0x2734;
constexpr uint16_t kRobotAims = 0x2752;
constexpr uint16_t kRobotShot = 0x27ac;
constexpr uint16_t kRobotShotHits = 0x27e8;
constexpr int16_t kRobotShots = 10;

void robotGo(World &world, Object &robot) {
    const Box &keen = world.keen.box;
    if ((robot.x & 0x40) != 0 || keen.bottom <= robot.box.top || keen.top >= robot.box.bottom)
        return;
    if (world.random() >= 0x10)
        return;
    robot.facingX = robot.x > world.keen.x ? -1 : 1;
    robot.own[0] = kRobotShots;
    robot.state = kRobotAims;
}

void robotShoot(World &world, Object &robot) {
    constexpr int kSpeed = 0x3c;
    constexpr int kBack = 0x40;
    if (--robot.own[0] == 0)
        robot.state = kRobotGoes;
    const int x = robot.facingX == 1 ? robot.x + 0x380 : robot.x;
    if (Object *shot = shootFrom(world, x, robot.y + 0x200, kRobotShot)) {
        shot->speedX = int16_t(robot.facingX * kSpeed);
        shot->speedY = robot.own[0] & 1 ? 8 : -8;
        world.sound(sound::kEnemyShoots);
        world.goX = robot.facingX == 1 ? -kBack : kBack;
    }
}

void robotTouch(World &world, Object &robot, Object &other) {
    if (other.kind == kShot) {
        burst(world, other);
        robot.facingX = world.keen.x > robot.x ? 1 : -1;
        robot.own[0] = kRobotShots;
        world.changeState(robot, kRobotAims);
    } else if (other.kind == kKeen) {
        kill(world);
    }
}

void robotShotTouch(World &world, Object &shot, Object &other) {
    if (other.kind != kKeen)
        return;
    kill(world);
    world.changeState(shot, kRobotShotHits);
}

void drawRobotShot(World &world, Object &shot) {
    if (hitsAnything(shot)) {
        world.sound(sound::kEnemyShotHits);
        world.changeState(shot, kRobotShotHits);
    }
    world.draw(shot);
}

// Spirogrips turn where they are, and fly off the way they point.

constexpr uint16_t kSpirogripStarts = 0x2824;

void spirogripTurn(World &world, Object &spirogrip) {
    // By where they point: what they turn in, and what they fly in.
    constexpr std::array<std::array<uint16_t, 2>, 4> kFlights = {
        {{0x2932, 0x2a5e}, {0x296e, 0x2a40}, {0x29aa, 0x2a04}, {0x29e6, 0x2a22}}};
    if (world.random() > 0x14)
        return;
    world.sound(sound::kSpirogripFlies);
    for (const auto &[turns, flies] : kFlights)
        if (spirogrip.state == turns) {
            spirogrip.state = flies;
            return;
        }
}

void drawFlyingSpirogrip(World &world, Object &spirogrip) {
    world.draw(spirogrip);
    if (hitsAnything(spirogrip)) {
        world.changeState(spirogrip, world.stateAt(spirogrip.state).next);
        world.sound(sound::kSpirogripLands);
    }
}

} // namespace

Object *shootFrom(World &world, int x, int y, uint16_t state) {
    Object &shot = addPassing(world, kind::kEnemyShot, Layer::kBack, x, y);
    world.setState(shot, state);
    if (world.isClear(shot))
        return &shot;
    world.remove(shot);
    return nullptr;
}

bool hitsAnything(const Object &object) {
    return object.ground || object.wallLeft || object.ceiling || object.wallRight;
}

void addVolteFace(World &world, int x, int y) {
    Object &volteFace = addAt(world, kind::kVolteFace, Layer::kFront, x * kTile, y * kTile);
    volteFace.activity = Activity::kAlways;
    volteFace.clipping = Clipping::kNone;
    world.setState(volteFace, kVolteFaceGoes);
    // It starts on its track, whose way there is the one it's come to by.
    constexpr int kFirstWay = 0x5b;
    const Level &level = world.level;
    const int way = level.info(x - 1, y) == kFirstWay + 1   ? 1
                    : level.info(x + 1, y) == kFirstWay + 3 ? 3
                    : level.info(x, y - 1) == kFirstWay + 2 ? 2
                                                            : 0;
    world.level.set(Plane::kInfo, x, y, kFirstWay + way);
    volteFace.own[0] = int16_t(way);
    volteFace.own[1] = kTile;
}

void addMine(World &world, int x, int y) {
    Object &mine = addAt(world, kind::kMine, Layer::kBack, x * kTile, y * kTile - 0x1f1);
    mine.clipping = Clipping::kNone;
    mine.own[1] = kEyeX;
    mine.own[2] = kEyeY;
    world.setState(mine, kMineTurnsEye);
    mine.speedX = kTile;
    for (int way = 0; way < kWays; ++way)
        if (faceIfFree(world, mine, way))
            break;
}

void addRoboRed(World &world, int x, int y) {
    Object &robot = addAt(world, kind::kRoboRed, Layer::kBack, x * kTile, y * kTile - 0x400);
    robot.facingX = eitherWay(world);
    world.setState(robot, kRobotGoes);
}

void addSpirogrip(World &world, int x, int y) {
    Object &spirogrip = addAt(world, kind::kSpirogrip, Layer::kBack, x * kTile, y * kTile - 0x100);
    spirogrip.facingX = 1;
    spirogrip.facingY = 1;
    world.setState(spirogrip, kSpirogripStarts);
}

std::span<const Function<Action>> machineActions() {
    static constexpr std::array<Function<Action>, 11> kActions = {{{0x10b9e, volteFaceGo},
                                                                   {0x11faa, mineGo},
                                                                   {0x12147, mineLook},
                                                                   {0x12266, mineTurnEye},
                                                                   {0x123c3, mineBurst},
                                                                   {0x1254e, drawMine},
                                                                   {0x125fc, robotGo},
                                                                   {0x126a1, robotShoot},
                                                                   {0x12749, drawRobotShot},
                                                                   {0x127ea, spirogripTurn},
                                                                   {0x12843, drawFlyingSpirogrip}}};
    return kActions;
}

std::span<const Function<Contact>> machineContacts() {
    static constexpr std::array<Function<Contact>, 6> kContacts = {{{0x10dbd, volteFaceTouch},
                                                                    {0x1207e, mineTouch},
                                                                    {0x12096, pieceTouch},
                                                                    {0x1264d, robotTouch},
                                                                    {0x12726, robotShotTouch},
                                                                    {0x129a1, hardTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode5
