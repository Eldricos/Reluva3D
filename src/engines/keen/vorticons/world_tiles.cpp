// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The tiles that do something in a level: what Keen takes from them, doors,
// switches and bridges. See docs/engines/keen/systems/vorticons-tiles.md.

#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/episode1_words.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>
#include <array>

namespace reluva::keen::vorticons {

namespace {

// What touching a tile does, by its behaviour (0x42ea).
enum Behaviour {
    kKills = 1,
    kFirstDoor = 2,
    kLastDoor = 5,
    kFirstPoints = 6,
    kLastPoints = 10,
    kFirstPart = 11,
    kLastPart = 14,
    kRaygun = 15,
    kPogoStick = 16,
    kExit = 17,
    kFirstKey = 18,
    kLastKey = 21,
    kStatue = 22,
    kSwitch = 23,
    kTeleporter = 24,
    kLightOrBridge = 25,
    kOtherSwitch = 26,
};

constexpr std::array<int, 5> kPoints = {500, 100, 200, 1000, 5000};
constexpr int kPartPoints = 10000;
constexpr int kRaygunShots = 5;

constexpr int kDoorTicks = 5; // to a pixel
constexpr int kDoorPixels = 32;
constexpr int kBridgeTicks = 12; // to a tile

// The level whose statue is among other tiles.
constexpr int kBlueStatueLevel = 11;

} // namespace

void World::touchTiles() {
    if (keen().action == Action::kDie)
        return;
    _atSwitch = false;
    const Box box = keen().box;
    for (int x = tileOf(box.left); x <= tileOf(box.right); ++x)
        for (int y = tileOf(box.top); y <= tileOf(box.bottom); ++y)
            touchTile(x, y);
}

void World::touchTile(int x, int y) {
    Object &o = keen();
    const int behaviour = infoAt(x, y).behaviour;
    const auto take = [&](int sound) {
        _console.play(sound);
        setTile(x, y, tile::kNothing);
    };
    if (behaviour == kKills) {
        killKeen();
    } else if (behaviour >= kFirstDoor && behaviour <= kLastDoor) {
        if (_progress.keys[size_t(behaviour - kFirstDoor)])
            openDoor(x, y);
        else
            o.x = (o.moveX > 0 ? o.x : o.x + kTile) & ~(kTile - 1);
    } else if (behaviour >= kFirstPoints && behaviour <= kLastPoints) {
        takePoints(kPoints[size_t(behaviour - kFirstPoints)]);
        _console.play(sound::kPoints);
        setTile(x, y, tileAt(x, y) < tile::kSecret ? tile::kNothing : tile::kNothingInSecret);
    } else if (behaviour >= kFirstPart && behaviour <= kLastPart) {
        _progress.parts[size_t(behaviour - kFirstPart)] = true;
        takePoints(kPartPoints);
        take(sound::kPart);
    } else if (behaviour == kRaygun) {
        _progress.shots = int16_t(_progress.shots + kRaygunShots);
        take(sound::kItem);
    } else if (behaviour == kPogoStick) {
        _progress.pogo = true;
        take(sound::kItem);
    } else if (behaviour == kExit) {
        if (o.action != Action::kWalk)
            return;
        _console.play(sound::kExit);
        o.action = Action::kLeave;
        o.contact = Contact::kNothing;
        o.time = int16_t(x + 2);
        o.own = int16_t(y);
    } else if (behaviour >= kFirstKey && behaviour <= kLastKey) {
        _progress.keys[size_t(behaviour - kFirstKey)] = 1;
        take(sound::kKey);
    } else if (behaviour == kStatue) {
        showMessage();
        setTile(x, y, _number == kBlueStatueLevel ? tile::kSpentBlue : tile::kSpentPurple);
    } else if (behaviour == kSwitch || behaviour == kLightOrBridge || behaviour == kOtherSwitch) {
        _atSwitch = true;
        _switchX = x;
        _switchY = y;
    } else if (behaviour == kTeleporter) {
        _leaving = 2;
    }
}

void World::takePoints(int points) {
    _progress.score += points;
    if (_progress.score - _game.lastExtraLife < Progress::kPointsToLife)
        return;
    _console.play(sound::kExtraLife);
    _game.lastExtraLife = _progress.score / Progress::kPointsToLife * Progress::kPointsToLife;
    ++_progress.lives;
}

void World::openDoor(int x, int y) {
    _console.play(sound::kDoor);
    const int behaviour = infoAt(x, y).behaviour;
    const int top = infoAt(x, y - 1).behaviour == behaviour ? y - 1 : y;
    Thing &door = addThing();
    door.kind = ThingKind::kDoor;
    door.action = ThingAction::kOpen;
    door.x = x * kTile;
    door.y = top * kTile;
    door.own[0] = int16_t(tileAt(x, top + 3));
    door.own[1] = int16_t(tileAt(x, top + 2));
    door.own[2] = int16_t(tileAt(x, top));
    _progress.keys[size_t(behaviour - kFirstDoor)] = 0;
    setTile(x, top, tile::kNothing);
    setTile(x, top + 1, tile::kNothing);
}

// Its two tiles slide into the ground, which is drawn over them (0x273d).
void World::slideDoor(Thing &thing) {
    thing.time = int16_t(thing.time + _ticks);
    int pixels = thing.time / kDoorTicks;
    if (pixels > kDoorPixels) {
        thing.kind = ThingKind::kNone;
        pixels = kDoorPixels;
    }
    Scene &scene = _game.scene;
    const uint16_t top = uint16_t(thing.own[2]);
    scene.addTile(thing.x, thing.y + pixels * kPixel, top);
    scene.addTile(thing.x, thing.y + pixels * kPixel + kTile, uint16_t(top + 1));
    scene.addTile(thing.x, thing.y + 2 * kTile, uint16_t(thing.own[1]));
    scene.addTile(thing.x, thing.y + 3 * kTile, uint16_t(thing.own[0]));
}

// The pogo stick's button, in front of one (0x35d2).
void World::useSwitch(const Object &o) {
    _console.play(sound::kSwitch);
    if (tileAt(_switchX + 3, _switchY + 5) == tile::kEarthShaker) {
        shakeEarth(o);
        return;
    }
    switch (tileAt(_switchX, _switchY)) {
    case tile::kLightSwitch:
        _console.frames(1);
        _console.setLight(_console.light() == Light::kNormal ? Light::kDim : Light::kNormal);
        return;
    case tile::kSwitchOff:
        setTile(_switchX, _switchY, tile::kSwitchOn);
        break;
    case tile::kSwitchOn:
        setTile(_switchX, _switchY, tile::kSwitchOff);
        break;
    default:
        break;
    }
    // Where the bridge starts is in the switch's object: how far across, then
    // down, a signed byte each.
    const uint16_t way = objectAt(_switchX, _switchY);
    const int x = _switchX + int8_t(way & 0xff);
    const int y = _switchY + int8_t(way >> 8);
    const auto same = std::ranges::find_if(
        _things, [&](const Thing &t) { return t.kind != ThingKind::kNone && t.x == x && t.y == y; });
    if (same != _things.end()) {
        same->action = same->action == ThingAction::kWithdraw ? ThingAction::kExtend : ThingAction::kWithdraw;
        return;
    }
    Thing &bridge = addThing();
    bridge.kind = ThingKind::kBridge;
    bridge.action = ThingAction::kExtend;
    bridge.x = x;
    bridge.y = y;
    bridge.own[0] = infoAt(x + 1, y).left ? -1 : 1;
    bridge.own[1] = int16_t(tileAt(x, y));
}

// The Vorticons' button, which ends the earth, and the level.
void World::shakeEarth(const Object &o) {
    constexpr int kSteps = 79;
    constexpr int kFurthest = 32; // pixels
    constexpr int kFrames = 100;
    const int32_t x = _view.x;
    const int32_t y = _view.y;
    const auto shake = [&](int32_t from) { return from - (_random.upTo(2 * kFurthest) - kFurthest) * kPixel; };
    for (int i = 0; i < kSteps; ++i) {
        _ticks = _console.step();
        _view.x = shake(x);
        _view.y = shake(y);
        _game.scene.setView(_view.x, _view.y);
        _game.scene.addSprite(o.x, o.y, o.picture);
        draw();
    }
    _game.windows.open(5, 1);
    _game.windows.print(_game.data.program.string(words::kOops));
    _game.windows.show();
    _console.frames(kFrames);
    _leaving = 3;
}

void World::extendBridge(Thing &thing) {
    thing.time = int16_t(thing.time + _ticks);
    if (thing.time < kBridgeTicks)
        return;
    thing.time = int16_t(thing.time - kBridgeTicks);
    const int x = thing.x + thing.own[2];
    if (tileAt(x, thing.y) != uint16_t(thing.own[1])) {
        thing.action = ThingAction::kNothing;
        return;
    }
    setTile(x, thing.y, tile::kBridge);
    thing.own[2] = int16_t(thing.own[2] + thing.own[0]);
}

void World::withdrawBridge(Thing &thing) {
    thing.time = int16_t(thing.time + _ticks);
    if (thing.time < kBridgeTicks)
        return;
    thing.time = int16_t(thing.time - kBridgeTicks);
    thing.own[2] = int16_t(thing.own[2] - thing.own[0]);
    const int x = thing.x + thing.own[2];
    if (tileAt(x, thing.y) != tile::kBridge)
        thing.kind = ThingKind::kNone;
    else
        setTile(x, thing.y, uint16_t(thing.own[1]));
}

// What a statue says (0x24f4).
void World::showMessage() {
    constexpr int kWidth = 21;
    constexpr int kHeight = 10;
    const uint32_t clock = _console.clock();
    Windows &windows = _game.windows;
    windows.draw(kWidth, kHeight);
    const auto message =
        std::ranges::find_if(words::kMessages, [&](const words::Message &m) { return m.level == _number; });
    if (message != words::kMessages.end())
        windows.print(_game.data.program.strings(message->at, message->lines));
    windows.printInMiddle(_game.data.program.string(words::kPressEnter), Windows::kMiddleRow + kHeight / 2);
    windows.show();
    _console.clearKeys();
    while (windows.waitForKey() != '\r') {}
    _console.clearKeys();
    _console.setClock(clock);
}

} // namespace reluva::keen::vorticons
