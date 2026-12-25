// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/overworld.h"

#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/game_over.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>
#include <array>
#include <memory>

namespace reluva::keen::vorticons {

namespace {

constexpr int kKeenNumber = 0xff; // in the map's objects

// Where the view is around Keen once he's put somewhere.
constexpr int32_t kAroundX = 9 * kTile;
constexpr int32_t kAroundY = 3 * kTile;

// His sprites, from the first.
constexpr int16_t kRight = 0;
constexpr int16_t kDown = 4;
constexpr int16_t kLeft = 8;
constexpr int16_t kUp = 12;

} // namespace

Overworld::Overworld(Game &game, const MapArt &art) : _game(game), _console(game.console), _art(art) {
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
        _game.step();
        draw();
        if (last == LevelEnd::kDied)
            showLives();
        // A teleporter has shown the map already.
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
        // It's still what's shown at the game's end.
        const std::unique_ptr<World> world = _game.episode.level(_game, _entering);
        last = world->play();
        if (last == LevelEnd::kToTitle)
            return showGameOver(_game);
        if (last == LevelEnd::kDied) {
            if (--progress.lives <= -1) {
                _console.waitForSound();
                loseGame();
                return showGameOver(_game);
            }
            continue;
        }
        if (last == LevelEnd::kExit)
            progress.done[size_t(_entering - 1)] = true;
        if (finish(last))
            return showGameOver(_game);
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
            tileAt(x + i % size, y + i / size) = uint16_t(big ? _art.bigDone + i : _art.done);
        }
    }
    _keen.x = progress.mapX;
    _keen.y = progress.mapY;
    _keen.moveX = 0;
    _keen.moveY = 0;
    _keen.picture = int16_t(_art.keen + kDown);
    _view.x = progress.mapViewX;
    _view.y = progress.mapViewY;
}

void Overworld::step() {
    _game.step();
    if (!moveOthers())
        walk(_console.controls());
    drawOthers();
    draw();
    notePlace();
    commonKeys(_game, kMapLevel);
}

void Overworld::notePlace() {
    Progress &progress = _game.progress;
    progress.mapX = _keen.x;
    progress.mapY = _keen.y;
    progress.mapViewX = _view.x;
    progress.mapViewY = _view.y;
}

// (0xaa95)
void Overworld::walk(const Controls &controls) {
    constexpr int16_t kStep = kTile / 4; // however long the step was
    struct Way {
        int16_t x;
        int16_t y;
        int16_t picture;
    };
    constexpr std::array<Way, 8> kWays = {{{0, -kStep, kUp},
                                           {kStep, -kStep, kUp},
                                           {kStep, 0, kRight},
                                           {kStep, kStep, kDown},
                                           {0, kStep, kDown},
                                           {-kStep, kStep, kDown},
                                           {-kStep, 0, kLeft},
                                           {-kStep, -kStep, kUp}}};
    const Sprite &sprite = _game.data.graphics.sprites[size_t(_keen.picture)];
    _keen.box = {_keen.x + sprite.left * kPixel, _keen.y + sprite.top * kPixel, _keen.x + sprite.right * kPixel,
                 _keen.y + sprite.bottom * kPixel};
    const Entrance entrance = controls.button() ? entranceUnderKeen() : Entrance();

    const bool walking = controls.direction != Controls::kNoDirection;
    const Way way = walking ? kWays[size_t(controls.direction)] : Way{0, 0, int16_t(_keen.picture - _art.keen)};
    _keen.moveX = way.x;
    _keen.moveY = way.y;
    _keen.picture = int16_t(_art.keen + way.picture);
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
    addKeen(_keen.picture + (walking ? int(clock >> 4 & 3) : 0));
    meetOthers();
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

void Overworld::waitForButtons() {
    Controls controls;
    do {
        _game.step();
        controls = _console.controls();
        addKeen(_keen.picture);
        draw();
        commonKeys(_game, kMapLevel);
    } while (controls.button());
}

// (0x8f26)
void Overworld::showLives() {
    constexpr int kMost = 6;
    Windows &windows = _game.windows;
    windows.open(16, 4);
    const int left = windows.column();
    windows.print(_game.data.program.string(_game.episode.words().livesLeft));
    for (int i = 0; i < std::min<int>(_game.progress.lives, kMost); ++i)
        _game.page.drawAt(_game.data.graphics.sprites[size_t(_art.keen + kDown)].picture, left + 1 + i * 2,
                          windows.row() * 8 + 11);
    windows.show();
    _console.play(sound::kLivesLeft);
}

void Overworld::moveKeen(int32_t x, int32_t y) {
    _keen.x = x;
    _keen.y = y;
    _view.x = x - kAroundX;
    _view.y = y - kAroundY;
    notePlace();
}

void Overworld::addKeen(int picture) {
    _game.scene.setView(_view.x, _view.y);
    _game.scene.addSprite(_keen.x, _keen.y, picture);
}

void Overworld::draw() {
    _game.scene.setView(_view.x, _view.y);
    _game.scene.draw(_game.page, _console.lastStep(), Game::kTilePace);
    _console.show(_game.page);
}

} // namespace reluva::keen::vorticons
