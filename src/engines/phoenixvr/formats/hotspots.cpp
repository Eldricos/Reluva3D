// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/formats/hotspots.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>

namespace reluva::phoenixvr {

namespace {

float floatAt(const std::vector<uint8_t> &data, size_t at) {
    const uint32_t bits = readLE32(data.data() + at);
    float f = 0;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

} // namespace

bool HotSpot::contains(float yaw, float pitch) const {
    const bool inYaw = yaw0 <= yaw1 ? yaw >= yaw0 && yaw <= yaw1 : yaw >= yaw0 || yaw <= yaw1;
    return inYaw && pitch >= std::min(pitch0, pitch1) && pitch <= std::max(pitch0, pitch1);
}

Error parseHotSpots(const std::vector<uint8_t> &data, std::vector<HotSpot> &out) {
    out.clear();
    if (data.size() % 16)
        return Error::fail("a hot spot file is a whole number of 16-byte records");
    for (size_t at = 0; at < data.size(); at += 16)
        out.push_back({floatAt(data, at), floatAt(data, at + 4), floatAt(data, at + 8), floatAt(data, at + 12)});
    return Error::success();
}

} // namespace reluva::phoenixvr
