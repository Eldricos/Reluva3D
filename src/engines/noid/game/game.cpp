// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/game.h"

#include "common/random.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace reluva::noid {

namespace {

constexpr int kStartX = 150;
constexpr int kStartOverX = 30; // on the same floor, a pizza less
constexpr int kOutdoorsX = 256; // where the player comes onto the street or the roof
// The sides, off the screen, where they come onto another floor.
constexpr int kLeftEdge = -50;
constexpr int kRightEdge = 340;

constexpr int kSpriteH = 31; // the usual height, which lower sprites are lined up with
constexpr int kNewFloorScore = 150;
constexpr int kFramesASecond = 4; // of the game's own, which are less than half a second long
constexpr int kRoofKeys = 3;
constexpr int kLastLocks = 3;
constexpr int kBarTop = 180;

} // namespace

Game::Game(const GameData &data, uint32_t seed) : _data(data), _random(seed), _screens(data.card) {
}

void Game::start(Host &host, int floor) {
    _floors = _data.tables.floors;
    _status = {};
    _score = 0;
    _climbing = false;
    _untilSecond = kFramesASecond - 1;
    _highestFloor = 1;
    _jumpNext = _rollNext = _steered = false;
    _noids = {};
    _player = {};
    _player.x = kStartX;
    _won = false;
    _lock.locked = true;
    _lock.opening = 0;
    _lastLocks = kLastLocks;
    _untilKeyMoves = kKeyStays;
    _roofKeys = kRoofKeys;
    _floor = floor;
    stand();
    _code = random::borlandRand(_random) % 1000; // 0299:0201
    enter(host, true);
}

// The steps in the order the game takes them (0069:0494).
bool Game::step(Host &host) {
    tick();
    if (chain(_jumpNext, _rollNext))
        _jumpNext = _rollNext = false;
    steer(host, host.stick());
    while (const std::optional<Command> command = host.key())
        obey(host, *command);
    if (!_won) {
        bringNoids();
        for (Noid &noid : _noids) {
            if (!noid.here)
                continue;
            keep(noid);
            act(noid);
            if (noid.here)
                move(noid);
            if (noid.here)
                animate(host, noid);
            if (noid.here && noid.storey < 1)
                remove(noid);
        }
        keep(_player);
        move();
        animate(host);
    }
    if (_player.storey < 1)
        leaveFloor(host);
    if (_status.lives <= 0)
        return false;
    draw(host);
    return true;
}

// 07b5:0877. The pizza left when the time is up is the last.
void Game::tick() {
    if (_untilSecond > 0) {
        --_untilSecond;
        return;
    }
    _untilSecond = kFramesASecond - 1;
    if (_status.seconds > 0) {
        --_status.seconds;
    } else if (_status.minutes > 0) {
        --_status.minutes;
        _status.seconds = 59;
    } else {
        _status.lives = 0;
        _player.storey = kLost;
    }
    _screens.onBars([&](Picture &screen) { drawTime(screen, _data, _status); });
}

// To another floor, or the start of this one with a pizza less (0069:062e).
void Game::leaveFloor(Host &host) {
    Figure &p = _player;
    const bool lost = p.storey == kLost;
    if (lost) {
        if (!_won) {
            if (host.lostPizza())
                _screens.hidden() = _screens.shown();
            --_status.lives;
        }
        p.x = kStartOverX;
        p.vx = 0;
        p.facing = 1;
        p.storey = 1;
        stand();
    } else {
        const bool up = p.storey == 0;
        _floor += up ? 1 : -1;
        p.x = up ? kLeftEdge : kRightEdge;
        p.storey = up ? 1 : kStoreys;
    }
    if (indoors()) {
        p.y = storeyY(p.storey);
    } else {
        p.x = kOutdoorsX;
        if (_floor == kRoof)
            p.vx = -p.vx;
        p.facing = -1;
        stand();
    }
    p.drop = 0;
    clearNoids();
    if (_status.lives > 0)
        enter(host, !lost);
    else
        host.gameOver(_won);
}

