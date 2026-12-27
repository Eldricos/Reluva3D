// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <span>

namespace reluva::pc {

/**
 * The IBM PC's 256 characters, code page 437, in a cell 8 dots wide
 * (docs/common/pc/text-mode.md): GNU Unifont's letters and symbols
 * (third_party/unifont), with the box-drawing, shade and block
 * characters (B0h-DFh) drawn by Reluva, so their lines meet the next
 * cell's.
 * @param height 16, 14 or 8 rows.
 * @return 256 characters of `height` bytes, a byte a row, bit 7 the
 *         leftmost dot; empty for another height.
 */
std::span<const uint8_t> cp437Font(int height);

} // namespace reluva::pc
