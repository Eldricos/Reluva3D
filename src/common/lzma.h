// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva {

/**
 * Unpacks an LZMA stream that ends with a mark, not at a size known
 * before, as NSIS installers keep theirs: five bytes that say how it was
 * packed, then its data. See docs/common/lzma.md.
 * @param out What it holds. On an error, what came before it.
 * @return An error on damaged or cut-short data, or past `maxSize` bytes out.
 */
Error decompressLZMA(const uint8_t *data, size_t size, std::vector<uint8_t> &out, size_t maxSize);

} // namespace reluva
