// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Item boxes, solid till they're opened, and devices, shot or bombed down
// (docs/engines/platformer/systems/objects.md#boxes-devices-and-letters).

#include "engines/platformer/game/world.h"

#include <algorithm>

namespace reluva::platformer {

namespace {

// How fast a box's pickup hops out of it, in units a tick upwards: about two thirds of a tile high.
constexpr int kPopSpeed = 36;

} // namespace

void World::placeBlocks() {
    _blocks.clear();
    for (const Actor &a : _actors) {
        // Shut, or opened and staying, a box is a wall.
        if (!a.alive || a.type != ActorType::kBox || !(a.on || a.value == 1))
            continue;
        const int tx = a.x >> 8;
        const int ty = (a.y - 1) >> 8;
        if (!_level.inside(tx, ty))
            continue;
        if (_blocks.empty())
            _blocks.assign(size_t(_level.width) * size_t(_level.height), 0);
        _blocks[size_t(ty) * size_t(_level.width) + size_t(tx)] = 1;
    }
}

Actor *World::boxAt(int tx, int ty) {
    if (_blocks.empty() || !_level.inside(tx, ty) || !_blocks[size_t(ty) * size_t(_level.width) + size_t(tx)])
        return nullptr;
    // Of two placed on one tile, the one still shut, so that it's opened in its turn.
    Actor *found = nullptr;
    for (Actor &a : _actors)
        if (a.alive && a.type == ActorType::kBox && a.x >> 8 == tx && (a.y - 1) >> 8 == ty && (!found || !found->on))
            found = &a;
    return found;
}

bool World::hitBox(Actor &box, int by, int damage) {
    if (!box.on)
        return false;
    // One that doesn't open this way only knocks.
    if (!(box.kind & by)) {
        sound(Sfx::kBump);
        return false;
    }
    box.health -= std::min(std::max(1, damage), box.health);
    box.timer = kShakeTicks;
    if (box.health > 0) {
        sound(Sfx::kBoxHit);
        return false;
    }
    openBox(box);
    return box.value == 0;
}

void World::openBox(Actor &box) {
    box.on = false;
    box.timer = kBoxBreakTicks;
    sound(Sfx::kBoxOpen);
    const Box was = box.box();
    // Its tile is open now, unless another box is on it.
    if (box.value == 0)
        placeBlocks();
    if (box.dx > 0) {
        // Its pickup hops up from where the box was, or from its top if it stays, and falls; the same every time.
        Actor &item = _actors[size_t(&box - _actors.data()) + size_t(box.dx)];
        item.state = kItemFalling;
        item.x = box.x;
        item.y = box.value == 1 ? was.top : was.bottom - kUnit;
        item.vx = 0;
        item.vy = -kPopSpeed;
        item.ground = false;
    }
    work(box.target);
    if (!box.text.empty())
        countSet(box.text, box.x, was.top);
}

bool World::bumpBox(int row, int by) {
    // The box nearest the middle of the player, of those the body spans.
    const Player &p = me();
    const int middle = p.x >> 8;
    Actor *box = boxAt(middle, row);
    for (int tx = (p.x - kPlayerHalfWidth) >> 8; !box && tx <= (p.x + kPlayerHalfWidth - 1) >> 8; ++tx)
        box = boxAt(tx, row);
    // Opened and staying, it's only a block now.
    return box && box->on && hitBox(*box, by);
}

void World::hitDevice(Actor &device, int damage) {
    device.health -= std::min(std::max(1, damage), device.health);
    device.timer = kShakeTicks;
    if (device.health > 0) {
        sound(Sfx::kDeviceHit);
        return;
    }
    device.on = false;
    sound(Sfx::kDeviceDown);
    Actor zap;
    zap.type = ActorType::kZap;
    zap.x = device.x;
    zap.y = device.y - device.height / 2 + 4 * kUnit;
    zap.halfWidth = 4 * kUnit;
    zap.height = 8 * kUnit;
    zap.timer = kZapTicks;
    add(zap);
    if (device.points > 0)
        addScore(device.points, device.x, device.y - device.height);
    work(device.target);
    if (!device.text.empty())
        countSet(device.text, device.x, device.y - device.height);
}

} // namespace reluva::platformer
