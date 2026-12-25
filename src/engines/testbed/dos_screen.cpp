// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testbed/dos_screen.h"

#include "graphics/cga.h"
#include "graphics/pc_font.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace reluva::testbed {

namespace {

constexpr uint8_t kGreen = 10;
constexpr uint8_t kRed = 12;
constexpr uint8_t kYellow = 14;
constexpr uint8_t kWhite = 15;

// Pixels at 4:3 are a fifth taller than they're wide, so a round circle
// has a fifth more of them across than down.
void drawCircle(Surface &screen, int centerX, int centerY, int down, uint8_t color) {
    const int across = down * 6 / 5;
    const auto inside = [&](int x, int y) {
        return x * x * down * down + y * y * across * across <= across * across * down * down;
    };
    for (int y = -down; y <= down; ++y)
        for (int x = -across; x <= across; ++x)
            if (inside(x, y) && !(inside(x - 2, y) && inside(x + 2, y) && inside(x, y - 2) && inside(x, y + 2)))
                screen.row(centerY + y)[centerX + x] = color;
}

} // namespace

void drawDosScreen(Surface &screen) {
    std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(0));
    pc_font::draw(screen, 8, 8, "320x200 AT 4:3", kYellow);
    pc_font::draw(screen, 8, 20, "Space: the PC's speaker", kGreen);
    pc_font::draw(screen, 8, 30, "D: back", kGreen);

    constexpr int kBarWidth = 18;
    constexpr int kBarsX = 16;
    for (int color = 0; color < 16; ++color) {
        const int left = kBarsX + color * kBarWidth;
        for (int y = 50; y < 74; ++y)
            std::fill_n(screen.row(y) + left, kBarWidth, uint8_t(color));
        pc_font::draw(screen, left + 5, 78, std::string(1, "0123456789ABCDEF"[color]), kWhite);
    }

    constexpr int kInRow = 19;
    for (int c = ' '; c <= '~'; ++c) {
        const int place = c - ' ';
        pc_font::draw(screen, 8 + place % kInRow * 8, 104 + place / kInRow * 12, std::string(1, char(c)), kWhite);
    }
    pc_font::draw(screen, 8, 180, "The quick brown fox", kYellow);
    drawCircle(screen, 250, 140, 45, kRed);
    pc_font::draw(screen, 230, 136, "Round", kRed);
}

std::vector<audio::PCSpeaker::Note> dosTune() {
    using audio::PCSpeaker;
    constexpr uint32_t kHertz[] = {262, 294, 330, 349, 392, 440, 494, 523, 494, 440, 392, 349, 330, 294, 262};
    std::vector<PCSpeaker::Note> notes;
    for (const uint32_t hertz : kHertz) {
        notes.push_back({uint16_t(PCSpeaker::kClock / hertz), PCSpeaker::kClock / 6});
        notes.push_back({0, PCSpeaker::kClock / 50});
    }
    return notes;
}

} // namespace reluva::testbed
