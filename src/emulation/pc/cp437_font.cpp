// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/cp437_font.h"

#include <array>
#include <vector>

namespace reluva::pc {

namespace {

#include "cp437.inc"

// A box-drawing character's four arms, up, down, left and right: 0 none,
// 1 a single line, 2 a double one. B3h to DAh, as Unicode names them.
constexpr std::array<const char *, 0xdb - 0xb3> kBoxes = {
    "1100", "1110", "1120", "2210", "0210", "0120", "2220", "2200", "0220", "2020", "2010", "1020", "0110", "1001",
    "1011", "0111", "1101", "0011", "1111", "1102", "2201", "2002", "0202", "2022", "0222", "2202", "0022", "2222",
    "1022", "2011", "0122", "0211", "2001", "1002", "0102", "0201", "2211", "1122", "1010", "0101",
};

enum Arm { kUp, kDown, kLeft, kRight };

// The cell's lines: a single one through its middle, at dot 3 and row
// height / 2 - 1; a double one a dot either side. An arm's rail runs
// from the cell's edge towards the middle, and where it stops makes the
// corners and joins: a double arm's rail beside a double arm across
// stops at its near rail; one with the arm opposite runs through; a
// single one meeting a double line that runs across stops at its near
// rail; any other turns at the far rail of the lines across.
void drawBox(uint8_t *rows, int height, const char *arms) {
    int style[4];
    for (int a = 0; a < 4; ++a)
        style[a] = arms[a] - '0';
    const int across[2] = {3, height / 2 - 1}; // the vertical lines' dot, the horizontal ones' row
    const auto set = [&](int x, int y) { rows[y] |= uint8_t(0x80 >> x); };
    for (int a = 0; a < 4; ++a) {
        if (!style[a])
            continue;
        const bool vertical = a == kUp || a == kDown;
        const int opposite = a ^ 1;
        const int sides[2] = {vertical ? kLeft : kUp, vertical ? kRight : kDown};
        const int otherStyle = std::max(style[sides[0]], style[sides[1]]);
        const int centre = across[vertical ? 1 : 0];        // where the lines across are
        const int toward = a == kUp || a == kLeft ? 1 : -1; // from the edge into the cell
        const int length = vertical ? height : 8;
        for (const int d : style[a] == 2 ? std::array<int, 2>{-1, 1} : std::array<int, 2>{0, 0}) {
            const int side = d < 0 ? sides[0] : sides[1];
            const bool crossing = style[sides[0]] && style[sides[1]] && otherStyle == 2;
            int stop; // the last dot or row the rail reaches
            if (d != 0 && style[side] == 2)
                stop = centre - toward;
            else if (style[opposite])
                stop = toward > 0 ? length - 1 : 0;
            else if (d == 0 && crossing)
                stop = centre - toward;
            else
                stop = centre + (otherStyle == 2 ? toward : 0);
            const int from = toward > 0 ? 0 : length - 1;
            for (int i = from;; i += toward) {
                const int lateral = across[vertical ? 0 : 1] + d;
                if (vertical)
                    set(lateral, i);
                else
                    set(i, lateral);
                if (i == stop)
                    break;
            }
        }
    }
}

void drawGenerated(uint8_t *font, int height) {
    for (int c = 0xb0; c <= 0xdf; ++c) {
        uint8_t *rows = font + c * height;
        for (int y = 0; y < height; ++y) {
            switch (c) {
            case 0xb0: // a quarter of the dots, a half and three quarters, in patterns that tile
                rows[y] = y % 2 ? 0x22 : 0x88;
                break;
            case 0xb1:
                rows[y] = y % 2 ? 0x55 : 0xaa;
                break;
            case 0xb2:
                rows[y] = y % 2 ? 0xdd : 0x77;
                break;
            case 0xdb:
                rows[y] = 0xff;
                break;
            case 0xdc:
                rows[y] = y >= height / 2 ? 0xff : 0x00;
                break;
            case 0xdd:
                rows[y] = 0xf0;
                break;
            case 0xde:
                rows[y] = 0x0f;
                break;
            case 0xdf:
                rows[y] = y < height / 2 ? 0xff : 0x00;
                break;
            default:
                rows[y] = 0;
                break;
            }
        }
        if (c >= 0xb3 && c <= 0xda)
            drawBox(rows, height, kBoxes[size_t(c - 0xb3)]);
    }
}

std::vector<uint8_t> make(const uint8_t *unifont, int height) {
    std::vector<uint8_t> font(unifont, unifont + 256 * height);
    drawGenerated(font.data(), height);
    return font;
}

} // namespace

std::span<const uint8_t> cp437Font(int height) {
    static const std::vector<uint8_t> k16 = make(kUnifont16, 16);
    static const std::vector<uint8_t> k14 = make(kUnifont14, 14);
    static const std::vector<uint8_t> k8 = make(kUnifont8, 8);
    switch (height) {
    case 16:
        return k16;
    case 14:
        return k14;
    case 8:
        return k8;
    default:
        return {};
    }
}

} // namespace reluva::pc
