// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/frontend/demo.h"

#include "engines/platformer/formats/tileset.h"
#include "engines/platformer/game/objects.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <utility>

namespace reluva::platformer {

namespace {

// How far ahead the engine's player plays each move, in ticks; one that dies by then isn't taken. Then it lets go
// for a while, and a move after which it can't stand still that long counts for less: on a platform that falls, say,
// it may yet jump off. From where the part it plays of the move ends, it plays a few moves on, and the best of them
// is what the move is worth; with none that lives, it's a dead end.
constexpr int kAhead = 72;
constexpr int kSettle = 30;
constexpr int kSettleWorth = 2 * kTileUnits;
constexpr int kDeadEndWorth = 8 * kTileUnits;
// How long it walks or waits on what it saw before looking again, in ticks; a jump it plays through to landing.
constexpr int kWalkKeep = 20;
// It gives up when it has got no nearer its goal by half a tile in this many ticks: six seconds.
constexpr int kGiveUp = 6 * kTicksPerSecond;
constexpr int kNearer = kTileUnits / 2;
// How far ahead, in units, an enemy is shot at, and what stunning one is worth to it against the distance.
constexpr int kShootReach = 8 * kTileUnits;
constexpr int kStunWorth = kTileUnits;
// A move that gets to its goal, out at the exit or with the key or the switch, beats any other, the sooner the
// better.
constexpr int64_t kGoalWorth = int64_t(1) << 40;

bool isEnemy(const Actor &a) {
    return a.alive && a.state != kStunned && isEnemyType(a.type);
}

int stunned(const World &world) {
    int n = 0;
    for (const Actor &a : world.actors())
        n += a.alive && a.state == kStunned && isEnemyType(a.type) ? 1 : 0;
    return n;
}

int keysHeld(const World &world) {
    int n = 0;
    for (const int keys : world.keys())
        n += keys;
    return n;
}

} // namespace

DemoTick demoPresses(const Controls &in) {
    return DemoTick((in.left ? kPressLeft : 0) | (in.right ? kPressRight : 0) | (in.up ? kPressUp : 0) |
                    (in.down ? kPressDown : 0) | (in.jump ? kPressJump : 0) | (in.pogo ? kPressPogo : 0) |
                    (in.shoot ? kPressShoot : 0) | (in.weapon ? kPressWeapon : 0) | (in.item ? kPressItem : 0) |
                    (in.nextItem ? kPressNextItem : 0));
}

DemoTick demoPresses(const Controls &in, const Project &project) {
    Controls kept = in;
    kept.weapon = kept.weapon && !project.weapons.empty();
    kept.item = kept.item && !project.items.empty();
    kept.nextItem = kept.nextItem && !project.items.empty();
    return demoPresses(kept);
}

Controls demoControls(DemoTick presses) {
    Controls in;
    in.left = (presses & kPressLeft) != 0;
    in.right = (presses & kPressRight) != 0;
    in.up = (presses & kPressUp) != 0;
    in.down = (presses & kPressDown) != 0;
    in.jump = (presses & kPressJump) != 0;
    in.pogo = (presses & kPressPogo) != 0;
    in.shoot = (presses & kPressShoot) != 0;
    in.weapon = (presses & kPressWeapon) != 0;
    in.item = (presses & kPressItem) != 0;
    in.nextItem = (presses & kPressNextItem) != 0;
    return in;
}

DemoPlay::DemoPlay(World world, std::vector<DemoTick> presses)
    : _world(std::move(world)), _presses(std::move(presses)), _own(_presses.empty()) {
    if (_own)
        chooseGoal(_world);
}

bool DemoPlay::tick() {
    if (_at >= (_own ? size_t(kOwnDemoTicks) : _presses.size()))
        return false;
    const Controls in = _own ? ownControls() : demoControls(_presses[_at]);
    ++_at;
    _world.tick(in);
    _world.takeMessage();
    _world.takeCheckpoint();
    if (_world.outcome() == Outcome::kDied) {
        _world.respawn();
        // Its moves worked out were for where it was.
        _plan.clear();
        _search.reset();
    }
    if (_own) {
        const int now = distance(_world.player());
        _sinceNearer = now < _nearest - kNearer ? 0 : _sinceNearer + 1;
        if (_sinceNearer == 0)
            _nearest = now;
        if (_sinceNearer >= kGiveUp)
            return false;
    }
    return _world.outcome() == Outcome::kPlaying;
}

void DemoPlay::chooseGoal(const World &world) {
    const Player &p = world.player();
    const std::vector<Actor> &actors = world.actors();
    Goal goal = Goal::kRight;
    int x = world.level().width * kTileUnits;
    int y = 0;
    // The shown exit furthest from the level's start: one nearer is more likely a secret way out, off the level's way.
    int startX = 0;
    int startY = 0;
    world.startPosition(startX, startY);
    int furthest = -1;
    for (const Actor &a : actors) {
        const int far = std::abs(a.x - startX) + std::abs(a.y - startY);
        if (a.alive && a.type == ActorType::kExit && !a.on && far > furthest) {
            furthest = far;
            x = a.x;
            y = a.y;
            goal = Goal::kExit;
        }
    }
    // A door shut between it and there: for a coloured one without its key, the nearest key; for one worked by a
    // switch or a gem holder, the nearest of those, or for a holder without its gem, the nearest gem.
    const auto nearest = [&](auto &&wanted) {
        const Actor *found = nullptr;
        int least = 0;
        for (const Actor &a : actors) {
            const int far = std::abs(a.x - p.x) + std::abs(a.y - p.y);
            if (a.alive && wanted(a) && (!found || far < least)) {
                found = &a;
                least = far;
            }
        }
        return found;
    };
    const auto keyOf = [&](int colour) {
        return nearest([&](const Actor &a) {
            return a.type == ActorType::kItem && a.kind == int(ItemKind::kKey) && a.value == colour;
        });
    };
    for (const Actor &door : actors) {
        if (goal != Goal::kExit || !door.alive || door.type != ActorType::kDoor || !door.on ||
            door.x <= std::min(p.x, x) || door.x >= std::max(p.x, x))
            continue;
        const Actor *to = nullptr;
        Goal kind = Goal::kKey;
        if (door.kind >= 0) {
            if (world.keys()[size_t(door.kind)] > 0)
                continue;
            to = keyOf(door.kind);
        } else if (!door.id.empty()) {
            to = nearest([&](const Actor &a) {
                return a.target == door.id && ((a.type == ActorType::kSwitch && (a.kind & kByUp) != 0) ||
                                               (a.type == ActorType::kHolder && !a.on && a.kind >= 0));
            });
            if (to && to->type == ActorType::kSwitch) {
                kind = Goal::kSwitch;
            } else if (to) {
                kind = Goal::kHolder;
                if (world.keys()[size_t(to->kind)] == 0) {
                    to = keyOf(to->kind);
                    kind = Goal::kKey;
                }
            }
        }
        if (to) {
            x = to->x;
            y = to->y;
            goal = kind;
            break;
        }
    }
    if (goal == _goal && x == _goalX && y == _goalY)
        return;
    _goal = goal;
    _goalX = x;
    _goalY = y;
    _nearest = distance(p);
    _sinceNearer = 0;
}

int DemoPlay::distance(const Player &p) const {
    return _goal != Goal::kRight ? std::abs(_goalX - p.x) + std::abs(_goalY - p.y) : std::max(0, _goalX - p.x);
}

Controls DemoPlay::ownControls() {
    if (_planAt >= _plan.size()) {
        if (!_search)
            startSearch(_world, _last);
        choose();
    } else if (_search) {
        // What's left of the search, shared out over the ticks left of the move playing.
        const size_t left = _search->tries.size() - _search->next;
        const size_t ticks = _plan.size() - _planAt;
        searchOn((left + ticks - 1) / ticks);
    }
    _last = _plan[_planAt++];
    return _last;
}

void DemoPlay::startSearch(const World &from, const Controls &last) {
    chooseGoal(from);
    const Player &p = from.player();
    const int toward = _goalX < p.x ? -1 : 1;
    // Walking on comes first, so that it's taken over a jump or a wait that does no better.
    std::vector<Try> tries = {{TrialMove::kWalk, toward, 0, toward, false}};
    for (const int dir : {toward, -toward}) {
        for (const int delay : {0, 4, 8, 12, 16, 24, 32})
            tries.push_back({TrialMove::kJumpHeld, dir, delay, dir, false});
        for (const int delay : {0, 8})
            tries.push_back({TrialMove::kJumpTapped, dir, delay, dir, false});
        for (const int delay : {0, 12})
            tries.push_back({TrialMove::kPogoHigh, dir, delay, dir, false});
    }
    tries.push_back({TrialMove::kWalk, -toward, 0, -toward, false});
    // Straight down on the pogo stick, for a floor to break; waiting for what moves; backing off for a run at it.
    for (const int delay : {0, 6, 12})
        tries.push_back({TrialMove::kPogoHigh, 0, delay, toward, false});
    for (const int delay : {10, 20, 30, 45})
        tries.push_back({TrialMove::kJumpHeld, toward, delay, 0, false});
    tries.push_back({TrialMove::kWalk, toward, 40, 0, false});
    tries.push_back({TrialMove::kJumpHeld, toward, 16, -toward, false});
    bool ahead = false;
    for (const Actor &a : from.actors())
        ahead = ahead || (isEnemy(a) && (a.x - p.x) * p.dir > 0 && std::abs(a.x - p.x) < kShootReach &&
                          std::abs(a.y - p.y) < 2 * kTileUnits);
    if (ahead && from.carried().ammo > 0) {
        tries.push_back({TrialMove::kWalk, toward, 0, toward, true});
        tries.push_back({TrialMove::kStand, 0, 0, 0, true});
        tries.push_back({TrialMove::kJumpHeld, toward, 8, toward, true});
    }
    _search = Search{from, last, std::move(tries), 0, Plan{}};
}

void DemoPlay::searchOn(size_t count) {
    Search &s = *_search;
    for (; count > 0 && s.next < s.tries.size(); --count) {
        Plan tried = play(s.tries[s.next++], s.from, s.last, true);
        if (tried.lives && (!s.best.lives || tried.score > s.best.score))
            s.best = std::move(tried);
    }
}

void DemoPlay::choose() {
    searchOn(_search->tries.size());
    Plan best = std::move(_search->best);
    _search.reset();
    // Nothing it tried lives: it stands, and looks again.
    if (!best.lives) {
        best.controls.assign(size_t(kWalkKeep), Controls{});
        best.keep = best.controls.size();
    }
    _plan.assign(best.controls.begin(), best.controls.begin() + std::ptrdiff_t(best.keep));
    _planAt = 0;
    // The world is the same where the move ends as it was played ahead: the next is worked out from there meanwhile.
    if (best.kept)
        startSearch(*best.kept, best.keptLast);
}

DemoPlay::Plan DemoPlay::play(const Try &t, const World &from, const Controls &last, bool further) const {
    World world = from;
    Plan out;
    const bool onPogo = world.player().state == PlayerState::kPogo;
    // Off the pogo stick first, for any move but a bounce on it. A key is pressed only once let go a tick.
    const int off = onPogo && t.move != TrialMove::kPogoHigh ? (last.pogo ? 2 : 1) : 0;
    const bool jumps = t.move == TrialMove::kJumpHeld || t.move == TrialMove::kJumpTapped;
    const bool release = jumps ? last.jump : t.move == TrialMove::kPogoHigh && !onPogo && last.pogo;
    const int start = off + std::max(t.delay, release ? 1 : 0);
    const int shootAt = last.shoot ? 1 : 0;
    const int stunnedBefore = stunned(world);
    const int keysBefore = keysHeld(world);
    const int64_t scoreBefore = world.carried().score;
    Controls was = last;
    bool aired = false;
    bool used = false; // Up pressed at the goal
    for (int i = 0; i < kAhead; ++i) {
        Controls in;
        if (i < off) {
            in.right = t.before > 0;
            in.left = t.before < 0;
            in.pogo = i == off - 1;
        } else if (i < start) {
            in = trialControls(t.before != 0 ? TrialMove::kWalk : TrialMove::kStand, t.before, 0);
        } else {
            in = trialControls(t.move, t.dir, i - start);
        }
        // Bouncing on, the stick is held as it was: pressed again, it would stop.
        if (onPogo && t.move == TrialMove::kPogoHigh)
            in.pogo = last.pogo;
        if (t.shoot && i == shootAt)
            in.shoot = true;
        const Player &p = world.player();
        // Up onto a ledge it hangs from, and once at an exit or a switch it heads for, pressed anew.
        if (p.state == PlayerState::kHang)
            in.up = true;
        else if ((_goal == Goal::kExit || _goal == Goal::kSwitch) && !used && std::abs(p.x - _goalX) < kTileUnits / 2 &&
                 std::abs(p.y - _goalY) < kTileUnits / 2)
            used = in.up = !was.up;
        world.tick(in);
        out.controls.push_back(in);
        was = in;
        const int keys = keysHeld(world);
        if (world.outcome() == Outcome::kExited || (_goal == Goal::kKey && keys > keysBefore) ||
            (_goal == Goal::kHolder && keys < keysBefore) || (_goal == Goal::kSwitch && used)) {
            out.lives = true;
            out.score = kGoalWorth - i;
            out.keep = out.controls.size();
            return out;
        }
        if (trialEnded(world))
            return out;
        const PlayerState state = world.player().state;
        aired = aired || state == PlayerState::kAir || state == PlayerState::kPogo;
        if (out.keep == 0 &&
            ((aired && state != PlayerState::kAir && state != PlayerState::kPogo) || (!aired && i + 1 == kWalkKeep))) {
            out.keep = out.controls.size();
            if (further) {
                out.kept = world;
                out.keptLast = in;
            }
        }
    }
    if (out.keep == 0) {
        out.keep = out.controls.size();
        if (further) {
            out.kept = world;
            out.keptLast = was;
        }
    }
    out.lives = true;
    const auto worth = [&] {
        return -int64_t(distance(world.player())) + (world.carried().score - scoreBefore) +
               int64_t(stunned(world) - stunnedBefore) * kStunWorth;
    };
    // Let go, and off the stick: it's worth where it comes to rest.
    out.score = worth() - kSettleWorth;
    bool rests = true;
    for (int i = 0; i < kSettle && rests; ++i) {
        Controls in;
        in.pogo = world.player().state == PlayerState::kPogo && !was.pogo;
        world.tick(in);
        was = in;
        rests = world.outcome() == Outcome::kExited || !trialEnded(world);
    }
    if (rests)
        out.score = worth();
    if (!out.kept)
        return out;
    const int toward = _goalX < out.kept->player().x ? -1 : 1;
    const Try next[] = {
        {TrialMove::kWalk, toward, 0, toward, false},
        {TrialMove::kJumpHeld, toward, 0, toward, false},
        {TrialMove::kJumpHeld, toward, 12, toward, false},
        {TrialMove::kPogoHigh, toward, 0, toward, false},
        {TrialMove::kStand, 0, 0, 0, false},
    };
    bool on = false;
    int64_t best = 0;
    for (const Try &n : next) {
        const Plan then = play(n, *out.kept, out.keptLast, false);
        if (then.lives && (!on || then.score > best)) {
            best = then.score;
            on = true;
        }
    }
    out.score = on ? std::max(best, out.score) : out.score - kDeadEndWorth;
    return out;
}

} // namespace reluva::platformer
