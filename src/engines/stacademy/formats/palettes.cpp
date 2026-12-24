// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/palettes.h"

#include "common/bytes.h"

namespace reluva::stacademy {

Error readPalette(const uint8_t *data, size_t size, std::array<Color, 256> &out) {
    constexpr size_t kColors = 768;
    constexpr size_t kNearest = 32768; // an index for each 15-bit colour
    if (size < kColors + kNearest + 4 || readBE32(data + kColors + kNearest) != tagBE('C', 'W', 'E', 'N'))
        return Error::fail("not a palette");
    // 6 bits each, but for a white some have written as 255.
    const auto widen = [](uint8_t v) { return v > 63 ? uint8_t(255) : uint8_t(v << 2 | v >> 4); };
    for (size_t i = 0; i < 256; ++i)
        out[i] = {widen(data[i * 3]), widen(data[i * 3 + 1]), widen(data[i * 3 + 2])};
    return Error::success();
}

} // namespace reluva::stacademy
