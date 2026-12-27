// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::dos {

/**
 * A real-mode program as DOS loads it, from an MZ file or a COM file
 * (docs/common/dos/real-mode.md#loading).
 */
struct RealProgram {
    /** A segment word to relocate, at a segment and offset from the image's start. */
    struct Relocation {
        uint16_t offset = 0;
        uint16_t segment = 0;
    };
    bool com = false;
    /** The load module: an MZ's after its header, to the size its header gives; a COM file whole. */
    std::vector<uint8_t> image;
    std::vector<Relocation> relocations;
    /** The paragraphs it needs after its image at least, and asks for at most (an MZ's; FFFFh, all). */
    uint16_t minimum = 0;
    uint16_t maximum = 0xffff;
    /** Its stack and start, from the image's segment (an MZ's). */
    uint16_t ss = 0;
    uint16_t sp = 0;
    uint16_t cs = 0;
    uint16_t ip = 0;

    /** The image's paragraphs, rounded up. */
    uint32_t paragraphs() const { return uint32_t((image.size() + 15) / 16); }
    /** Puts the image at `segment` in `memory`, its segment words plus `relocateBy`; false if it doesn't fit. */
    bool place(std::span<uint8_t> memory, uint16_t segment, uint16_t relocateBy) const;
};

/**
 * Reads a program: an MZ by its mark ("MZ" or "ZM"), else a COM file of
 * at most FF00h bytes, which fits a segment above its PSP.
 */
Error readRealProgram(std::span<const uint8_t> file, RealProgram &program);

} // namespace reluva::dos
