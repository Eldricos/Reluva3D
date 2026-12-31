// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/host/widescreen.h"

#include <bit>
#include <cstdint>
#include <utility>

namespace reluva::factor5 {

namespace {

constexpr int kNativeWidth = 640;
constexpr int kLines = 480;

/** A place in the program, what it holds, and what it's to hold. */
struct Change {
    uint32_t at;
    uint32_t bytes; // 1, 2 or 4
    uint32_t was;
    uint32_t now;
};

/** A mode flown in, in the program's table: its width and its height, and what follows is its number. */
struct Row {
    uint32_t at;
    int width;
    int height;
};
constexpr Row kRows[] = {{0x60355c, 640, 480}, {0x603568, 800, 600}, {0x603574, 1024, 768}};

Change number(uint32_t at, int was, int now) {
    return {at, 4, uint32_t(was), uint32_t(now)};
}

Change number(uint32_t at, float was, float now) {
    return {at, 4, std::bit_cast<uint32_t>(was), std::bit_cast<uint32_t>(now)};
}

int widerRow(const Row &row, int width) {
    return (width * row.height / kLines + 1) & ~1;
}

std::vector<Change> changes(int width) {
    const float shape = float(width) / float(kLines);
    const float across = 1 / shape;
    const int out = (width - kNativeWidth) / 2; // how far the edges move
    std::vector<Change> all;
    for (const Row &row : kRows)
        all.push_back(number(row.at, row.width, widerRow(row, width)));

    // The view's shape (0x56ec3c), and the corner of the landscape's (0x4d5543).
    all.push_back(number(0x56ec42, 4.0f / 3, shape));
    all.push_back(number(0x5c1544, -4.0f, -3 * shape));
    // The same turned over, for the sun's flare (0x4ceb01) and the crosshair (0x422ac6).
    all.push_back(number(0x5c14ec, 0.75f, across));
    all.push_back(number(0x5bf87c, 0.75f, across));
    // The crosshair's place on the screen, in pixels and in halves of it.
    all.push_back(number(0x5bf85c, float(kNativeWidth), float(width)));
    all.push_back(number(0x5bf884, 2.0f / kNativeWidth, 2 / float(width)));

    // The gauges' sizes and places scaled across as they are down: each
    // instruction's operand, the other scale's (0x47bbaa).
    all.push_back({0x47bc96, 1, 0xfc, 0xf8});
    all.push_back({0x47bcbe, 1, 0xfc, 0xf8});
    // Each gauge's place across, from the middle: the radar's ring and
    // face at the right, the craft, the lives and the weapon at the left.
    for (const auto &[at, x] : {std::pair{0x47a7dfu, 166}, {0x47a81au, 166}, {0x47a8b3u, 228}})
        all.push_back(number(at, x, x + out));
    for (const auto &[at, x] : {std::pair{0x47a9cau, -280},
                                {0x47aa11u, -282},
                                {0x47aa8du, -256},
                                {0x47aae2u, -254},
                                {0x47ab59u, -280},
                                {0x47ac2eu, -280}})
        all.push_back(number(at, x, x - out));
    // The weapon's count is placed anew at each frame, by the width alone.
    for (const auto &[at, x] : {std::pair{0x5c0578u, -254}, {0x5c0580u, -262}})
        all.push_back(number(at, float(x), float((x - out) * kNativeWidth) / float(width)));
    // The radar's map is in the view, 0.9 away: a pixel there is this much.
    constexpr float kMapPixels = 418.6f;
    all.push_back(number(0x47a95b, 0.55f, 0.55f + float(out) / kMapPixels));

    // The shade behind the menu in flight, a square's four corners (0x47c6e5).
    constexpr int kShade = 256;
    const int shade = kShade * width / kNativeWidth;
    for (const auto &[at, side] : {std::pair{0x47c6ecu, -1}, {0x47c710u, -1}, {0x47c734u, 1}, {0x47c740u, 1}})
        all.push_back({at, 2, uint16_t(side * kShade), uint16_t(side * shade)});
    return all;
}

uint32_t held(const x86::Cpu &cpu, const Change &c) {
    if (!cpu.valid(c.at, c.bytes))
        return ~c.was;
    return c.bytes == 4 ? cpu.read32(c.at) : c.bytes == 2 ? cpu.read16(c.at) : cpu.read8(c.at);
}

} // namespace

int wideWidth(std::string_view shape) {
    return shape == "16:9" ? 854 : shape == "16:10" ? 768 : shape == "21:9" ? 1120 : 0;
}

std::vector<x86::DirectX::Mode> widen(x86::Cpu &cpu, int width) {
    if (width < kNativeWidth || width % 2)
        return {};
    const std::vector<Change> all = changes(width);
    for (const Change &c : all)
        if (held(cpu, c) != c.was)
            return {};
    for (const Change &c : all) {
        if (c.bytes == 4)
            cpu.write32(c.at, c.now);
        else if (c.bytes == 2)
            cpu.write16(c.at, uint16_t(c.now));
        else
            cpu.write8(c.at, uint8_t(c.now));
    }
    std::vector<x86::DirectX::Mode> modes;
    for (const int bits : {16, 32})
        for (const Row &row : kRows)
            modes.push_back({widerRow(row, width), row.height, bits});
    return modes;
}

} // namespace reluva::factor5
