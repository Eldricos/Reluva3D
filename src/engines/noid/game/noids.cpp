// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Noids and their rockets (docs/engines/noid/systems/noids.md).

#include "common/random.h"
#include "engines/noid/game/game.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::noid {

namespace {

// Off the screen, where they come in and go out.
constexpr int kLeftEdge = -50;
constexpr int kRightEdge = 340;
constexpr int kFromLeftX = -20;
constexpr int kFromRightX = 320;
// None comes in on the player's storey while they're this near that side.
constexpr int kNearLeftX = 126;
constexpr int kNearRightX = 168;

constexpr int kTurns = 3; // from floor 7 on

constexpr int kLeapSpeed = 6;
constexpr int kPounceReach = 7; // the pixels from the player it takes to knock them down, and to leap at them
constexpr int kLeapReach = 55;
constexpr int kPounceSpeed = 4;
constexpr int kPounceFall = 9;

constexpr int kRocketSpeed = 12;
constexpr int kBalloonSpeed = 5; // down
constexpr int kFiringReach = 90; // none is fired at a player any nearer
constexpr int kFiringStep = 18;  // back, and forward again
constexpr int kArmedSpeed = 4;
constexpr int kMostOverlap = 3; // that a rocket flies past with, and the same for a balloon that has burst
constexpr int kMostSplash = 35;

// The plane comes in from further away on the left, flies this much higher
// than a Noid stands, and drops its balloons between these two.
constexpr int kPlaneLeftEdge = -100;
constexpr int kPlaneRise = 24;
constexpr int kDropsFromX = -38;
constexpr int kDropsToX = 180;
constexpr int kBurstBelowY = 166;
constexpr int kSplashY = 142;

constexpr int kSplashEffect = 5; // by its place in SOUNDS.SND

// A sprite on the screen, as drawSprite() has it: in steps of 4, but of 8 if
// it's partly off the EGA's screen.
class Shape {
public:
    Shape(const Sprite &sprite, const Figure &figure, Card card)
        : _sprite(sprite), _x(figure.x), _y(figure.y), _left(figure.x & -cellOf(card)),
          _whole(figure.x >= 0 && figure.x + w() <= kScreenW) {
        const bool byFours = card != Card::kEga || (figure.x >= 0 && (figure.x + 7) / 8 + w() / 8 <= kScreenW / 8 + 1);
        _drawnX = figure.x & (byFours ? ~3 : ~7);
    }

    int w() const { return _sprite.picture.w; }
    int h() const { return _sprite.picture.h; }
    /** The left of the byte it starts in, and of its picture. */
    ///@{
    int left() const { return _left; }
    int drawnLeft() const { return _drawnX; }
    ///@}
    /** Whether its pixel at (x, y) of the screen shows something. */
    bool shows(int x, int y) const {
        const int col = x - _drawnX;
        const int row = y - _y;
        return col >= 0 && col < w() && row >= 0 && row < h() &&
               !_sprite.clear[size_t(row) * size_t(w()) + size_t(col)];
    }
    /** Whether the game clears the screen at (x, y) for it, which it does only if the whole of it is on the screen. */
    bool clears(int x, int y) const {
        return _whole && _y >= 0 && _y + h() <= kScreenH && x >= left() && x < left() + w() && y >= _y && y < _y + h();
    }

private:
    const Sprite &_sprite;
    int _x;
    int _y;
    int _left;
    bool _whole;
    int _drawnX;
};

} // namespace

// Among the first `most`.
Noid *Game::findRoom(int most) {
    for (Noid &noid : _noids)
        if (most-- > 0 && !noid.here)
            return &noid;
    return nullptr;
}

