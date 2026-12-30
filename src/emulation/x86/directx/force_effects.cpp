// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/force_effects.h"

#include "common/maths.h"
#include "emulation/x86/cpu.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86 {

namespace {

constexpr double kMax = 10000; // DI_FFNOMINALMAX
constexpr double kPi = 3.14159265358979;

// DIEFFECT's parts (SetParameters' DIEP_ flags) and its fields' offsets.
constexpr uint32_t kDuration = 0x1;
constexpr uint32_t kGain = 0x4;
constexpr uint32_t kAxes = 0x20;
constexpr uint32_t kDirection = 0x40;
constexpr uint32_t kEnvelope = 0x80;
constexpr uint32_t kTypeSpecific = 0x100;
constexpr uint32_t kStartDelay = 0x200;
constexpr uint32_t kFirstKind = 0x13541c20; // GUID_ConstantForce's first part; the other kinds' follow

} // namespace

bool DiEffect::kindOf(uint32_t guidData1, Kind &kind) {
    if (guidData1 < kFirstKind || guidData1 > kFirstKind + kCustom)
        return false;
    kind = Kind(guidData1 - kFirstKind);
    return true;
}

void DiEffect::set(const std::function<uint32_t(uint32_t)> &read32, uint32_t at, uint32_t which) {
    const uint32_t size = read32(at);
    const uint32_t flags = read32(at + 4);
    if (which & kDuration)
        durationUs = read32(at + 8);
    if (which & kGain)
        gain = std::min<uint32_t>(read32(at + 16), 10000);
    if (which & kAxes) {
        // rgdwAxes: by offset in the data format (DIEFF_OBJECTOFFSETS, 2),
        // X's 0 and Y's 4; or by object ID (DIEFF_OBJECTIDS, 1), X's
        // instance 0 of an axis and Y's 1.
        axisCount = std::clamp<uint32_t>(read32(at + 28), 0, 3);
        xAxis = yAxis = -1;
        const uint32_t axes = read32(at + 32);
        for (uint32_t i = 0; axes && i < axisCount; ++i) {
            const uint32_t a = read32(axes + 4 * i);
            const uint32_t axis = (flags & 2) ? a / 4 : (a & 3) ? a >> 8 & 0xffff : 2;
            if (axis == 0 && xAxis < 0)
                xAxis = int(i);
            else if (axis == 1 && yAxis < 0)
                yAxis = int(i);
        }
    }
    if (which & kDirection) {
        coordinates = flags & 0x70;
        const uint32_t values = read32(at + 36);
        const uint32_t n = coordinates == 0x10 ? axisCount : axisCount - 1;
        for (uint32_t i = 0; i < 3; ++i)
            direction[i] = values && i < n ? int32_t(read32(values + 4 * i)) : 0;
    }
    if (which & kEnvelope) {
        const uint32_t e = read32(at + 40);
        envelope = e != 0;
        if (e) {
            attackLevel = read32(e + 4);
            attackUs = read32(e + 8);
            fadeLevel = read32(e + 12);
            fadeUs = read32(e + 16);
        }
    }
    if (which & kStartDelay && size >= 56)
        startDelayUs = read32(at + 52);
    const uint32_t bytes = read32(at + 44);
    const uint32_t p = read32(at + 48);
    if (!(which & kTypeSpecific) || !p || !bytes)
        return;
    switch (kind) {
    case kConstant: // DICONSTANTFORCE
        magnitude = int32_t(read32(p));
        break;
    case kRamp: // DIRAMPFORCE
        magnitude = int32_t(read32(p));
        rampEnd = int32_t(read32(p + 4));
        break;
    case kSquare:
    case kSine:
    case kTriangle:
    case kSawUp:
    case kSawDown: // DIPERIODIC
        magnitude = int32_t(std::min<uint32_t>(read32(p), 10000));
        offset = int32_t(read32(p + 4));
        periodUs = read32(p + 12);
        break;
    case kSpring:
    case kDamper:
    case kInertia:
    case kFriction: { // DICONDITION, one for each axis or one for all
        auto read = [&](int axis) {
            const uint32_t own = 24 * uint32_t(std::max(axis, 0));
            const uint32_t c = p + (bytes >= own + 24 ? own : 0);
            return Condition{int32_t(read32(c)), int32_t(read32(c + 4)), int32_t(read32(c + 8)), read32(c + 12),
                             read32(c + 16)};
        };
        conditionX = read(xAxis);
        conditionY = read(yAxis);
        break;
    }
    case kCustom:
        break;
    }
}

