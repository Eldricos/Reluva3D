// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The player: the keys and the joystick, and what they do
// (docs/engines/noid/systems/player.md).

#include "engines/noid/game/game.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::noid {

namespace {

constexpr int kStreetY = 138;
constexpr int kRoofY = 145;

constexpr int kSpeedStep = 4;
constexpr int kTopSpeed = 8;
constexpr int kCheatedKeyScore = 100;
constexpr int kLeapSpeed = 6; // of one from standing still
// How far the stick is from its middle, of all it can be, for walking and for
// running or climbing (0525:0bca).
constexpr float kStickWalks = 1 / 3.0f;
constexpr float kStickRuns = 2 / 3.0f;
constexpr int kFallSpeed = 10;
constexpr int kFlailingHeight = 35; // the player flails about until the floor is this near

// By these on either side, Up and Down climb (0525:00eb), and a shut door
// stops the player (0069:0b3c), a little earlier when knocked down to the right.
constexpr int kLeftDoorX = 12;
constexpr int kRightDoorX = 280;
constexpr int kKnockedDownW = 38;
// The sides themselves, off the screen, and where the next storey starts.
constexpr int kLeftEdge = -50;
constexpr int kRightEdge = 340;
constexpr int kFromLeftX = -20;
constexpr int kFromRightX = 320;
constexpr int kOutdoorsRightEdge = 285;
// On the storey the player comes to, nobody waits this near the side.
constexpr int kClearLeftX = -12;
constexpr int kClearRightX = 306;

// Effects, by their place in SOUNDS.SND.
constexpr int kKnockedDownEffect = 0;
constexpr int kBangEffect = 1;
constexpr int kBlownUpEffect = 2;
constexpr int kFallingEffect = 4;

// The speed a stick held that way gives.
int speedOf(float way) {
    const float far = std::abs(way);
    const int speed = far > kStickRuns ? kTopSpeed : far > kStickWalks ? kSpeedStep : 0;
    return way < 0 ? -speed : speed;
}

} // namespace

// Whether the player can start something new.
bool Game::free() const {
    const int animation = _player.animation;
    return animation < kJumping || (animation >= kUnlocking && animation <= kTurningAway + 1);
}

bool Game::byDoor() const {
    return _player.x < kLeftDoorX || _player.x > kRightDoorX;
}

// The middle storey's stairs go up on the left, the others' on the right.
int Game::upstairs() const {
    return _player.storey == 2 ? -1 : 1;
}

// A jump straight out of a roll, or a roll out of a jump, if it's asked for
// and the time for it: whether it was.
bool Game::chain(bool jump, bool roll) {
    Figure &p = _player;
    if (p.step != 9)
        return false;
    if (jump && p.is(kRolling)) {
        p.animation = p.facingRow(kJumping);
        p.step = 1;
        p.riseAndFall();
        return true;
    }
    if (roll && p.is(kJumping)) {
        p.animation = p.facingRow(kRolling);
        p.step = 4;
        p.vy = 0;
        return true;
    }
    return false;
}

// 0525:08fd. There, a stick in its middle holds the player still whatever
// the keys do; here only until a key sets their speed.
void Game::steer(Host &host, const Stick &stick) {
    Figure &p = _player;
    int speed = speedOf(stick.x);
    if (byDoor() && std::abs(stick.y) > kStickRuns)
        speed = (stick.y < 0 ? kTopSpeed : -kTopSpeed) * upstairs();
    _steered = _steered || speed != 0;
    if (_steered && p.vx != speed && free()) {
        p.vx = speed;
        if (speed != 0)
            p.facing = speed > 0 ? 1 : -1;
        stand();
    }
    if (stick.button1 && stick.button2) {
        useAvoider(host);
        return;
    }
    if (stick.button1) {
        const bool roll = stick.y > kStickWalks;
        if (free())
            leap(roll ? kRolling : kJumping, p.facing);
        else
            chain(!roll, roll);
    }
    if (stick.button2)
        use(host);
}

// 0525:00eb.
void Game::obey(Host &host, Command command) {
    // The last key alone counts for these.
    _jumpNext = _rollNext = false;

    const int animation = _player.animation;
    const bool jumping = _player.is(kJumping);
    const bool rolling = _player.is(kRolling);

    switch (command) {
    case Command::kLeft:
        speedUp(-kSpeedStep);
        break;
    case Command::kRight:
        speedUp(kSpeedStep);
        break;
    case Command::kUp:
        if (free() && byDoor())
            speedUp(kSpeedStep * upstairs());
        else if (free())
            leap(kJumping, _player.facing);
        else
            _jumpNext = rolling;
        break;
    case Command::kDown:
        if (free() && byDoor())
            speedUp(-kSpeedStep * upstairs());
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
        if (free() && !_player.is(kTurningAway))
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
        use(host);
        break;
    case Command::kAvoider:
        useAvoider(host);
        break;
    case Command::kHelp:
        showBox(host, "HELPSCR.XYZ");
        break;
    case Command::kPause:
        host.pause();
        break;
    case Command::kMoreKeys: // 0525:039f, and the others after it
        ++_status.keys;
        _score += kCheatedKeyScore;
        showPossessions();
        break;
    case Command::kMoreAvoiders:
        ++_status.avoiders;
        showPossessions();
        break;
    case Command::kMorePizzas:
        ++_status.lives;
        showPossessions();
        break;
    default: // somebody else's
        break;
    }
}

