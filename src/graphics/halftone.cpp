// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/halftone.h"

#include "graphics/system_palette.h"

namespace reluva {

namespace {

constexpr int kSteps = 6;
constexpr int kStep = 51; // 255 / 5
constexpr int kCube = kSteps * kSteps * kSteps;

struct Halftone {
    std::array<uint32_t, 256> colors{};
    std::array<uint8_t, kCube> slots{}; // red + green * 6 + blue * 36
};

Halftone build() {
    Halftone h;
    const std::array<uint32_t, 20> &windows = windowsColors();
    for (size_t i = 0; i < 10; ++i) {
        h.colors[i] = windows[i];
        h.colors[246 + i] = windows[10 + i];
    }
    const auto windowsSlot = [&](uint32_t color) {
        for (int i = 0; i < 256; i += i == 9 ? 237 : 1)
            if (h.colors[size_t(i)] == color)
                return i;
        return -1;
    };
    // The cube's colours come in pairs of opposites, i and 215 - i; those
    // that are Windows' too, its corners, are there already.
    int next = 10;
    const auto addPair = [&](uint32_t color) {
        h.colors[size_t(next)] = color;
        h.colors[size_t(255 - next)] = ~color & 0xffffff;
        return next++;
    };
    for (int i = 0; i < kCube / 2; ++i) {
        const auto color = uint32_t(i % kSteps * kStep | i / kSteps % kSteps * kStep << 8 | i / 36 * kStep << 16);
        const int there = windowsSlot(color);
        const int slot = there >= 0 ? there : addPair(color);
        h.slots[size_t(i)] = uint8_t(slot);
        h.slots[size_t(kCube - 1 - i)] = uint8_t(there >= 0 ? windowsSlot(~color & 0xffffff) : 255 - slot);
    }
    // The 28 slots left: greys between black and white.
    for (int i = 1; next < 128; ++i)
        addPair(uint32_t((i * 255 + 14) / 29) * 0x010101);
    return h;
}

const Halftone &halftone() {
    static const Halftone kHalftone = build();
    return kHalftone;
}

// How many of n * n places in an ordered dither come before this one.
int dispersed(int x, int y, int bits) {
    // Each halving of the square visits its quarters corner to corner.
    int order = 0;
    for (int bit = 0; bit < bits; ++bit) {
        const int right = x >> bit & 1;
        const int down = y >> bit & 1;
        order = order * 4 + ((right ^ down) * 2 + down);
    }
    return order;
}

} // namespace

const std::array<uint32_t, 256> &halftonePalette() {
    return halftone().colors;
}

uint8_t halftoneSlot(int red, int green, int blue) {
    return halftone().slots[size_t(red + green * kSteps + blue * kSteps * kSteps)];
}

std::array<uint8_t, 64> halftonePattern(uint32_t color, HalftoneDither dither) {
    // A dot that grows from the middle out.
    static constexpr std::array<uint8_t, 16> kClustered = {12, 5, 6, 13, 4, 0, 1, 7, 11, 3, 2, 8, 15, 10, 9, 14};
    std::array<uint8_t, 64> pattern{};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            int order = 0;
            int places = 16;
            if (dither == HalftoneDither::kClustered4x4) {
                order = kClustered[size_t((y & 3) * 4 + (x & 3))];
            } else if (dither == HalftoneDither::kDispersed4x4) {
                order = dispersed(x, y, 2);
            } else {
                order = dispersed(x, y, 3);
                places = 64;
            }
            // The step below, or above in as many places as it's on its way there.
            const auto step = [&](uint32_t value) {
                const int v = int(value & 0xff);
                return v / kStep + (v % kStep * places * 2 > (order * 2 + 1) * kStep ? 1 : 0);
            };
            pattern[size_t(y * 8 + x)] = halftoneSlot(step(color), step(color >> 8), step(color >> 16));
        }
    return pattern;
}

} // namespace reluva
