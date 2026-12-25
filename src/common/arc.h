// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The ways the ARC archiver of 1985 packed a file, which games' own files
// used too. See docs/common/arc.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/** ARC's numbers for its methods, of which Reluva has these. */
enum class ArcMethod : uint8_t {
    kSqueezed = 4, ///< Runs, then Huffman codes.
    kCrunched = 8, ///< Runs, then LZW with codes of 9 to 12 bits.
};

/**
 * Unpacks what a method packed.
 * @param size How large it is unpacked, which the packed bytes don't say.
 * @return An error if they're damaged or end before then; `out` is then not
 *         to be used.
 */
Error unpackArc(ArcMethod method, std::span<const uint8_t> packed, size_t size, std::vector<uint8_t> &out);

/** The checksum ARC keeps of a file unpacked: CRC-16, polynomial 0xa001, from 0. */
uint16_t arcCrc(std::span<const uint8_t> bytes);

} // namespace reluva