// Each of the floor's kinds has its chance, but no more than one tries to
// come in a frame (0258:0145).
void Game::bringNoids() {
    bool tried = false;
    for (const Wave &wave : here().waves) {
        const int drawn = random::borlandRand(_random);
        if (drawn % wave.chance != 0 || tried)
            continue;
        Noid *room = findRoom(here().mostNoids);
        if (!room)
            continue;
        tried = true;
        if (wave.storey == _player.storey && (wave.fromLeft ? _player.x <= kNearLeftX : _player.x >= kNearRightX))
            continue;
        Noid &noid = *room;
        noid = {};
        noid.here = true;
        noid.kind = wave.kind;
        noid.storey = wave.storey;
        noid.facing = wave.fromLeft ? 1 : -1;
        // Planes come from the right and the left by turns, whatever the wave says.
        const bool plane = noid.kind == NoidKind::kPlane;
        if (plane)
            noid.facing = _planeFacing = -_planeFacing;
        noid.x = noid.facing == -1 ? kRightEdge : plane ? kPlaneLeftEdge : kLeftEdge;
        noid.vx = noid.facing * wave.speed;
        noid.turns = _floor > 2 ? kTurns : 0;
        stand(noid);
        if (noid.kind == NoidKind::kRocket)
            noid.y += 8;
    }
}

// All of them, and from the screen shown (0069:18ac).
void Game::clearNoids() {
    for (Noid &noid : _noids)
        noid.here = false;
    copyArea(_screens.shown(), _screens.hidden(), 0, 0, kScreenW, 180);
}

// 0069:1839.
void Game::remove(Noid &noid) {
    const Figure::Area &a = noid.drawn;
    copyArea(_screens.shown(), _screens.hidden(), a.x, a.y, a.w + 1, a.h + 1);
    noid.here = false;
}

// What one does about the player (06d2:0532).
void Game::act(Noid &noid) {
    if (noid.thrown()) {
        hit(noid);
        return;
    }
    noid.y -= noid.drop;
    if (noid.is(kPouncing)) {
        if (noid.step > 3)
            noid.vx = 0;
        if (noid.step < 5) {
            const int floorY = storeyY(noid.storey);
            noid.vy = noid.y < floorY ? kPounceFall : 0;
            noid.y = std::min(noid.y, floorY);
        }
    }
    if (noid.kind == NoidKind::kPlane && noid.x > kDropsFromX && noid.x < kDropsToX) {
        const int drawn = random::borlandRand(_random);
        if (drawn % 5 == 3 && !_player.is(kSoaked))
            fire(noid, NoidKind::kBalloon);
    }
    if (noid.storey == _player.storey) {
        pounce(noid);
        const int distance = std::abs(noid.x - _player.x);
        if (noid.kind == NoidKind::kWalking && distance < kLeapReach && noid.animation < kJumping) {
            noid.animation = noid.facingRow(kJumping);
            noid.step = 0;
        }
        if (noid.kind == NoidKind::kLauncher) {
            const int drawn = random::borlandRand(_random);
            if (drawn % 18 == 5 && !_player.is(kBlownUp) && noid.animation >= kArmedStanding &&
                distance > kFiringReach && fire(noid, NoidKind::kRocket)) {
                noid.animation = noid.facingRow(kFiring);
                noid.step = 0;
                noid.vx = 0;
                if (noid.x > -25)
                    noid.x -= kFiringStep;
            }
        }
    }
    noid.y += noid.drop;
}

// Knocks the player down once it's upon them. They're safe in a leap, and
// at the doors.
void Game::pounce(Noid &noid) {
    Figure &p = _player;
    if (std::abs(noid.x - p.x) >= kPounceReach || (p.animation >= kJumping && p.animation < kUnlocking) || p.x <= -4 ||
        p.x >= 298)
        return;
    p.facing = noid.facing;
    p.animation = p.facingRow(kKnockedDown);
    p.vx = noid.facing * kPounceSpeed;
    p.step = 0;
    if (p.facing == 1)
        p.x -= 30;
    noid.animation = noid.facingRow(kPouncing);
    noid.step = 0;
    noid.vx = -noid.facing * kPounceSpeed;
    noid.vy = 0;
}

