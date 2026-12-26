// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/navigator.h"

#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/soldier.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <queue>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kMargin = 1;      // how far inside a hub's edge its points are
constexpr float kArrived = 2;     // metres
constexpr float kFeeler = 3;      // how far ahead it looks for what's in the way
constexpr float kUpShare = 0.25f; // what a metre up counts for, in how far a hub is
constexpr float kLookEach = 0.1f; // seconds between two looks ahead
constexpr float kMoved = 2;       // further than this isn't stuck
constexpr float kSideTime = 2;    // seconds it keeps to one side of something
constexpr float kTryAfter = 2;    // seconds stuck before it goes any way at all
constexpr float kTryFor = 1.2f;
constexpr float kNoGain = 6;                         // seconds without getting nearer before it looks for a way round
constexpr float kPace = 1.5f;                        // metres between two places it tries on the way round
constexpr size_t kMostPlaces = 800;                  // that it tries
constexpr float kSearchAgain = 10;                   // seconds after it found none
constexpr float kStepUp = 1.4f;                      // the highest it can jump on, and the
constexpr float kStepDown = 6;                       // furthest it may drop, in metres
constexpr std::array<float, 2> kHeights{0.9f, 1.6f}; // of a soldier, that must have room

float levelLength(const gfx::Vec3 &a) {
    return maths::hypot(a[0], a[2]);
}

// How far a hub is, whose height may be wrong.
float farFrom(const gfx::Vec3 &place, const gfx::Vec3 &to) {
    const gfx::Vec3 way = minus(place, to);
    return maths::hypot(levelLength(way), way[1] * kUpShare);
}

gfx::Vec3 levelled(const gfx::Vec3 &a) {
    const float size = levelLength(a);
    return size > 1e-4f ? gfx::Vec3{a[0] / size, 0, a[2] / size} : gfx::Vec3{};
}

gfx::Vec3 turnedBy(const gfx::Vec3 &way, float angle) {
    const float c = maths::cos(angle);
    const float s = maths::sin(angle);
    return {way[0] * c + way[2] * s, 0, way[2] * c - way[0] * s};
}

// Whether a line on the ground crosses an oblong, from outside it.
bool crosses(const WorldBarrier &barrier, const gfx::Vec3 &from, const gfx::Vec3 &to) {
    const gfx::Vec3 centre = originOf(barrier.place);
    const gfx::Vec3 start = minus(from, centre);
    const gfx::Vec3 end = minus(to, centre);
    float in = 0;
    float out = 1;
    for (const size_t axis : {size_t(0), size_t(2)}) {
        const gfx::Vec3 way = axisOf(barrier.place, axis);
        const float a = start[0] * way[0] + start[2] * way[2];
        const float b = end[0] * way[0] + end[2] * way[2];
        const float size = barrier.size[axis];
        if (std::abs(b - a) < 1e-5f) {
            if (std::abs(a) > size)
                return false;
            continue;
        }
        const float one = (-size - a) / (b - a);
        const float other = (size - a) / (b - a);
        in = std::max(in, std::min(one, other));
        out = std::min(out, std::max(one, other));
    }
    return in > 0 && in < out;
}

} // namespace

void Navigator::setGoal(const gfx::Vec3 &goal) {
    if (_planned && length(minus(goal, _goal)) < kArrived)
        return;
    _goal = goal;
    _planned = false;
    _stuckTime = 0;
}

// The narrowest that holds it (0x4cb580). Some maps' hubs are far below the
// floors they're for, so without one it's the nearest up or down.
int Navigator::hubHolding(const gfx::Vec3 &place) const {
    int best = -1;
    int above = -1;
    float nearest = 0;
    const auto &hubs = _field->plan().hubs();
    for (int i = 0; i < int(hubs.size()); ++i) {
        const RoutePlan::Hub &hub = hubs[size_t(i)];
        const gfx::Vec3 way = minus(place, hub.place);
        if (levelLength(way) > hub.radius)
            continue;
        if (length(way) <= hub.radius && (best < 0 || hub.radius < hubs[size_t(best)].radius))
            best = i;
        const float up = std::abs(way[1]) + hub.radius * 0.1f;
        if (above < 0 || up < nearest) {
            above = i;
            nearest = up;
        }
    }
    return best >= 0 ? best : above;
}

