// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/moment.h"

#include "common/maths.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <optional>

namespace reluva::testdrive {

namespace {

constexpr int kStretch = Driving::kStretch;

/** How far along the road something is, of which a stretch is kStretch. */
int along(int place, int into) {
    return place * kStretch + kStretch - into;
}

void setAlong(int at, int &place, int &into) {
    place = at / kStretch;
    into = kStretch - at % kStretch;
}

/** Whether it's a car that comes towards us, whose `into` counts the other way; one that has hit us is put where we are. */
bool isComing(const DrivingState &state, size_t thing) {
    const RoadThing &car = state.things[thing];
    const bool hasHit = state.outcome == Outcome::kWrecked && car.place == state.place + 1 && car.into == state.into;
    return thing < DrivingState::kSameWay && !hasHit;
}

int carAlong(const DrivingState &state, size_t thing) {
    const RoadThing &car = state.things[thing];
    return along(car.place, isComing(state, thing) ? kStretch - car.into : car.into);
}

/** Where the car would point and be as it gets to the next stretch, by as much of this one as is behind it. */
struct Way {
    double view;
    double across;
};

// As Driving::enterStretch does it all at once.
Way wayOf(const DrivingState &state) {
    const double part = double(kStretch - state.into) / kStretch;
    const int heading = state.skidding ? (state.curve * 2 + state.steering) >> 1 : state.steering + state.curve;
    const int view = state.skidding ? state.view : heading;
    const double aside = heading >> 8 == 0 ? 0 : 512 * maths::sin(heading / 256.0 * std::numbers::pi / 180);
    return {state.view + part * (view - state.view), state.across + part * aside};
}

// The car that this one was a step ago. They change their places in the
// list as others come and go.
std::optional<int> carBefore(const DrivingState &before, const DrivingState &after, size_t thing) {
    constexpr int kFurthest = 9 * kStretch; // one that's passed is put 6 behind us, from 1 ahead
    const size_t part = thing < DrivingState::kSameWay ? DrivingState::kOncoming : DrivingState::kSameWay;
    const int now = carAlong(after, thing);
    std::optional<int> found;
    for (size_t i = part; i < part + DrivingState::kSameWay; ++i) {
        const int was = carAlong(before, i);
        if (before.things[i].place != 0 && before.things[i].kind == after.things[thing].kind &&
            std::abs(was - now) < (found ? std::abs(*found - now) : kFurthest))
            found = was;
    }
    return found;
}

bool isPoliceThere(const DrivingState &state) {
    return state.police != Police::kNone && state.police != Police::kAlerted;
}

} // namespace

DrivingState momentBetween(const DrivingState &before, const DrivingState &after, int part, int parts) {
    const auto between = [&](int from, int to) { return from + (to - from) * part / parts; };
    DrivingState out = after;

    setAlong(between(along(before.place, before.into), along(after.place, after.into)), out.place, out.into);
    out.stretchCount = uint8_t(after.stretchCount - (after.place - out.place));
    const Way from = wayOf(before);
    const Way to = wayOf(after);
    out.view = int(from.view + (to.view - from.view) * part / parts);
    out.across = int(from.across + (to.across - from.across) * part / parts);

    for (size_t i = 0; i < DrivingState::kUnused; ++i) {
        RoadThing &car = out.things[i];
        if (car.place == 0)
            continue;
        const int now = carAlong(after, i);
        setAlong(between(carBefore(before, after, i).value_or(now), now), car.place, car.into);
    }
    // What we've just gone by is still in sight.
    if (after.things[DrivingState::kObstacle].place == 0)
        out.things[DrivingState::kObstacle] = before.things[DrivingState::kObstacle];

    constexpr int kFiner = kMomentLane / 16;
    constexpr int kSamePolice = 5 * kStretch;
    int police = along(after.policePlace, after.policeInto);
    out.policeAcross = after.policeAcross * kFiner;
    if (const int was = along(before.policePlace, before.policeInto);
        isPoliceThere(before) && isPoliceThere(after) && std::abs(was - police) < kSamePolice) {
        police = between(was, police);
        out.policeAcross = between(before.policeAcross * kFiner, after.policeAcross * kFiner);
    }
    setAlong(police, out.policePlace, out.policeInto);
    return out;
}

} // namespace reluva::testdrive
