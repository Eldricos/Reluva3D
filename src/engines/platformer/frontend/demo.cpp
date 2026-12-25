// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/frontend/demo.h"

#include "engines/platformer/formats/tileset.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::platformer {

namespace {

bool isEnemy(const Actor &a) {
    return a.alive && a.state != kStunned && a.type >= ActorType::kWalker && a.type <= ActorType::kShooter;
}

// The engine's player's ways: a jump held this long reaches its height, and a shot waits this long for the next.
constexpr int kJumpHold = 14;
constexpr int kShootWait = 40;
// How near ahead an enemy is jumped (the world's units), and how far one is shot at.
constexpr int kJumpReach = 3 * kTileUnits;
constexpr int kShootReach = 8 * kTileUnits;

} // namespace

uint8_t demoPresses(const Controls &in) {
    return uint8_t((in.left ? kPressLeft : 0) | (in.right ? kPressRight : 0) | (in.up ? kPressUp : 0) |
                   (in.down ? kPressDown : 0) | (in.jump ? kPressJump : 0) | (in.pogo ? kPressPogo : 0) |
                   (in.shoot ? kPressShoot : 0));
}

Controls demoControls(uint8_t presses) {
    Controls in;
    in.left = (presses & kPressLeft) != 0;
    in.right = (presses & kPressRight) != 0;
    in.up = (presses & kPressUp) != 0;
    in.down = (presses & kPressDown) != 0;
    in.jump = (presses & kPressJump) != 0;
    in.pogo = (presses & kPressPogo) != 0;
    in.shoot = (presses & kPressShoot) != 0;
    return in;
}

DemoPlay::DemoPlay(World world, std::vector<uint8_t> presses)
    : _world(std::move(world)), _presses(std::move(presses)), _own(_presses.empty()), _lastX(_world.player().x) {
}

bool DemoPlay::tick() {
    if (_at >= (_own ? size_t(kOwnDemoTicks) : _presses.size()))
        return false;
    const Controls in = _own ? ownControls() : demoControls(_presses[_at]);
    ++_at;
    _world.tick(in);
    _world.takeMessage();
    _world.takeCheckpoint();
    if (_world.outcome() == Outcome::kDied)
        _world.respawn();
    return _world.outcome() == Outcome::kPlaying;
}

Controls DemoPlay::ownControls() {
    // Right all the way, jumping at walls, gaps and enemies near ahead, shooting those further; jumping as well when
    // it's been held up a while by what it can't see.
    const Player &p = _world.player();
    Controls in;
    in.right = true;
    _stuck = p.x == _lastX ? _stuck + 1 : 0;
    _lastX = p.x;
    const int ahead = (p.x + kPlayerHalfWidth + kTileUnits / 2) >> 8;
    bool wall = false;
    for (int ty = (p.y - kPlayerHeight) >> 8; ty <= (p.y - 1) >> 8; ++ty)
        wall = wall || (_world.tileAt(ahead, ty).solid & side::kLeft) != 0;
    const bool gap = !(_world.tileAt(ahead, p.y >> 8).solid & side::kTop) &&
                     !(_world.tileAt(ahead, (p.y >> 8) + 1).solid & side::kTop);
    bool enemyNear = false;
    bool enemyFar = false;
    for (const Actor &a : _world.actors()) {
        if (!isEnemy(a) || a.x < p.x || std::abs(a.y - p.y) > kTileUnits)
            continue;
        enemyNear = enemyNear || a.x - p.x < kJumpReach;
        enemyFar = enemyFar || a.x - p.x < kShootReach;
    }
    _shootWait = std::max(0, _shootWait - 1);
    if (enemyFar && _shootWait == 0) {
        in.shoot = true;
        _shootWait = kShootWait;
    }
    if (_jumpLeft > 0) {
        --_jumpLeft;
        in.jump = true;
    } else if (!_jumped && p.state == PlayerState::kGround && (wall || gap || enemyNear || _stuck > 20)) {
        _jumpLeft = kJumpHold - 1;
        in.jump = true;
        _stuck = 0;
    }
    // Let go a tick between jumps, so that the next is a new press.
    _jumped = in.jump;
    return in;
}

} // namespace reluva::platformer
