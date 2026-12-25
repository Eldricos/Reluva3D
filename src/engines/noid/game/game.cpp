// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/game.h"

#include "engines/noid/game_data.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::noid {

namespace {

constexpr int kStreetY = 138;
constexpr int kRoofY = 145;
constexpr int kStartX = 150;
constexpr int kOutdoorsX = 256; // where the player comes onto the street or the roof

constexpr int kSpeedStep = 4;
constexpr int kTopSpeed = 8;
constexpr int kLeapSpeed = 6; // of one from standing still
constexpr int kJumpSpeed = 9; // up, then down

// By these on either side, Up and Down climb (0525:00eb), and a shut door
// stops the player (0069:0b3c).
constexpr int kLeftDoorX = 12;
constexpr int kRightDoorX = 280;
// The sides themselves, off the screen, and where the next storey starts.
constexpr int kLeftEdge = -50;
constexpr int kRightEdge = 340;
constexpr int kFromLeftX = -20;
constexpr int kFromRightX = 320;
constexpr int kOutdoorsRightEdge = 285;

constexpr int kSpriteH = 31; // the usual height, which lower sprites are lined up with
constexpr int kNewFloorScore = 150;
constexpr uint8_t kWhite = 15;

} // namespace

void Game::start(int floor) {
    _status = {};
    _score = 0;
    _highestFloor = 1;
    _jumpNext = _rollNext = false;
    _player = {};
    _player.x = kStartX;
    _floor = floor;
    stand();
    enter();
}

// What coming to any floor does (0969:0006). Every door stands open until
// there are keys to open them with.
void Game::enter() {
    _doors = {};
    if (_floor > _highestFloor) {
        _highestFloor = _floor;
        _score += kNewFloorScore;
    }
    _player.step = std::max(_player.step, 1);
    _arrival = empty();
}

// The steps in the order the game takes them (0069:0494).
bool Game::step(std::span<const Command> commands) {
    chain();
    for (const Command command : commands)
        obey(command);
    move();
    animate();

    // 0069:0616.
    Figure &p = _player;
    const bool up = p.storey == 0;
    const bool left = up || p.storey < 0;
    if (left) {
        _floor += up ? 1 : -1;
        p.x = up ? kLeftEdge : kRightEdge;
        p.storey = up ? 1 : kStoreys;
        if (indoors()) {
            p.y = _data.tables.storeyY[size_t(p.storey - 1)];
        } else {
            p.x = kOutdoorsX;
            if (_floor == kRoof)
                p.vx = -p.vx;
            p.facing = -1;
            stand();
        }
        p.drop = 0;
        enter();
    }

    // 0069:0a02.
    p.y -= p.drop;
    p.drop = 0;
    if ((p.animation & ~1) != kJumping && size_t(p.sprite) < _data.player.size())
        p.drop = kSpriteH - _data.player[size_t(p.sprite)].picture.h;
    p.y += p.drop;

    // 07b5:0001.
    const int behind = _score - _status.score;
    _status.score += std::min(behind, 9) + (behind > 100 ? 53 : 0);
    return left;
}

// Whether the player can start something new.
bool Game::free() const {
    const int animation = _player.animation;
    return animation < kJumping || (animation >= kUnlocking && animation <= kTurningAway + 1);
}

// A jump straight out of a roll, or a roll out of a jump, asked for while
// it was under way.
void Game::chain() {
    Figure &p = _player;
    if (p.step != 9)
        return;
    const int row = p.animation & ~1;
    const int left = p.facing == 1 ? 0 : 1;
    if (_jumpNext && row == kRolling) {
        p.animation = kJumping + left;
        p.step = 1;
        p.vy = -kJumpSpeed;
        _jumpNext = false;
    } else if (_rollNext && row == kJumping) {
        p.animation = kRolling + left;
        p.step = 4;
        p.vy = 0;
        _rollNext = false;
    }
}

