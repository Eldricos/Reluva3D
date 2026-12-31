// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/com.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <vector>

namespace reluva::x86 {

struct DiEffect;

/** What the force feedback of a DirectInput device asks of it. */
class ForceDevice {
public:
    virtual ~ForceDevice() = default;
    /** The force axis (0 for X, 1 for Y) a program names by a DIPH_ `how`, or -1. */
    virtual int forceAxis(uint32_t object, uint32_t how) const = 0;
    /** How a program would name a force axis by a DIPH_ `how`; nothing if its data format hasn't it. */
    virtual std::optional<uint32_t> forceAxisName(int axis, uint32_t how) const = 0;
    /** Whether the program holds the device exclusively, as playing an effect takes. */
    virtual bool holdsForces() const = 0;
};

/**
 * The force feedback of one controller, as DirectInput 5 to 8 give it: its
 * effect objects (IDirectInputEffect), the device's own calls and
 * properties for them, and what those playing add up to. Any thread may
 * call sum(); the rest is for the program's.
 */
class ForceFeedback {
public:
    /** Both have to outlive it. */
    ForceFeedback(Win32Process &process, ComHost &com);
    ~ForceFeedback();

    /** Runs a device's method `m` if it's one of force feedback's. `wide`: its strings in 16-bit characters. */
    std::optional<uint32_t> invoke(std::string_view m, Cpu &c, const std::shared_ptr<ForceDevice> &device, bool wide);
    /** Gets or sets a device's property `which` at `p` (DIPROPDWORD) if it's one of force feedback's. */
    std::optional<uint32_t> property(Cpu &c, bool set, uint32_t which, uint32_t p);
    /** Tells it whether the program has the device; the effects stop when it lets go. */
    void setAcquired(bool acquired);
    /** What the effects playing add up to now (sumForces). */
    GamepadForce sum(bool anyDirection) const;

private:
    class Effect;
    uint32_t create(Cpu &c, const std::shared_ptr<ForceDevice> &device);
    uint32_t list(Cpu &c, bool wide);
    uint32_t listCreated(Cpu &c);
    uint32_t command(uint32_t flags);
    void stopAll();

    Win32Process &_process;
    ComHost &_com;
    ComInterface _interface;   // IDirectInputEffect, defined with the first effect
    mutable std::mutex _mutex; // guards what follows, the effects' contents too
    std::vector<std::weak_ptr<DiEffect>> _effects;
    uint32_t _gain = 10000; // DIPROP_FFGAIN
    bool _autoCentre = true;
    bool _acquired = false;
    bool _paused = false;
    bool _actuatorsOff = false;
};

} // namespace reluva::x86
