// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scripted events: trigger areas, spawners, screen shakes, rising liquids,
// crushers and auto-scrolls (docs/engines/platformer/systems/objects.md#scripted-events).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"

#include <algorithm>

namespace reluva::platformer {

namespace {

// The engine's own enemies a spawner can bring by name; any other name is one of the game's types.
bool ownEnemy(const std::string &name) {
    return name == "walker" || name == "hopper" || name == "flyer" || name == "charger" || name == "dropper" ||
           name == "guard";
}

// A shake eases off over its last ticks, so that it doesn't stop dead.
constexpr int kShakeEase = 10;

// Walls stop the part of a body above its feet as walking does, so that a push meets a step as a walk does.
constexpr int kPushMargin = kPlayerHalfWidth + kUnit;

// Pushed off what they stood on, the pole, ladder, rope or wall they held, or the ledge they hung from or climbed
// onto, the player falls from there; none of those is caught again at once, as one let go of isn't.
void letGo(Player &p) {
    if (p.state != PlayerState::kGround && p.state != PlayerState::kHang && p.state != PlayerState::kClimb &&
        p.state != PlayerState::kPole && p.state != PlayerState::kLadder && p.state != PlayerState::kCling &&
        p.state != PlayerState::kRope)
        return;
    if (p.state != PlayerState::kGround)
        p.noGrab = 20;
    p.state = PlayerState::kAir;
    p.stateTicks = 0;
    p.platform = -1;
    p.hold = -1;
}

} // namespace

void World::tickTrigger(Actor &a) {
    // Coming in: in it this tick and not the last, so that standing in it works it once.
    int inside = 0;
    for (int i = 0; i < _count; ++i)
        if (standing(i) && _players[size_t(i)].box().overlaps(a.box()))
            inside |= 1 << i;
    const int came = inside & ~a.state;
    a.state = inside;
    if (came == 0 || !a.on)
        return;
    if (a.kind == 0)
        a.on = false;
    work(a.target);
}

void World::tickSpawner(size_t index) {
    Actor &a = _actors[index];
    const int mine = a.object + 1;
    const auto brought = [&](const Actor &e) {
        return e.alive && e.object < 0 && e.holds == mine && isEnemyType(e.type) && e.state != kStunned;
    };
    const int alive = int(std::count_if(_actors.begin(), _actors.end(), brought) +
                          std::count_if(_spawned.begin(), _spawned.end(), brought));
    if (a.value > 0 && a.dx >= a.value) {
        // All brought and beaten: its target is worked, once.
        if (alive == 0 && a.state == 0) {
            a.state = 1;
            a.on = false;
            work(a.target);
        }
        return;
    }
    if (!a.on)
        return;
    if (a.timer > 0 && --a.timer > 0)
        return;
    if (alive >= a.dy || _actors.size() + _spawned.size() >= size_t(kMaxObjects))
        return;
    if (a.homeX > 0) {
        bool near = false;
        for (int i = 0; i < _count; ++i) {
            const Player &p = _players[size_t(i)];
            near = near || (standing(i) && std::abs(p.x - a.x) <= a.homeX && std::abs(p.y - a.y) <= a.homeX);
        }
        if (!near)
            return;
    }
    // Made as one placed on its tile would be, at the difficulty; a game's type without what it carries, as a boss's
    // summons are, since what's carried is found by its place after its boss.
    const LevelObject &placed = _level.objects[size_t(a.object)];
    LevelObject o;
    o.type = ownEnemy(a.text) ? a.text : "enemy";
    o.x = placed.x;
    o.y = placed.y;
    o.props["dir"] = a.dir > 0 ? "right" : "left";
    if (o.type == "enemy")
        o.props["kind"] = a.text;
    const size_t at = _actors.size();
    spawn(o, -1, {});
    if (_actors.size() == at)
        return; // a type the game doesn't make: Check names it
    Actor made = _actors[at];
    _actors.resize(at);
    made.holds = mine;
    add(made);
    sound(Sfx::kTeleport);
    Actor &s = _actors[index];
    s.timer = s.speed;
    ++s.dx;
}

void World::tickFlood(Actor &a) {
    if (!a.on)
        return;
    const int top = a.y - a.height;
    a.homeY = std::clamp(a.homeY + a.dy * a.speed, top, a.y);
    // At its end it stops, and a work after sends it back.
    if (a.homeY == (a.dy < 0 ? top : a.y)) {
        a.on = false;
        a.dy = -a.dy;
    }
}

int World::crushStep(const Actor &a, int step) const {
    // God Mode's player isn't crushed: the block stops against them, going down or up.
    if (!_powers.god)
        return step;
    const Box box = a.box();
    for (int i = 0; i < _count; ++i) {
        const Player &p = _players[size_t(i)];
        if (p.out || p.state == PlayerState::kDead || p.x + kPlayerHalfWidth <= box.left ||
            p.x - kPlayerHalfWidth >= box.right)
            continue;
        if (step > 0 && p.y > a.y)
            step = std::clamp(p.y - kPlayerHeight - a.y, 0, step);
        if (step < 0 && p.y <= box.top && p.y > box.top + step) {
            int y = p.y;
            moveUp(p.x, y, kPlayerHalfWidth, kPlayerHeight, box.top + step - p.y);
            step = std::clamp(y - box.top, step, 0);
        }
    }
    return step;
}

void World::squash(int which) {
    const int was = _who;
    _who = which;
    kill();
    _who = was;
}

void World::crushed(Actor &e) {
    e.alive = false;
    // What stood on a crate now stands on nothing: it falls.
    for (int i = 0; i < _count; ++i)
        if (Player &p = _players[size_t(i)]; e.type == ActorType::kCrate && p.platform == int(&e - _actors.data()))
            p.platform = -1;
    Actor zap;
    zap.type = ActorType::kZap;
    zap.x = e.x;
    zap.y = e.y;
    zap.halfWidth = 4 * kUnit;
    zap.height = 8 * kUnit;
    zap.timer = kZapTicks;
    add(zap);
    sound(Sfx::kBreak);
    // As one fallen out of the level: beaten all the same, for what it works and its collection.
    if (e.state != kStunned && e.type != ActorType::kCrate)
        beaten(e);
}

void World::crushPlayers(const Actor &a, const Box &now, int step, int index) {
    const Box was = a.box();
    for (int i = 0; i < _count; ++i) {
        Player &p = _players[size_t(i)];
        if (p.out || p.state == PlayerState::kDead || p.state == PlayerState::kWarp || p.state == PlayerState::kDoor ||
            _powers.noClip || p.x + kPlayerHalfWidth <= now.left || p.x - kPlayerHalfWidth >= now.right)
            continue;
        const bool rides = p.state == PlayerState::kGround && p.platform == index;
        if (step > 0 && !rides && p.y > was.bottom && p.y - kPlayerHeight < now.bottom) {
            // Under it: pushed down, and crushed where there's no room below, a platform's or crusher's top too.
            const int want = now.bottom + kPlayerHeight;
            int platform = -1;
            if (floorBetween(p.x, kPlayerHalfWidth, p.y, want, &platform, p.dropped) >= 0) {
                squash(i);
                continue;
            }
            p.y = want;
            p.vy = std::max(p.vy, step);
            letGo(p);
        } else if (step < 0 && (rides || (p.y <= was.top && p.y > now.top))) {
            // On top: lifted, and crushed against a ceiling.
            int y = p.y;
            if (moveUp(p.x, y, kPlayerHalfWidth, kPlayerHeight, now.top - p.y)) {
                squash(i);
                continue;
            }
            p.y = now.top;
            if (p.vy > 0)
                p.vy = 0;
        } else if (step > 0 && rides) {
            p.y = now.top;
        }
    }
}

void World::crushEnemies(const Actor &a, const Box &now, int step) {
    const Box was = a.box();
    // Crates as enemies: pushed while there's room, broken where there's none, a head under one being no room; lifted,
    // with what stands on them.
    for (size_t i = 0; i < _actors.size(); ++i) {
        Actor &e = _actors[i];
        const bool crate = e.type == ActorType::kCrate;
        if (!e.alive || (!isEnemyType(e.type) && !crate) || e.state == kAttached || e.x + e.halfWidth <= now.left ||
            e.x - e.halfWidth >= now.right)
            continue;
        if (step > 0 && e.y > was.bottom && e.y - e.height < now.bottom) {
            const int want = now.bottom + e.height;
            int platform = -1;
            if (floorBetween(e.x, e.halfWidth, e.y, want, &platform, int(i)) >= 0 ||
                (crate && headUnder(e, want) >= 0)) {
                crushed(e);
                continue;
            }
            e.y = want;
            e.ground = false;
        } else if (step < 0 && crate && e.y <= was.top && e.y > now.top) {
            liftCrate(e, int(i), now.top - e.y);
        } else if (step < 0 && e.y <= was.top && e.y > now.top) {
            int y = e.y;
            if (moveUp(e.x, y, e.halfWidth, e.height, now.top - e.y)) {
                crushed(e);
                continue;
            }
            e.y = now.top;
        }
    }
}

void World::tickCrusher(Actor &a, int index) {
    a.vx = 0;
    a.vy = 0;
    switch (a.state) {
    case kCrusherUp:
        if (!a.on)
            return;
        if (a.timer > 0) {
            --a.timer;
            return;
        }
        a.state = kCrusherDropping;
        return;
    case kCrusherDown:
        if (a.timer > 0) {
            --a.timer;
            return;
        }
        a.state = kCrusherRising;
        return;
    default:
        break;
    }
    const bool down = a.state == kCrusherDropping;
    int step = down ? std::min(a.speed, a.homeX - a.y) : -std::min(a.value, a.y - a.homeY);
    // The floor it meets, tiles alone: it drops through platforms, and what it finds under it is crushed.
    const int floor = down ? floorBetween(a.x, a.halfWidth, a.y, a.y + step) : -1;
    if (floor >= 0)
        step = floor - a.y;
    step = crushStep(a, step);
    const Box box = a.box();
    const Box now = {box.left, box.top + step, box.right, box.bottom + step};
    crushPlayers(a, now, step, index);
    crushEnemies(a, now, step);
    a.y += step;
    a.vy = step;
    if (down && (a.y == floor || a.y >= a.homeX)) {
        a.state = kCrusherDown;
        a.timer = a.dy;
        sound(Sfx::kCrush);
    } else if (!down && a.y == a.homeY) {
        a.state = kCrusherUp;
        a.timer = a.dx;
        // Dropping once each time it's worked, it waits to be worked again.
        if (a.kind == 1)
            a.on = false;
    }
}

void World::startScroll(Actor &a) {
    const bool across = a.dx != 0;
    const int levelSize = (across ? _level.width : _level.height) * kTileUnits;
    const int size = std::min(across ? kScrollViewW : kScrollViewH, levelSize);
    const Box area = a.box();
    const int from = across ? area.left : area.top;
    const int to = std::max(from, (across ? area.right : area.bottom) - size);
    // Its view on the player it'd follow, inside its area and the level.
    const Player &p = _players[size_t(leader())];
    const int middle = across ? p.x : p.y - kPlayerHeight / 2;
    a.homeX = std::clamp(std::clamp(middle - size / 2, from, to), 0, levelSize - size);
    a.state = kScrollGoing;
}

void World::tickScroll(Actor &a) {
    if (a.state != kScrollGoing || !a.on)
        return;
    const bool across = a.dx != 0;
    const int levelSize = (across ? _level.width : _level.height) * kTileUnits;
    const int size = std::min(across ? kScrollViewW : kScrollViewH, levelSize);
    const Box area = a.box();
    const int way = across ? a.dx : a.dy;
    const int end = std::clamp(way > 0 ? (across ? area.right : area.bottom) - size : (across ? area.left : area.top),
                               0, levelSize - size);
    a.homeX = way > 0 ? std::min(a.homeX + a.speed, std::max(end, a.homeX))
                      : std::max(a.homeX - a.speed, std::min(end, a.homeX));
    // At its end, the view follows the players again.
    if (a.homeX == end) {
        a.state = kScrollDone;
        a.on = false;
    }
}

void World::holdInView() {
    Box view;
    bool across = false;
    if (!scrollView(view, across))
        return;
    int way = 0;
    for (const int i : _scrolls)
        if (const Actor &s = _actors[size_t(i)]; s.state == kScrollGoing) {
            way = across ? s.dx : s.dy;
            break;
        }
    for (int i = 0; i < _count; ++i) {
        Player &p = _players[size_t(i)];
        // God Mode and No-Clip are held by nothing: the view moves on without them.
        if (p.out || p.state == PlayerState::kDead || p.state == PlayerState::kDoor || p.state == PlayerState::kWarp ||
            _powers.god || _powers.noClip)
            continue;
        if (across) {
            const int low = view.left + kPlayerHalfWidth;
            const int high = view.right - kPlayerHalfWidth;
            const int want = std::clamp(p.x, low, high);
            if (want == p.x)
                continue;
            const int from = p.x;
            moveAcross(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, want - p.x, kPushMargin);
            if (p.x != from && p.state != PlayerState::kGround)
                letGo(p);
            // Pushed by the edge behind into a wall: caught between the two.
            if (p.x != want && (want > p.x) == (way > 0))
                squash(i);
            continue;
        }
        // Up and down: below the view is out of the level, as a fall out of its bottom.
        if (p.y - kPlayerHeight >= view.bottom) {
            p.fell = true;
            squash(i);
            continue;
        }
        if (p.y - kPlayerHeight >= view.top)
            continue;
        const int want = view.top + kPlayerHeight;
        int platform = -1;
        if (floorBetween(p.x, kPlayerHalfWidth, p.y, want, &platform, p.dropped) >= 0) {
            // Pushed down by the top onto a floor; above the top going up, a jump too high, it stays.
            if (way > 0)
                squash(i);
            continue;
        }
        p.y = want;
        p.vy = std::max(p.vy, 0);
        p.jumpTicks = 0;
        letGo(p);
    }
}

void World::workEvent(Actor &a) {
    switch (a.type) {
    case ActorType::kSpawner:
        a.on = !a.on;
        break;
    case ActorType::kShake:
        a.timer = a.value;
        sound(Sfx::kRumble);
        break;
    case ActorType::kFlood:
        // Moving, it turns back; still, it goes the way it's facing.
        if (a.on)
            a.dy = -a.dy;
        a.on = true;
        break;
    case ActorType::kCrusher:
        if (a.kind == 0) {
            a.on = !a.on;
        } else if (!a.on && a.state == kCrusherUp) {
            a.on = true;
            a.timer = 0;
        }
        break;
    case ActorType::kScroll:
        if (a.state == kScrollWaiting) {
            startScroll(a);
            a.on = true;
        } else if (a.state == kScrollGoing)
            a.on = !a.on;
        break;
    default:
        break;
    }
}

void World::releaseEvent(Actor &a) {
    switch (a.type) {
    case ActorType::kFlood:
        // Let go, it goes back the way it came.
        workEvent(a);
        break;
    case ActorType::kSpawner:
        a.on = a.heldFrom;
        break;
    case ActorType::kCrusher:
        if (a.kind == 0)
            a.on = a.heldFrom;
        break;
    case ActorType::kScroll:
        if (a.state == kScrollGoing)
            a.on = a.heldFrom;
        break;
    default:
        break;
    }
}

bool World::crusherIn(const Box &box) const {
    return std::any_of(_solids.begin(), _solids.end(), [&](int i) {
        const Actor &c = _actors[size_t(i)];
        return c.alive && c.box().overlaps(box);
    });
}

bool World::lavaIn(const Box &hurt) const {
    for (const int i : _floods) {
        const Actor &f = _actors[size_t(i)];
        const Box box = f.box();
        if (f.alive && f.kind == 1 && hurt.overlaps({box.left, f.homeY, box.right, box.bottom}))
            return true;
    }
    return false;
}

TileKind World::liquidAt(int x, int y) const {
    for (const int i : _floods) {
        const Actor &f = _actors[size_t(i)];
        const Box box = f.box();
        if (f.alive && x >= box.left && x < box.right && y >= f.homeY && y < box.bottom)
            return f.kind == 1 ? TileKind::kHazard : TileKind::kWater;
    }
    return TileKind::kNone;
}

int World::shake() const {
    int strength = 0;
    for (const Actor &a : _actors)
        if (a.alive && a.type == ActorType::kShake && a.timer > 0)
            strength = std::max(strength, (a.kind * std::min(a.timer, kShakeEase) + kShakeEase - 1) / kShakeEase);
    return strength;
}

bool World::scrollView(Box &view, bool &across) const {
    for (const int i : _scrolls) {
        const Actor &a = _actors[size_t(i)];
        if (!a.alive || a.state != kScrollGoing)
            continue;
        across = a.dx != 0;
        const int levelW = _level.width * kTileUnits;
        const int levelH = _level.height * kTileUnits;
        if (across)
            view = {a.homeX, 0, a.homeX + std::min(kScrollViewW, levelW), levelH};
        else
            view = {0, a.homeX, levelW, a.homeX + std::min(kScrollViewH, levelH)};
        return true;
    }
    return false;
}

} // namespace reluva::platformer
