// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/disasm.h"

#include <cstdint>
#include <vector>

namespace reluva {
struct PeImage;
}

namespace reluva::x86 {

/** How many instructions of each set a program's code holds, and where (docs/common/x86/windows-needs.md). */
struct InstructionScan {
    /** One instruction set the code uses. */
    struct Use {
        InstructionSet set = InstructionSet::k386;
        uint32_t reached = 0;      // instructions found by following the code from where it's entered
        uint32_t swept = 0;        // found by decoding the code sections from end to end, reached or not
        uint32_t firstReached = 0; // the address (VA) of the first of each, 0 if none
        uint32_t firstSwept = 0;
    };
    std::vector<Use> uses; // in InstructionSet's order, only those found
    uint32_t reachedTotal = 0;
    uint32_t sweptTotal = 0;
    bool stopped = false; // the code was larger than the scan follows (kMostInstructions)

    static constexpr uint32_t kMostInstructions = 8'000'000;
};

/**
 * The instruction sets a 32-bit PE image's code uses: by following it from
 * its entry point, its exports and the code addresses its relocations name
 * (vtables, jump tables, function pointers), through every direct call and
 * jump; and by a sweep of its executable sections, which finds what is
 * reached only through pointers an image without relocations doesn't mark,
 * and also data in those sections taken for code.
 * @param file the image's file, as `pe` was parsed from
 */
InstructionScan scanInstructions(const PeImage &pe, const std::vector<uint8_t> &file);

/** Whether Reluva's processor runs a set's instructions (docs/common/x86/cpu.md). */
bool processorRuns(InstructionSet set);

} // namespace reluva::x86