// Sets out what stands on the floor, and shows it (0969:0006).
void Game::enter(Host &host, bool another) {
    if (_floor > _highestFloor) {
        _highestFloor = _floor;
        _score += kNewFloorScore;
    }
    _player.step = std::max(_player.step, 1);
    _left = _right = {};
    _holes.clear();
    _ringing.assign(here().phones.size(), {});

    Picture &screen = _screens.hidden();
    if (another) {
        screen = Picture::blank(kScreenW, kScreenH, _data.card);
        if (const Picture *p = _data.picture(floorPictureFile(_floor)))
            copyPicture(screen, *p, 0, 0);
    } else {
        screen = _screens.clean();
        for (size_t i = 0; i < _underKeys.size(); ++i)
            copyPicture(screen, _underKeys[i], _keys[i].x, _keys[i].y);
    }
    layKeys();
    drawFurniture(screen, _data, _floor);
    drawDoors(host, screen, screen);
    drawStatusBar(screen, _data, _status);
    drawScore(screen, _data, _status);
    _screens.clean() = screen;
    host.arrive(screen, another ? std::optional(floorSong(_floor)) : std::nullopt);
    _screens.shown() = screen;
}

// 0069:0776.
void Game::draw(Host &host) {
    openTrapDoors();
    drawHoles();
    ring(host);
    lineUp(_player, false);
    for (Noid &noid : _noids)
        if (noid.here)
            lineUp(noid, noid.thrown());
    takeKeys(host);

    Picture &screen = _screens.hidden();
    const auto drawIf = [&](bool thrown) {
        for (const Noid &noid : _noids)
            if (noid.here && noid.thrown() == thrown)
                if (const Sprite *sprite = spriteOf(noid, noid.sprite))
                    drawSprite(screen, *sprite, noid.x, noid.y);
    };
    if (const Sprite *sprite = spriteOf(_player, _player.sprite))
        drawSprite(screen, *sprite, _player.x, _player.y);
    drawIf(true);
    drawIf(false);
    drawHoles();
    drawFurniture(screen, _data, _floor);
    drawDoors(host, screen, _screens.shown());
    drawMarks();
    if (_screens.takeTurns())
        _screens.flip();
    else
        showChanges();
    host.refresh(); // before the score's change, and before anybody is erased

    climbScore(host);

    erase(_player);
    for (Noid &noid : _noids)
        if (noid.here)
            erase(noid);
}

// On the CGA's one screen, from the one drawn on: where everybody was and is
// (0069:1064), and the phones that ring (086a:03a2).
void Game::showChanges() {
    const auto show = [&](int x, int y, int w, int h) { copyArea(_screens.shown(), _screens.hidden(), x, y, w, h); };
    const auto showFigure = [&](const Figure &figure) {
        const Figure::Area &a = figure.drawn;
        show(a.x, a.y, a.w + 1, a.h + 1);
        if (const Sprite *sprite = spriteOf(figure, figure.sprite))
            show(figure.x, figure.y, sprite->picture.w, sprite->picture.h);
    };
    showFigure(_player);
    for (const Noid &noid : _noids)
        if (noid.here)
            showFigure(noid);
    if (const Picture *p = _data.picture("BACKGR.XYZ", kPhonePicture))
        for (size_t i = 0; i < _ringing.size(); ++i)
            if (_ringing[i].active)
                show(here().phones[i].x, storeyY(here().phones[i].storey) - 1, p->w, p->h);
}

// The score shown climbs to the player's, with a tone each time (07b5:0001).
void Game::climbScore(Host &host) {
    const int behind = _score - _status.score;
    const bool climbed = std::exchange(_climbing, behind != 0);
    if (behind == 0) {
        if (climbed)
            host.quiet();
        return;
    }
    host.tone(2700 + _status.score % 8 * 200);
    _status.score += std::min(behind, 9) + (behind > 100 ? 53 : 0);
    _screens.onBars([&](Picture &screen) { drawScore(screen, _data, _status); });
}

