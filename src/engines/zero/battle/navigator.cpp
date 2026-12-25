// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/navigator.h"

#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace reluva::zero {

namespace {

constexpr float kMargin = 1;   // how far inside a hub's edge its points are
constexpr float kArrived = 2;  // metres
constexpr float kFeeler = 3;   // how far ahead it looks for what's in the way
constexpr float kMoved = 2;    // further than this isn't stuck
constexpr float kSideTime = 2; // seconds it keeps to one side of something
constexpr float kTryAfter = 2; // seconds stuck before it goes any way at all
constexpr float kTryFor = 1.2f;

float levelLength(const gfx::Vec3 &a) {
    return maths::hypot(a[0], a[2]);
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

// The narrowest that holds it (0x4cb580).
int Navigator::hubHolding(const gfx::Vec3 &place) const {
    int best = -1;
    const auto &hubs = _field->plan().hubs();
    for (int i = 0; i < int(hubs.size()); ++i) {
        const RoutePlan::Hub &hub = hubs[size_t(i)];
        if (length(minus(place, hub.place)) <= hub.radius && (best < 0 || hub.radius < hubs[size_t(best)].radius))
            best = i;
    }
    return best;
}

int Navigator::hubNearest(const gfx::Vec3 &place) const {
    if (const int holding = hubHolding(place); holding >= 0)
        return holding;
    int best = -1;
    float nearest = std::numeric_limits<float>::max();
    const auto &hubs = _field->plan().hubs();
    for (int i = 0; i < int(hubs.size()); ++i) {
        const float far = length(minus(place, hubs[size_t(i)].place)) - hubs[size_t(i)].radius;
        if (far < nearest && !hubs[size_t(i)].ways.empty()) {
            nearest = far;
            best = i;
        }
    }
    return best;
}

bool Navigator::leadsBy(int from, int goal, int connection) const {
    const auto choices = _field->plan().choices(from, goal, MoverSize::kSoldier);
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
        if (!each.isFor(MoverSize::kSoldier))
            continue;
        const RoutePlan::Hub &from = plan.hubs()[size_t(each.from)];
        const RoutePlan::Hub &to = plan.hubs()[size_t(each.to)];
        const gfx::Vec3 way = minus(to.place, from.place);
        const float size = std::max(dot(way, way), 1e-4f);
        const float at = std::clamp(dot(minus(place, from.place), way) / size, 0.0f, 1.0f);
        const float wide = from.radius + (to.radius - from.radius) * at;
        const float far = length(minus(place, along(from.place, way, at))) - wide;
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

bool Navigator::isOpen(const gfx::Vec3 &place, const gfx::Vec3 &way, float far) const {
    const gfx::Vec3 to = along(place, way, far);
    for (const float up : {0.9f, 1.6f})
        if (_field->world().ray(plus(place, {0, up, 0}), plus(to, {0, up, 0}), Stops::kSoldiers))
            return false;
    if (std::any_of(_field->barriers().begin(), _field->barriers().end(), [&](const WorldBarrier &barrier) {
            return (barrier.flags >> int(MoverSize::kSoldier) & 1) != 0 && crosses(barrier, place, to);
        }))
        return false;
    // Not over an edge, nor into deep water.
    const std::optional<RayHit> ground =
        _field->world().ray(plus(to, {0, 2.5f, 0}), plus(to, {0, -4, 0}), Stops::kSoldiers);
    return ground && !(_field->water() && ground->point[1] < *_field->water() - 1.5f);
}

gfx::Vec3 Navigator::steer(float seconds, const gfx::Vec3 &place, const gfx::Vec3 &way) {
    _sideTime -= seconds;
    const float far = std::min(kFeeler, std::max(levelLength(minus(_point, place)), 0.5f));
    if (isOpen(place, way, far))
        return way;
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
            if (const gfx::Vec3 round = turnedBy(way, side * turn); isOpen(place, round, far))
                return round;
    return way;
}

// Whether it gets on, and what to do when it doesn't.
void Navigator::watch(float seconds, const gfx::Vec3 &place, std::mt19937 &random) {
    if (levelLength(minus(place, _was)) > kMoved) {
        _was = place;
        _stuckTime = 0;
        return;
    }
    const float before = _stuckTime;
    _stuckTime += seconds;
    if (int(before / kTryAfter) == int(_stuckTime / kTryAfter))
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
    const bool there = levelLength(to) < kArrived && std::abs(to[1]) < 4;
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
            std::vector<RoutePlan::Choice> choices = _field->plan().choices(_hub, _goalHub, MoverSize::kSoldier);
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
    } else {
        out.way = steer(seconds, place, levelled(minus(_point, place)));
    }
    // Waist high or less can be jumped on.
    const gfx::Vec3 ahead = along(place, out.way, 1.2f);
    const auto blocked = [&](float up) {
        return _field->world().ray(plus(place, {0, up, 0}), plus(ahead, {0, up, 0}), Stops::kSoldiers).has_value();
    };
    out.jump = _stuckTime > 0.5f && blocked(0.5f) && !blocked(1.6f);
    return out;
}

} // namespace reluva::zero
