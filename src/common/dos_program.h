// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva {

/**
 * A DOS program (an MZ file; docs/common/dos-programs.md) as DOS has it in
 * memory, were it loaded at segment 0: offsets are from the image's start.
 */
struct DosProgram {
    std::vector<uint8_t> image;        // what the file holds of it: it may ask for more memory after
    std::vector<uint32_t> relocations; // where the image holds a segment, for DOS to add the one it's loaded at
    uint16_t codeSegment = 0;          // where it starts
    uint16_t codeOffset = 0;
    uint16_t stackSegment = 0;
    uint16_t stackOffset = 0;
    bool packed = false; // whether the file was, by EXEPACK: the rest is as unpacked
};

/**
 * Reads a program, and unpacks it if it was packed by Microsoft's EXEPACK.
 * Fails if it isn't an MZ file, or it's cut short or damaged.
 */
Error readDosProgram(const std::vector<uint8_t> &file, DosProgram &out);

} // namespace reluva
