// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::x86 {

class Cpu;

/**
 * A DirectInput force feedback effect (IDirectInputEffect) as a program
 * sets it: DIEFFECT and its type-specific parameters, and whether it's
 * playing. Times are in microseconds, as DirectInput has them; levels in
 * its units, 10000 the most (DI_FFNOMINALMAX).
 */
struct DiEffect {
    /**
     * Its kind, from the first part of its GUID (GUID_ConstantForce...,
     * 13541C2x-8E33-11D0-9AD0-00A0C9A06E35).
     */
    enum Kind {
        kConstant,
        kRamp,
        kSquare,
        kSine,
        kTriangle,
        kSawUp,
        kSawDown,
        kSpring,
        kDamper,
        kInertia,
        kFriction,
        kCustom
    };
    /** The kind of an effect by its GUID's first part; false for one that isn't a kind above. */
    static bool kindOf(uint32_t guidData1, Kind &kind);
    Kind kind = kConstant;

    static constexpr uint32_t kInfinite = 0xffffffffu;
    uint32_t durationUs = kInfinite;
    uint32_t gain = 10000;
    uint32_t startDelayUs = 0;
    // Its axes: how many, and which of them are X and Y (-1: none); its direction
    // (DIEFF_CARTESIAN 0x10, POLAR 0x20 or SPHERICAL 0x40, and the values).
    uint32_t axisCount = 1;
    int xAxis = 0;
    int yAxis = -1;
    uint32_t coordinates = 0x10;
    int32_t direction[3] = {1, 0, 0};
    /**
     * The part of the push along X (-1..1) from its axes and direction,
     * the sign the side it comes from (+ from +X).
     */
    float alongX() const;
    /** The same along Y: + from behind, a stick pushed forward. */
    float alongY() const;
    bool envelope = false;
    uint32_t attackLevel = 0;
    uint32_t attackUs = 0;
    uint32_t fadeLevel = 0;
    uint32_t fadeUs = 0;
    // Constant: magnitude; ramp: start and end.
    int32_t magnitude = 0;
    int32_t rampEnd = 0;
    // Periodic: magnitude (in `magnitude`), offset and period.
    int32_t offset = 0;
    uint32_t periodUs = 0;
    /** A spring or damper's DICONDITION: its centre, and each side's stiffness and most force. */
    struct Condition {
        int32_t offset = 0;
        int32_t positiveCoefficient = 0;
        int32_t negativeCoefficient = 0;
        uint32_t positiveSaturation = 10000;
        uint32_t negativeSaturation = 10000;
        /** The two sides' coefficients' mean, 0..1. */
        float stiffness() const;
        /** The greater side's saturation, 0..1. */
        float saturation() const;
    };
    Condition conditionX;
    Condition conditionY;

    // Playing since startedMs, for `iterations` times its duration.
    bool playing = false;
    uint64_t startedMs = 0;
    uint32_t iterations = 1;

    /**
     * Reads what DIEFFECT at `at` gives, for the DIEP_ parts in `which`
     * (SetParameters' flags; CreateEffect sets all). `read32` reads the
     * program's memory.
     */
    void set(const std::function<uint32_t(uint32_t)> &read32, uint32_t at, uint32_t which);
    /**
     * Whether it plays at `nowMs`: started, past its delay and not past
     * its iterations.
     */
    bool active(uint64_t nowMs) const;
};

/**
 * What the effects playing add up to at `nowMs`, with the device's gain
 * (DIPROP_FFGAIN, 0..10000).
 */
GamepadForce sumForces(const std::vector<const DiEffect *> &effects, uint32_t deviceGain, uint64_t nowMs);
/** Writes a kind's DIEFFECTINFOA (292 bytes) at `at`; its type (DIEFT_). */
uint32_t writeEffectInfo(Cpu &c, uint32_t at, DiEffect::Kind kind);
/** Writes a kind's GUID, 16 bytes, at `at`. */
void writeEffectGuid(Cpu &c, uint32_t at, DiEffect::Kind kind);

} // namespace reluva::x86
