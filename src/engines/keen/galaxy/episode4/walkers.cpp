// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 4's creatures that walk or stay on the ground.

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/creatures.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/keen.h"

#include <array>

namespace reluva::keen::galaxy::episode4 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kScenery;
using galaxy::kind::kShot;

// Council members.

constexpr uint16_t kMemberWalks = 0x1fb8;
constexpr uint16_t kMemberThinks = 0x1ff4;

void councilWalk(World &world, Object &member) {
    if (world.random() < world.ticks * 8)
        member.state = kMemberThinks;
}

// Poison slugs.

constexpr uint16_t kSlugWalks = 0x2012;
constexpr uint16_t kSlugStops = 0x204e;
constexpr std::array<uint16_t, 2> kSlugStunned = {0x206c, 0x208a};
constexpr uint16_t kSlime = 0x20a8;

void slugWalk(World &world, Object &slug) {
    if (world.random() >= 0x10)
        return;
    slug.facingX = wayToKeen(world, slug);
    slug.state = kSlugStops;
    world.sound(sound::kSlug);
}

void slugSlime(World &world, Object &slug) {
    Object &slime = addPassing(world, kScenery, Layer::kBack, slug.x, slug.box.bottom - 0x80);
    world.setState(slime, kSlime);
}

void slugTouch(World &world, Object &slug, Object &other) {
    if (other.kind == kKeen) {
        kill(world);
    } else if (other.kind == kShot) {
        stun(world, slug, other, kSlugStunned[world.random() < 0x80 ? 0 : 1]);
        slug.speedY = -0x18;
        slug.speedX = int16_t(slug.facingX * 8);
    }
}

// Arachnuts, which only stay down for a while.

constexpr uint16_t kArachnutWalks = 0x2378;
constexpr uint16_t kArachnutStunned = 0x23f0;

void arachnutTurn(World &world, Object &arachnut) {
    arachnut.facingX = arachnut.x > world.keen.x ? -1 : 1;
}

void arachnutTouch(World &world, Object &arachnut, Object &other) {
    if (other.kind == kShot)
        stun(world, arachnut, other, kArachnutStunned);
    else if (other.kind == kKeen)
        kill(world);
}

void stunnedArachnutTouch(World &world, Object &arachnut, Object &other) {
    if (other.kind == kShot)
        stun(world, arachnut, other, kArachnutStunned);
}

// Wormouths.

constexpr uint16_t kWormCreeps = 0x26de;
constexpr uint16_t kWormLooks = 0x26fc;
constexpr uint16_t kWormBites = 0x27ec;
constexpr uint16_t kWormStunned = 0x2882;

void wormCreep(World &world, Object &worm) {
    const int below = int16_t(world.keen.box.bottom - worm.box.bottom);
    const int away = int16_t(world.keen.x - worm.x);
    if ((away < -0x300 || away > 0x300) && world.random() < 6) {
        worm.state = kWormLooks;
        return;
    }
    if (below < -0x100 || below > 0x100)
        return;
    if ((worm.facingX == 1 && away > 0x80 && away < 0x180) || (worm.facingX == -1 && away < -0x80 && away > -0x200)) {
        world.sound(sound::kWormouth);
        worm.state = kWormBites;
    }
}

void wormLookRight(World &world, Object &worm) {
    if (world.keen.x > worm.x) {
        worm.facingX = 1;
        worm.state = kWormCreeps;
    }
}

void wormLookLeft(World &world, Object &worm) {
    if (world.keen.x < worm.x) {
        worm.facingX = -1;
        worm.state = kWormCreeps;
    }
}

void wormTurn(World &world, Object &worm) {
    worm.facingX = world.keen.x > worm.x ? 1 : -1;
}

void wormTouch(World &world, Object &worm, Object &other) {
    if (other.kind == kShot)
        stun(world, worm, other, kWormStunned);
}

void bitingWormTouch(World &world, Object &worm, Object &other) {
    if (other.kind != kKeen) {
        wormTouch(world, worm, other);
        return;
    }
    // Not from behind.
    if ((worm.facingX == 1 && worm.x > other.x) || (worm.facingX == -1 && worm.x < other.x))
        return;
    kill(world);
}

// Berkeloids: they float up and down as they go, and throw fire.

