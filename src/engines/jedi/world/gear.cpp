// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/gear.h"

namespace reluva::jedi {

namespace {

// How much of the battery each uses in a second.
constexpr Fixed kHeadlightDrain = 0x111;
constexpr Fixed kGogglesDrain = 0x444;
constexpr Fixed kMaskDrain = 0x444;

// Messages in TEXT.MSG.
constexpr int kGogglesOff = 9;
constexpr int kGogglesOn = 10;
constexpr int kNoPower = 11;
constexpr int kHeadlightOff = 12;
constexpr int kHeadlightOn = 13;
constexpr int kMaskOff = 19;
constexpr int kMaskOn = 20;
constexpr int kCleatsOff = 21;
constexpr int kCleatsOn = 22;

constexpr uint32_t kBreath = 0x123;
constexpr uint32_t kShieldTicks = 0x199a;
constexpr int kBlinks = 4;
constexpr uint32_t kBlinkTicks = 0x57;
constexpr int kUnseenShields = -1; // which the display has a sign of its own for

} // namespace

bool Gear::hasPower() {
    const bool has = _stage.state.carried.count(Supply::kBattery) != 0;
    if (!has)
        _stage.host.showMessage(kNoPower);
    return has;
}

void Gear::switchHeadlight() {
    bool &isOn = _stage.state.worn.headlight;
    if (!isOn && !hasPower())
        return;
    isOn = !isOn;
    _stage.host.showMessage(isOn ? kHeadlightOn : kHeadlightOff);
}

void Gear::switchGoggles() {
    MissionState &state = _stage.state;
    bool &areOn = state.worn.goggles;
    if (!state.carried.has(Thing::kGoggles))
        return;
    if (!areOn && !hasPower()) {
        _stage.host.playSound("goggles2.voc");
        return;
    }
    areOn = !areOn;
    if (areOn)
        _stage.host.playSound("goggles1.voc");
    _stage.host.showMessage(areOn ? kGogglesOn : kGogglesOff);
}

void Gear::switchMask() {
    MissionState &state = _stage.state;
    if (state.worn.mask) {
        takeOffMask();
        return;
    }
    if (!state.carried.has(Thing::kMask) || !hasPower())
        return;
    state.worn.mask = true;
    _stage.host.showMessage(kMaskOn);
    _breath.start(breathe());
}

void Gear::takeOffMask() {
    if (!_stage.state.worn.mask)
        return;
    _stage.state.worn.mask = false;
    _stage.host.showMessage(kMaskOff);
    _breath.stop();
}

void Gear::switchCleats() {
    MissionState &state = _stage.state;
    if (!state.carried.has(Thing::kCleats))
        return;
    state.worn.cleats = !state.worn.cleats;
    _stage.host.showMessage(state.worn.cleats ? kCleatsOn : kCleatsOff);
}

void Gear::drain() {
    MissionState &state = _stage.state;
    int left = state.carried.count(Supply::kBattery);
    if (left == 0)
        return;
    if (state.worn.headlight)
        left -= _stage.eachSecond(kHeadlightDrain);
    if (state.worn.mask)
        left -= _stage.eachSecond(kMaskDrain);
    if (state.worn.goggles)
        left -= _stage.eachSecond(kGogglesDrain);
    if (left <= 0) {
        left = 0;
        if (state.worn.goggles)
            _stage.host.showMessage(kGogglesOff);
        if (state.worn.headlight)
            _stage.host.showMessage(kHeadlightOff);
        state.worn.goggles = state.worn.headlight = false;
        takeOffMask();
    }
    state.carried.set(Supply::kBattery, left);
}

void Gear::run() {
    _breath.run();
    _shield.run();
}

void Gear::protect() {
    _shield.start(keepShielded());
    _shield.run();
}

void Gear::endProtection() {
    _shield.stop();
    _stage.state.protection = MissionState::Protection::kNone;
}

// 0x2fc74
Task Gear::breathe() {
    for (;;) {
        co_await _breath.wait(kBreath);
        _stage.host.playSound("mask1.voc");
        co_await _breath.wait(kBreath);
        _stage.host.playSound("mask2.voc");
    }
}

// 0x2fbe8
Task Gear::keepShielded() {
    MissionState &state = _stage.state;
    state.protection = MissionState::Protection::kItem;
    state.carried.set(Supply::kShields, kUnseenShields);
    co_await _shield.wait(kShieldTicks);
    for (int i = 0; i < kBlinks; ++i) {
        _stage.host.playSound("quarter.voc");
        state.carried.set(Supply::kShields, Belongings::kMostShields);
        co_await _shield.wait(kBlinkTicks);
        state.carried.set(Supply::kShields, kUnseenShields);
        co_await _shield.wait(kBlinkTicks);
    }
    state.carried.set(Supply::kShields, Belongings::kMostShields);
    state.protection = MissionState::Protection::kNone;
}

} // namespace reluva::jedi
