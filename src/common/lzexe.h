// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// DOS programs packed by Fabrice Bellard's LZEXE, unpacked without running
// them, for the tables and text a game keeps in its program. See
// docs/common/lzexe.md.

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/** A real-mode address: `segment` counts 16-byte paragraphs from the start of the program. */
struct DosAddress {
    uint16_t segment = 0;
    uint16_t offset = 0;
};

/** A DOS program as it's loaded, before the segments in it are changed to where that is. */
struct DosProgram {
    std::vector<uint8_t> image;
    /** The words in `image` that hold a segment, to which DOS adds the one it loads the program at. */
    std::vector<DosAddress> relocations;
    DosAddress entry;
    DosAddress stack;
    uint16_t extraParagraphs = 0; ///< Memory it needs past its image, in paragraphs.
};

/** Whether it's a program packed by LZEXE 0.91, by its header. */
bool isLzexe(std::span<const uint8_t> file);

/**
 * Unpacks one.
 * @return An error if it's something else, damaged or cut short; `out` is
 *         then not to be used.
 */
Error unpackLzexe(std::span<const uint8_t> file, DosProgram &out);

/** The program as an MZ file, as disassemblers read it. */
std::vector<uint8_t> writeDosProgram(const DosProgram &program);

} // namespace reluva
