// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Drivers for reluva-tool's Test Drive commands, which drive as different
// players might (docs/engines/testdrive/TESTING.md).

#include "common/random.h"
#include "engines/testdrive/formats/car.h"
#include "engines/testdrive/game/driving.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <random>
#include <span>

namespace reluva::testdrive {

/** How a made-up driver drives. */
struct Driver {
    const char *name;
    int overLimit;     // miles an hour
    int changesUpAt;   // of a hundred, how near the red line
    int muddle;        // of a hundred steps, how many go wrong
    bool stopsForLaws; // brakes when the police are behind
};

inline constexpr std::array kDrivers = {
    Driver{"careful", 0, 70, 0, true},
    Driver{"fast", 200, 93, 0, false},
    Driver{"caught", 25, 85, 0, true},
    Driver{"muddled", 40, 90, 4, false},
};

/** Works the car by what's on the road, not well, but far enough to bring everything into play. */
class MadeUpDriver {
public:
    MadeUpDriver(const Driver &driver, const CarFigures &car, uint32_t seed)
        : _driver(driver), _car(car), _random(seed) {}

    Controls controls(const DrivingState &state) {
        if (_driver.muddle != 0 && int(random::below(_random, 100)) < _driver.muddle)
            return muddled();
        Controls out;
        const int revs = state.revs * 100 / _car.redLine;
        if (!state.leverMoving && !state.leverHeld) {
            constexpr int kLowRevs = 22;
            if (state.gear < _car.gears && (state.gear == 0 || revs >= _driver.changesUpAt))
                return {.direction = 1, .button = true};
            if (state.gear > 1 && revs < kLowRevs)
                return {.direction = 5, .button = true};
        }
        const int pedal = pedalFor(state);
        const int wheel = wheelFor(state);
        // By the wheel, then by the pedal: brake, nothing, throttle.
        constexpr std::array<std::array<int, 3>, 3> kDirections = {{{4, 3, 2}, {5, 0, 1}, {6, 7, 8}}};
        out.direction = kDirections[size_t(wheel + 1)][size_t(pedal + 1)];
        return out;
    }

private:
    int pedalFor(const DrivingState &state) const {
        constexpr std::array kLimits = {30, 50, 60};
        constexpr int kNear = 10;
        const int mph = state.speed >> 8;
        int wanted = kLimits[state.limit] + _driver.overLimit;
        if (_driver.stopsForLaws && state.police == Police::kChasing)
            wanted = 0;
        const RoadThing *ahead = carAhead(state);
        if (ahead != nullptr && !mayPass(state) && ahead->place - state.place < kNear)
            wanted = std::min(wanted, kLimits[state.limit] - kNear);
        if (mph < wanted)
            return 1;
        return mph > wanted + kNear || wanted == 0 ? -1 : 0;
    }

    int wheelFor(const DrivingState &state) const {
        constexpr int kOurLane = -117;
        constexpr int kOtherLane = 150;
        constexpr int kMost = 1200;
        constexpr int kNearEnough = 120;
        const int lane = carAhead(state) != nullptr && mayPass(state) ? kOtherLane : kOurLane;
        const int wanted = std::clamp((lane - state.across) * 8, -kMost, kMost) - state.curve;
        if (std::abs(wanted - state.steering) < kNearEnough)
            return 0;
        return wanted > state.steering ? 1 : -1;
    }

    static const RoadThing *carAhead(const DrivingState &state) {
        constexpr int kSees = 14;
        for (int i = state.sameWayCars - 1; i >= 0; --i) {
            const RoadThing &car = state.things[DrivingState::kSameWay + size_t(i)];
            if (car.place + 2 >= state.place)
                return car.place - state.place < kSees ? &car : nullptr;
        }
        return nullptr;
    }

    static bool mayPass(const DrivingState &state) {
        constexpr int kClear = 45;
        return std::ranges::none_of(std::span(state.things).first(size_t(state.oncomingCars)), [&](const auto &car) {
            return car.place >= state.place - 1 && car.place - state.place < kClear;
        });
    }

    Controls muddled() {
        constexpr std::array<uint16_t, 3> kStray = {0x1071, 0x1c0d, 0x3920}; // Q, Enter and the space bar
        Controls out;
        out.joystick = random::below(_random, 2) == 0;
        switch (random::below(_random, 8)) {
        case 0:
            out.strayKey = random::pick(_random, kStray);
            break;
        case 1:
            out.switchLever = true;
            out.strayKey = 0x186f; // O
            break;
        case 2:
        case 3:
            out.button = true;
            [[fallthrough]];
        default:
            out.direction = int(random::below(_random, CarFigures::kDirections));
        }
        return out;
    }

    const Driver &_driver;
    const CarFigures &_car;
    std::mt19937 _random;
};

} // namespace reluva::testdrive
