// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstddef>
#include <cstdint>

namespace reluva::hasbroclassic {

/** Whether `bytes` are what the program has at `at`, for a change to its code to be safe. */
template<size_t N>
bool isAt(const x86::Cpu &cpu, uint32_t at, const uint8_t (&bytes)[N]) {
    if (!cpu.valid(at, N))
        return false;
    for (uint32_t i = 0; i < N; ++i)
        if (cpu.read8(at + i) != bytes[i])
            return false;
    return true;
}

} // namespace reluva::hasbroclassic
