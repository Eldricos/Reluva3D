// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva {

/**
 * A DOS program (the MZ format; docs/common/mz.md) as it is in memory when
 * it starts, already unpacked if Microsoft's EXEPACK packed it. A Windows
 * program is read as the DOS program in front of it.
 */
struct MzImage {
    /** A place in memory, its segment counted from where the program is loaded. */
    struct Address {
        uint16_t segment = 0;
        uint16_t offset = 0;
        /** Where it is in `memory`, or past its end. Segments wrap round at 1 MB, so 0xfff0 is 256 bytes below. */
        size_t position() const { return (size_t(segment) * 16 + offset) & 0xfffff; }
    };

    std::vector<uint8_t> memory;       // the program's bytes, as if loaded at segment 0
    std::vector<uint32_t> relocations; // where in `memory` a word is a segment, to add the one it's loaded at to
    Address start;
    Address stack;
    bool packed = false; // by EXEPACK, in the file
};

/** Reads a program from the bytes of its file. Fails if it's cut short, or packed in a way it can't unpack. */
Error parseMz(const std::vector<uint8_t> &file, MzImage &out);

} // namespace reluva