constexpr uint16_t kBerkeloidWalks = 0x2af8;
constexpr uint16_t kBerkeloidThrows = 0x2b70;
constexpr uint16_t kFireFlies = 0x2cd8;
constexpr uint16_t kFireLands = 0x2d14;

void berkeloidWalk(World &world, Object &berkeloid) {
    if (world.random() < 0x20)
        berkeloid.facingX = world.keen.x < berkeloid.x ? -1 : 1;
    if (world.random() < 8) {
        berkeloid.state = kBerkeloidThrows;
        return;
    }
    if (world.random() > 0x40)
        return;
    const int below = int16_t(world.keen.y - berkeloid.y);
    const int away = int16_t(world.keen.x - berkeloid.x);
    if (below < -0x100 || below > 0x100)
        return;
    if ((berkeloid.facingX == 1 && away > 0) || (berkeloid.facingX == -1 && away < 0)) {
        berkeloid.state = kBerkeloidThrows;
        world.sound(sound::kBerkeloid);
    }
}

void berkeloidThrow(World &world, Object &berkeloid) {
    const bool right = berkeloid.facingX == 1;
    Object &fire =
        addPassing(world, kind::kBerkeloid, Layer::kMiddle, berkeloid.x + (right ? 0x200 : -0x100), berkeloid.y + 0x80);
    fire.speedY = -8;
    fire.speedX = right ? 0x30 : -0x30;
    fire.facingX = right ? 1 : -1;
    world.setState(fire, kFireFlies);
    berkeloid.changed = true;
}

void berkeloidRest(World & /*world*/, Object &berkeloid) {
    berkeloid.skips = 4;
    berkeloid.changed = true;
}

void berkeloidTouch(World &world, Object & /*berkeloid*/, Object &other) {
    if (other.kind == kShot)
        burst(world, other);
    else if (other.kind == kKeen)
        kill(world);
}

void drawFloating(World &world, Object &berkeloid) {
    int16_t &height = berkeloid.own[0];
    int16_t &speed = berkeloid.own[1];
    height = int16_t(height + speed * world.ticks);
    if (height > 0) {
        height = 0;
        speed = -8;
    } else if (height < -0x100) {
        height = -0x100;
        speed = 8;
    }
    world.draw(berkeloid.sprite, berkeloid.x, berkeloid.y + height, berkeloid.picture, Layer::kBack);
}

void drawBerkeloid(World &world, Object &berkeloid) {
    if (atWall(berkeloid))
        turnBack(world, berkeloid, berkeloid.moveX);
    else if (berkeloid.ground == 0)
        turnBack(world, berkeloid, berkeloid.moveX * 2);
    drawFloating(world, berkeloid);
}

void drawFire(World &world, Object &fire) {
    if (fire.wallLeft || fire.wallRight)
        fire.speedX = 0;
    if (fire.ground) {
        world.sound(sound::kFire);
        world.changeState(fire, kFireLands);
    }
    world.draw(fire);
}

// Inchworms, and the foot that enough of them make.

constexpr uint16_t kInchwormWalks = 0x2e9a;
constexpr uint16_t kFootStands = 0x2ef4;
constexpr uint16_t kSmoke = 0x2e22;

void inchwormTurn(World &world, Object &worm) {
    worm.facingX = worm.x > world.keen.x ? -1 : 1;
}

void inchwormTouch(World &world, Object &worm, Object &other) {
    if (other.kind != kind::kInchworm)
        return;
    // Eleven others in one step.
    constexpr int kEnough = 11;
    int16_t &when = worm.own[0];
    int16_t &touched = worm.own[1];
    if (when != int16_t(world.clock)) {
        when = int16_t(world.clock);
        touched = 0;
    }
    if (++touched != kEnough)
        return;
    world.sound(sound::kFound);
    worm.y = uint16_t(worm.y - 0x500);
    worm.kind = kind::kFoot;
    world.changeState(worm, kFootStands);
    constexpr std::array<std::array<int, 2>, 4> kSmokes = {
        {{-0x80, 0x100}, {0x100, 0x180}, {0x280, 0x100}, {0, -0x80}}};
    for (const auto &[x, y] : kSmokes)
        world.setState(addAt(world, 0, Layer::kTop, worm.x + x, worm.y + y), kSmoke);
    for (Object *o = world.keen.next; o;) {
        Object *next = o->next;
        if (o->kind == kind::kInchworm)
            world.remove(*o);
        o = next;
    }
}

