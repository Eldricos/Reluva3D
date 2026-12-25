// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/creatures.h"

#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"

namespace reluva::keen::galaxy {

Object &addAt(World &world, int16_t kind, Layer layer, int x, int y) {
    Object &object = world.add();
    object.kind = kind;
    object.layer = layer;
    object.x = uint16_t(x);
    object.y = uint16_t(y);
    return object;
}

Object &addPassing(World &world, int16_t kind, Layer layer, int x, int y) {
    Object &object = addAt(world, kind, layer, x, y);
    object.activity = Activity::kUntilOutside;
    return object;
}

int16_t eitherWay(World &world) {
    return world.random() < 0x80 ? 1 : -1;
}

int16_t wayToKeen(const World &world, const Object &object) {
    return object.x < world.keen.x ? 1 : -1;
}

bool atWall(const Object &object) {
    return (object.facingX == 1 && object.wallRight) || (object.facingX == -1 && object.wallLeft);
}

void turnBack(World &world, Object &object, int back) {
    object.x = uint16_t(object.x - back);
    object.facingX = int16_t(-object.facingX);
    object.skips = int16_t(world.random() >> 5);
    world.changeState(object, object.state);
}

void stun(World &world, Object &creature, Object &shot, uint16_t state) {
    burst(world, shot);
    creature.own = {0, 0, 0, creature.kind};
    world.changeState(creature, state);
    creature.kind = world.game.episode.stunnedKind;
}

namespace creature_actions {

void fallAndGo(World &world, Object &object) {
    world.fall(object);
    world.goX = object.speedX * world.ticks;
}

void fallSlowlyAndGo(World &world, Object &object) {
    world.fallSlowly(object);
    world.goX = object.speedX * world.ticks;
}

void goOn(World &world, Object &object) {
    world.goX = object.speedX * world.ticks;
    world.goY = object.speedY * world.ticks;
}

void showAgain(World & /*world*/, Object &object) {
    object.changed = true;
}

void hurt(World &world, Object & /*object*/, Object &other) {
    if (other.kind == kind::kKeen)
        kill(world);
}

void drawWalker(World &world, Object &object) {
    if (atWall(object) || object.ground == 0)
        turnBack(world, object, object.moveX);
    world.draw(object);
}

void drawCarefulWalker(World &world, Object &object) {
    if (atWall(object))
        turnBack(world, object, object.moveX);
    else if (object.ground == 0 || (object.ground & ~7) != 0)
        turnBack(world, object, object.moveX * 2);
    world.draw(object);
}

void drawStunned(World &world, Object &object) {
    constexpr int kTurn = 10;
    constexpr int kPictures = 3;
    if (object.wallRight || object.wallLeft)
        object.speedX = 0;
    if (object.ceiling)
        object.speedY = 0;
    if (object.ground) {
        object.speedX = object.speedY = 0;
        if (const uint16_t next = world.stateAt(object.state).next)
            world.changeState(object, next);
    }
    world.draw(object);
    int16_t &time = object.own[0];
    int16_t &picture = object.own[1];
    time = int16_t(time + world.ticks);
    if (time > kTurn) {
        time -= kTurn;
        if (++picture == kPictures)
            picture = 0;
    }
    const Episode &episode = world.game.episode;
    const StarsPlace stars = episode.stars(object.own[3]);
    world.draw(object.extras[0], object.x + stars.x, object.y + stars.y, episode.starsPicture + picture, Layer::kTop);
}

void drawMissile(World &world, Object &object) {
    if (object.ground || object.wallLeft || object.ceiling || object.wallRight)
        world.remove(object);
    else
        world.draw(object);
}

} // namespace creature_actions

} // namespace reluva::keen::galaxy
