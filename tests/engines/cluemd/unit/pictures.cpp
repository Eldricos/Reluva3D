// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's pictures and font
// (docs/engines/cluemd/formats/pictures.md), from files made here.

#include "engines/cluemd/formats/pictures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;

namespace {

using Bytes = std::vector<uint8_t>;

// A screen whose first lines are as given, and the rest the same as the last of them.
Bytes screenFile(const std::vector<Bytes> &lines) {
    Bytes file;
    for (const Bytes &line : lines)
        file.insert(file.end(), line.begin(), line.end());
    for (size_t y = lines.size(); y < 200; ++y)
        file.insert(file.end(), {127, 0, 33, 0});
    return file;
}

void testEgaScreen() {
    // Blue on the leftmost pixel, bright on the rightmost, green on none and
    // red on the first eight; then only the leftmost turned off.
    const Bytes first = {0x81, 0x80, 79, 0, 0x81, 0xff, 78, 0, 0x81, 0x01};
    const Bytes second = {0x81, 0x80, 127, 0, 0, 99, 0x80, 32, 0}; // counts of 0 do nothing
    Surface s;
    CHECK(!readScreen(screenFile({first, second}), Display::kEga, s));
    CHECK(s.w == 320 && s.h == 200 && s.format == PixelFormat::kCLUT8);
    CHECK(s.row(0)[0] == 5 && s.row(0)[1] == 4 && s.row(0)[7] == 4 && s.row(0)[8] == 0 && s.row(0)[319] == 8);
    CHECK(s.row(1)[0] == 4 && s.row(1)[1] == 4 && s.row(1)[319] == 8);
    CHECK(std::equal(s.row(1), s.row(1) + 320, s.row(199)));

    Bytes file = screenFile({first});
    file.push_back(1); // what follows is nobody's
    CHECK(!readScreen(file, Display::kEga, s));
    file.resize(file.size() - 2);
    CHECK(bool(readScreen(file, Display::kEga, s)));
    CHECK(bool(readScreen({}, Display::kEga, s)));
    CHECK(bool(readScreen(screenFile({{127, 0, 34, 0}}), Display::kEga, s))); // past the line's end
}

void testCgaScreen() {
    Bytes file(16000);
    file[0] = 0x1b;          // 0, 1, 2, 3
    file[80 * 199 + 79] = 2; // the last pixel
    Surface s;
    CHECK(!readScreen(file, Display::kCga, s));
    CHECK(s.row(0)[0] == 0 && s.row(0)[1] == 1 && s.row(0)[2] == 2 && s.row(0)[3] == 3 && s.row(199)[319] == 2);
    file.pop_back();
    CHECK(bool(readScreen(file, Display::kCga, s)));
    CHECK(palette(Display::kCga).size() == 4 && palette(Display::kEga).size() == 16);
}

void testCards() {
    Bytes file(size_t(1120) * 31);
    file[1120 + 280] = 0x40;   // card 1, green, second pixel
    file[1120 * 2 - 1] = 0x01; // bright, the last
    std::vector<Surface> cards;
    CHECK(!readCards(file, Display::kEga, cards) && cards.size() == 31);
    CHECK(cards[1].w == 40 && cards[1].h == 56 && cards[1].row(0)[1] == 2 && cards[1].row(55)[39] == 8);
    CHECK(std::ranges::count(cards[1].pixels, 0) == 40 * 56 - 2);
    file.pop_back();
    CHECK(bool(readCards(file, Display::kEga, cards)));

    file.assign(size_t(560) * 31, 0);
    file[560 * 30 + 10] = 0xc0; // card 30, its second line
    CHECK(!readCards(file, Display::kCga, cards) && cards.size() == 31 && cards[30].row(1)[0] == 3);
    file.pop_back();
    CHECK(bool(readCards(file, Display::kCga, cards)));
}

void testFigures() {
    // Every figure's first four pixels are 0, 1, 2 and 3.
    Bytes file(size_t(256) * 182);
    for (size_t i = 0; i < 182; ++i) {
        file[i * 256] = 0x50;
        file[i * 256 + 128] = 0x30;
    }
    std::vector<Surface> figures;
    CHECK(!readFigures(file, Display::kEga, figures) && figures.size() == 182);
    const auto colours = [&](size_t figure) {
        const uint8_t *row = figures[figure].row(0);
        return std::vector<int>(row, row + 4);
    };
    CHECK((colours(0) == std::vector<int>{kSeeThrough, 6, 7, 14}));      // Mustard
    CHECK((colours(35) == std::vector<int>{kSeeThrough, 1, 7, 9}));      // Plum's last
    CHECK((colours(8 * 18) == std::vector<int>{kSeeThrough, 15, 7, 0})); // White, with black
    CHECK((colours(181) == std::vector<int>{kSeeThrough, 8, 7, 6}));     // the victim
    file.pop_back();
    CHECK(bool(readFigures(file, Display::kEga, figures)));

    file.assign(size_t(256) * 182, 0);
    file[256 + 8] = 0x1b;
    CHECK(!readFigures(file, Display::kCga, figures) && figures.size() == 182);
    CHECK(figures[1].row(1)[0] == kSeeThrough && figures[1].row(1)[1] == 1 && figures[1].row(1)[3] == 3);
}

void testFont() {
    Bytes file(1016);
    file['A' * 8 + 1] = 0x81;
    std::vector<Surface> letters;
    CHECK(!readFont(file, letters) && letters.size() == 127);
    const uint8_t *row = letters['A'].row(1);
    CHECK(letters['A'].w == 8 && letters['A'].h == 8 && row[0] == 1 && row[1] == 0 && row[7] == 1);
    file.resize(1100); // one with the last letter, and more
    CHECK(!readFont(file, letters) && letters.size() == 128);
    file.resize(1015);
    CHECK(bool(readFont(file, letters)));
}

} // namespace

static const test::Suite kSuite("cluemd.unit.pictures",
                                {
                                    {"EGA screen", [](const std::filesystem::path &) { testEgaScreen(); }},
                                    {"CGA screen", [](const std::filesystem::path &) { testCgaScreen(); }},
                                    {"cards", [](const std::filesystem::path &) { testCards(); }},
                                    {"figures", [](const std::filesystem::path &) { testFigures(); }},
                                    {"font", [](const std::filesystem::path &) { testFont(); }},
                                });
