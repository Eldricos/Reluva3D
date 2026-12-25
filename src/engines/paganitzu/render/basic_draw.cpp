// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/render/basic_draw.h"

#include <algorithm>
#include <cstdint>

namespace reluva::paganitzu {

namespace {

constexpr uint8_t kWhite = 15;

/** The colours of Part 2's amulets and Part 3's balls, as their drawings for CGA have them. */
uint8_t cgaOf(int color) {
    switch (color) {
    case 4:
    case 12:
        return 2;
    case 6:
        return 3;
    default:
        return 1;
    }
}

Point directionOf(char command) {
    switch (command) {
    case 'U':
        return {0, -1};
    case 'D':
        return {0, 1};
    case 'L':
        return {-1, 0};
    case 'R':
        return {1, 0};
    case 'E':
        return {1, -1};
    case 'F':
        return {1, 1};
    case 'G':
        return {-1, 1};
    case 'H':
        return {-1, -1};
    default:
        return {0, 0};
    }
}

} // namespace

void basicDraw(Surface &screen, std::string_view commands, Point at, Display display) {
    constexpr int kFarthest = 999;
    uint8_t color = kWhite;
    bool isBlank = false;
    bool comesBack = false;
    while (!commands.empty()) {
        const char command = commands.front();
        commands.remove_prefix(1);
        bool hasNumber = false;
        const auto readNumber = [&] {
            int read = 0;
            for (; !commands.empty() && commands.front() >= '0' && commands.front() <= '9'; commands.remove_prefix(1)) {
                read = std::min(read * 10 + (commands.front() - '0'), kFarthest);
                hasNumber = true;
            }
            return read;
        };
        const int number = readNumber();
        if (command == 'C') {
            color = display == Display::kCga ? cgaOf(number) : uint8_t(number);
        } else if (command == 'B') {
            isBlank = true;
        } else if (command == 'M') { // only after a B: no line is drawn to it
            if (!commands.empty())
                commands.remove_prefix(1); // the comma
            at = {number, readNumber()};
            isBlank = false;
        } else if (command == 'N') {
            comesBack = true;
        } else if (const Point way = directionOf(command); way.x || way.y) {
            const int steps = hasNumber ? number : 1;
            for (int i = 0; i <= steps && !isBlank; ++i) {
                const Point pixel(at.x + way.x * i, at.y + way.y * i);
                if (pixel.x >= 0 && pixel.x < screen.w && pixel.y >= 0 && pixel.y < screen.h)
                    *draw::at(screen, pixel.x, pixel.y) = color;
            }
            if (!comesBack)
                at = {at.x + way.x * steps, at.y + way.y * steps};
            isBlank = false;
            comesBack = false;
        }
    }
}

} // namespace reluva::paganitzu
