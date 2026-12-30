// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/formats/text.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::surfacethunder {

Error parseText(const std::vector<uint8_t> &bytes, TextFile &out) {
    out.lines.clear();
    if (bytes.size() < 12)
        return Error::fail("too short for a .mgText file");
    // What follows the size is what the game reads in (0x441830): the
    // offsets below count from there.
    const uint32_t size = readLE32(bytes.data());
    if (size > bytes.size() - 4)
        return Error::fail("cut short: it says " + std::to_string(size) + " bytes follow");
    const uint8_t *data = bytes.data() + 4;
    const uint32_t count = readLE32(data);
    const uint32_t table = readLE32(data + 4);
    if (table > size || count > (size - table) / 8)
        return Error::fail("its table runs past its end");
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t id = readLE32(data + table + 8 * i);
        const uint32_t at = readLE32(data + table + 8 * i + 4);
        const uint8_t *end = at < size ? std::find(data + at, data + size, 0) : data + size;
        if (end == data + size)
            return Error::fail("line " + std::to_string(id) + " runs past the end");
        out.lines.emplace_back(id, std::string(data + at, end));
    }
    return Error::success();
}

} // namespace reluva::surfacethunder
