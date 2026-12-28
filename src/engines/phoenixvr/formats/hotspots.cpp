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

constexpr float kPi = 3.14159265f;

// The lesser and the greater, or, more than π apart, the greater to the lesser past 2π (0x44a690).
void span(float a, float b, float &from, float &to) {
    from = std::min(a, b);
    to = std::max(a, b);
    if (to - from > kPi) {
        const float lesser = from;
        from = to;
        to = lesser + 2 * kPi;
    }
}

bool within(float v, float a, float b) {
    float from = 0;
    float to = 0;
    span(a, b, from, to);
    return (v >= from && v <= to) || (v + 2 * kPi >= from && v + 2 * kPi <= to);
}

} // namespace

bool HotSpot::contains(float yaw, float pitch) const {
    return within(yaw, yaw0, yaw1) && within(pitch, pitch0, pitch1);
}

void HotSpot::yawSpan(float &from, float &to) const {
    span(yaw0, yaw1, from, to);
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
