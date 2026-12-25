// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/ega.h"

namespace reluva::ega {

namespace {

constexpr uint8_t kBlue = 1;
constexpr uint8_t kGreen = 2;
constexpr uint8_t kRed = 4;
constexpr uint8_t kBright = 0x10;
constexpr uint8_t kDarkYellow = kRed | kGreen;

} // namespace

Color registerColor(uint8_t value) {
    constexpr int kOn = 0xaa;
    const int more = value & kBright ? 0x55 : 0;
    const auto level = [&](uint8_t bit) { return uint8_t((value & bit ? kOn : 0) + more); };
    Color color{level(kRed), level(kGreen), level(kBlue)};
    // The monitor itself makes this one brown.
    if ((value & (kBright | kRed | kGreen | kBlue)) == kDarkYellow)
        color.g /= 2;
    return color;
}

const std::array<Color, kColors> &standardColors() {
    static const std::array<Color, kColors> kStandard = [] {
        std::array<Color, kColors> colors;
        for (int i = 0; i < kColors; ++i)
            colors[size_t(i)] = registerColor(uint8_t(i < 8 ? i : kBright | (i - 8)));
        return colors;
    }();
    return kStandard;
}

std::vector<uint8_t> readPlanes(std::span<const uint8_t> data, size_t stride, size_t bytes, int planes) {
    const size_t before = size_t(planes - 1) * stride;
    if (planes < 1 || planes > 8 || data.size() < before || data.size() - before < bytes)
        return {};
    std::vector<uint8_t> pixels(bytes * 8);
    for (int plane = 0; plane < planes; ++plane) {
        const auto from = data.subspan(size_t(plane) * stride, bytes);
        for (size_t i = 0; i < pixels.size(); ++i)
            pixels[i] |= uint8_t((from[i / 8] >> (7 - i % 8) & 1) << plane);
    }
    return pixels;
}

} // namespace reluva::ega