// 0525:00eb.
void Game::obey(Command command) {
    // The last key alone counts for these.
    _jumpNext = _rollNext = false;

    const int animation = _player.animation;
    const bool jumping = (animation & ~1) == kJumping;
    const bool rolling = (animation & ~1) == kRolling;
    const bool byDoor = _player.x < kLeftDoorX || _player.x > kRightDoorX;
    // The middle storey's stairs go up on the left, the others' on the right.
    const int upstairs = _player.storey == 2 ? -kSpeedStep : kSpeedStep;

    switch (command) {
    case Command::kLeft:
        speedUp(-kSpeedStep);
        break;
    case Command::kRight:
        speedUp(kSpeedStep);
        break;
    case Command::kUp:
        if (free() && byDoor)
            speedUp(upstairs);
        else if (free())
            leap(kJumping, _player.facing);
        else
            _jumpNext = rolling;
        break;
    case Command::kDown:
        if (free() && byDoor)
            speedUp(-upstairs);
        else if (free())
            leap(kRolling, _player.facing);
        else
            _rollNext = jumping;
        break;
    case Command::kJump:
        if (free())
            leap(kJumping, _player.facing);
        else
            _jumpNext = rolling;
        break;
    case Command::kJumpLeft:
    case Command::kJumpRight: {
        const int left = command == Command::kJumpLeft ? 1 : 0;
        if (free())
            leap(kJumping, left ? -1 : 1);
        else
            _jumpNext = animation == kRolling + left;
        break;
    }
    case Command::kRoll:
        if (free() && (animation & ~1) != kTurningAway)
            leap(kRolling, _player.facing);
        else
            _rollNext = jumping;
        break;
    case Command::kRollLeft:
    case Command::kRollRight: {
        const int left = command == Command::kRollLeft ? 1 : 0;
        if (free())
            leap(kRolling, left ? -1 : 1);
        else
            _rollNext = animation == kJumping + left;
        break;
    }
    case Command::kUse:
        use();
        break;
    case Command::kOther:
    case Command::kHelp:
    case Command::kPause:
    case Command::kQuit:
        break;
    }
}

// 0525:000a.
void Game::speedUp(int by) {
    Figure &p = _player;
    if (p.animation >= kJumping && (p.animation & ~1) != kUnlocking)
        return;
    const int speed = p.vx + by;
    p.vx = std::clamp(speed, -kTopSpeed, kTopSpeed);
    if (p.vx != 0)
        p.facing = p.vx > 0 ? 1 : -1;
    // At the top speed already, the animation goes on as it was.
    if (p.vx == speed)
        stand();
}

void Game::turn(int facing) {
    if (_player.facing != facing)
        _player.vx = -_player.vx;
    _player.facing = facing;
}

void Game::leap(PlayerAnimation animation, int facing) {
    turn(facing);
    _player.animation = animation + (facing == 1 ? 0 : 1);
    _player.step = 0;
}

// Without doors and phones to use, only the turning away (0069:129b).
void Game::use() {
    Figure &p = _player;
    if (p.vx != 0 || p.animation >= kJumping)
        return;
    p.animation = kTurningAway + (p.facing == 1 ? 0 : 1);
    p.step = 1;
    showStep();
}

// 0069:0b3c.
void Game::move() {
    Figure &p = _player;
    p.y += p.vy;
    const int row = p.animation & ~1;
    if (p.vx != 0)
        p.x += p.vx;
    else if (row == kJumping || row == kRolling)
        p.x += p.facing * kLeapSpeed;
    stopAtDoor();

    if (!indoors()) {
        if (p.x < 0) {
            p.x = 0;
            p.vx = p.vy = 0;
            stand();
        } else if (p.x > kOutdoorsRightEdge) {
            // The building's way in, and the roof's way down.
            p.facing = _floor == kRoof ? -1 : 1;
            stand();
            p.storey = _floor == kRoof ? -1 : 0;
            if (_floor == kRoof)
                p.vx = -p.vx;
        }
        return;
    }
    if (p.x >= kLeftEdge && p.x <= kRightEdge)
        return;
    // Off the screen, storeys 2 and 3 meet on the left, and 1 and 2 on the
    // right; the other ways lead to the floors below (-1) and above (0).
    const bool right = p.x > kRightEdge;
    if (p.storey == (right ? kStoreys : 1)) {
        p.x = right ? kRightEdge : kLeftEdge;
        p.storey = right ? 0 : -1;
    } else {
        p.x = right ? kFromRightX : kFromLeftX;
        p.storey = (right ? 3 : 5) - p.storey;
        turn(right ? -1 : 1);
    }
    stand();
}