// The princess, who floats up and down.

constexpr uint16_t kPrincessFloats = 0x38ea;

void princessFloat(World &world, Object &princess) {
    world.accelerateY(princess, princess.facingY, 8);
    const auto usual = uint16_t(princess.own[0]);
    if (int16_t(usual - princess.y) > 0x20)
        princess.facingY = 1;
    if (int16_t(princess.y - usual) > 0x20)
        princess.facingY = -1;
}

} // namespace

void addCouncilMember(World &world, int x, int y) {
    Object &member = addAt(world, kind::kCouncilMember, Layer::kBack, x * kTile, y * kTile - 0x171);
    member.facingX = eitherWay(world);
    member.facingY = 1;
    world.setState(member, kMemberWalks);
}

void addSlug(World &world, int x, int y) {
    Object &slug = addAt(world, kind::kSlug, Layer::kFront, x * kTile, y * kTile - 0x71);
    slug.facingX = eitherWay(world);
    slug.facingY = 1;
    world.setState(slug, kSlugWalks);
}

void addArachnut(World &world, int x, int y) {
    Object &arachnut = addAt(world, kind::kArachnut, Layer::kBack, x * kTile, y * kTile - 0x171);
    arachnut.facingX = eitherWay(world);
    arachnut.facingY = 1;
    world.setState(arachnut, kArachnutWalks);
}

void addWormouth(World &world, int x, int y) {
    Object &worm = addAt(world, kind::kWormouth, Layer::kBack, x * kTile, y * kTile + 0x8f);
    worm.facingX = eitherWay(world);
    worm.facingY = 1;
    world.setState(worm, kWormCreeps);
}

void addBerkeloid(World &world, int x, int y) {
    Object &berkeloid = addAt(world, kind::kBerkeloid, Layer::kFront, x * kTile, y * kTile - 0x200);
    berkeloid.facingX = eitherWay(world);
    berkeloid.facingY = 1;
    berkeloid.own[1] = 8;
    world.setState(berkeloid, kBerkeloidWalks);
}

void addInchworm(World &world, int x, int y) {
    Object &worm = addAt(world, kind::kInchworm, Layer::kFront, x * kTile, y * kTile);
    worm.facingX = eitherWay(world);
    worm.facingY = 1;
    world.setState(worm, kInchwormWalks);
    worm.time = int16_t(world.random() / 0x20);
}

void addFoot(World &world, int x, int y) {
    Object &foot = addAt(world, kind::kFoot, Layer::kBack, x * kTile, (y - 3) * kTile);
    world.setState(foot, kFootStands);
}

void addPrincess(World &world, int x, int y) {
    Object &princess = addAt(world, kind::kPrincess, Layer::kBack, x * kTile, y * kTile - 0x100);
    princess.own[0] = int16_t(princess.y);
    princess.facingY = 1;
    world.setState(princess, kPrincessFloats);
}

std::span<const Function<Action>> walkerActions() {
    static constexpr std::array<Function<Action>, 16> kActions = {{{0xfd54, councilWalk},
                                                                   {0xfde9, slugWalk},
                                                                   {0xfe26, slugSlime},
                                                                   {0x10579, arachnutTurn},
                                                                   {0x108d4, wormCreep},
                                                                   {0x108b4, wormLookLeft},
                                                                   {0x10871, wormLookRight},
                                                                   {0x10891, wormTurn},
                                                                   {0x10c0b, berkeloidWalk},
                                                                   {0x10ca4, berkeloidThrow},
                                                                   {0x10d1c, berkeloidRest},
                                                                   {0x10db5, drawFloating},
                                                                   {0x10e10, drawBerkeloid},
                                                                   {0x10d5e, drawFire},
                                                                   {0x10f70, inchwormTurn},
                                                                   {0x12821, princessFloat}}};
    return kActions;
}

std::span<const Function<Contact>> walkerContacts() {
    static constexpr std::array<Function<Contact>, 7> kContacts = {{{0xfe6a, slugTouch},
                                                                    {0x1059c, arachnutTouch},
                                                                    {0x105c8, stunnedArachnutTouch},
                                                                    {0x1095d, wormTouch},
                                                                    {0x1097c, bitingWormTouch},
                                                                    {0x10d30, berkeloidTouch},
                                                                    {0x10f93, inchwormTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode4