int Navigator::hubNearest(const gfx::Vec3 &place) const {
    if (const int holding = hubHolding(place); holding >= 0)
        return holding;
    int best = -1;
    float nearest = std::numeric_limits<float>::max();
    const auto &hubs = _field->plan().hubs();
    for (int i = 0; i < int(hubs.size()); ++i) {
        const float far = farFrom(place, hubs[size_t(i)].place) - hubs[size_t(i)].radius;
        if (far < nearest && !hubs[size_t(i)].ways.empty()) {
            nearest = far;
            best = i;
        }
    }
    return best;
}

bool Navigator::leadsBy(int from, int goal, int connection) const {
    const auto choices = _field->plan().choices(from, goal, _mover.size);
    return std::any_of(choices.begin(), choices.end(),
                       [&](const RoutePlan::Choice &choice) { return choice.connection == connection; });
}

// Where to begin from outside every hub: the nearest connection's end that's
// further on (0x4cb800).
int Navigator::firstHub(const gfx::Vec3 &place, int goal) const {
    const RoutePlan &plan = _field->plan();
    int best = -1;
    float nearest = std::numeric_limits<float>::max();
    for (int i = 0; i < int(plan.connections().size()); ++i) {
        const RoutePlan::Connection &each = plan.connections()[size_t(i)];
        if (!each.isFor(_mover.size))
            continue;
        const RoutePlan::Hub &from = plan.hubs()[size_t(each.from)];
        const RoutePlan::Hub &to = plan.hubs()[size_t(each.to)];
        const gfx::Vec3 way = minus(to.place, from.place);
        const float size = std::max(dot(way, way), 1e-4f);
        const float at = std::clamp(dot(minus(place, from.place), way) / size, 0.0f, 1.0f);
        const float wide = from.radius + (to.radius - from.radius) * at;
        const float far = farFrom(place, along(from.place, way, at)) - wide;
        if (far < nearest) {
            nearest = far;
            best = i;
        }
    }
    if (best < 0)
        return -1;
    const RoutePlan::Connection &by = plan.connections()[size_t(best)];
    if (by.to == goal || leadsBy(by.from, goal, best))
        return by.to;
    return by.from;
}

void Navigator::headFor(int hub, std::mt19937 &random) {
    _hub = hub;
    _nearest = std::numeric_limits<float>::max();
    _noGainTime = 0;
    _round.clear();
    if (hub < 0) {
        _point = _goal;
        return;
    }
    // Anywhere in it, each place as likely (0x4cb2d0).
    const RoutePlan::Hub &to = _field->plan().hubs()[size_t(hub)];
    const float angle = random::between(random, 0.0f, 2 * std::numbers::pi_v<float>);
    const float out = std::sqrt(random::unit(random)) * std::max(to.radius - kMargin, 0.0f);
    _point = plus(to.place, {maths::cos(angle) * out, 0, maths::sin(angle) * out});
}

void Navigator::plan(const gfx::Vec3 &place, std::mt19937 &random) {
    _planned = true;
    _by = -1;
    _was = place;
    _goalHub = hubNearest(_goal);
    const int here = hubHolding(place);
    if (_goalHub < 0 || here == _goalHub) {
        headFor(-1, random);
        return;
    }
    headFor(here >= 0 ? here : firstHub(place, _goalHub), random);
    if (here >= 0) // it's in it already
        _point = place;
}

bool Navigator::isClear(const gfx::Vec3 &from, const gfx::Vec3 &to) const {
    if (_mover.radius <= 0)
        return std::none_of(kHeights.begin(), kHeights.end(), [&](float up) {
            return _world->ray(plus(from, {0, up, 0}), plus(to, {0, up, 0}), Stops::kSoldiers);
        });
    // A vehicle's sides and its middle.
    const gfx::Vec3 way = levelled(minus(to, from));
    const float half = _mover.radius * 0.6f;
    for (const float aside : {0.0f, -half, half}) {
        const gfx::Vec3 off{way[2] * aside, 1.8f, -way[0] * aside};
        if (_world->ray(plus(from, off), plus(to, off), Stops::kVehicles))
            return false;
    }
    return true;
}

bool Navigator::isBarred(const gfx::Vec3 &from, const gfx::Vec3 &to) const {
    return std::any_of(_field->barriers().begin(), _field->barriers().end(), [&](const WorldBarrier &barrier) {
        return (barrier.flags >> int(_mover.size) & 1) != 0 && crosses(barrier, from, to);
    });
}

