// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/time_split.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

struct Entered {
    TimeSplit::Part part;
    uint32_t label;
};

// The parts this thread has entered and not left, innermost last.
std::vector<Entered> &entered() {
    thread_local std::vector<Entered> parts;
    return parts;
}

uint64_t steadyNanoseconds() {
    return uint64_t(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

} // namespace

TimeSplit::TimeSplit(Clock clock) : _clock(clock ? std::move(clock) : Clock(steadyNanoseconds)) {
    _since = _clock();
}

void TimeSplit::charge(uint64_t now) {
    _spent[_current] += now - _since;
    if (_current == kNative && _label)
        _labelled[_label] += now - _since;
    _since = now;
}

void TimeSplit::enter(Part part, uint32_t label) {
    charge(_clock());
    std::vector<Entered> &parts = entered();
    if (!label && !parts.empty())
        label = parts.back().label;
    if (label >= _labelled.size())
        _labelled.resize(label + 1);
    parts.push_back({part, label});
    _current = part;
    _label = label;
}

void TimeSplit::leave() {
    charge(_clock());
    std::vector<Entered> &parts = entered();
    if (!parts.empty())
        parts.pop_back();
    // Back to what this thread was in, which another thread may have
    // left the split in meanwhile.
    _current = parts.empty() ? kHost : parts.back().part;
    _label = parts.empty() ? 0 : parts.back().label;
}

void TimeSplit::resumed() {
    charge(_clock());
    const std::vector<Entered> &parts = entered();
    _current = parts.empty() ? kHost : parts.back().part;
    _label = parts.empty() ? 0 : parts.back().label;
}

std::array<uint64_t, TimeSplit::kParts> TimeSplit::spent() const {
    std::array<uint64_t, kParts> all = _spent;
    all[_current] += _clock() - _since;
    return all;
}

std::vector<uint64_t> TimeSplit::labelled() const {
    std::vector<uint64_t> all = _labelled;
    if (_current == kNative && _label)
        all[_label] += _clock() - _since;
    return all;
}

const char *TimeSplit::name(Part part) {
    static constexpr std::array<const char *, kParts> kNames = {
        "the host",
        "the program's code",
        "other stand-ins",
        "Direct3D, the rest",
        "vertices",
        "drawing",
        "waiting for drawing",
        "presenting",
        "sound",
        "every thread waiting",
    };
    return part < kParts ? kNames[part] : "?";
}

} // namespace reluva::x86
