// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::xwing {

/** A picture's pixels as `.CBM` and `.ABP` files code them: a byte each, and which are drawn at all. */
struct CodedRows {
    std::vector<uint8_t> values;
    std::vector<bool> drawn;
};

/**
 * Decodes `h` coded rows of `w` pixels (docs/engines/xwing/games/xwa/formats/cbm.md).
 * @param used How many bytes they took.
 * @return False if a row isn't its width or its stated length.
 */
bool readCodedRows(const uint8_t *data, size_t size, int w, int h, CodedRows &out, size_t &used);

} // namespace reluva::xwing
