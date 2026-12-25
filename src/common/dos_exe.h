// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// DOS programs (.EXE files in the MZ format), those packed by Microsoft's
// EXEPACK unpacked. See docs/common/dos-exe.md.

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/** A DOS program as DOS loads it. */
struct DosProgram {
    /** A place in it. Segments, of 16 bytes, count from the image's start. */
    struct Address {
        uint16_t segment = 0;
        uint16_t offset = 0;
        /** Where that is in the image. */
        uint32_t place() const { return uint32_t(segment) * 16 + offset; }
        /** Equal when both parts are, not when they merely lead to one place. */
        bool operator==(const Address &) const = default;
    };
    std::vector<uint8_t> image;
    std::vector<Address> relocations; ///< The words that hold a segment, all in the image.
    Address entry;
    Address stack;
    bool packed = false; ///< Whether EXEPACK's packing was undone.
};

/**
 * Reads a program; what follows it in the file is left out.
 * @return An error if it isn't one, is damaged or is cut short; `out` is
 *         then not to be used.
 */
Error readDosProgram(std::span<const uint8_t> file, DosProgram &out);

} // namespace reluva