// 0525:000a.
void Game::speedUp(int by) {
    Figure &p = _player;
    if (p.animation >= kJumping && !p.is(kUnlocking))
        return;
    _steered = false;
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

void Game::leap(FigureAnimation animation, int facing) {
    turn(facing);
    _player.animation = _player.facingRow(animation);
    _player.step = 0;
}

// A phone, a door, or nothing at all (0069:129b).
void Game::use(Host &host) {
    Figure &p = _player;
    if (p.storey < 1 || p.animation >= kJumping || p.is(kRunning) || answer(host) || p.vx != 0)
        return;
    const bool left = p.facing == -1;
    const Doors &doors = here().doors;
    const bool shut = (left ? doors.shutLeft : doors.shutRight)[size_t(p.storey - 1)];
    if (shut && _status.keys > 0 && (left ? p.x <= kLeftDoorX : p.x >= kRightDoorX)) {
        // No key opens the one the computer locks.
        if (!lockedByCode(left, p.storey))
            p.animation = p.facingRow(kUnlocking);
    } else {
        p.animation = p.facingRow(kTurningAway);
    }
    p.step = 1;
    showStep(p);
}

// 0069:1de8.
void Game::useAvoider(Host &host) {
    if (_status.avoiders > 0) {
        --_status.avoiders;
        host.avoider();
        keep(_player);
        if (const Sprite *sprite = spriteOf(_player, _player.sprite))
            drawSprite(_screens.hidden(), *sprite, _player.x, _player.y);
        clearNoids();
        const Figure::Area &a = _player.drawn;
        copyArea(_screens.hidden(), _screens.clean(), a.x, a.y, a.w, a.h);
    }
    host.dropKeys();
    showPossessions();
}

// 0069:0b3c.
void Game::move() {
    Figure &p = _player;
    p.y += p.vy;
    if (p.vx != 0)
        p.x += p.vx;
    else if (p.is(kJumping) || p.is(kRolling))
        p.x += p.facing * kLeapSpeed;
    if (p.storey < 1)
        return; // the pizza is lost already
    stopAtDoor();

    if (!indoors()) {
        if (p.x < 0) {
            p.x = 0;
            p.vx = p.vy = 0;
            if (!p.is(kSoaked))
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
    for (Noid &noid : _noids)
        if (noid.storey == p.storey && (right ? noid.x > kClearRightX : noid.x < kClearLeftX))
            noid.here = false;
}

void Game::stopAtDoor() {
    Figure &p = _player;
    if (p.vx == 0 && (p.animation < kJumping || p.animation > kKnockedDown + 1))
        return;
    const bool left = p.facing == -1;
    const int doorX = left ? kLeftDoorX : kRightDoorX - (p.animation == kKnockedDown ? kKnockedDownW : 0);
    const Doors &doors = here().doors;
    bool shut = (left ? doors.shutLeft : doors.shutRight)[size_t(p.storey - 1)];
    // The original has no row of doors for the roof: it reads on into its
    // note of a plane or balloon in the storey 2 doorway (7a86).
    if (_floor == kRoof)
        shut = left && _left[1].passing;
    if (!shut || (left ? p.x > doorX : p.x < doorX))
        return;
    p.x = doorX;
    p.vx = p.vy = 0;
    if (!p.is(kKnockedDown))
        stand();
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
        p.y = storeyY(p.storey);
    if (p.vx == 0)
        p.animation = p.facingRow(kStanding);
    else
        p.animation = p.facingRow(std::abs(p.vx) > kSpeedStep ? kRunning : kWalking);
    p.step = 1;
    showStep(p);
    p.step = 0;
}

// 06d2:000b.
void Game::animate(Host &host) {
    Figure &p = _player;
    // Sprites of different widths, and some that face left, are moved to
    // stay where the player is.
    constexpr int kNudge = 4;
    if (p.is(kFalling)) {
        if (p.step == 5)
            p.vy = kFallSpeed;
        if (p.step == 12 && storeyY(p.storey) - p.y > kFlailingHeight)
            p.step = 6;
        if (p.vy != 0 && p.y >= storeyY(p.storey))
            land();
    }
    if (p.is(kBlownUp) || p.is(kSoaked)) {
        if (p.step <= 1)
            p.vy = kFallSpeed;
        if (_floor != kRoof && p.y >= storeyY(p.storey)) {
            land();
        } else if (_floor == kRoof && p.y >= kRoofY) {
            p.vy = 0;
            p.y = kRoofY - 2;
        }
    }
    if (p.is(kKnockedDown) && p.step > 8)
        p.vx = 0;
    if (p.animation == kTurningAway && p.step == 1)
        p.x -= kNudge;
    if (p.is(kUnlocking) && p.step == 18)
        unlock(host);
    if (p.is(kKnockedDown) && p.step == 1)
        host.effect(kKnockedDownEffect);
    if (p.is(kFalling) && p.step == 5)
        host.effect(kFallingEffect);
    if (p.is(kBlownUp) && (p.step == 2 || p.step == 4))
        host.effect(p.step == 2 ? kBangEffect : kBlownUpEffect);

    const bool ended = advance(p);
    if (p.step == 1 && (p.animation == kJumping + 1 || p.animation == kRolling + 1))
        p.x -= kNudge;
    if (p.is(kJumping))
        p.riseAndFall();
    if (ended && (p.is(kBlownUp) || p.is(kSoaked)))
        p.storey = kLost;
    if (ended && p.animation >= kJumping) {
        if (p.animation == kTurningAway || (p.facing == -1 && p.animation < kBlownUp))
            p.x += kNudge;
        stand();
        p.step = 1;
    }
    showStep(p);
}

// On the floor below, or that of their own when blown up.
void Game::land() {
    closeTrapDoors();
    _player.vy = 0;
    _player.y = storeyY(_player.storey);
}

} // namespace reluva::noid
