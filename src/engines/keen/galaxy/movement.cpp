// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/world.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// How everything in a level moves, and what stops it. See
// docs/engines/keen/systems/galaxy-steps.md#clipping.

namespace reluva::keen::galaxy {

namespace {

constexpr int kFastest = 0x46; // of anything that falls
// The most that anything goes in a step, a little less than a tile.
constexpr int kMostGo = 0xef;
// How far down an object kept on the ground is sent besides, to find it.
constexpr int kReach = 0x10;

// Where a slope's surface is under each pixel, from the tile's top: that of
// a tile's side by its number, the lowest three bits of what FrontTile has.
int slope(int side, int pixel) {
    constexpr std::array<std::array<int, 2>, 8> kEnds = {
        {{256, 0}, {0, 0}, {0, 8}, {128, 8}, {0, 16}, {120, -8}, {248, -8}, {240, -16}}};
    const auto &[start, step] = kEnds[size_t(side & 7)];
    return start + step * pixel;
}

// Calls `tick` for each of a step's ticks; every other one speeds things up.
template<typename Tick>
void eachTick(const World &world, Tick tick) {
    for (uint32_t at = world.clock - uint32_t(world.ticks); at != world.clock; ++at)
        tick((at & 1) != 0);
}

} // namespace

// Speeds.

void World::fallBy(Object &object, int by) {
    bool turned = false;
    eachTick(*this, [&](bool faster) {
        if (turned)
            return;
        if (faster) {
            // At the top of a rise the rest of the step is lost (0xb085).
            if (object.speedY < 0 && object.speedY >= -by) {
                goY += object.speedY;
                object.speedY = 0;
                turned = true;
                return;
            }
            object.speedY = int16_t(std::min(object.speedY + by, kFastest));
        }
        goY += object.speedY;
    });
}

void World::glide(const Object &object) {
    goY += object.speedY * ticks;
}

void World::accelerateX(Object &object, int by, int most) {
    eachTick(*this, [&](bool faster) {
        if (faster)
            object.speedX = int16_t(std::clamp(object.speedX + by, -most, most));
        goX += object.speedX;
    });
}

void World::accelerateY(Object &object, int by, int most) {
    eachTick(*this, [&](bool faster) {
        if (faster)
            object.speedY = int16_t(std::clamp(object.speedY + by, -most, most));
        goY += object.speedY;
    });
}

void World::accelerateFacing(Object &object, int by, int most) {
    bool left = object.speedX < 0;
    eachTick(*this, [&](bool faster) {
        if (faster) {
            const int speed = object.speedX + by;
            if ((speed < 0) != left) {
                left = speed < 0;
                object.facingX = left ? -1 : 1;
            }
            object.speedX = int16_t(std::clamp(speed, -most, most));
        }
        goX += object.speedX;
    });
}

void World::slowDown(Object &object) {
    const bool left = object.speedX < 0;
    const int by = object.speedX > 0 ? -1 : left ? 1 : 0;
    eachTick(*this, [&](bool slower) {
        if (slower) {
            const int speed = object.speedX + by;
            object.speedX = int16_t((speed < 0) == left ? speed : 0);
        }
        goX += object.speedX;
    });
}

// Boxes.

void World::setBox(Object &object) const {
    const Sprite &sprite = game.sprite(object.picture);
    Box &box = object.box;
    box.left = uint16_t(object.x + sprite.left);
    box.right = uint16_t(object.x + sprite.right);
    box.top = uint16_t(object.y + sprite.top);
    box.bottom = uint16_t(object.y + sprite.bottom);
    box.middle = uint16_t(box.left + uint16_t(box.right - box.left) / 2);
}

void World::setTiles(Object &object) {
    const Box &box = object.box;
    object.tiles = {uint16_t(box.left >> 8), uint16_t(box.top >> 8), uint16_t(box.right >> 8),
                    uint16_t(box.bottom >> 8), uint16_t(box.middle >> 8)};
}

World::Before World::moveBox(Object &object) const {
    const Box box = object.box;
    const Box tiles = object.tiles;
    setBox(object);
    setTiles(object);
    return {tiles, int16_t(object.box.top - box.top), int16_t(object.box.bottom - box.bottom),
            int16_t(object.box.middle - box.middle)};
}

void World::shiftX(Object &object, int by) const {
    object.x = uint16_t(object.x + by);
    object.box.left = uint16_t(object.box.left + by);
    object.box.right = uint16_t(object.box.right + by);
    object.tiles.left = object.box.left >> 8;
    object.tiles.right = object.box.right >> 8;
}

void World::shiftY(Object &object, int by) const {
    object.y = uint16_t(object.y + by);
    object.box.top = uint16_t(object.box.top + by);
    object.box.bottom = uint16_t(object.box.bottom + by);
    object.tiles.top = object.box.top >> 8;
    object.tiles.bottom = object.box.bottom >> 8;
}

void World::limitGo(int mostDown) {
    goX = std::clamp(int(int16_t(goX)), -kMostGo, kMostGo);
    goY = std::clamp(int(int16_t(goY)), -kMostGo, mostDown);
}

// What the map does.

void World::clipVertically(Object &object, const Before &before) const {
    const int pixel = (object.box.middle & 0xf0) >> 4;
    const int middle = object.tiles.middle;
    const int most = -std::abs(before.middle) - before.bottom - kReach;
    for (int row = before.tiles.bottom - 1; row >= 0 && row <= object.tiles.bottom; ++row) {
        const int side = level.frontTile(middle, row).top;
        const int by = row * kTile + slope(side, pixel) - 1 - object.box.bottom;
        if (side == 0 || by >= 0 || by < most)
            continue;
        object.ground = int16_t(side);
        shiftY(object, by);
        return;
    }
    const int least = std::abs(before.middle) - before.top + kReach;
    for (int row = before.tiles.top + 1; row >= object.tiles.top && row >= 0; --row) {
        const int side = level.frontTile(middle, row).bottom;
        const int by = (row + 1) * kTile - slope(side, pixel) - object.box.top;
        if (side == 0 || by <= 0 || by > least || std::abs(goY + by) >= kTile)
            continue;
        object.ceiling = int16_t(side);
        shiftY(object, by);
    }
}

void World::clipSideways(Object &object) const {
    // Not by the tiles of slopes it's on or under.
    const int top = object.tiles.top + (object.ceiling > 1 ? 1 : 0);
    const int bottom = object.tiles.bottom - (object.ground > 1 ? 1 : 0);
    for (int row = top; row <= bottom; ++row) {
        object.wallLeft = level.frontTile(object.tiles.left, row).right;
        if (object.wallLeft) {
            shiftX(object, (object.tiles.left + 1) * kTile - object.box.left);
            return;
        }
    }
    for (int row = top; row <= bottom; ++row) {
        object.wallRight = level.frontTile(object.tiles.right, row).left;
        if (object.wallRight) {
            shiftX(object, object.tiles.right * kTile - 1 - object.box.right);
            return;
        }
    }
}

void World::keepOnSlope(Object &object, int bottomMoved) const {
    const bool right = object.facingX == 1;
    const int row = object.tiles.bottom;
    const int column = right ? object.tiles.right : object.tiles.left;
    const auto wall = [&](int y) {
        const FrontTile &tile = level.frontTile(column, y);
        return right ? tile.left : tile.right;
    };
    if (wall(row - 2) || wall(row - 1) || level.frontTile(column, row - 1).top)
        return;
    if (level.frontTile(column, row).top != 1)
        return;
    const int by = row * kTile + slope(1, right ? 0 : 15) - 1 - object.box.bottom;
    if (by > 0 || -bottomMoved > by)
        return;
    object.ground = 1;
    shiftY(object, by);
    shiftX(object, (right ? object.box.right : object.box.left) - object.box.middle);
}

void World::keepUnderSlope(Object &object, int topMoved) const {
    const bool right = object.facingX == 1;
    const int row = object.tiles.top;
    const int column = right ? object.tiles.right : object.tiles.left;
    const auto wall = [&](int y) {
        const FrontTile &tile = level.frontTile(column, y);
        return right ? tile.left : tile.right;
    };
    if (wall(row + 2) || wall(row + 3) || level.frontTile(column, row + 1).bottom)
        return;
    const int side = level.frontTile(column, row).bottom;
    const int by = (row + 1) * kTile - slope(side, right ? 0 : 15) - object.box.top;
    if (side == 0 || by < 0 || -topMoved < by)
        return;
    object.ceiling = int16_t(side);
    shiftY(object, by);
}

void World::move(Object &object) {
    const uint16_t x = object.x;
    const uint16_t y = object.y;
    // Without a state it is too: the program takes what its data starts with for one.
    const bool pressed = !object.state || known(object.state).state.pressed;
    const bool carried = pressed && object.ground == kCarried;
    if (pressed) {
        constexpr int kCarriedDown = 0x91;
        goY = carried ? kCarriedDown : std::abs(int(int16_t(goX))) + kReach;
    }
    limitGo(0xff);
    object.x = uint16_t(object.x + goX);
    object.y = uint16_t(object.y + goY);
    object.changed = true;
    if (object.picture == 0)
        return;
    const Before before = moveBox(object);
    object.wallRight = object.ceiling = object.wallLeft = object.ground = 0;
    if (object.clipping != Clipping::kNone) {
        clipVertically(object, before);
        if (&object == &keen && !slopesOff) {
            if (object.ground == 0 && before.bottom > 0)
                keepOnSlope(object, before.bottom);
            if (object.ceiling == 0 && before.top < 0)
                keepUnderSlope(object, before.top);
        }
        clipSideways(object);
    }
    // Over an edge: it stays as high as it was, unless it was carried.
    if (pressed && !carried && object.ground == 0) {
        object.y = y;
        object.x = uint16_t(x + goX);
        setBox(object);
        setTiles(object);
    }
    object.moveX = int16_t(object.moveX + object.x - x);
    object.moveY = int16_t(object.moveY + object.y - y);
}

bool World::isClear(const Object &object) const {
    for (int row = object.tiles.top; row <= object.tiles.bottom; ++row)
        for (int column = object.tiles.left; column <= object.tiles.right; ++column) {
            const FrontTile &tile = level.frontTile(column, row);
            if (tile.top || tile.right || tile.bottom || tile.left)
                return false;
        }
    return true;
}

void World::moveWhole(Object &object) {
    const uint16_t x = object.x;
    const uint16_t y = object.y;
    limitGo(kMostGo);
    object.x = uint16_t(object.x + goX);
    object.y = uint16_t(object.y + goY);
    object.changed = true;
    const WholeSize size = game.episode.wholeSize(object.kind);
    Box &box = object.box;
    box.left = object.x;
    box.right = uint16_t(object.x + size.width);
    box.top = object.y;
    box.bottom = uint16_t(object.y + size.height);
    const uint16_t middle = object.tiles.middle;
    setTiles(object);
    object.tiles.middle = middle;
    object.wallRight = object.ceiling = object.wallLeft = object.ground = 0;
    const auto side = [&] { (goX > 0 ? object.wallRight : object.wallLeft) = 1; };
    if (!isClear(object)) {
        shiftX(object, -goX);
        if (isClear(object)) {
            side();
        } else {
            (goY > 0 ? object.ground : object.ceiling) = 1;
            shiftX(object, goX);
            shiftY(object, -goY);
            if (!isClear(object)) {
                shiftX(object, -goX);
                side();
            }
        }
    }
    object.moveX = int16_t(object.moveX + object.x - x);
    object.moveY = int16_t(object.moveY + object.y - y);
    setBox(object);
}

void World::push(Object &object) {
    const uint16_t x = object.x;
    const uint16_t y = object.y;
    object.x = uint16_t(object.x + goX);
    object.y = uint16_t(object.y + goY);
    object.changed = true;
    if (object.picture == 0)
        return;
    const Before before = moveBox(object);
    if (object.clipping != Clipping::kNone) {
        clipVertically(object, before);
        clipSideways(object);
    }
    object.moveX = int16_t(object.moveX + object.x - x);
    object.moveY = int16_t(object.moveY + object.y - y);
}

// What objects do to each other.

void World::standOn(Object &object, Object &other) {
    const int moved = int16_t(object.moveY - other.moveY);
    const int in = int16_t(object.box.bottom - other.box.top);
    if (in < 0 || in > moved)
        return;
    if (&object == &keen)
        carrier = &other;
    goY = -in;
    // Off whatever ground it's kept on.
    Known &state = _known.at(object.state);
    const bool pressed = state.state.pressed;
    state.state.pressed = false;
    move(object);
    state.state.pressed = pressed;
    if (object.ceiling == 0)
        object.ground = kCarried;
}

void World::blockBy(Object &object, Object &other) {
    const int moved = int16_t(other.moveX - object.moveX);
    const int inLeft = int16_t(other.box.right - object.box.left);
    const int inRight = int16_t(object.box.right - other.box.left);
    goX = goY = 0;
    if (inLeft > 0 && inLeft <= moved + 1) {
        goX = inLeft;
        object.speedX = 0;
        push(object);
        object.wallLeft = 1;
        return;
    }
    if (inRight > 0 && inRight <= 1 - moved) {
        goX = -inRight;
        object.speedX = 0;
        push(object);
        object.wallRight = 1;
        return;
    }
    const int fell = int16_t(object.moveY - other.moveY);
    const int inTop = int16_t(other.box.bottom - object.box.top);
    const int inBottom = int16_t(object.box.bottom - other.box.top);
    if (inBottom >= 0 && inBottom <= fell) {
        if (&object == &keen)
            carrier = &other;
        goY = -inBottom;
        push(object);
        if (object.ceiling == 0)
            object.ground = kCarried;
    } else if (inTop >= 0 && inTop <= fell) {
        goY = inTop;
        move(object);
        object.ceiling = kCarried;
    }
}

void World::pushAside(Object &object, const Object &other) {
    const int moved = int16_t(other.moveX - object.moveX);
    const int inLeft = int16_t(other.box.right - object.box.left);
    const int inRight = int16_t(object.box.right - other.box.left);
    // goY is still what the last object run had.
    if (inLeft > 0 && inLeft <= moved) {
        goX = inLeft;
        move(object);
        object.wallLeft = 1;
    } else if (inRight > 0 && inRight <= -moved) {
        goX = -inRight;
        move(object);
        object.wallRight = 1;
    }
}

} // namespace reluva::keen::galaxy
