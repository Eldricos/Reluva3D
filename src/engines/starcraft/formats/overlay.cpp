// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/overlay.h"

#include "common/bytes.h"

namespace reluva::starcraft {

Error Overlay::open(std::span<const uint8_t> data) {
    frames.clear();
    if (data.size() < 8)
        return Error::fail("it's cut short");
    const uint64_t count = readLE32(data.data());
    const uint64_t places = readLE32(&data[4]);
    if (8 + count * 4 > data.size())
        return Error::fail("its list of frames is cut short");
    for (size_t i = 0; i < count; ++i) {
        const uint32_t at = readLE32(&data[8 + i * 4]);
        if (at + places * 2 > data.size())
            return Error::fail("a frame is cut short");
        std::vector<Point> &frame = frames.emplace_back();
        for (size_t j = 0; j < places; ++j)
            frame.push_back({int8_t(data[at + j * 2]), int8_t(data[at + j * 2 + 1])});
    }
    return Error::success();
}

} // namespace reluva::starcraft