// Whether a soldier's legs can't push them up there. Vehicles have other limits.
bool Navigator::isTooSteep(const gfx::Vec3 &from, const RayHit &ground) const {
    constexpr float kLevel = 0.3f; // metres up that are none
    return _mover.radius <= 0 && ground.point[1] > from[1] + kLevel && ground.normal[1] < kFlatEnough;
}

bool Navigator::isOpen(const gfx::Vec3 &place, const gfx::Vec3 &way, float far) const {
    const gfx::Vec3 to = along(place, way, far);
    if (!isClear(place, to))
        return false;
    if (isBarred(place, to))
        return false;
    // Not over an edge, nor into deep water.
    const std::optional<RayHit> ground = _world->ray(plus(to, {0, 2.5f, 0}), plus(to, {0, -4, 0}), Stops::kSoldiers);
    return ground && !isTooSteep(place, *ground) && !(_field->water() && ground->point[1] < *_field->water() - 1.5f);
}

gfx::Vec3 Navigator::steer(float seconds, const gfx::Vec3 &place, const gfx::Vec3 &way) {
    _sideTime -= seconds;
    _lookIn -= seconds;
    if (_lookIn <= 0) {
        _lookIn = kLookEach;
        _lean = leanAt(place, way);
    }
    return _lean == 0 ? way : turnedBy(way, _lean);
}

// How far off its way it has to go, to get round what's there.
float Navigator::leanAt(const gfx::Vec3 &place, const gfx::Vec3 &way) {
    const float far = std::min(kFeeler + 2 * _mover.radius, std::max(levelLength(minus(_point, place)), 0.5f));
    if (isOpen(place, way, far))
        return 0;
    constexpr float kTurns[] = {0.4f, 0.8f, 1.2f, 1.6f, 2.1f};
    if (_sideTime <= 0) {
        // Round it by the side that opens first.
        for (const float turn : kTurns) {
            const bool left = isOpen(place, turnedBy(way, turn), far);
            if (left || isOpen(place, turnedBy(way, -turn), far)) {
                _side = left ? 1.0f : -1.0f;
                break;
            }
        }
        _sideTime = kSideTime;
    }
    for (const float side : {_side, -_side})
        for (const float turn : kTurns)
            if (isOpen(place, turnedBy(way, side * turn), far))
                return side * turn;
    return 0;
}

// Searches the ground nearby, a pace at a time, for a way to where it's going
// (A*), as feeling along what's in the way won't leave a dead end.
bool Navigator::findWayRound(const gfx::Vec3 &place) {
    struct Step {
        gfx::Vec3 place;
        size_t from;
    };
    using Cell = std::pair<int, int>;
    using Entry = std::pair<float, size_t>;
    const float pace = std::max(kPace, _mover.radius);
    const float near = _hub >= 0 ? std::max(_field->plan().hubs()[size_t(_hub)].radius, kArrived) : kArrived;
    const auto goal = _hub >= 0 ? _field->plan().hubs()[size_t(_hub)].place : _goal;
    std::vector<Step> steps{{place, 0}};
    std::map<Cell, float> walked{{{0, 0}, 0.0f}};
    std::vector<std::pair<Cell, float>> at{{{0, 0}, 0.0f}};
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> next;
    next.push({0, 0});
    _round.clear();
    if (_searchIn > 0)
        return false;
    _searchIn = kSearchAgain;
    while (!next.empty() && steps.size() < kMostPlaces) {
        const size_t here = next.top().second;
        next.pop();
        const auto [cell, far] = at[here];
        if (far > walked[cell])
            continue;
        const gfx::Vec3 from = steps[here].place;
        if (levelLength(minus(goal, from)) < near) {
            for (size_t i = here; i != 0; i = steps[i].from)
                _round.push_back(steps[i].place);
            _searchIn = 0;
            return !_round.empty();
        }
        for (int x = -1; x <= 1; ++x)
            for (int z = -1; z <= 1; ++z) {
                if (x == 0 && z == 0)
                    continue;
                const Cell to{cell.first + x, cell.second + z};
                const float step = pace * maths::hypot(float(x), float(z));
                if (const auto known = walked.find(to); known != walked.end() && known->second <= far + step + 0.01f)
                    continue;
                gfx::Vec3 there = plus(place, {float(to.first) * pace, 0, float(to.second) * pace});
                there[1] = from[1];
                const std::optional<RayHit> ground =
                    _world->ray(plus(there, {0, kStepUp, 0}), plus(there, {0, -kStepDown, 0}), Stops::kSoldiers);
                if (!ground || isTooSteep(from, *ground) ||
                    (_field->water() && ground->point[1] < *_field->water() - 1.5f))
                    continue;
                there[1] = std::max(from[1], ground->point[1]);
                if (!isClear(from, there) || isBarred(from, there))
                    continue;
                there[1] = ground->point[1];
                walked[to] = far + step;
                at.emplace_back(to, far + step);
                steps.push_back({there, here});
                next.push({far + step + levelLength(minus(goal, there)), steps.size() - 1});
            }
    }
    return false;
}