float DiEffect::Condition::stiffness() const {
    return float((std::abs(positiveCoefficient) + std::abs(negativeCoefficient)) / 2.0 / kMax);
}

float DiEffect::Condition::saturation() const {
    return float(std::min<uint32_t>(std::max(positiveSaturation, negativeSaturation), 10000) / kMax);
}

float DiEffect::alongX() const {
    if (xAxis < 0)
        return 0;
    if (axisCount <= 1)
        return direction[0] < 0 ? -1.0f : 1.0f;
    if (coordinates == 0x20) // polar: hundredths of a degree clockwise from north (-Y), east +X
        return float(maths::sin(direction[0] / 18000.0 * kPi));
    if (coordinates == 0x40) // spherical: from +X towards +Y
        return float(maths::cos(direction[0] / 18000.0 * kPi));
    double norm = 0;
    for (uint32_t i = 0; i < axisCount; ++i)
        norm += double(direction[i]) * direction[i];
    return norm > 0 ? float(direction[xAxis] / std::sqrt(norm)) : 0.0f;
}

float DiEffect::alongY() const {
    if (yAxis < 0)
        return 0;
    if (axisCount <= 1)
        return direction[0] < 0 ? -1.0f : 1.0f;
    if (coordinates == 0x20)
        return float(-maths::cos(direction[0] / 18000.0 * kPi));
    if (coordinates == 0x40)
        return float(maths::sin(direction[0] / 18000.0 * kPi));
    double norm = 0;
    for (uint32_t i = 0; i < axisCount; ++i)
        norm += double(direction[i]) * direction[i];
    return norm > 0 ? float(direction[yAxis] / std::sqrt(norm)) : 0.0f;
}

bool DiEffect::active(uint64_t nowMs) const {
    const uint64_t from = startedMs + startDelayUs / 1000;
    if (!playing || nowMs < from)
        return false;
    if (durationUs == kInfinite || iterations == kInfinite)
        return true;
    return (nowMs - from) * 1000 < uint64_t(durationUs) * iterations;
}

