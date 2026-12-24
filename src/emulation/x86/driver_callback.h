// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/win32.h"

#include <cstdint>

namespace reluva::x86 {

/** How a program asked WINMM's wave and MIDI devices to tell it things: their open calls' last three arguments. */
struct DriverCallback {
    /** The flags that say what `target` is. */
    ///@{
    static constexpr uint32_t kMask = 0x70000;
    static constexpr uint32_t kWindow = 0x10000;
    static constexpr uint32_t kFunction = 0x30000;
    static constexpr uint32_t kEvent = 0x50000;
    ///@}

    uint32_t type = 0; // one of those; 0: nothing's told
    uint32_t target = 0;
    uint32_t instance = 0; // the program's own number, given to its function

    /** Whether it's one of those, with a target. */
    bool valid() const { return !type || (target && (type == kFunction || type == kWindow || type == kEvent)); }
    /** Tells the program; on one of the process's threads. */
    void call(Win32Process &process, Cpu &cpu, uint32_t device, uint32_t message, uint32_t parameter) const {
        if (type == kFunction) {
            uint32_t ignored = 0;
            if (Error error = cpu.call(target, {device, message, instance, parameter, 0}, ignored))
                cpu.abort(error.message);
        } else if (type == kWindow) {
            process.postMessage(target, message, device, parameter);
        } else if (type == kEvent) {
            process.setEvent(target);
        }
    }
};

} // namespace reluva::x86
