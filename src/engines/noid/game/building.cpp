// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What stands on a floor, and what it does: doors, trap doors, keys and
// phones (docs/engines/noid/systems/building.md).

#include "common/random.h"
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

constexpr int kLockFrames = 28; // from the right code to an open lock
constexpr int kLockScore = 2500;
constexpr int kLockPitch = 275; // Hz for each frame left
constexpr int kDoorW = 16;
constexpr int kDoorH = 53;

// Once the player has a key from the roof, the next comes from here, after a while.
constexpr int kNextKeyX = 25;
constexpr int kNextKeyWait = 50; // frames

constexpr int kSecondScore = 10; // for each of the clock's left at the end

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
void Game::drawDoors(Host &host, Picture &screen, Picture &shown) {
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
            if (lockedByCode(left, int(i) + 1))
                drawLock(host, shown);
            else
                drawTo(screen, picture);
        }
    }
}

bool Game::lockedByCode(bool left, int storey) const {
    return _lock.locked && left && _floor == kLockedDoorFloor && storey == kLockedDoorStorey;
}

// Its light flashes until it's open, with a falling tone as it opens. Then
// it's a door like the others, still shut (068b:01d8).
void Game::drawLock(Host &host, Picture &shown) {
    const int y = _data.tables.doorY[size_t(kLockedDoorStorey - 1)];
    if (const Picture *p = _data.picture("BACKGR.XYZ", kLockedDoorPicture + _lock.picture))
        copyPicture(shown, *p, kDoorLeftX, y);
    _lock.picture ^= 1;
    if (_lock.opening == 0)
        return;
    if (--_lock.opening > 0) {
        host.tone(_lock.opening * kLockPitch);
        return;
    }
    host.quiet();
    _lock.locked = false;
    _score += kLockScore;
    const Picture *door = _data.picture("BACKGR.XYZ", doorPicture(true, true));
    for (Picture *screen : {&shown, &_screens.hidden()}) {
        if (_screens.takeTurns())
            copyArea(*screen, _screens.clean(), kDoorLeftX, y, kDoorW, kDoorH);
        else if (door)
            copyPicture(*screen, *door, kDoorLeftX, y);
    }
}

// 068b:03ad.
void Game::unlock(Host &host) {
    Doors &doors = here().doors;
    (_player.facing == 1 ? doors.shutRight : doors.shutLeft)[size_t(_player.storey - 1)] = false;
    --_status.keys;
    drawDoors(host, _screens.hidden(), _screens.shown());
    drawDoors(host, _screens.clean(), _screens.shown());
    drawDoors(host, _screens.shown(), _screens.shown());
    showPossessions(host);
}

// 0601:000f.
void Game::layKeys() {
    _keys = here().keys;
    _underKeys.clear();
    for (const Key &key : _keys) {
        _underKeys.push_back(underKey(key));
        drawKey(_screens.hidden(), key);
    }
}

Picture Game::underKey(const Key &key) {
    const Picture *picture = _data.picture("BACKGR.XYZ", kKeyPicture);
    return cutPicture(_screens.hidden(), key.x, key.y, picture ? picture->w : 0, picture ? picture->h : 0);
}

void Game::drawKey(Picture &screen, const Key &key) const {
    if (const Picture *mask = _data.picture("BACKGR.XYZ", kKeyMask))
        maskPicture(screen, *mask, key.x, key.y);
    if (const Picture *picture = _data.picture("BACKGR.XYZ", kKeyPicture))
        addPicture(screen, *picture, key.x, key.y);
}

// To anywhere on the roof but near the player (0601:01f9).
void Game::moveKey(size_t i) {
    Key &key = _keys[i];
    _screens.onAll([&](Picture &screen) { copyPicture(screen, _underKeys[i], key.x, key.y); });
    do {
        key.x = random::borlandRand(_random) % 31 * 8;
        key.y = random::borlandRand(_random) % 50 + 120;
    } while (key.x - _player.x >= -50 && key.x - _player.x <= 72);
    _underKeys[i] = underKey(key);
    _screens.onAll([&](Picture &screen) { drawKey(screen, key); });
}

