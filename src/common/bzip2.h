// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva {

/**
 * Decodes one bzip2 stream as NSIS installers keep it (their own bzlib,
 * NSIS 2 and 3): the usual blocks, Huffman-coded move-to-front runs of a
 * Burrows-Wheeler transform, but no stream header, a single 0x31 byte to
 * start each block in place of its 48-bit magic, no block or stream CRC,
 * no randomised flag, and a single 0x17 byte to end the stream.
 * @param consumed The bytes of `data` it took, to the end of the byte its
 *        last bit is in.
 * @return An error on damaged data, or past `maxSize` bytes out.
 */
Error decodeNsisBzip2(const uint8_t *data, size_t size, std::vector<uint8_t> &out, size_t &consumed, size_t maxSize);

/**
 * Decodes one bzip2 stream as bzip2 itself writes it (as Inno Setup keeps
 * its files): "BZh" and the block size, each block after its 48-bit magic
 * and CRC, the stream's own CRC at its end. Each CRC is checked.
 * A block marked randomised (bzip2 before 0.9.5) is refused as damaged.
 * @return An error on damaged data, or past `maxSize` bytes out.
 */
Error decodeBzip2(const uint8_t *data, size_t size, std::vector<uint8_t> &out, size_t maxSize);

} // namespace reluva