// Nobody shows in the last byte's pixels on the sides with stairs. The white
// marks there tell the player's storey, and move up and down as they climb
// out of sight (0069:1c1a).
void Game::drawMarks() {
    Picture &screen = _screens.hidden();
    if (indoors())
        copyArea(screen, _screens.clean(), 0, 0, 1, kScreenH);
    if (_floor != kRoof)
        copyArea(screen, _screens.clean(), kScreenW - 1, 0, 1, kScreenH);
    if (!indoors())
        return;
    const int markW = cellOf(screen.card);
    const int height = std::max(_player.x - 300, 0) - std::max(-8 - _player.x, 0);
    const int y = storeyY(_player.storey) + 11 - (_player.storey == 2 ? -height : height);
    if (y >= 0 && y + 1 < kScreenH)
        for (const int row : {y, y + 1})
            for (int i = 0; i < markW; ++i)
                screen.at(i, row) = screen.at(kScreenW - 1 - i, row) = whiteOf(screen.card);
    // They show at once.
    for (const int side : {0, kScreenW - 1})
        copyArea(_screens.shown(), screen, side, 0, 1, kScreenH);
}

// The copy for the Hercules shows nobody, for they've been erased.
void Game::showPossessions(Host &host) {
    _screens.onBars([&](Picture &screen) { drawPossessions(screen, _data, _status); });
    host.refresh(); // 07b5:0525
}

void Game::showBox(Host &host, const Picture &picture) {
    host.box(picture);
    _screens.hidden() = _screens.clean(); // 0069:1b7c
}

void Game::showBox(Host &host, const char *file) {
    if (const Picture *box = _data.picture(file))
        showBox(host, *box);
}

// Where the figure is on the screen shown, to be cleared once that's the
// hidden one (0069:0a72). With the CGA, erase() does that.
void Game::keep(Figure &figure) const {
    const Sprite *sprite = spriteOf(figure, figure.sprite);
    if (sprite && _screens.takeTurns())
        figure.drawn = {figure.x, figure.y, sprite->picture.w + 4, sprite->picture.h};
}

// Rids the hidden screen of the figure: the EGA's is the one before last,
// and the CGA's the one just drawn (0069:0aab).
void Game::erase(Figure &figure) {
    const Sprite *sprite = spriteOf(figure, figure.sprite);
    if (sprite && !_screens.takeTurns())
        figure.drawn = {figure.x, figure.y, sprite->picture.w, sprite->picture.h};
    const Figure::Area &a = figure.drawn;
    copyArea(_screens.hidden(), _screens.clean(), a.x, a.y, a.w, a.h);
}

// Stands a figure on the floor, whatever its sprite's height, but in a jump
// or for one that flies `level` (0069:0a02).
void Game::lineUp(Figure &figure, bool level) const {
    const Sprite *sprite = spriteOf(figure, figure.sprite);
    figure.y -= figure.drop;
    // The plane has the row that the player does as they're soaked.
    const bool asItIs = level || figure.is(kJumping) || figure.is(kSoaked);
    figure.drop = asItIs || !sprite ? 0 : kSpriteH - sprite->picture.h;
    figure.y += figure.drop;
}

const Animation &Game::stepsOf(const Figure &figure) const {
    const auto &animations = &figure == &_player ? _data.tables.player : _data.tables.noids;
    return animations[size_t(figure.animation)];
}

const Sprite *Game::spriteOf(const Figure &figure, int sprite) const {
    const std::vector<Sprite> &sprites = &figure == &_player ? _data.player : _data.noids;
    return size_t(sprite) < sprites.size() ? &sprites[size_t(sprite)] : nullptr;
}

// 0069:13bc.
void Game::showStep(Figure &figure) const {
    const Animation &steps = stepsOf(figure);
    const size_t step = size_t(figure.step - 1);
    figure.sprite = step < steps.size() ? steps[step] : 0;
}

// The next step of the animation; true if it starts again.
bool Game::advance(Figure &figure) const {
    ++figure.step;
    const bool ended = size_t(figure.step) > stepsOf(figure).size();
    if (ended)
        figure.step = 1;
    return ended;
}

int Game::storeyY(int storey) const {
    return storey >= 1 && storey <= kStoreys ? _data.tables.storeyY[size_t(storey - 1)] : 0;
}

} // namespace reluva::noid