// A rocket or a balloon, if there's room for it (09e6:0008).
bool Game::fire(const Noid &from, NoidKind kind) {
    Noid *room = findRoom(int(_noids.size()));
    if (!room)
        return false;
    const bool balloon = kind == NoidKind::kBalloon;
    Noid &thrown = *room;
    thrown = {};
    thrown.here = true;
    thrown.kind = kind;
    thrown.storey = from.storey;
    thrown.facing = from.facing;
    thrown.x = from.x + (from.facing == -1 ? 24 : balloon ? 56 : -18);
    thrown.vx = balloon ? 0 : from.facing * kRocketSpeed;
    stand(thrown);
    thrown.vy = balloon ? kBalloonSpeed : 0;
    thrown.step = 1;
    thrown.y = from.y + (balloon ? 7 : 15);
    return true;
}

// On the roof, or on the player (0069:0fe3, 06d2:09b9).
void Game::burst(Noid &balloon) const {
    balloon.x -= 12;
    balloon.y = kSplashY;
    balloon.vy = 0;
    balloon.animation = kSplash;
    balloon.step = 1;
}

// Whether a rocket or a balloon hits the player, wherever they are on the screen (06d2:08a2).
void Game::hit(Noid &thrown) {
    Figure &p = _player;
    const Sprite *mine = spriteOf(p, p.sprite);
    const Sprite *its = spriteOf(thrown, thrown.sprite);
    const bool splash = thrown.animation == kSplash;
    if (!mine || !its || p.x <= -4 || p.x >= 298 || p.is(kKnockedDown))
        return;
    const int dx = thrown.x - p.x;
    const int dy = thrown.y - p.y;
    if (dx <= -its->picture.w || dx >= mine->picture.w || dy <= -its->picture.h || dy >= mine->picture.h ||
        overlap(thrown) <= (splash ? kMostSplash : kMostOverlap))
        return;
    if (thrown.kind == NoidKind::kRocket) {
        remove(thrown);
        p.animation = p.facingRow(kBlownUp);
    } else {
        if (!splash)
            burst(thrown);
        if (!p.is(kSoaked)) {
            p.y -= 2;
            p.x -= p.facing == 1 ? 8 : 0;
        }
        p.animation = p.facingRow(kSoaked);
    }
    p.step = 1;
    p.vx = p.vy = 0;
    p.drop = 0;
}

// In how many places, four pixels wide, a rocket or a balloon and the player meet
// (06d2:0a5a). On the hidden screen the game clears the space around both to
// white, draws the rocket's shape in black, and the player's surroundings in
// white over it; then it counts what's black where the player is. As it looks
// from a multiple of 8 on, but the player is drawn from one of 4, a rocket
// may meet the four columns before the player as well. Past the right side
// it looks at the left of the next row, as the screen's memory goes on there.
// The CGA has none of that: both are looked for and drawn from a multiple of 4
// on, so it's just where they meet.
int Game::overlap(const Figure &thrown) {
    const auto now = [&](const Figure &figure) {
        const Animation &steps = stepsOf(figure);
        const size_t step = size_t(std::max(figure.step, 1) - 1);
        return step < steps.size() ? spriteOf(figure, steps[step]) : nullptr;
    };
    const Sprite *mine = now(_player);
    const Sprite *its = now(thrown);
    if (!mine || !its)
        return 0;
    const bool cga = _data.card != Card::kEga;
    const Shape player(*mine, _player, _data.card);
    const Shape other(*its, thrown, _data.card);
    Picture &screen = _screens.hidden();
    const auto black = [&](int x, int y) {
        if (cga)
            return x < kScreenW && player.shows(x, y) && other.shows(x, y);
        if (x >= kScreenW)
            return y + 1 < kScreenH && screen.at(x - kScreenW, y + 1) == 0;
        if (x >= player.drawnLeft() && !player.shows(x, y))
            return false;
        return other.shows(x, y) || (!player.clears(x, y) && !other.clears(x, y) && screen.at(x, y) == 0);
    };
    int count = 0;
    for (int y = std::max(_player.y, 0); y < std::min(_player.y + player.h(), kScreenH); ++y)
        for (int x = std::max(player.left(), 0); x < player.left() + player.w(); x += 4)
            count += black(x, y) || black(x + 1, y) || black(x + 2, y) || black(x + 3, y) ? 1 : 0;
    copyArea(screen, _screens.clean(), thrown.x, thrown.y, other.w() + 8, other.h());
    copyArea(screen, _screens.clean(), _player.x, _player.y, player.w() + 8, player.h());
    return count;
}

