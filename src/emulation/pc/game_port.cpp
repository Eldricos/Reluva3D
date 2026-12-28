// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game control adapter as IBM's PC technical reference describes it:
// a write to 201h starts each axis's one-shot, whose time is 24.2 µs and
// 0.011 µs an ohm of its stick's 0 to 100 kΩ.

#include "emulation/pc/game_port.h"

#include <algorithm>

namespace reluva::pc {

namespace {

constexpr double kBaseMicroseconds = 24.2;
constexpr double kMicrosecondsPerOhm = 0.011;
constexpr double kOhms = 100000;

} // namespace

void GamePort::map(PortBus &bus) {
    bus.map(0x201, 1, this);
}

void GamePort::connect(bool a, bool b) {
    _connected = {a, b};
}

void GamePort::setAxis(int axis, double place) {
    if (axis >= 0 && axis < kAxes)
        _place[size_t(axis)] = (std::clamp(place, -1.0, 1.0) + 1) / 2;
}

uint64_t GamePort::axisCycles(int axis) const {
    const double us = kBaseMicroseconds + kMicrosecondsPerOhm * kOhms * _place[size_t(axis)];
    return uint64_t(us * double(kClockRate) / 1e6);
}

uint16_t GamePort::biosReading(int axis) const {
    if (axis < 0 || axis >= kAxes || !_connected[size_t(axis / 2)])
        return 0;
    return uint16_t(_place[size_t(axis)] * 255 + 0.5);
}

uint8_t GamePort::in(uint16_t /*port*/) {
    uint8_t v = buttonBits();
    if (!_fired)
        return v;
    const uint64_t since = _scheduler.now() - _firedAt;
    for (int axis = 0; axis < kAxes; ++axis)
        if (!_connected[size_t(axis / 2)] || since < axisCycles(axis))
            v |= uint8_t(1 << axis);
    return v;
}

void GamePort::out(uint16_t /*port*/, uint8_t /*value*/) {
    _fired = true;
    _firedAt = _scheduler.now();
}

void GamePort::sync(SavedState &s) {
    s.part("game port");
    s.io(_connected);
    s.io(_place);
    s.io(_buttons);
    s.io(_fired);
    s.io(_firedAt);
}

} // namespace reluva::pc
