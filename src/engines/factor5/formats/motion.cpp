// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/motion.h"

#include "engines/factor5/formats/read.h"

#include <utility>

namespace reluva::factor5 {

namespace {

constexpr uint32_t kTurns = 4; // a part's flags: which of the two has a value for each key
constexpr uint32_t kMoves = 8;
constexpr float kPositionUnits = 256;
constexpr float kShareUnits = 4096; // times, turns and scales

Vector readVector(const uint8_t *p, float units) {
    return {float(readSigned16(p)) / units, float(readSigned16(p + 2)) / units, float(readSigned16(p + 4)) / units};
}

} // namespace

Error parseMotion(std::span<const uint8_t> data, Motion &out) {
    out = {};
    const Error damaged = Error::fail("The motion is damaged");
    if (data.size() < kMotionHeader || readLE32(data.data()) != 1 || readLE32(&data[12]) != kMotionHeader)
        return damaged;
    const size_t count = readLE16(&data[26]);
    if (!inside(data, kMotionHeader, count * kMotionPartSize))
        return damaged;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = &data[kMotionHeader + i * kMotionPartSize];
        const size_t keys = readLE32(p);
        const uint32_t flags = readLE32(p + 4);
        const size_t times = readLE32(p + 8);
        const size_t scale = readLE32(p + 16);
        const size_t turns = readLE32(p + 20);
        const size_t positions = readLE32(p + 24);
        const size_t turnCount = flags & kTurns ? keys : 1;
        const size_t positionCount = flags & kMoves ? keys : 1;
        if (!inside(data, times, uint64_t(keys) * 2) || !inside(data, scale, 6) ||
            !inside(data, turns, uint64_t(turnCount) * 8) || !inside(data, positions, uint64_t(positionCount) * 6))
            return damaged;
        Motion::Part part;
        for (size_t k = 0; k < keys; ++k)
            part.times.push_back(float(readLE16(&data[times + k * 2])) / kShareUnits);
        for (size_t k = 0; k < turnCount; ++k) {
            const uint8_t *q = &data[turns + k * 8];
            std::array<float, 4> turn{};
            for (size_t n = 0; n < 4; ++n)
                turn[n] = float(readSigned16(q + n * 2)) / kShareUnits;
            part.turns.push_back(turn);
        }
        for (size_t k = 0; k < positionCount; ++k)
            part.positions.push_back(readVector(&data[positions + k * 6], kPositionUnits));
        part.scale = readVector(&data[scale], kShareUnits);
        out.parts.push_back(std::move(part));
    }
    return Error::success();
}

} // namespace reluva::factor5
