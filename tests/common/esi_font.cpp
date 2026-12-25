// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// ESI fonts (docs/common/graphics/esi-fonts.md), on one made up here.
//
//   reluva-tests common.unit.esi_font

#include "graphics/esi_font.h"
#include "tests/support/esi_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

using namespace reluva;

namespace {

constexpr int kCount = 3; // '!', '"' and '#'
constexpr int kHeight = 5;
constexpr int kGlyphBytes = 16; // two bytes a row, and room for 8 rows

// '!' is a dot at the top left, '"' a bar along the bottom, '#' a stroke
// from corner to corner of 9 pixels by 5.
std::vector<uint8_t> makeFont() {
    std::vector<uint8_t> pictures(size_t(kCount) * kGlyphBytes);
    pictures[0] = 0x80;
    pictures[16 + 8] = 0xFF, pictures[16 + 9] = 0xF0;
    pictures[32] = 0x80, pictures[34] = 0x20, pictures[36] = 0x08, pictures[38] = 0x02, pictures[41] = 0x80;
    return test::makeEsiFont({1, 12, 9}, kHeight, 4, kGlyphBytes, pictures);
}

int pixelsOf(const EsiFont &font, uint8_t character) {
    int n = 0;
    for (int y = -1; y <= kHeight; ++y)
        for (int x = -1; x <= 16; ++x)
            n += font.pixel(character, x, y);
    return n;
}

void testReading(const std::filesystem::path & /*tmp*/) {
    EsiFont font;
    CHECK(!font.load(makeFont()));
    CHECK(font.firstChar() == '!' && font.count() == kCount && font.height() == kHeight && font.ascent() == 4);
    CHECK(font.pictureWidth() == 16);
    CHECK(font.width('!') == 1 && font.width('"') == 12 && font.width('#') == 9);
    CHECK(font.width(' ') == 0 && font.width('$') == 0);
    CHECK(pixelsOf(font, '!') == 1 && font.pixel('!', 0, 0));
    CHECK(pixelsOf(font, '"') == 12 && font.pixel('"', 11, 4) && !font.pixel('"', 12, 4));
    CHECK(pixelsOf(font, '#') == 5);
    for (int i = 0; i < 5; ++i)
        CHECK(font.pixel('#', i * 2, i));
    CHECK(pixelsOf(font, ' ') == 0 && pixelsOf(font, '$') == 0);
}

void testDrawing(const std::filesystem::path & /*tmp*/) {
    EsiFont font;
    CHECK(!font.load(makeFont()));
    Surface s;
    s.create(20, 10, PixelFormat::kCLUT8);
    std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(7));
    font.draw(s, 3, 8, '#', 2);
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x)
            CHECK(s.row(y)[x] == (y >= 4 && y < 9 && x == 3 + (y - 4) * 2 ? 2 : 7));
    // Clipped on every side, and nothing for a character it lacks.
    std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(7));
    for (const int x : {-20, -4, 14, 40})
        for (const int y : {-5, 1, 11, 40})
            font.draw(s, x, y, '"', 1);
    CHECK(std::count(s.pixels.begin(), s.pixels.end(), 1) == 8 + 6);
    std::fill(s.pixels.begin(), s.pixels.end(), uint8_t(7));
    font.draw(s, 3, 8, ' ', 1);
    CHECK(std::count(s.pixels.begin(), s.pixels.end(), 7) == ptrdiff_t(s.pixels.size()));
}

void testDamaged(const std::filesystem::path & /*tmp*/) {
    const std::vector<uint8_t> whole = makeFont();
    EsiFont font;
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(font.load(std::span(whole).first(size)));
    CHECK(font.count() == 0 && font.width('!') == 0 && !font.pixel('!', 0, 0));
    // None or too many characters, no rows, no columns, and a picture too small for its rows.
    const struct {
        size_t at;
        uint8_t value;
    } kWrong[] = {{1, 0}, {1, 96}, {5, 0}, {6, 0}, {6, 4}, {8, 9}};
    for (const auto &[at, value] : kWrong) {
        std::vector<uint8_t> font2 = whole;
        font2.resize(font2.size() + size_t(96) * kGlyphBytes);
        font2[at] = value;
        CHECK(font.load(font2));
    }
}

} // namespace

static const test::Suite kSuite("common.unit.esi_font",
                                {{"reading", testReading}, {"drawing", testDrawing}, {"damaged", testDamaged}});
