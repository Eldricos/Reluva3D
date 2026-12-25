// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 4's creatures that fly.

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/creatures.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/sound_numbers.h"

#include <array>

namespace reluva::keen::galaxy::episode4 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kScenery;
using galaxy::kind::kShot;

// Council page's birds: an egg breaks into an eagle and three pieces of shell.

constexpr uint16_t kEggLies = 0x2120;
constexpr uint16_t kEggBroken = 0x213e;
constexpr uint16_t kEagleHatches = 0x21b6;
constexpr uint16_t kEagleWalks = 0x21d4;
constexpr uint16_t kEagleFlies = 0x224c;
constexpr uint16_t kEagleStunned = 0x22e2;

void hatch(World &world, int x, int y) {
    Object &eagle = addAt(world, kind::kEagle, Layer::kMiddle, x, y);
    eagle.facingX = wayToKeen(world, eagle);
    eagle.facingY = 1;
    world.setState(eagle, kEagleHatches);
}

void eggTouch(World &world, Object &egg, Object &other) {
    if (other.kind != kShot && other.kind != kKeen)
        return;
    if (other.kind == kShot)
        burst(world, other);
    egg.kind = kScenery;
    egg.activity = Activity::kUntilOutside;
    world.changeState(egg, kEggBroken);
    hatch(world, egg.x, egg.y - 0x80);
    struct Piece {
        int16_t speedX;
        int16_t speedY;
        uint16_t state;
    };
    constexpr std::array<Piece, 3> kPieces = {{{-0x1c, -0x28, 0x215c}, {0x1c, -0x28, 0x217a}, {0, -0x38, 0x2198}}};
    for (const Piece &piece : kPieces) {
        Object &shell = addPassing(world, kScenery, Layer::kMiddle, egg.x, egg.y);
        shell.speedX = piece.speedX;
        shell.speedY = piece.speedY;
        world.setState(shell, piece.state);
    }
}

void drawShell(World &world, Object &shell) {
    if (shell.ground)
        shell.speedX = shell.speedY = 0;
    world.draw(shell);
}

void eagleGetUp(World & /*world*/, Object &eagle) {
    eagle.kind = kind::kEagle;
}

void eagleWalk(World &world, Object &eagle) {
    eagle.facingX = wayToKeen(world, eagle);
    if (eagle.box.bottom < uint16_t(world.keen.box.bottom + 0x300) || world.keen.ground == 0)
        return;
    if (!world.fits(eagle, kEagleFlies))
        return;
    eagle.state = kEagleFlies;
    eagle.clipping = Clipping::kWhole;
    eagle.speedY = -8;
    eagle.own[0] = 0;
}

void eagleFly(World &world, Object &eagle) {
    if (eagle.own[0] == 0)
        eagle.facingX = wayToKeen(world, eagle);
    world.accelerateX(eagle, eagle.facingX, 0x10);
    world.accelerateY(eagle, eagle.y < world.keen.y ? 1 : -1, 0x10);
}

void eagleTouch(World &world, Object &eagle, Object &other) {
    if (other.kind == kKeen) {
        kill(world);
    } else if (other.kind == kShot) {
        eagle.speedX = 0;
        eagle.clipping = Clipping::kNormal;
        stun(world, eagle, other, kEagleStunned);
    }
}

void stunnedEagleTouch(World &world, Object &eagle, Object &other) {
    if (other.kind != kShot)
        return;
    eagle.speedX = 0;
    stun(world, eagle, other, kEagleStunned);
}

void drawWalkingEagle(World &world, Object &eagle) {
    if (atWall(eagle))
        turnBack(world, eagle, eagle.moveX);
    if (eagle.ground == 0) {
        eagle.speedY = -0x10;
        eagle.clipping = Clipping::kWhole;
        world.changeState(eagle, kEagleFlies);
    }
    world.draw(eagle);
}

void drawFallingEagle(World &world, Object &eagle) {
    if (eagle.ground)
        world.changeState(eagle, kEagleWalks);
    world.draw(eagle);
}

void drawFlyingEagle(World &world, Object &eagle) {
    int16_t &stopped = eagle.own[0]; // it doesn't turn to Keen until it's free
    if ((eagle.ceiling || eagle.ground) && stopped == 0)
        ++stopped;
    if ((eagle.wallLeft && eagle.speedX < 0) || (eagle.wallRight && eagle.speedX > 0)) {
        eagle.speedX = 0;
        eagle.facingX = int16_t(-eagle.facingX);
    }
    if (eagle.ground == 1 && uint16_t(world.keen.box.bottom - eagle.box.bottom) < 0x80) {
        const uint16_t flying = eagle.state;
        eagle.clipping = Clipping::kNormal;
        world.changeState(eagle, kEagleWalks);
        world.goX = 0;
        world.goY = 0x80;
        world.push(eagle);
        if (eagle.ground)
            return;
        eagle.clipping = Clipping::kWhole;
        world.changeState(eagle, flying);
        return;
    }
    if (eagle.ceiling == 0 && eagle.ground == 0)
        stopped = 0;
    world.draw(eagle);
}

