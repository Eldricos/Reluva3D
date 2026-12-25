// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode5/overworld.h"

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/map_walk.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::keen::galaxy::episode5 {

namespace {

constexpr uint16_t kRides = 0x137a;
constexpr uint16_t kFlagStands = 0x148a;

// What front tiles do to Keen on the map: an elevator has two doors.
constexpr int kTeleporter = 0x14;
constexpr int kLeftDoor = 0x21;
constexpr int kRightDoor = 0x22;

// His pictures as he goes up, away from us, and down; each the first of three.
constexpr int16_t kGoesUp = 0xf8;
constexpr int16_t kGoesDown = 0xfb;

// The part of the map in the asteroid ends here; the moon is below.
constexpr int kLastRow = 100;

// A place that the info layer has for a tile: where a way from there comes out.
struct Place {
    int x;
    int y;
};
Place wayOut(const World &world, int x, int y) {
    const int info = world.level.info(x, y);
    return {info >> 8, info & 0x7f};
}

// The elevator's doors, shut a bit more in each picture: two tiles each way, from the map's corner.
constexpr int kDoorPictures = 6;
constexpr int kDoorSize = 2;

void setDoor(World &world, int x, int y, int picture) {
    std::array<uint16_t, size_t(kDoorSize) * kDoorSize> tiles;
    for (int i = 0; i < kDoorSize * kDoorSize; ++i)
        tiles[size_t(i)] = uint16_t(world.level.front(picture * kDoorSize + i % kDoorSize, i / kDoorSize));
    world.level.change(Plane::kFront, {x, y, kDoorSize, kDoorSize}, tiles);
}

void showDoor(World &world, int x, int y, int picture) {
    constexpr int kFrames = 8;
    setDoor(world, x, y, picture);
    world.nextStep();
    world.game.console.frames(kFrames);
}

// Takes him a bit nearer to a tile; whether he was there.
bool walkTo(World &world, Object &keen, int x, int y) {
    if (keen.x == x && keen.y == y)
        return true;
    const auto nearer = [by = world.ticks * 2](int from, int to) {
        return uint16_t(from < to ? std::min(from + by, to) : std::max(from - by, to));
    };
    keen.y = nearer(keen.y, y);
    keen.x = nearer(keen.x, x);
    return false;
}

// How long he walks in at most.
constexpr int kWalkTicks = 130;

void teleport(World &world, int x, int y) {
    constexpr int kFirstLit = 0xa7f; // of two
    constexpr int kUnlit = 0x427;
    constexpr int kOutTicks = 90;
    Object &keen = world.keen;
    Level &level = world.level;
    const auto flicker = [&] { level.change(Plane::kFront, x, y, kFirstLit + int(world.clock >> 2 & 1)); };
    const auto draw = [&](int16_t pictures) {
        keen.picture = int16_t(pictures + int((world.clock >> 3) % 3));
        world.draw(keen);
        flicker();
    };
    world.sound(sound::kTeleport);
    for (int gone = 0; gone < kWalkTicks;) {
        world.nextStep();
        gone += world.ticks;
        if (walkTo(world, keen, x * kTile, y * kTile))
            break;
        draw(kGoesUp);
    }
    level.change(Plane::kFront, x, y, kUnlit);

    const Place to = wayOut(world, x, y);
    x = to.x;
    y = to.y;
    keen.x = uint16_t(x * kTile);
    keen.y = uint16_t(y * kTile);
    keen.facingX = 0;
    keen.facingY = 1;
    keen.own[0] = 4;
    world.setState(keen, keen.state);
    world.centreView();
    // The flags there are awake at once.
    for (Object *o = keen.next; o; o = o->next)
        if (o->activity == Activity::kAsleep && o->kind == kind::kFlag && world.inView(*o, 1)) {
            o->changed = true;
            o->activity = Activity::kAwake;
            world.draw(*o);
        }
    world.updateScoreBox();
    world.showAgain();
    world.sound(sound::kTeleport);
    for (int gone = 0; gone < kOutTicks;) {
        world.nextStep();
        gone += world.ticks;
        keen.y = uint16_t(keen.y + world.ticks * 3);
        draw(kGoesDown);
    }
    level.change(Plane::kFront, x, y, 0);
    world.goX = world.goY = 0;
    world.move(keen);
}

// Has him walk into an elevator; `door` is where its door is from there, in tiles.
void enterElevator(World &world, int x, int y, int door) {
    Object &keen = world.keen;
    for (int gone = 0; gone < kWalkTicks;) {
        world.setBox(keen);
        world.followOnMap();
        world.updateScoreBox();
        world.nextStep();
        gone += world.ticks;
        if (walkTo(world, keen, x * kTile, y * kTile))
            break;
        keen.picture = int16_t(kGoesUp + gone / 8 % 3);
        world.draw(keen);
    }
    world.sound(sound::kElevator);
    for (int picture = kDoorPictures - 1; picture >= 0; --picture)
        showDoor(world, x + door, y - 1, picture);
    world.sprites.erase(keen.sprite);
    // Where he gets out: below the door.
    const Place to = wayOut(world, x, y);
    keen.own[1] = int16_t(to.x * kTile);
    keen.own[0] = int16_t((to.y + 1) * kTile);
    keen.facingY = uint16_t(keen.own[0]) < keen.y ? -1 : 1;
    keen.facingX = uint16_t(keen.own[1]) < keen.x ? -1 : 1;
    keen.clipping = Clipping::kNone;
    keen.state = kRides;
}

void leaveElevator(World &world, Object &keen) {
    constexpr int kSteps = 32;
    keen.layer = Layer::kMiddle;
    keen.own[0] = 4;
    keen.own[1] = 3;
    keen.own[2] = 0;
    keen.facingX = keen.facingY = 0;
    keen.state = world.game.episode.map.stands;
    keen.picture = kGoesDown + 2;
    keen.clipping = Clipping::kNormal;
    const int x = keen.x / kTile;
    const int y = keen.y / kTile;
    world.followOnMap();
    world.updateScoreBox();
    world.showAgain();
    keen.y = uint16_t(keen.y - kTile);
    world.draw(keen);
    world.sound(sound::kElevator);
    for (int picture = 0; picture < kDoorPictures; ++picture)
        showDoor(world, x, y - 2, picture);
    for (int i = 0; i < kSteps; ++i) {
        keen.y = uint16_t(keen.y + kTile / kSteps);
        keen.picture = int16_t(kGoesDown + i / 4 % 3);
        world.draw(keen);
        world.nextStep();
    }
}

// Unseen, to where the elevator comes out: Object::own has how far down that is, and how far across.
void ride(World &world, Object &keen) {
    constexpr int kSpeedX = 12;
    constexpr int kSpeedY = 64;
    const int toX = uint16_t(keen.own[1]);
    const int toY = uint16_t(keen.own[0]);
    world.goY = keen.facingY * kSpeedY * world.ticks;
    if (keen.x != toX) {
        world.goX = keen.facingX * kSpeedX * world.ticks;
        const int x = uint16_t(keen.x + world.goX);
        if ((keen.facingX == 1 && x > toX) || (keen.facingX == -1 && x < toX))
            world.goX = toX - keen.x;
    }
    keen.box.left = uint16_t(keen.x + world.goX);
    keen.box.right = uint16_t(keen.box.left + kTile - 1);
    keen.box.top = uint16_t(keen.y + world.goY);
    keen.box.bottom = uint16_t(keen.box.top + kTile - 1);
    const int y = keen.box.top;
    if (keen.facingY == 1 ? y < toY : y > toY)
        return;
    world.goX = world.goY = 0;
    keen.x = uint16_t(toX);
    keen.y = uint16_t(toY);
    leaveElevator(world, keen);
}

void addFlag(World &world, int /*level*/, int x, int y) {
    Object &flag = addAt(world, kind::kFlag, Layer::kTop, x * kTile - 0x50, y * kTile - 0x1e0);
    flag.clipping = Clipping::kNone;
    flag.time = int16_t(world.random() / 0x10);
    world.setState(flag, kFlagStands);
}

// Has the elevators be open or shut, by the row Keen is in as the map starts.
void setDoors(World &world) {
    constexpr int kOpen = kDoorPictures - 1;
    constexpr int kShut = 0;
    // The levels that have to be done for the one to the top.
    constexpr std::array<size_t, 4> kNeeded = {4, 6, 8, 10};
    constexpr int kTopRow = 39;
    constexpr int kLowRow = 75;
    const auto &done = world.game.progress.done;
    const int row = world.keen.y >> 8;
    if (row < kLowRow || row > kLastRow) {
        setDoor(world, 24, 76, kShut);
        setDoor(world, 22, 55, kOpen);
    }
    if (row > kTopRow && std::ranges::all_of(kNeeded, [&](size_t level) { return done[level] != 0; }))
        setDoor(world, 26, 55, kOpen);
    if (row <= kTopRow || row > kLastRow)
        setDoor(world, 24, 30, kOpen);
}

// Puts him on the map at a place, in 16ths of a pixel.
void addKeen(World &world, uint16_t x, uint16_t y) {
    Object &keen = world.keen;
    keen.kind = galaxy::kind::kKeen;
    keen.activity = Activity::kAlways;
    keen.x = x;
    keen.y = y;
    keen.layer = Layer::kMiddle;
    standOnMap(world, keen);
    world.setState(keen, world.game.episode.map.stands);
}

} // namespace

void addOnMap(World &world, int x, int y) {
    if (world.before == Leaving::kDoneBeyond)
        return;
    const Progress &progress = world.game.progress;
    if (progress.mapX)
        addKeen(world, progress.mapX, progress.mapY);
    else
        addKeen(world, uint16_t(x * kTile), uint16_t(y * kTile));
}

void addBeyond(World &world, int x, int y) {
    if (world.before == Leaving::kDoneBeyond)
        addKeen(world, uint16_t(x * kTile), uint16_t(y * kTile));
}

bool isBelow(const World &world) {
    return world.keen.y > kLastRow * kTile;
}

void startMap(World &world) {
    clearDoneLevels(world, addFlag);
    setDoors(world);
}

void touchMap(World &world, Object &keen) {
    if (keen.own[2] != 0)
        return;
    const int x = keen.tiles.middle;
    const int y = uint16_t(keen.box.top + uint16_t(keen.box.bottom - keen.box.top) / 2) >> 8;
    switch (world.level.frontTile(x, y).behaviour) {
    case kTeleporter:
        teleport(world, x, y);
        break;
    case kLeftDoor:
        enterElevator(world, x, y, 0);
        break;
    case kRightDoor:
        enterElevator(world, x, y, -1);
        break;
    default:
        break;
    }
}

std::span<const Function<Action>> mapActions() {
    static constexpr std::array<Function<Action>, 3> kActions = {
        {{0xd304, map_actions::stand}, {0xd345, map_actions::walk}, {0xd719, ride}}};
    return kActions;
}

} // namespace reluva::keen::galaxy::episode5
