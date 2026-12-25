// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Finding a table in the program by the code that reads it.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reluva::testdrive {

/** In what's looked for, a byte that could be anything. */
constexpr int kAny = -1;

/** The next code in `image` like that, and what's after it is left there; empty if there's none. */
inline std::span<const uint8_t> nextCode(std::span<const uint8_t> &image, std::span<const int> like) {
    for (; image.size() >= like.size(); image = image.subspan(1)) {
        const std::span<const uint8_t> code = image.first(like.size());
        if (std::ranges::equal(code, like, [](uint8_t byte, int as) { return as == kAny || byte == as; })) {
            image = image.subspan(like.size());
            return code;
        }
    }
    return {};
}

} // namespace reluva::testdrive
