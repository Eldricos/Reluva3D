// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// EAX 2.0's property sets: their identifiers, numbers, structures, ranges
// and flags are as Creative's eax.h of July 1999 gives them.

#include "emulation/x86/directx/eax.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::x86 {

namespace {

constexpr uint32_t kDeferred = 0x80000000u;
constexpr uint32_t kAll = 1;   // the whole structure
constexpr uint32_t kFirst = 2; // its first field; 0 is no property

struct Field {
    bool real; // a float, else a whole number
    double min;
    double max;
};

// EAXLISTENERPROPERTIES' fields.
enum : size_t {
    kRoom,
    kRoomHigh,
    kRoomRolloff,
    kDecayTime,
    kDecayHighRatio,
    kReflections,
    kReflectionsDelay,
    kReverb,
    kReverbDelay,
    kEnvironment,
    kSize,
    kDiffusion,
    kAirAbsorptionHigh,
    kListenerFlags,
};
const std::vector<Field> kListenerFields = {
    {false, -10000, 0}, {false, -10000, 0},
    {true, 0, 10},      {true, 0.1, 20},
    {true, 0.1, 2},     {false, -10000, 1000},
    {true, 0, 0.3},     {false, -10000, 2000},
    {true, 0, 0.1},     {false, 0, audio::kEnvironments - 1},
    {true, 1, 100},     {true, 0, 1},
    {true, -100, 0},    {false, 0, 0x3f},
};
constexpr uint32_t kDecayTimeScales = 0x01;
constexpr uint32_t kReflectionsScale = 0x02;
constexpr uint32_t kReflectionsDelayScales = 0x04;
constexpr uint32_t kReverbScales = 0x08;
constexpr uint32_t kReverbDelayScales = 0x10;
constexpr uint32_t kAllScale = 0x1f;
constexpr uint32_t kDecayHighLimit = 0x20;

// EAXBUFFERPROPERTIES' fields.
enum : size_t {
    kSourceDirect,
    kSourceDirectHigh,
    kSourceRoom,
    kSourceRoomHigh,
    kSourceRoomRolloff,
    kObstruction,
    kObstructionLowRatio,
    kOcclusion,
    kOcclusionLowRatio,
    kOcclusionRoomRatio,
    kOutsideHigh,
    kAirAbsorption,
    kSourceFlags,
};
const std::vector<Field> kSourceFields = {
    {false, -10000, 1000}, {false, -10000, 0}, {false, -10000, 1000}, {false, -10000, 0}, {true, 0, 10},
    {false, -10000, 0},    {true, 0, 1},       {false, -10000, 0},    {true, 0, 1},       {true, 0, 10},
    {false, -10000, 0},    {true, 0, 10},      {false, 0, 7},
};
constexpr uint32_t kDirectHighAuto = 0x1;
constexpr uint32_t kRoomAuto = 0x2;
constexpr uint32_t kRoomHighAuto = 0x4;

uint32_t bitsOf(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
float floatOf(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

const std::vector<Field> &fieldsOf(EaxProperties::Set set) {
    return set == EaxProperties::Set::kListener ? kListenerFields : kSourceFields;
}

std::vector<uint32_t> valuesFrom(const audio::Environment &e, uint32_t number, uint32_t scales) {
    return {uint32_t(e.room),
            uint32_t(e.roomHigh),
            bitsOf(e.roomRolloff),
            bitsOf(e.decayTime),
            bitsOf(e.decayHighRatio),
            uint32_t(e.reflections),
            bitsOf(e.reflectionsDelay),
            uint32_t(e.reverb),
            bitsOf(e.reverbDelay),
            number,
            bitsOf(e.size),
            bitsOf(e.diffusion),
            bitsOf(e.airAbsorptionHigh),
            scales | (e.limitHighDecay ? kDecayHighLimit : 0)};
}

audio::Environment environmentFrom(const std::vector<uint32_t> &v) {
    audio::Environment e;
    e.room = int32_t(v[kRoom]);
    e.roomHigh = int32_t(v[kRoomHigh]);
    e.roomRolloff = floatOf(v[kRoomRolloff]);
    e.decayTime = floatOf(v[kDecayTime]);
    e.decayHighRatio = floatOf(v[kDecayHighRatio]);
    e.reflections = int32_t(v[kReflections]);
    e.reflectionsDelay = floatOf(v[kReflectionsDelay]);
    e.reverb = int32_t(v[kReverb]);
    e.reverbDelay = floatOf(v[kReverbDelay]);
    e.size = floatOf(v[kSize]);
    e.diffusion = floatOf(v[kDiffusion]);
    e.airAbsorptionHigh = floatOf(v[kAirAbsorptionHigh]);
    e.limitHighDecay = v[kListenerFlags] & kDecayHighLimit;
    return e;
}

} // namespace

std::optional<EaxProperties::Set> EaxProperties::named(std::string_view guid) {
    if (guid == "{0306a6a8-b224-11d2-99e5-0000e8d8c722}")
        return Set::kListener;
    if (guid == "{0306a6a7-b224-11d2-99e5-0000e8d8c722}")
        return Set::kSource;
    return std::nullopt;
}

EaxProperties::EaxProperties(Set set) : _set(set) {
    if (set == Set::kListener) {
        _now = valuesFrom(audio::namedEnvironment(0), 0, kAllScale);
    } else {
        const audio::EnvironmentSource s;
        _now = {uint32_t(s.direct),
                uint32_t(s.directHigh),
                uint32_t(s.room),
                uint32_t(s.roomHigh),
                bitsOf(s.roomRolloff),
                uint32_t(s.obstruction),
                bitsOf(s.obstructionLowRatio),
                uint32_t(s.occlusion),
                bitsOf(s.occlusionLowRatio),
                bitsOf(s.occlusionRoomRatio),
                uint32_t(s.outsideHigh),
                bitsOf(s.airAbsorption),
                kDirectHighAuto | kRoomAuto | kRoomHighAuto};
    }
    _next = _now;
}

bool EaxProperties::commits(uint32_t property) {
    return property == 0;
}

bool EaxProperties::has(uint32_t property) const {
    property &= ~kDeferred;
    return property >= kAll && property < kFirst + fieldsOf(_set).size();
}

uint32_t EaxProperties::valuesOf(uint32_t property) const {
    return (property & ~kDeferred) == kAll ? uint32_t(_now.size()) : 1;
}

void EaxProperties::put(size_t field, uint32_t bits) {
    const Field &f = fieldsOf(_set)[field];
    if (f.real) {
        const float v = floatOf(bits);
        _next[field] = bitsOf(std::isfinite(v) ? std::clamp(v, float(f.min), float(f.max)) : float(f.min));
    } else {
        _next[field] = uint32_t(int32_t(std::clamp<double>(int32_t(bits), f.min, f.max)));
    }
}

void EaxProperties::set(uint32_t property, const std::vector<uint32_t> &values) {
    const uint32_t number = property & ~kDeferred;
    if (number == kAll) {
        // As they are: neither the environment nor its size changes others.
        for (size_t i = 0; i < _next.size(); ++i)
            put(i, values[i]);
    } else {
        const size_t field = number - kFirst;
        const std::vector<uint32_t> before = _next;
        put(field, values[0]);
        if (_set == Set::kListener && field == kEnvironment) {
            const uint32_t environment = _next[kEnvironment];
            _next = valuesFrom(audio::namedEnvironment(int(environment)), environment, kAllScale);
        } else if (_set == Set::kListener && field == kSize) {
            const uint32_t flags = _next[kListenerFlags];
            audio::SizeScales scales;
            scales.decayTime = flags & kDecayTimeScales;
            scales.reflections = flags & kReflectionsScale;
            scales.reflectionsDelay = flags & kReflectionsDelayScales;
            scales.reverb = flags & kReverbScales;
            scales.reverbDelay = flags & kReverbDelayScales;
            _next = valuesFrom(audio::resized(environmentFrom(before), floatOf(_next[kSize]), scales),
                               before[kEnvironment], flags & kAllScale);
        }
    }
    if (!(property & kDeferred))
        commit();
}

std::vector<uint32_t> EaxProperties::get(uint32_t property) const {
    const uint32_t number = property & ~kDeferred;
    return number == kAll ? _now : std::vector<uint32_t>{_now[number - kFirst]};
}

float EaxProperties::real(size_t field) const {
    return floatOf(_now[field]);
}

audio::Environment EaxProperties::environment() const {
    return environmentFrom(_now);
}

audio::EnvironmentSource EaxProperties::source() const {
    audio::EnvironmentSource s;
    s.direct = whole(kSourceDirect);
    s.directHigh = whole(kSourceDirectHigh);
    s.room = whole(kSourceRoom);
    s.roomHigh = whole(kSourceRoomHigh);
    s.roomRolloff = real(kSourceRoomRolloff);
    s.obstruction = whole(kObstruction);
    s.obstructionLowRatio = real(kObstructionLowRatio);
    s.occlusion = whole(kOcclusion);
    s.occlusionLowRatio = real(kOcclusionLowRatio);
    s.occlusionRoomRatio = real(kOcclusionRoomRatio);
    s.outsideHigh = whole(kOutsideHigh);
    s.airAbsorption = real(kAirAbsorption);
    s.directHighAuto = _now[kSourceFlags] & kDirectHighAuto;
    s.roomAuto = _now[kSourceFlags] & kRoomAuto;
    s.roomHighAuto = _now[kSourceFlags] & kRoomHighAuto;
    return s;
}

} // namespace reluva::x86
