// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/** Whether it's a DOS program packed by LZEXE 0.91, by its header. */
bool isLzexe(std::span<const uint8_t> file);

/**
 * Unpacks the program in such a file (docs/common/lzexe.md).
 * @param image What DOS would have in memory once it's unpacked, from the
 *     program's first byte; without the places DOS changes as it loads one.
 * @return An error if it's something else, damaged, or larger than
 *     `maxSize` unpacked; `image` is then not to be used.
 */
Error unpackLzexe(std::span<const uint8_t> file, std::vector<uint8_t> &image, size_t maxSize = size_t(1) << 20);

} // namespace reluva