// 0069:0b3c.
void Game::move(Noid &noid) {
    noid.y += noid.vy;
    if (noid.vx != 0)
        noid.x += noid.vx;
    else if (noid.is(kJumping))
        noid.x += noid.facing * kLeapSpeed;

    const bool plane = noid.kind == NoidKind::kPlane;
    if (noid.x > kRightEdge || (plane ? noid.x <= kPlaneLeftEdge : noid.x < kLeftEdge)) {
        if (plane || noid.thrown()) {
            remove(noid);
            return;
        }
        // By the same stairs as the player, but not to another floor.
        const bool right = noid.x > kRightEdge;
        if (noid.storey == (right ? kStoreys : 1)) {
            noid.x = right ? kRightEdge : kLeftEdge;
            noid.storey = right ? 0 : -1;
        } else {
            noid.x = right ? kFromRightX : kFromLeftX;
            noid.storey = (right ? 3 : 5) - noid.storey;
            noid.facing = right ? -1 : 1;
            noid.vx = -noid.vx;
        }
        stand(noid);
    }
    if (noid.kind == NoidKind::kBalloon && noid.y > kBurstBelowY)
        burst(noid);
    // Doors open for them.
    if (noid.x > 280 && noid.x < 310)
        _right[size_t(noid.storey - 1)].passing = true;
    if (noid.x > -18 && noid.x < 12)
        _left[size_t(noid.storey - 1)].passing = true;
}

// 0069:10d2.
void Game::stand(Noid &noid) const {
    noid.vy = 0;
    noid.drop = 0;
    noid.y = storeyY(noid.storey) - (noid.kind == NoidKind::kPlane ? kPlaneRise : 0);
    const bool moving = noid.vx != 0;
    if (noid.kind == NoidKind::kRocket)
        noid.animation = noid.facingRow(kFlying);
    else if (noid.kind == NoidKind::kBalloon)
        noid.animation = kDropping;
    else if (noid.kind == NoidKind::kPlane)
        noid.animation = noid.facingRow(kSwooping);
    else if (noid.kind == NoidKind::kLauncher)
        noid.animation = noid.facingRow(moving ? kArmedWalking : kArmedStanding);
    else
        noid.animation = noid.facingRow(moving ? kWalking : kStanding);
    noid.step = 1;
    showStep(noid);
    noid.step = 0;
}

// 06d2:000b.
void Game::animate(Host &host, Noid &noid) {
    if (noid.animation == kSplash && noid.step == 2)
        host.effect(kSplashEffect);
    // Sprites of different widths, and some that face left, are moved to
    // stay where the Noid is.
    constexpr int kNudge = 4;
    if (noid.animation == kPouncing + 1 && noid.step == 5 && noid.kind == NoidKind::kWalking)
        noid.x -= 32;
    const bool ended = advance(noid);
    if (ended && noid.animation == kSplash) {
        remove(noid);
        return;
    }
    if (noid.is(kJumping)) {
        if (noid.step == 9)
            noid.y += 5;
        if (noid.facing == -1 && noid.step == 1)
            noid.x -= kNudge;
        noid.riseAndFall();
    }
    if (ended && !noid.thrown()) {
        if (noid.is(kPouncing))
            _player.storey = kLost;
        if (noid.is(kFiring)) {
            noid.vx = noid.facing * kArmedSpeed;
            if (noid.x > -25)
                noid.x += kFiringStep;
        }
        if (noid.animation >= kJumping) {
            if (noid.facing == -1 && noid.animation < kFiring)
                noid.x += kNudge;
            // Past the player, some turn round.
            if (noid.kind == NoidKind::kWalking && noid.turns > 0 && noid.facing * (noid.x - _player.x) > 0) {
                --noid.turns;
                noid.facing = -noid.facing;
                noid.vx = -noid.vx;
            }
            stand(noid);
            noid.step = 1;
        }
    }
    showStep(noid);
}

} // namespace reluva::noid
