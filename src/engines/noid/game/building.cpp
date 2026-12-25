// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What stands on a floor, and what it does: doors, trap doors, keys and
// phones (docs/engines/noid/systems/building.md).

#include "engines/noid/game/game.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <utility>

namespace reluva::noid {

namespace {

constexpr int kPhoneReach = 10; // on either side
constexpr int kKeyScore = 100;
constexpr int kBonusScore = 1000;
constexpr int kBonusPizzas = 2;
constexpr int kBonusAvoiders = 2;

constexpr int kTrapDoorW = 21; // where one gives way under the player

// How a phone rings, in frames.
struct Ring {
    int frames;
    int pause; ///< Before the next.
};

// The two a phone has by turns tell what kind it is (086a:0126).
Ring ringOf(PhoneKind kind, bool second) {
    constexpr Ring kShort = {2, 5};
    constexpr Ring kLong = {10, 15};
    switch (kind) {
    case PhoneKind::kBomb:
        return kLong;
    case PhoneKind::kBombTwice:
        return second ? kShort : kLong;
    case PhoneKind::kBombThrice:
        return second ? Ring{20, 25} : kLong;
    case PhoneKind::kClue:
        return second ? kShort : Ring{4, 4};
    case PhoneKind::kBonus:
        return second ? kShort : Ring{2, 4};
    default:
        return kShort;
    }
}

} // namespace

// A locked door is shown open while a Noid is in it, though it stops the
// player all the same (068b:0001).
void Game::drawDoors(Picture &screen, Picture &shown) {
    for (const bool left : {true, false}) {
        const auto &shut = left ? here().doors.shutLeft : here().doors.shutRight;
        for (size_t i = 0; i < size_t(kStoreys); ++i) {
            Doorway &way = (left ? _left : _right)[i];
            const bool passing = std::exchange(way.passing, false);
            if (!indoors())
                continue;
            const bool held = shut[i] && passing;
            const auto drawTo = [&](Picture &to, int picture) {
                if (const Picture *p = _data.picture("BACKGR.XYZ", picture))
                    copyPicture(to, *p, left ? kDoorLeftX : kDoorRightX, _data.tables.doorY[i]);
            };
            const int picture = doorPicture(left, shut[i] && !held);
            if (held != way.held) {
                way.held = held;
                drawTo(_screens.clean(), picture);
                drawTo(shown, picture);
            }
            if (left && _floor == kLockedDoorFloor && i == size_t(kLockedDoorStorey - 1)) {
                drawTo(shown, kLockedDoorPicture + _lockPicture);
                _lockPicture ^= 1;
            } else {
                drawTo(screen, picture);
            }
        }
    }
}

// 068b:03ad.
void Game::unlock() {
    Doors &doors = here().doors;
    (_player.facing == 1 ? doors.shutRight : doors.shutLeft)[size_t(_player.storey - 1)] = false;
    --_status.keys;
    drawDoors(_screens.hidden(), _screens.shown());
    drawDoors(_screens.clean(), _screens.shown());
    drawDoors(_screens.shown(), _screens.shown());
    showPossessions();
}

// 0601:000f.
void Game::layKeys() {
    Picture &screen = _screens.hidden();
    const Picture *picture = _data.picture("BACKGR.XYZ", kKeyPicture);
    const Picture *mask = _data.picture("BACKGR.XYZ", kKeyMask);
    _underKeys.clear();
    for (const Key &key : here().keys) {
        _underKeys.push_back(cutPicture(screen, key.x, key.y, picture ? picture->w : 0, picture ? picture->h : 0));
        if (mask)
            maskPicture(screen, *mask, key.x, key.y);
        if (picture)
            addPicture(screen, *picture, key.x, key.y);
    }
}

// Those the player touches, whatever they're doing (0601:01ac).
void Game::takeKeys() {
    const Sprite *sprite = spriteOf(_player, _player.sprite);
    std::vector<Key> &keys = here().keys;
    for (size_t i = 0; sprite && i < keys.size();) {
        const Key key = keys[i];
        const int dx = key.x - _player.x;
        const int dy = key.y - _player.y;
        if (dx < 0 || dx >= sprite->picture.w || dy < 0 || dy >= sprite->picture.h) {
            ++i;
            continue;
        }
        _screens.onAll([&](Picture &screen) { copyPicture(screen, _underKeys[i], key.x, key.y); });
        keys.erase(keys.begin() + std::ptrdiff_t(i));
        _underKeys.erase(_underKeys.begin() + std::ptrdiff_t(i));
        _score += kKeyScore;
        ++_status.keys;
        showPossessions();
    }
}

// Under a player who isn't in the air or knocked down (04d2:000f).
void Game::openTrapDoors() {
    Figure &p = _player;
    if (p.is(kJumping) || p.is(kKnockedDown) || p.is(kBlownUp))
        return;
    const Picture *hole = _data.picture("BACKGR.XYZ", kHolePicture);
    for (const TrapDoor &door : here().trapDoors) {
        const int in = p.x - door.x - 2;
        if (door.storey != p.storey || in < 0 || in >= kTrapDoorW)
            continue;
        if (hole) {
            const int y = storeyY(door.storey) + kHoleY;
            _holes.push_back({door, cutPicture(_screens.clean(), door.x, y, hole->w, hole->h)});
            _screens.onAll([&](Picture &screen) { copyPicture(screen, *hole, door.x, y); });
        }
        p.animation = p.facingRow(kFalling);
        p.step = 1;
        showStep(p);
        p.vx = p.vy = 0;
        --p.storey;
    }
}

// 04d2:0327.
void Game::closeTrapDoors() {
    for (const Hole &hole : _holes)
        _screens.onAll(
            [&](Picture &screen) { copyPicture(screen, hole.under, hole.door.x, storeyY(hole.door.storey) + kHoleY); });
    _holes.clear();
}

void Game::drawHoles() {
    if (const Picture *edge = _data.picture("BACKGR.XYZ", kHoleEdgePicture))
        for (const Hole &hole : _holes)
            copyPicture(_screens.hidden(), *edge, hole.door.x, storeyY(hole.door.storey) + kHoleEdgeY);
}

// The phones on the player's storey, which finish their ring once they've
// left it (086a:000a).
void Game::ring() {
    for (size_t i = 0; i < here().phones.size(); ++i) {
        const Phone &phone = here().phones[i];
        Ringing &r = _ringing[i];
        if (!rings(phone.kind))
            continue;
        r.active |= phone.storey == _player.storey;
        if (!r.active)
            continue;
        const Ring ring = ringOf(phone.kind, r.second);
        int picture = kPhonePicture;
        if (r.count++ > ring.frames) {
            r.second = !r.second;
            r.count = -ring.pause;
            r.active = false;
        } else if (r.count >= 0) {
            r.moved = !r.moved;
            picture = r.moved ? kPhoneRingingPicture : kPhonePicture;
        } else {
            continue;
        }
        if (const Picture *p = _data.picture("BACKGR.XYZ", picture))
            copyPicture(_screens.hidden(), *p, phone.x, storeyY(phone.storey) - 1);
    }
}

// The phone the player is at; false if there's none (086a:0423).
bool Game::answer(Host &host) {
    for (Phone &phone : here().phones) {
        const int from = _player.x + (_player.facing == -1 ? kPhoneReach : 0) - phone.x;
        if (phone.storey != _player.storey || from < -kPhoneReach || from >= kPhoneReach)
            continue;
        switch (phone.kind) {
        case PhoneKind::kBomb:
        case PhoneKind::kBombTwice:
        case PhoneKind::kBombThrice:
            setOffBomb(host, phone, int(phone.kind));
            return true;
        case PhoneKind::kKey:
            showBox(host, "KEYBOX.XYZ");
            _score += kKeyScore;
            ++_status.keys;
            break;
        case PhoneKind::kClue:
            showBox(host, clue());
            return true;
        case PhoneKind::kBonus:
            showBox(host, "BONUS.XYZ");
            _score += kBonusScore;
            _status.avoiders += kBonusAvoiders;
            _status.lives += kBonusPizzas;
            break;
        case PhoneKind::kComputer:
        case PhoneKind::kLastDoor:
            // Neither is in the game yet (docs/engines/noid/PLAN.md, phase 5).
            continue;
        }
        // Who calls again gets the Noid.
        phone.kind = PhoneKind::kBomb;
        showPossessions();
        return true;
    }
    return false;
}

// The box with a figure of floor 29's access code, and which one it is (086a:0e46).
Picture Game::clue() const {
    const Picture *box = _data.picture("CLUEBOX.XYZ");
    if (!box)
        return {};
    Picture picture = *box;
    // The box's own digits come after the score's.
    const auto digit = [&](int n, int x) {
        if (const Picture *p = _data.picture("FONT.XYZ", 10 + n))
            copyPicture(picture, *p, x, 55);
    };
    const int which = _floor == 6 ? 0 : _floor == 9 ? 2 : 1;
    const int figures[] = {_code / 100, _code / 10 % 10, _code % 10};
    digit(which + 1, 24);
    digit(figures[which], 64);
    return picture;
}

// 086a:05e1.
void Game::setOffBomb(Host &host, const Phone &phone, int rounds) {
    Figure &p = _player;
    Picture &hidden = _screens.hidden();
    keep(p);
    p.x = phone.x - 16;
    copyArea(hidden, _screens.clean(), p.drawn.x, p.drawn.y, p.drawn.w, p.drawn.h);
    lineUp(p, false);
    if (const Sprite *standing = spriteOf(p, 0))
        drawSprite(hidden, *standing, p.x, p.y);
    copyArea(_screens.shown(), hidden, p.drawn.x, p.drawn.y, p.drawn.w + 1, p.drawn.h + 1);
    if (const Sprite *sprite = spriteOf(p, p.sprite))
        copyArea(_screens.shown(), hidden, p.x, p.y, sprite->picture.w, sprite->picture.h);
    host.bomb(phone.x, storeyY(phone.storey), rounds);
    p.storey = kLost;
}

} // namespace reluva::noid
