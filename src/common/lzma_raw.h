// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva {

/** LZMA as installers keep it: raw streams behind their properties, no .xz or .lzma header. */
enum class LzmaKind {
    kLzma1, ///< 5 bytes of properties (NSIS, Inno Setup)
    kLzma2, ///< 1 byte, the dictionary size (Inno Setup)
};

/** Where a raw LZMA stream ends. */
enum class LzmaEnd {
    /** At its end marker, which it must have; more than `limit` bytes out is an error. */
    kMarker,
    /**
     * Once `limit` bytes are out, at an end marker, or where the data
     * ends, whichever comes first, as for a reader that takes only what it
     * needs (Inno Setup's writes no end marker); the caller checks the size.
     */
    kLimit,
};

/** Decodes a raw LZMA stream, its properties first. */
Error decodeLzma(LzmaKind kind, const uint8_t *data, size_t size, size_t limit, LzmaEnd end, std::vector<uint8_t> &out);

} // namespace reluva
