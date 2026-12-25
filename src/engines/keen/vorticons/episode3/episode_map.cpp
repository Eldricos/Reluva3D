// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 3's map: the sea monster, the teleporters and Keen's ship. See
// docs/engines/keen/systems/vorticons-map.md.

#include "engines/keen/vorticons/episode3/episode_map.h"

#include "engines/keen/vorticons/episode3/art.h"
#include "engines/keen/vorticons/episode3/ending.h"
#include "engines/keen/vorticons/episode3/words.h"
#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/world.h"

namespace reluva::keen::vorticons::episode3 {

namespace {

// What the map's objects are, besides levels.
constexpr int kShipNumber = 0x14;
constexpr int kPath = 0x2000;      // the sea monster's way
constexpr int kPathWait = 0x2100;  // where it waits on that
constexpr int kLand = 0x2200;      // where it sets Keen down
constexpr int kTeleporter = 0xf00; // plus which one it is times 16, and which it leads to
constexpr int kLastLevel = 16;

constexpr int16_t kSwimming = 0x200; // a step
constexpr int kStepsToTile = kTile / kSwimming;
constexpr int kWaiting = 0x82;
constexpr int kResting = 0x1e;

} // namespace

EpisodeMap::EpisodeMap(Game &game) : Overworld(game, {tile::kDone, tile::kBigDone, sprite::kMapRight}) {
    const Level &map = game.level(kMapLevel);
    for (int y = 0; y < map.height; ++y) {
        for (int x = 0; x < map.width; ++x) {
            const int number = map.objects[size_t(y * map.width + x)] & ~kBlocked;
            if ((number & kTeleporter) == kTeleporter)
                _teleporters[size_t(number >> 4 & 15)] = {x, y};
        }
    }
    // It starts where its way crosses the map's middle (0x891b).
    for (int y = 0; y < map.height; ++y) {
        const int x = map.width / 2;
        if (map.objects[size_t(y * map.width + x)] != kPath)
            continue;
        _monster.x = x * kTile;
        _monster.y = y * kTile;
        _monster.moveX = -kSwimming;
        _monster.time = kStepsToTile;
        _monsterBefore = {x, y};
        break;
    }
}

// (0x8e1d)
bool EpisodeMap::moveOthers() {
    // Pictures from the first, for each way: up and left, up, and so on.
    constexpr std::array<int16_t, 9> kSeen = {6, 6, 4, 0, 0, 2, 0, 2, 2};
    if (_monster.time <= kStepsToTile) {
        _monster.x += _monster.moveX;
        _monster.y += _monster.moveY;
    }
    const int way = (_monster.moveY / kSwimming + 1) * 3 + _monster.moveX / kSwimming + 1;
    _monster.picture = int16_t((_carried ? sprite::kSeaMonsterWithKeen : sprite::kSeaMonster) + kSeen[size_t(way)]);
    if (--_monster.time == 0) {
        _monster.time = kStepsToTile;
        turnMonster();
    }
    if (!_carried)
        return false;
    landKeen();
    _view.follow(_monster);
    return _carried;
}

void EpisodeMap::turnMonster() {
    const Place here = {tileOf(_monster.x), tileOf(_monster.y)};
    for (int x = here.x - 1; x <= here.x + 1; ++x) {
        for (int y = here.y - 1; y <= here.y + 1; ++y) {
            const int number = objectAt(x, y);
            if ((number != kPath && number != kPathWait) || (x == here.x && y == here.y) ||
                (x == _monsterBefore.x && y == _monsterBefore.y))
                continue;
            _monster.moveX = int16_t((x - here.x) * kSwimming);
            _monster.moveY = int16_t((y - here.y) * kSwimming);
            _monsterBefore = here;
            if (number == kPathWait)
                _monster.time = kWaiting;
            return;
        }
    }
}

void EpisodeMap::landKeen() {
    const Controls controls = _console.controls();
    if (controls.direction == Controls::kNoDirection)
        return;
    const int across = controls.sideways();
    const int down = controls.upOrDown();
    if (objectAt(tileOf(_monster.x) + across, tileOf(_monster.y) + down) != kLand)
        return;
    _carried = false;
    _keen.x = _monster.x + across * kTile;
    _keen.y = _monster.y + down * kTile;
    _rest = kResting;
}

// (0xb754)
void EpisodeMap::meetOthers() {
    if (_rest) {
        --_rest;
        return;
    }
    const Picture &drawn = _game.data.graphics.sprites[size_t(sprite::kSeaMonster)].picture;
    if (_keen.x < _monster.x || _keen.x > _monster.x + drawn.width * kPixel || _keen.y < _monster.y ||
        _keen.y > _monster.y + drawn.height * kPixel)
        return;
    _console.play(sound::kPickUp);
    _carried = true;
    _rest = kResting;
}

void EpisodeMap::drawOthers() {
    _game.scene.setView(_view.x, _view.y);
    _game.scene.addSprite(_monster.x, _monster.y, _monster.picture + _monsterSteps++ / 2 % 2);
}

// (0xb84f)
bool EpisodeMap::useEntrance(const Entrance &entrance) {
    if (entrance.number == kShipNumber) {
        showThought();
        return true;
    }
    const int group = entrance.number & 0xff00;
    if (group >= kPath && group <= kLand)
        return true;
    if ((entrance.number & kTeleporter) != kTeleporter)
        return false;
    teleport(entrance.number >> 4 & 15, entrance.number & 15);
    return true;
}

void EpisodeMap::teleport(int from, int to) {
    // How far from the view's edges he's put, unless the map ends there.
    constexpr int kAcross = 10;
    constexpr int kDown = 6;
    flicker(_teleporters[size_t(from)]);
    const Place there = _teleporters[size_t(to)];
    _view.x = there.x < kAcross ? View::kEdge : (there.x - kAcross) * kTile;
    _view.y = there.y < kDown ? View::kEdge : (there.y - kDown) * kTile;
    flicker(there);
    _keen.x = there.x * kTile;
    _keen.y = there.y * kTile;
}

void EpisodeMap::flicker(const Place &at) {
    constexpr int kTimes = 2;
    constexpr int kPictures = 4;
    constexpr int kFrames = 4;
    for (int i = 0; i < kTimes; ++i) {
        _console.play(sound::kTeleport);
        for (int picture = 0; picture < kPictures; ++picture) {
            tileAt(at.x, at.y) = uint16_t(tile::kTeleporting + picture);
            _game.step();
            drawOthers();
            draw();
            _console.frames(kFrames);
        }
    }
    tileAt(at.x, at.y) = tile::kTeleporter;
}

void EpisodeMap::showThought() {
    const Program &program = _game.data.program;
    const words::Lines &said = words::kAtShip[size_t(_game.random.upTo(3))];
    Windows &windows = _game.windows;
    windows.open(32, 6);
    const int row = windows.row();
    windows.print(program.strings(said.at, said.count));
    windows.setPlace(windows.column(), row + 4);
    windows.print(program.string(words::kPressA));
    windows.print(program.string(words::kKey));
    windows.show();
    windows.waitForAnything();
}

bool EpisodeMap::finish(LevelEnd) {
    if (!_game.progress.done[kLastLevel - 1])
        return false;
    showEnding(_game, _level);
    return true;
}

void EpisodeMap::loseGame() {
    _console.fadeIn();
}

} // namespace reluva::keen::vorticons::episode3
