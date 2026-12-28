// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <bit>
#include <cstdint>

namespace reluva::x86::gl {

/** A command's word as the floating point number it is, and one made. */
///@{
inline float asFloat(uint32_t word) {
    return std::bit_cast<float>(word);
}
inline uint32_t wordOf(float value) {
    return std::bit_cast<uint32_t>(value);
}
///@}

/** Where line `i` of a grid (glMapGrid) is: its ends exactly. */
inline float gridAt(int i, int segments, float from, float to) {
    if (i == segments)
        return to;
    return from + float(i) * (to - from) / float(segments);
}

} // namespace reluva::x86::gl