// Skypests, which only the pogo stick stops, while they clean themselves.

constexpr uint16_t kSkypestFlies = 0x2486;
constexpr uint16_t kSkypestSquashed = 0x24c2;
constexpr uint16_t kSkypestCleans = 0x24e0;

void skypestFly(World &world, Object &skypest) {
    if (world.random() < world.ticks)
        skypest.facingX = int16_t(-skypest.facingX);
    if (skypest.facingY == -1 && world.random() < world.ticks)
        skypest.facingY = 1;
    if (skypest.facingY == 1 && world.random() < world.ticks * 2)
        skypest.facingY = -1;
    world.accelerateFacing(skypest, skypest.facingX, 0x14);
    world.accelerateY(skypest, skypest.facingY, 0x14);
}

void skypestTouch(World &world, Object &skypest, Object &other) {
    if (other.kind == kKeen)
        kill(world);
    if (other.kind != kShot)
        return;
    // A shot only blows it along.
    constexpr int16_t kBlown = 0x14;
    if (other.facingX == 1 || other.facingX == -1)
        skypest.speedX = int16_t(other.facingX * kBlown);
    else if (other.facingY == 1 || other.facingY == -1)
        skypest.speedY = int16_t(other.facingY * kBlown);
    burst(world, other);
}

void cleaningSkypestTouch(World &world, Object &skypest, Object &other) {
    constexpr std::array<uint16_t, 3> kPogoStates = {0x110c, 0x112a, 0x1148};
    for (const uint16_t state : kPogoStates)
        if (other.state == state) {
            world.changeState(skypest, kSkypestSquashed);
            world.sound(sound::kSkypestSquashed);
            skypest.kind = kScenery;
            return;
        }
}

void skypestTakeOff(World &world, Object &skypest) {
    skypest.facingY = -1;
    skypest.speedY = -0x10;
    world.goY = -0x90;
}

void drawSkypest(World &world, Object &skypest) {
    if (skypest.ceiling) {
        skypest.speedY = 8;
        skypest.facingY = 1;
    }
    if (skypest.ground && !skypest.wallLeft && !skypest.wallRight) {
        skypest.y = uint16_t(skypest.y + 0x80);
        world.changeState(skypest, kSkypestCleans);
    }
    if (skypest.wallRight) {
        skypest.speedX = 0;
        skypest.facingX = -1;
    }
    if (skypest.wallLeft) {
        skypest.speedX = 0;
        skypest.facingX = 1;
    }
    world.draw(skypest);
}

// Thunderclouds, asleep until touched.

constexpr uint16_t kCloudSleeps = 0x28a0;
constexpr uint16_t kCloudWakes = 0x28be;
constexpr uint16_t kCloudStops = 0x28fa;
constexpr uint16_t kCloudFlashes = 0x2936;
constexpr uint16_t kBolt = 0x2a44;

void cloudFloat(World &world, Object &cloud) {
    if (world.random() < world.ticks)
        cloud.facingX = cloud.x > world.keen.x ? -1 : 1;
    world.accelerateFacing(cloud, cloud.facingX, 0xa);
    const Box &keen = world.keen.box;
    if (keen.bottom < cloud.box.bottom || int16_t(keen.top - cloud.box.bottom) > 0x400 ||
        cloud.box.left >= keen.right || cloud.box.right <= keen.left)
        return;
    cloud.state = kCloudStops;
}

// It flashes from where it's drawn to the pixel.
void cloudStop(World &world, Object &cloud) {
    constexpr int kStep = 0x80;
    world.accelerateFacing(cloud, cloud.facingX, 0xa);
    const int past = cloud.x & (kStep - 1);
    if (world.goX < 0 && past + world.goX <= 0) {
        world.goX = -past;
        cloud.state = kCloudFlashes;
    }
    if (world.goX > 0 && past + world.goX >= kStep) {
        world.goX = kStep - past;
        cloud.state = kCloudFlashes;
    }
}

void cloudStrike(World &world, Object &cloud) {
    Object &bolt = addPassing(world, kind::kLightning, Layer::kMiddle, cloud.x + kTile, cloud.y + kTile);
    bolt.clipping = Clipping::kNone;
    world.setState(bolt, kBolt);
    world.sound(sound::kLightning);
}

void cloudTouch(World &world, Object &cloud, Object &other) {
    if (other.kind == kKeen)
        world.changeState(cloud, kCloudWakes);
}

