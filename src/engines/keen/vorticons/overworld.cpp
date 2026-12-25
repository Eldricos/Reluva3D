// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/overworld.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/ending.h"
#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/episode1_words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/game_over.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>
#include <array>
#include <string>

namespace reluva::keen::vorticons {

namespace {

// What the map's objects are: a level's number, with kBlocked while it's in the way, or one of these.
constexpr int kBlocked = 0x8000;
constexpr int kKeenNumber = 0xff;
constexpr int kShipNumber = 0x14;
constexpr int kTeleporter = 0x20; // plus where it goes, and where it is times 4, each from 1

struct Teleporter {
    int32_t x;
    int32_t y;
    bool light; // on light ground
};
constexpr std::array<Teleporter, 3> kTeleporters = {
    {{28 * kTile, 6 * kTile, true}, {36 * kTile, 5 * kTile, true}, {62 * kTile, 37 * kTile, false}}};
// Where the teleporter in a level leads.
constexpr size_t kFromLevel = 2;

// Where the view is around Keen once he's put somewhere.
constexpr int32_t kAroundX = 9 * kTile;
constexpr int32_t kAroundY = 3 * kTile;

} // namespace

Overworld::Overworld(Game &game) : _game(game), _console(game.console) {
    _keen.kind = Kind::kKeen;
}

uint16_t &Overworld::tileAt(int x, int y) {
    const size_t at = size_t(y * _level.width + x);
    return at < _level.tiles.size() ? _level.tiles[at] : _outside;
}

uint16_t &Overworld::objectAt(int x, int y) {
    const size_t at = size_t(y * _level.width + x);
    return at < _level.objects.size() ? _level.objects[at] : _outside;
}

// (0x7c04)
void Overworld::play() {
    Progress &progress = _game.progress;
    _game.lastExtraLife = progress.score / Progress::kPointsToLife * Progress::kPointsToLife;
    _game.toTitle = false;
    LevelEnd last = LevelEnd::kDied;
    while (progress.lives > -1) {
        restore();
        _console.step();
        draw();
        if (last == LevelEnd::kDied)
            showLives();
        // The teleporter has shown the map already.
        if (last != LevelEnd::kTeleported)
            _console.fadeIn();
        if (last == LevelEnd::kDied) {
            constexpr int kFrames = 60;
            _console.clearKeys();
            for (int i = 0; i < kFrames && !_console.controls().button() && !_console.keyWaiting(); ++i)
                _console.frames(1);
            while (_console.controls().button())
                _console.frames(1);
        }
        _console.clearKeys();

        for (_entering = 0; !_entering;) {
            step();
            if (_game.toTitle)
                return showGameOver(_game);
        }
        _console.play(sound::kEnterLevel);
        World world(_game, _entering);
        last = world.play();
        switch (last) {
        case LevelEnd::kToTitle:
            return showGameOver(_game);
        case LevelEnd::kDied:
            // The level is still what's shown, once the last life is lost.
            if (--progress.lives <= -1) {
                _console.waitForSound();
                _console.fadeIn();
                return showGameOver(_game);
            }
            continue;
        case LevelEnd::kExit:
            progress.done[size_t(_entering - 1)] = true;
            break;
        case LevelEnd::kTeleported:
            teleportFromLevel();
            break;
        case LevelEnd::kLitUp:
            break;
        }
        if (std::ranges::all_of(progress.parts, [](bool part) { return part; })) {
            showEnding(_game);
            return showGameOver(_game);
        }
    }
}

// The map as the player last saw it, with the levels done so far covered up.
void Overworld::restore() {
    const Progress &progress = _game.progress;
    _level = _game.level(kMapLevel);
    _view.setLevel(_level);
    _game.scene.setLevel(_level);
    for (int number = 1; number <= Progress::kLevels; ++number) {
        const auto at = std::ranges::find_if(_level.objects, [&](uint16_t o) { return (o & ~kBlocked) == number; });
        if (!progress.done[size_t(number - 1)] || at == _level.objects.end())
            continue;
        const int x = int(at - _level.objects.begin()) % _level.width;
        const int y = int(at - _level.objects.begin()) / _level.width;
        const bool big = (objectAt(x + 1, y) & ~kBlocked) == number;
        const int size = big ? 2 : 1;
        for (int i = 0; i < size * size; ++i) {
            objectAt(x + i % size, y + i / size) = 0;
            tileAt(x + i % size, y + i / size) = uint16_t(big ? tile::kBigDone + i : tile::kDone);
        }
    }
    _keen.x = progress.mapX;
    _keen.y = progress.mapY;
    _keen.moveX = 0;
    _keen.moveY = 0;
    _keen.picture = sprite::kMapDown;
    _view.x = progress.mapViewX;
    _view.y = progress.mapViewY;
}

void Overworld::step() {
    _console.step();
    walk(_console.controls());
    Progress &progress = _game.progress;
    progress.mapX = _keen.x;
    progress.mapY = _keen.y;
    progress.mapViewX = _view.x;
    progress.mapViewY = _view.y;
    commonKeys(_game, kMapLevel);
}

// (0xaa95)
void Overworld::walk(const Controls &controls) {
    constexpr int16_t kStep = kTile / 4; // however long the step was
    struct Way {
        int16_t x;
        int16_t y;
        int16_t picture;
    };
    constexpr std::array<Way, 8> kWays = {{{0, -kStep, sprite::kMapUp},
                                           {kStep, -kStep, sprite::kMapUp},
                                           {kStep, 0, sprite::kMapRight},
                                           {kStep, kStep, sprite::kMapDown},
                                           {0, kStep, sprite::kMapDown},
                                           {-kStep, kStep, sprite::kMapDown},
                                           {-kStep, 0, sprite::kMapLeft},
                                           {-kStep, -kStep, sprite::kMapUp}}};
    const Sprite &sprite = _game.data.graphics.sprites[size_t(_keen.picture)];
    _keen.box = {_keen.x + sprite.left * kPixel, _keen.y + sprite.top * kPixel, _keen.x + sprite.right * kPixel,
                 _keen.y + sprite.bottom * kPixel};
    const Entrance entrance = controls.button() ? entranceUnderKeen() : Entrance();

    const bool walking = controls.direction != Controls::kNoDirection;
    const Way way = walking ? kWays[size_t(controls.direction)] : Way{0, 0, _keen.picture};
    _keen.moveX = way.x;
    _keen.moveY = way.y;
    _keen.picture = way.picture;
    const uint32_t clock = _console.lastStep();
    unsigned walls = 0;
    if (!_game.god) {
        // A cheat of the original's: no level is in the way.
        const bool through = _console.held(scan::kTab) && _console.held(scan::kLeftShift);
        const auto &tiles = _game.data.program.tiles();
        walls = moveToWall(_keen, [&](int x, int y, Side side) {
            const uint16_t number = tileAt(x, y);
            const TileInfo tile = number < tiles.size() ? tiles[number] : TileInfo();
            const int blocks = side == kBottomSide  ? tile.top
                               : side == kTopSide   ? tile.bottom
                               : side == kRightSide ? tile.left
                                                    : tile.right;
            return blocks != 0 || (!through && (objectAt(x, y) & kBlocked));
        });
    }
    _keen.x += _keen.moveX;
    _keen.y += _keen.moveY;
    if (walking && (clock >> 3 & 3) == 0)
        _console.play(walls ? sound::kMapBump : sound::kMapStep);
    _view.follow(_keen);
    drawKeen(_keen.picture + (walking ? int(clock >> 4 & 3) : 0));
    if (entrance.number && !useEntrance(entrance))
        _entering = entrance.number & 0xff;
}

Overworld::Entrance Overworld::entranceUnderKeen() {
    Entrance found;
    for (int x = tileOf(_keen.box.left); x <= tileOf(_keen.box.right); ++x) {
        for (int y = tileOf(_keen.box.top); y <= tileOf(_keen.box.bottom); ++y) {
            const int number = objectAt(x, y);
            if (number)
                found = {number == kKeenNumber ? 0 : number, x, y};
        }
    }
    return found;
}

// (0xae1c)
bool Overworld::useEntrance(const Entrance &entrance) {
    if (entrance.number == kShipNumber) {
        showMissingParts();
        return true;
    }
    if (!(entrance.number & kTeleporter))
        return false;
    const int to = (entrance.number & 3) - 1;
    const int from = (entrance.number >> 2 & 3) - 1;
    if (to < 0 || from < 0)
        return false;
    _console.play(sound::kTeleport);
    flicker(entrance.x, entrance.y, kTeleporters[size_t(from)].light);
    const Teleporter &there = kTeleporters[size_t(to)];
    moveKeen(there.x, there.y);
    flicker(tileOf(there.x), tileOf(there.y), there.light);
    waitForButtons();
    return true;
}

// The way from the last level's teleporter to the far side of the map (0x8919).
void Overworld::teleportFromLevel() {
    _level = _game.level(kMapLevel);
    _game.scene.setLevel(_level);
    _console.play(sound::kTeleport);
    _keen.picture = sprite::kMapDown;
    const Teleporter &there = kTeleporters[kFromLevel];
    moveKeen(there.x, there.y);
    Progress &progress = _game.progress;
    progress.mapX = _keen.x;
    progress.mapY = _keen.y;
    progress.mapViewX = _view.x;
    progress.mapViewY = _view.y;
    _console.step();
    draw();
    _console.fadeIn();
    flicker(tileOf(there.x), tileOf(there.y), there.light);
    waitForButtons();
}

void Overworld::flicker(int x, int y, bool light) {
    constexpr int kSteps = 16;
    constexpr uint16_t kWorking = 0x152; // the first of four
    constexpr uint16_t kWorkingLight = 0x156;
    constexpr uint16_t kStill = 0x145;
    constexpr uint16_t kStillLight = 0x63;
    for (int i = 0; i < kSteps; ++i) {
        _console.step();
        tileAt(x, y) = uint16_t((light ? kWorkingLight : kWorking) + (i / 2 + 1) % 4);
        draw();
    }
    tileAt(x, y) = light ? kStillLight : kStill;
}

void Overworld::waitForButtons() {
    Controls controls;
    do {
        _console.step();
        controls = _console.controls();
        drawKeen(_keen.picture);
        commonKeys(_game, kMapLevel);
    } while (controls.button());
}

void Overworld::showMissingParts() {
    constexpr int kFrames = 15;
    const Program &program = _game.data.program;
    Windows &windows = _game.windows;
    windows.open(20, 8);
    const int left = windows.column();
    windows.print(program.string(words::kMissingParts));
    windows.print(program.strings(words::kGetThem, 2));
    windows.print(program.string(words::kKey));
    for (int i = 0; i < int(_game.progress.parts.size()); ++i)
        if (!_game.progress.parts[size_t(i)])
            _game.page.drawAt(_game.data.graphics.tiles[size_t(tile::kMissingPart + i)], left + 3 + i * 4,
                              (windows.row() - 4) * 8);
    windows.show();
    _console.frames(kFrames);
    windows.waitForAnything();
}

// (0x8f26)
void Overworld::showLives() {
    constexpr int kMost = 6;
    Windows &windows = _game.windows;
    windows.open(16, 4);
    const int left = windows.column();
    windows.print(_game.data.program.string(words::kLivesLeft));
    for (int i = 0; i < std::min<int>(_game.progress.lives, kMost); ++i)
        _game.page.drawAt(_game.data.graphics.sprites[sprite::kMapDown].picture, left + 1 + i * 2,
                          windows.row() * 8 + 11);
    windows.show();
    _console.play(sound::kLivesLeft);
}

void Overworld::moveKeen(int32_t x, int32_t y) {
    _keen.x = x;
    _keen.y = y;
    _view.x = x - kAroundX;
    _view.y = y - kAroundY;
}

void Overworld::drawKeen(int picture) {
    _game.scene.setView(_view.x, _view.y);
    _game.scene.addSprite(_keen.x, _keen.y, picture);
    draw();
}

void Overworld::draw() {
    _game.scene.setView(_view.x, _view.y);
    _game.scene.draw(_game.page, _console.lastStep(), Game::kTilePace);
    _console.show(_game.page);
}

} // namespace reluva::keen::vorticons