// Those the player touches, whatever they're doing (0601:01ac).
void Game::takeKeys(Host &host) {
    const Sprite *sprite = spriteOf(_player, _player.sprite);
    std::vector<Key> &keys = here().keys;
    for (size_t i = 0; sprite && i < keys.size();) {
        if (_floor == kRoof && --_untilKeyMoves < 0) {
            _untilKeyMoves = kKeyStays;
            moveKey(i);
        }
        const Key key = _keys[i];
        const int dx = key.x - _player.x;
        const int dy = key.y - _player.y;
        if (dx < 0 || dx >= sprite->picture.w || dy < 0 || dy >= sprite->picture.h) {
            ++i;
            continue;
        }
        _screens.onAll([&](Picture &screen) { copyPicture(screen, _underKeys[i], key.x, key.y); });
        _score += kKeyScore;
        ++_status.keys;
        showPossessions(host);
        if (_floor == kRoof && --_roofKeys > 0) {
            // It isn't drawn until it moves.
            keys[i].x = kNextKeyX;
            _keys[i] = keys[i];
            _underKeys[i] = underKey(_keys[i]);
            _untilKeyMoves = kNextKeyWait;
            ++i;
            continue;
        }
        keys.erase(keys.begin() + std::ptrdiff_t(i));
        _keys.erase(_keys.begin() + std::ptrdiff_t(i));
        _underKeys.erase(_underKeys.begin() + std::ptrdiff_t(i));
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
void Game::ring(Host &host) {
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
            host.quiet();
            if (!_screens.takeTurns())
                continue; // with the CGA it's left as it last was
        } else if (r.count >= 0) {
            r.moved = !r.moved;
            host.tone(1500 + int(phone.kind) * 100 + (r.moved ? 1000 : 0)); // 095b:0000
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
            if (!_lock.locked)
                continue;
            useComputer(host);
            return true;
        case PhoneKind::kLastDoor:
            return openLastDoor(host);
        }
        // Who calls again gets the Noid.
        phone.kind = PhoneKind::kBomb;
        showPossessions(host);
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

// It opens the lock on its storey, whose phone then has a key for the door,
// or blows up (0299:01a9).
void Game::useComputer(Host &host) {
    const Picture *box = _data.picture("COMPUTER.XYZ");
    if (!box)
        return;
    const std::optional<int> code = host.accessCode(*box);
    _screens.hidden() = _screens.clean();
    if (code == _code) {
        _lock.opening = kLockFrames;
        for (Phone &phone : here().phones)
            if (phone.storey == kLockedDoorStorey && rings(phone.kind))
                phone.kind = PhoneKind::kKey;
    } else if (code) {
        Figure &p = _player;
        p.animation = p.facingRow(kBlownUp);
        p.step = 0;
        p.vx = p.vy = 0;
        p.drop = 0;
    }
}

// A lock of it, with a key; false if the player has none (086a:0be5).
bool Game::openLastDoor(Host &host) {
    if (_status.keys == 0)
        return false;
    --_status.keys;
    --_lastLocks;
    showPossessions(host);
    if (_lastLocks <= 0)
        win(host);
    else if (_lastLocks == 2)
        showBox(host, "FINALD.XYZ"); // there's a box for two more keys, and none for one
    return true;
}

// The pizza is there, and the time left is worth points (086a:0c0d).
void Game::win(Host &host) {
    _won = true;
    clearNoids();
    Picture scene = _screens.hidden(); // apart, for the door opens on the one shown meanwhile
    if (const Picture *p = _data.picture("FINAL.XYZ", 2))
        copyPicture(scene, *p, 0, 0);
    drawStatusBar(scene, _data, _status); // the score comes as it's counted
    host.deliver(scene);
    _screens.shown() = scene;
    while (_status.minutes > 0 || _status.seconds > 0) {
        _untilSecond = 0;
        _score += kSecondScore;
        tick();
        climbScore(host);
        host.count();
    }
    host.refresh(); // 086a:0dcc
    host.quiet();
    _screens.hidden() = _screens.clean() = _screens.shown();
    _status.lives = 0;
    _player.storey = kLost;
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
