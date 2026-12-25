// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 3's last level: Mortimer McMire, and his machine. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/episode3/art.h"
#include "engines/keen/vorticons/episode3/episode_world.h"

#include <array>
#include <string_view>

namespace reluva::keen::vorticons::episode3 {

namespace {

constexpr int kSparks = 6;
constexpr int kPoints = 1000; // for each, and for the heart

// The machine's place in the level.
constexpr int kFirstRow = 2;
constexpr int kLegsFirstRow = 6;
constexpr int kGroundRow = 0x13;
constexpr int kBodyLeft = 8;
constexpr int kBodyRight = 0x10;
constexpr int kLegsAcross = 3; // the columns that a leg is in, beside the body

} // namespace

// (0x5705)
void EpisodeWorld::talk() {
    _console.play(sound::kMortimer);
    _console.play(sound::kDoor);
    _console.waitForSound();
    for (const words::Speech &speech : words::kTalk) {
        const bool cut = say(speech);
        draw();
        if (cut)
            return;
    }
}

bool EpisodeWorld::cutShort() {
    const char key = _console.keyWaiting();
    if (key != '\x1b' && key != ' ')
        return false;
    _console.clearKeys();
    return true;
}

bool EpisodeWorld::say(const words::Speech &speech) {
    constexpr int kLetterFrames = 6;
    const int height = speech.lines.count;
    const int left = Windows::kMiddleColumn - speech.width / 2;
    const int top = (speech.his ? 18 : 20) - height / 2;
    Windows &windows = _game.windows;
    windows.drawAt(left, top, left + speech.width + 1, top + height + 1);
    windows.show();
    for (const char c : _game.data.program.strings(speech.lines.at, speech.lines.count)) {
        windows.print(std::string_view(&c, 1));
        windows.show();
        _console.frames(kLetterFrames);
        if (cutShort())
            return true;
    }
    for (int i = 0; i < speech.frames; ++i) {
        _console.frames(1);
        if (cutShort()) {
            // A button that's held by then has been pressed already.
            _lastControls.jump = true;
            _lastControls.pogo = true;
            return true;
        }
    }
    return false;
}

// (0x4e19)
void EpisodeWorld::breakSpark(Object &o) {
    o.kind = Kind::kNone;
    flashBorder();
    takePoints(kPoints);
    if (++_sparks != kSparks)
        return;
    for (Thing &thing : _things)
        if (thing.kind == ThingKind::kLeg)
            thing.kind = ThingKind::kNone;
    Thing &end = World::addThing();
    end.kind = ThingKind::kLegsEnd;
    end.action = ThingAction::kLoseLegs;
    end.y = kLegsFirstRow;
}

// Everything but Keen goes with it (0x4ebe).
void EpisodeWorld::breakHeart(Object &o) {
    o.kind = Kind::kNone;
    flashBorder();
    takePoints(kPoints);
    for (Thing &thing : _things)
        if (thing.kind == ThingKind::kArm)
            thing.kind = ThingKind::kNone;
    Thing &end = World::addThing();
    end.kind = ThingKind::kEnd;
    end.action = ThingAction::kLoseRest;
    end.y = kFirstRow;
    _keenAlone = true;
}

void EpisodeWorld::putLeg(int x, int y, bool there) {
    constexpr std::array<uint16_t, 3> kSide = {tile::kLegTop, tile::kLegMiddle, tile::kLegFoot};
    setTile(x, y, there ? tile::kRod : tile::kAir);
    for (int i = 0; i < int(kSide.size()); ++i)
        for (const int side : {-1, 1})
            setTile(x + side, y + i, there ? kSide[size_t(i)] : tile::kAir);
}

// (0x50f4)
void EpisodeWorld::moveLeg(Thing &leg) {
    constexpr int kUpTicks = 40;
    leg.own[0] = int16_t(leg.own[0] + _ticks);
    if (leg.own[0] < leg.own[1])
        return;
    leg.own[0] = int16_t(leg.own[0] - leg.own[1]);
    putLeg(leg.x, leg.y, false);
    if (leg.time < 0) {
        if (tileAt(leg.x, leg.y - 1) == tile::kRod) {
            --leg.y;
        } else {
            leg.time = 1;
            leg.own[1] = kLegDownTicks;
        }
    } else if (tileAt(leg.x, leg.y + 3) == tile::kLegGround) {
        leg.time = -1;
        leg.own[1] = kUpTicks;
    } else {
        setTile(leg.x, leg.y, tile::kRod);
        ++leg.y;
    }
    putLeg(leg.x, leg.y, true);
}

void EpisodeWorld::putArm(int x, int y, int side, bool there) {
    constexpr int kReach = 3;
    for (int i = 0; i <= kReach; ++i) {
        const bool left = i == (side < 0 ? kReach : 0);
        const bool right = i == (side < 0 ? 0 : kReach);
        const uint16_t part = left ? tile::kArmLeft : right ? tile::kArmRight : tile::kArmMiddle;
        setTile(x + side * i, y, there ? part : tile::kAir);
    }
}

// (0x52f1)
void EpisodeWorld::moveArm(Thing &arm) {
    constexpr int kStepTicks = 35;
    const int side = arm.own[1];
    arm.own[0] = int16_t(arm.own[0] + _ticks);
    if (arm.own[0] < kStepTicks)
        return;
    arm.own[0] = int16_t(arm.own[0] - kStepTicks);
    putArm(arm.x, arm.y, side, false);
    if (arm.time < 0) {
        if (tileAt(arm.x, arm.y - 1) == tile::kRod)
            --arm.y;
        else
            arm.time = 1;
    } else if (tileAt(arm.x, arm.y + 1) == tile::kArmGround) {
        arm.time = -1;
        _console.play(sound::kArmLifts);
        arm.action = ThingAction::kHold;
        arm.own[0] = 0;
    } else {
        setTile(arm.x, arm.y, tile::kRod);
        ++arm.y;
    }
    putArm(arm.x, arm.y, side, true);
}

void EpisodeWorld::holdArm(Thing &arm) const {
    constexpr int kWhole = 200;
    arm.own[0] = int16_t(arm.own[0] + _ticks);
    if (arm.own[0] <= kWhole)
        return;
    arm.own[0] = 0;
    arm.action = ThingAction::kReach;
}

void EpisodeWorld::burstRow(int y, int first, int last) {
    for (int x = first; x <= last; ++x)
        if (tileAt(x, y) != tile::kAir)
            burstTile(x, y, tile::kAir);
}

// (0x4fb6)
void EpisodeWorld::loseLegs(Thing &thing) {
    constexpr int kRowTicks = 30;
    thing.time = int16_t(thing.time + _ticks);
    if (thing.time < kRowTicks)
        return;
    thing.time = int16_t(thing.time - kRowTicks);
    if (++thing.y == kGroundRow) {
        thing.kind = ThingKind::kNone;
        return;
    }
    burstRow(thing.y, kBodyLeft - kLegsAcross, kBodyLeft - 1);
    burstRow(thing.y, kBodyRight + 1, kBodyRight + kLegsAcross);
}

// Once it's all gone, so is the level (0x5063).
void EpisodeWorld::loseRest(Thing &thing) {
    constexpr int kRowTicks = 20;
    constexpr int kLastRow = 0x18;
    thing.time = int16_t(thing.time + _ticks);
    if (thing.time < kRowTicks)
        return;
    thing.time = int16_t(thing.time - kRowTicks);
    if (++thing.y == kLastRow) {
        _leaving = 1;
        thing.kind = ThingKind::kNone;
    } else if (thing.y < kGroundRow) {
        burstRow(thing.y, kBodyLeft, kBodyRight);
    }
}

} // namespace reluva::keen::vorticons::episode3
