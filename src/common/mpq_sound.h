// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/**
 * The two packings MPQ archives keep sounds in (docs/common/mpq.md), one
 * over the other. Each adds what it unpacks to `out`, `size` bytes at most,
 * and returns false on damaged or cut-short data.
 */
///@{
/** Adaptive Huffman coding: fails too for a set of starting weights that isn't known. */
bool unpackMpqHuffman(std::span<const uint8_t> data, size_t size, std::vector<uint8_t> &out);
/** ADPCM of 16-bit samples, written little-endian; `channels` is 1 or 2. */
bool unpackMpqAdpcm(std::span<const uint8_t> data, int channels, size_t size, std::vector<uint8_t> &out);
///@}

} // namespace reluva