// Whether it gets on, and what to do when it doesn't.
void Navigator::watch(float seconds, const gfx::Vec3 &place, std::mt19937 &random) {
    const float far = levelLength(minus(_point, place));
    _noGainTime += seconds;
    _searchIn -= seconds;
    if (far < _nearest - 1) {
        _nearest = far;
        _noGainTime = 0;
    }
    if (_round.empty() && _noGainTime > kNoGain) {
        _noGainTime = 0;
        findWayRound(place);
    }
    if (levelLength(minus(place, _was)) > kMoved) {
        _was = place;
        _stuckTime = 0;
        return;
    }
    const float before = _stuckTime;
    _stuckTime += seconds;
    if (int(before / kTryAfter) == int(_stuckTime / kTryAfter))
        return;
    if (!_round.empty())
        _round.clear();
    else if (findWayRound(place))
        return;
    _freeTime = kTryFor;
    _side = -_side;
    _sideTime = kSideTime;
    for (int i = 0; i < 8; ++i) {
        _freeWay = turnedBy({0, 0, 1}, random::between(random, 0.0f, 2 * std::numbers::pi_v<float>));
        if (isOpen(place, _freeWay, kFeeler))
            break;
    }
    if (_stuckTime > 2 * kTryAfter)
        _planned = false;
}

Heading Navigator::update(float seconds, const gfx::Vec3 &place, std::mt19937 &random) {
    if (!_planned)
        plan(place, random);
    const gfx::Vec3 to = minus(_point, place);
    const bool there = levelLength(to) < kArrived + _mover.radius && (std::abs(to[1]) < 4 || _hub >= 0);
    if (_hub < 0 && there) {
        _stuckTime = 0;
        _was = place;
        return {};
    }
    if (_hub >= 0 && (there || hubHolding(place) == _hub)) {
        // On from here, but not back the way it came (0x4cbad0).
        if (_hub == _goalHub) {
            headFor(-1, random);
        } else {
            std::vector<RoutePlan::Choice> choices = _field->plan().choices(_hub, _goalHub, _mover.size);
            if (choices.size() > 1)
                std::erase_if(choices, [this](const RoutePlan::Choice &choice) { return choice.connection == _by; });
            if (choices.empty()) {
                headFor(-1, random);
            } else {
                int at = int(random::below(random, 31));
                const RoutePlan::Choice *taken = &choices.back();
                for (const RoutePlan::Choice &choice : choices)
                    if (at -= choice.share; at < 0) {
                        taken = &choice;
                        break;
                    }
                _by = taken->connection;
                headFor(_field->plan().connections()[size_t(_by)].other(_hub), random);
            }
        }
    }
    watch(seconds, place, random);
    Heading out;
    if (_freeTime > 0) {
        _freeTime -= seconds;
        out.way = _freeWay;
    } else if (!_round.empty()) {
        out.way = levelled(minus(_round.back(), place));
        if (levelLength(minus(_round.back(), place)) < 0.8f + 0.5f * _mover.radius)
            _round.pop_back();
    } else {
        out.way = steer(seconds, place, levelled(minus(_point, place)));
    }
    // Waist high or less can be jumped on.
    const gfx::Vec3 ahead = along(place, out.way, 1.2f);
    const auto blocked = [&](float up) {
        return _world->ray(plus(place, {0, up, 0}), plus(ahead, {0, up, 0}), Stops::kSoldiers).has_value();
    };
    out.jump = _stuckTime > 0.5f && blocked(0.5f) && !blocked(1.6f);
    return out;
}

} // namespace reluva::zero