void drawCloud(World &world, Object &cloud) {
    if (cloud.wallRight || cloud.wallLeft) {
        cloud.speedX = 0;
        cloud.facingX = cloud.wallRight ? -1 : 1;
    }
    world.draw(cloud);
}

// Blue sprites.

constexpr uint16_t kSpriteFloats = 0x37a0;
constexpr uint16_t kSpriteTurns = 0x37be;
constexpr uint16_t kSpriteShoots = 0x37dc;
constexpr uint16_t kSpriteShot = 0x3818;

bool levelWithKeen(const World &world, const Object &object) {
    return world.keen.box.top < object.box.bottom && world.keen.box.bottom > object.box.top;
}

void spriteFloat(World &world, Object &sprite) {
    world.accelerateY(sprite, sprite.facingY, 8);
    const auto usual = uint16_t(sprite.own[0]);
    if (int16_t(usual - sprite.y) > 0x20)
        sprite.facingY = 1;
    if (int16_t(sprite.y - usual) > 0x20)
        sprite.facingY = -1;
    if (levelWithKeen(world, sprite)) {
        sprite.facingX = world.keen.x < sprite.x ? -1 : 1;
        sprite.state = kSpriteTurns;
    }
}

void spriteAim(World &world, Object &sprite) {
    if (levelWithKeen(world, sprite))
        sprite.state = kSpriteShoots;
}

void spriteShoot(World &world, Object &sprite) {
    Object &shot = addPassing(world, kind::kMissile, Layer::kBack, sprite.x, sprite.y + 0x80);
    world.sound(galaxy::sound::kShoot);
    shot.facingX = sprite.facingX;
    world.setState(shot, kSpriteShot);
    world.sound(sound::kSpriteShot);
}

} // namespace

void addEgg(World &world, int x, int y) {
    Object &egg = addAt(world, kind::kEgg, Layer::kFront, x * kTile, y * kTile - 0x71);
    egg.facingX = 1;
    egg.facingY = 1;
    world.setState(egg, kEggLies);
}

void addEagle(World &world, int x, int y) {
    Object &eagle = addAt(world, kind::kEagle, Layer::kFront, x * kTile, y * kTile - 0xf1);
    eagle.facingX = wayToKeen(world, eagle);
    eagle.facingY = 1;
    world.setState(eagle, kEagleHatches);
}

void addSkypest(World &world, int x, int y) {
    Object &skypest = addAt(world, kind::kSkypest, Layer::kBack, x * kTile, y * kTile);
    skypest.facingX = eitherWay(world);
    skypest.facingY = eitherWay(world);
    world.setState(skypest, kSkypestFlies);
}

void addThundercloud(World &world, int x, int y) {
    Object &cloud = addAt(world, kind::kThundercloud, Layer::kFront, x * kTile, y * kTile);
    cloud.facingX = 1;
    cloud.facingY = 1;
    world.setState(cloud, kCloudSleeps);
}

void addSprite(World &world, int x, int y) {
    Object &sprite = addAt(world, kind::kSprite, Layer::kBack, x * kTile, y * kTile);
    sprite.clipping = Clipping::kNone;
    sprite.own[0] = int16_t(sprite.y);
    sprite.facingX = 1;
    sprite.facingY = 1;
    world.setState(sprite, kSpriteFloats);
}

std::span<const Function<Action>> flierActions() {
    static constexpr std::array<Function<Action>, 17> kActions = {{{0x103ff, drawShell},
                                                                   {0x1002b, eagleGetUp},
                                                                   {0x101f9, eagleWalk},
                                                                   {0x10257, eagleFly},
                                                                   {0x10321, drawWalkingEagle},
                                                                   {0x103c5, drawFallingEagle},
                                                                   {0x10434, drawFlyingEagle},
                                                                   {0x10667, skypestFly},
                                                                   {0x10771, skypestTakeOff},
                                                                   {0x1078b, drawSkypest},
                                                                   {0x10a0c, cloudFloat},
                                                                   {0x10a78, cloudStop},
                                                                   {0x10b2a, cloudStrike},
                                                                   {0x10ae1, drawCloud},
                                                                   {0x125d1, spriteFloat},
                                                                   {0x12638, spriteAim},
                                                                   {0x1265b, spriteShoot}}};
    return kActions;
}

std::span<const Function<Contact>> flierContacts() {
    static constexpr std::array<Function<Contact>, 6> kContacts = {{{0x100a7, eggTouch},
                                                                    {0x102c0, eagleTouch},
                                                                    {0x102fa, stunnedEagleTouch},
                                                                    {0x106d7, skypestTouch},
                                                                    {0x10730, cleaningSkypestTouch},
                                                                    {0x10b7d, cloudTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode4