void Game::stopAtDoor() {
    Figure &p = _player;
    if (p.vx == 0 && p.animation < kJumping)
        return;
    const size_t storey = size_t(p.storey - 1);
    if (p.facing == -1 ? _doors.shutLeft[storey] && p.x <= kLeftDoorX
                       : _doors.shutRight[storey] && p.x >= kRightDoorX) {
        p.x = p.facing == -1 ? kLeftDoorX : kRightDoorX;
        p.vx = p.vy = 0;
        stand();
    }
}

// Puts the player back on their feet, at the speed they have (0069:10d2).
void Game::stand() {
    Figure &p = _player;
    p.vy = 0;
    p.drop = 0;
    if (_floor == kRoof)
        p.y = kRoofY;
    else if (_floor == kStreet)
        p.y = kStreetY;
    else if (p.storey >= 1)
        p.y = _data.tables.storeyY[size_t(p.storey - 1)];
    if (p.vx == 0)
        p.animation = kStanding;
    else
        p.animation = std::abs(p.vx) > kSpeedStep ? kRunning : kWalking;
    p.animation += p.facing == 1 ? 0 : 1;
    p.step = 1;
    showStep();
    p.step = 0;
}

// 06d2:000b.
void Game::animate() {
    Figure &p = _player;
    // Sprites of different widths, and some that face left, are moved to
    // stay where the player is.
    constexpr int kNudge = 4;
    if (p.animation == kTurningAway && p.step == 1)
        p.x -= kNudge;

    ++p.step;
    const bool ended = size_t(p.step) > _data.tables.player[size_t(p.animation)].size();
    if (ended)
        p.step = 1;
    if (p.step == 1 && (p.animation == kJumping + 1 || p.animation == kRolling + 1))
        p.x -= kNudge;
    if ((p.animation & ~1) == kJumping) {
        if (p.step <= 2)
            p.vy = -kJumpSpeed;
        else if (p.step == 7)
            p.vy = kJumpSpeed;
        else if (p.step == 3 || p.step == 9)
            p.vy = 0;
    }
    if (ended && p.animation >= kJumping) {
        if (p.animation == kTurningAway || p.animation == kJumping + 1 || p.animation == kRolling + 1)
            p.x += kNudge;
        stand();
        p.step = 1;
    }
    showStep();
}

void Game::showStep() {
    const Animation &steps = _data.tables.player[size_t(_player.animation)];
    const size_t step = size_t(_player.step - 1);
    _player.sprite = step < steps.size() ? steps[step] : 0;
}

Picture Game::empty() const {
    Picture screen = drawFloor(_data, _floor, _doors);
    drawStatusBar(screen, _data, _status);
    return screen;
}

// 0069:0776.
Picture Game::picture(bool withPlayer) const {
    const Picture behind = empty();
    Picture screen = behind;
    if (withPlayer && size_t(_player.sprite) < _data.player.size())
        drawSprite(screen, _data.player[size_t(_player.sprite)], _player.x, _player.y);
    drawFurniture(screen, _data, _floor);
    drawDoors(screen, _data, _floor, _doors);
    // Nobody shows in the last eight pixels on the sides with stairs.
    if (indoors())
        copyArea(screen, behind, 0, 0, 1, kScreenH);
    if (_floor != kRoof)
        copyArea(screen, behind, kScreenW - 1, 0, 1, kScreenH);
    if (indoors())
        drawMarks(screen);
    return screen;
}

// The white marks on both sides, which tell the player's storey, and move
// up and down as they climb out of sight (0069:1c1a).
void Game::drawMarks(Picture &screen) const {
    constexpr int kMarkW = 8;
    const int height = std::max(_player.x - 300, 0) - std::max(-8 - _player.x, 0);
    const int y = _data.tables.storeyY[size_t(_player.storey - 1)] + 11 - (_player.storey == 2 ? -height : height);
    for (int row = std::max(y, 0); row < std::min(y + 2, kScreenH); ++row)
        for (int i = 0; i < kMarkW; ++i)
            screen.at(i, row) = screen.at(kScreenW - 1 - i, row) = kWhite;
}

} // namespace reluva::noid