GamepadForce sumForces(const std::vector<const DiEffect *> &effects, uint32_t deviceGain, uint64_t nowMs) {
    GamepadForce f;
    float strongestVibration = 0;
    float strongestSpring = 0;
    float strongestSpringY = 0;
    for (const DiEffect *e : effects) {
        if (!e || !e->active(nowMs))
            continue;
        const double g = e->gain / kMax * std::min<uint32_t>(deviceGain, 10000) / kMax;
        // Where it is in its iteration, for ramps and envelopes.
        const uint64_t elapsedUs =
            (nowMs - e->startedMs) * 1000 - std::min<uint64_t>(e->startDelayUs, (nowMs - e->startedMs) * 1000);
        const bool finite = e->durationUs != DiEffect::kInfinite && e->durationUs > 0;
        const double t = finite ? double(elapsedUs % e->durationUs) : double(elapsedUs);
        // A level through its envelope: from the attack level to the
        // effect's, and on to the fade level at the end.
        auto shaped = [&](double level) {
            if (!e->envelope)
                return level;
            double size = std::fabs(level);
            if (e->attackUs && t < e->attackUs)
                size = e->attackLevel + (size - e->attackLevel) * t / e->attackUs;
            else if (finite && e->fadeUs && t > double(e->durationUs) - e->fadeUs)
                size += (e->fadeLevel - size) * (t - (double(e->durationUs) - e->fadeUs)) / e->fadeUs;
            return std::copysign(size, level);
        };
        const float x = e->alongX();
        const float y = e->alongY();
        switch (e->kind) {
        case DiEffect::kConstant:
            f.constant += float(shaped(e->magnitude) / kMax * g * x);
            f.constantY += float(shaped(e->magnitude) / kMax * g * y);
            break;
        case DiEffect::kRamp: {
            const double level = finite ? e->magnitude + (e->rampEnd - e->magnitude) * t / e->durationUs : e->magnitude;
            f.constant += float(shaped(level) / kMax * g * x);
            f.constantY += float(shaped(level) / kMax * g * y);
            break;
        }
        case DiEffect::kSquare:
        case DiEffect::kSine:
        case DiEffect::kTriangle:
        case DiEffect::kSawUp:
        case DiEffect::kSawDown: {
            f.constant += float(e->offset / kMax * g * x);
            f.constantY += float(e->offset / kMax * g * y);
            const float size = float(std::fabs(shaped(e->magnitude)) / kMax * g);
            f.vibration += size * std::fabs(x);
            f.vibrationY += size * std::fabs(y);
            const float felt = size * std::max(std::fabs(x), std::fabs(y));
            if (felt > strongestVibration) {
                strongestVibration = felt;
                f.vibrationPeriodMs = std::max<uint32_t>(e->periodUs / 1000, 1);
                f.vibrationSquare = e->kind == DiEffect::kSquare;
            }
            break;
        }
        case DiEffect::kSpring: {
            auto add = [&](const DiEffect::Condition &c, float &spring, float &centre, float &saturation,
                           float &strongest) {
                const float stiffness = float(c.stiffness() * g);
                spring += stiffness;
                if (stiffness > strongest) {
                    strongest = stiffness;
                    centre = float(std::clamp(c.offset / kMax, -1.0, 1.0));
                    saturation = c.saturation();
                }
            };
            if (e->xAxis >= 0)
                add(e->conditionX, f.spring, f.springCentre, f.springSaturation, strongestSpring);
            if (e->yAxis >= 0)
                add(e->conditionY, f.springY, f.springCentreY, f.springSaturationY, strongestSpringY);
            break;
        }
        case DiEffect::kDamper:
        case DiEffect::kInertia:
        case DiEffect::kFriction:
            // All taken as a damper: each resists being moved.
            if (e->xAxis >= 0)
                f.damper += float(e->conditionX.stiffness() * g);
            if (e->yAxis >= 0)
                f.damperY += float(e->conditionY.stiffness() * g);
            break;
        case DiEffect::kCustom:
            break;
        }
    }
    f.constant = std::clamp(f.constant, -1.0f, 1.0f);
    f.constantY = std::clamp(f.constantY, -1.0f, 1.0f);
    f.spring = std::min(f.spring, 1.0f);
    f.damper = std::min(f.damper, 1.0f);
    f.springY = std::min(f.springY, 1.0f);
    f.damperY = std::min(f.damperY, 1.0f);
    f.vibration = std::min(f.vibration, 1.0f);
    f.vibrationY = std::min(f.vibrationY, 1.0f);
    if (f.vibration <= 0 && f.vibrationY <= 0)
        f.vibrationPeriodMs = 0, f.vibrationSquare = false;
    if (f.spring <= 0)
        f.springCentre = 0, f.springSaturation = 1;
    if (f.springY <= 0)
        f.springCentreY = 0, f.springSaturationY = 1;
    return f;
}

void writeEffectGuid(Cpu &c, uint32_t at, DiEffect::Kind kind) {
    c.write32(at, kFirstKind + uint32_t(kind));
    c.write16(at + 4, 0x8e33);
    c.write16(at + 6, 0x11d0);
    const uint8_t rest[8] = {0x9a, 0xd0, 0x00, 0xa0, 0xc9, 0xa0, 0x6e, 0x35};
    for (uint32_t i = 0; i < 8; ++i)
        c.write8(at + 8 + i, rest[i]);
}

uint32_t writeEffectInfo(Cpu &c, uint32_t at, DiEffect::Kind kind) {
    static const char *const kNames[] = {"Constant Force", "Ramp Force", "Square", "Sine",    "Triangle", "Sawtooth Up",
                                         "Sawtooth Down",  "Spring",     "Damper", "Inertia", "Friction", "Custom"};
    // DIEFT_CONSTANTFORCE 1, RAMPFORCE 2, PERIODIC 3, CONDITION 4; with
    // envelopes (DIEFT_FFATTACK, FFFADE) or both coefficients and
    // saturations (DIEFT_POSNEGCOEFFICIENTS, POSNEGSATURATION, SATURATION),
    // and a start delay (DIEFT_STARTDELAY).
    const uint32_t type = kind == DiEffect::kConstant ? 1 | 0x600
                          : kind == DiEffect::kRamp   ? 2 | 0x600
                          : kind < DiEffect::kSpring  ? 3 | 0x600
                                                      : 4 | 0x3800;
    for (uint32_t o = 0; o < 292; o += 4)
        c.write32(at + o, 0);
    c.write32(at, 292);
    writeEffectGuid(c, at + 4, kind);
    c.write32(at + 20, type | 0x8000);
    c.write32(at + 24, 0x3ff); // DIEP_ALLPARAMS, set when made...
    c.write32(at + 28, 0x3ff); // ... and while it plays
    c.writeString(at + 32, kNames[kind], 260);
    return type;
}

} // namespace reluva::x86
