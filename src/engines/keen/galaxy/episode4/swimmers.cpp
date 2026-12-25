// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Keen in episode 4's well, and what swims there.

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/creatures.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/episode4/swimming.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"

#include <algorithm>
#include <array>

namespace reluva::keen::galaxy::episode4 {

namespace {

using galaxy::kind::kItem;
using galaxy::kind::kKeen;
using galaxy::kind::kScenery;

// Keen.

constexpr uint16_t kSwims = 0x19ec;
constexpr uint16_t kStrokes = 0x1a28;
constexpr uint16_t kOtherStrokes = 0x1a46;
constexpr int kStrokeSpeed = 0x12;

void breathe(World &world, Object &keen) {
    constexpr int kBreath = 60;
    constexpr std::array<uint16_t, 4> kBubbles = {0x1a64, 0x1a82, 0x1aa0, 0x1abe};
    int16_t &since = keen.own[3];
    since = int16_t(since + world.ticks);
    if (since <= kBreath)
        return;
    since = 0;
    Object &bubble = addPassing(world, kScenery, Layer::kTop, keen.facingX == -1 ? keen.x : keen.x + 0x180, keen.y);
    bubble.clipping = Clipping::kNone;
    bubble.speedY = -0x18;
    bubble.speedX = 4;
    world.setState(bubble, kBubbles[size_t(world.random() / 0x40)]);
    world.sound(sound::kBubble);
}

// How water slows a speed, eight times a second or so; `rest` is what it comes to.
int drag(int speed, int rest) {
    constexpr int kFast = 0xc;
    return speed > kFast ? -3 : speed > rest ? -1 : speed > -kFast ? 1 : 3;
}

void swim(World &world, Object &keen) {
    // Keen sinks a little.
    constexpr int kSinks = 4;
    const bool wentLeft = keen.speedX < 0;
    const bool rose = keen.speedY < kSinks;
    const Controls &controls = world.controls;
    breathe(world, keen);
    if (world.buttons.jump.take()) {
        if (controls.x)
            keen.speedX = int16_t(controls.x * kStrokeSpeed);
        if (controls.y)
            keen.speedY = int16_t(controls.y * kStrokeSpeed);
        keen.state = world.stateAt(keen.state).next;
    }
    if (controls.x)
        keen.facingX = int16_t(controls.x);
    for (uint32_t at = world.clock - uint32_t(world.ticks); at != world.clock; ++at) {
        if ((at & 7) == 0) {
            keen.speedX = int16_t(keen.speedX + drag(keen.speedX, 0) + controls.x * 2);
            if (controls.x == 0 && (keen.speedX < 0) != wentLeft)
                keen.speedX = 0;
            keen.speedY = int16_t(keen.speedY + drag(keen.speedY, kSinks) + controls.y * 2);
            if (controls.y == 0 && keen.speedY > kSinks && rose)
                keen.speedY = 0;
        }
        world.goX += keen.speedX;
        world.goY += keen.speedY;
    }
}

void swimStroke(World &world, Object &keen) {
    const Controls &controls = world.controls;
    breathe(world, keen);
    if (world.buttons.jump.take()) {
        keen.speedX = int16_t(controls.x * kStrokeSpeed);
        if (controls.y)
            keen.speedY = int16_t(controls.y * kStrokeSpeed);
        keen.state = keen.state == kStrokes ? kOtherStrokes : kStrokes;
    }
    world.goX += keen.speedX * world.ticks;
    world.goY += keen.speedY * world.ticks;
    if (world.goX != 0)
        keen.facingX = world.goX > 0 ? 1 : -1;
    world.goY += world.ticks * 4;
}

void swimmerTouch(World &world, Object & /*keen*/, Object &other) {
    if (other.kind == kItem)
        takeItem(world, other);
    else if (other.kind == kind::kCouncilMember)
        world.leaving = Leaving::kRescued;
}

void drawSwimmer(World &world, Object &keen) {
    if ((keen.wallLeft && keen.speedX < 0) || (keen.wallRight && keen.speedX > 0))
        keen.speedX = 0;
    if ((keen.ground && keen.speedY > 0) || (keen.ceiling && keen.speedY < 0))
        keen.speedY = 0;
    world.draw(keen);
}

void bubbleRise(World &world, Object &bubble) {
    creature_actions::goOn(world, bubble);
    if (world.random() < world.ticks * 16)
        bubble.speedX = int16_t(-bubble.speedX);
    if (bubble.y < 0x300)
        world.remove(bubble);
}

// The dopefish.

constexpr uint16_t kFishSwims = 0x35c0;
constexpr uint16_t kFishEats = 0x35fc;
constexpr uint16_t kFishFull = 0x361a;
constexpr uint16_t kSchoolfishEaten = 0x3692;
constexpr uint16_t kKeenEaten = 0x36b0;
constexpr uint16_t kKeenGone = 0x36ce;
constexpr uint16_t kBurpRises = 0x36ec;
constexpr int kFishSpeed = 0x20;

void chase(World &world, Object &fish) {
    if (fish.own[0] == 0)
        fish.facingX = wayToKeen(world, fish);
    world.accelerateX(fish, fish.facingX, 0xa);
    world.accelerateY(fish, fish.y < world.keen.y ? 1 : -1, 0xa);
}

// Goes to a place as fast as the fish does; whether it's there.
bool goTo(World &world, int x, int y) {
    const int most = world.ticks * kFishSpeed;
    world.goX = std::clamp(x, -most, most);
    world.goY = std::clamp(y, -most, most);
    return world.goX == x && world.goY == y;
}

void fishEat(World &world, Object &fish) {
    Object &prey = world.objects.at(fish.own[3]);
    const int x = fish.facingX == 1 ? int16_t(prey.box.right + 0x20 - fish.box.right)
                                    : int16_t(prey.box.left - 0x20 - fish.box.left);
    if (!goTo(world, x, int16_t(prey.y - 0x100 - fish.y)))
        return;
    if (&prey == &world.keen)
        world.changeState(prey, kKeenGone);
    else if (const uint16_t next = world.stateAt(prey.state).next)
        world.changeState(prey, next);
    else
        world.remove(prey);
    fish.state = kFishFull;
}

void fishReturn(World &world, Object &fish) {
    if (!goTo(world, int16_t(fish.own[1] - fish.x), int16_t(fish.own[2] - fish.y)))
        return;
    fish.state = world.stateAt(fish.state).next;
    fish.clipping = Clipping::kWhole;
}

void fishBurp(World &world, Object &fish) {
    Object &bubble = addPassing(world, kScenery, Layer::kTop, fish.x + 0x380, fish.y + 0x200);
    bubble.clipping = Clipping::kNone;
    bubble.speedY = -0x14;
    bubble.speedX = 4;
    world.setState(bubble, kBurpRises);
    world.sound(sound::kBurp);
}

void keenEaten(World &world, Object & /*keen*/) {
    world.leaving = Leaving::kDied;
}

void fishTouch(World &world, Object &fish, Object &other) {
    if (other.kind == kind::kSchoolfish) {
        world.changeState(other, kSchoolfishEaten);
    } else if (other.kind == kKeen && !world.game.god) {
        other.kind = kScenery;
        other.clipping = Clipping::kNone;
        world.sound(sound::kEaten);
        world.changeState(other, kKeenEaten);
    } else {
        return;
    }
    fish.own[1] = int16_t(fish.x);
    fish.own[2] = int16_t(fish.y);
    fish.own[3] = int16_t(other.number);
    fish.facingX = other.box.middle < fish.box.middle ? -1 : 1;
    world.changeState(fish, kFishEats);
    fish.clipping = Clipping::kNone;
}

void drawFish(World &world, Object &fish) {
    int16_t &stopped = fish.own[0]; // it doesn't turn to Keen until it's free
    if ((fish.ceiling || fish.ground) && stopped == 0)
        ++stopped;
    if (fish.wallLeft || fish.wallRight) {
        fish.speedX = 0;
        fish.facingX = int16_t(-fish.facingX);
        stopped = 1;
    }
    if (fish.ceiling == 0 && fish.ground == 0)
        stopped = 0;
    world.draw(fish);
}

constexpr uint16_t kSchoolfishSwims = 0x3764;

} // namespace

void addSwimmer(World &world, int x, int y) {
    Object &keen = world.keen;
    keen.kind = kKeen;
    keen.activity = Activity::kAlways;
    keen.layer = Layer::kMiddle;
    keen.x = uint16_t(x * kTile);
    keen.y = uint16_t(y * kTile);
    keen.facingX = 1;
    keen.facingY = 1;
    keen.clipping = Clipping::kWhole;
    world.setState(keen, kSwims);
}

void addDopefish(World &world, int x, int y) {
    Object &fish = addAt(world, kind::kDopefish, Layer::kFront, x * kTile, y * kTile - 0x300);
    fish.clipping = Clipping::kWhole;
    fish.facingX = eitherWay(world);
    fish.facingY = 1;
    world.setState(fish, kFishSwims);
}

void addSchoolfish(World &world, int x, int y) {
    Object &fish = addAt(world, kind::kSchoolfish, Layer::kBack, x * kTile, y * kTile);
    fish.clipping = Clipping::kWhole;
    fish.facingX = 1;
    fish.facingY = 1;
    world.setState(fish, kSchoolfishSwims);
}

std::span<const Function<Action>> swimmerActions() {
    static constexpr std::array<Function<Action>, 11> kActions = {{{0xf707, swim},
                                                                   {0xf89e, swimStroke},
                                                                   {0xfa1f, drawSwimmer},
                                                                   {0x12394, bubbleRise},
                                                                   {0x12131, chase},
                                                                   {0x12516, chase},
                                                                   {0x1219a, fishEat},
                                                                   {0x1228e, fishReturn},
                                                                   {0x12332, fishBurp},
                                                                   {0x12120, keenEaten},
                                                                   {0x1245c, drawFish}}};
    return kActions;
}

std::span<const Function<Contact>> swimmerContacts() {
    static constexpr std::array<Function<Contact>, 2> kContacts = {{{0xf951, swimmerTouch}, {0x123d0, fishTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode4
