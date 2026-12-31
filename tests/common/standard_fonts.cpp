// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The typefaces built in for Windows' (graphics/standard_fonts.h).

#include "common/code_page.h"
#include "graphics/standard_fonts.h"
#include "graphics/truetype.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>

using namespace reluva;

namespace {

void testWestern() {
    // The widths of Windows' own: "H" is 1479 of 2048 units in Arial and its
    // bold, and in Times New Roman.
    constexpr int kEm = 2048;
    for (const auto which :
         {ttf::StandardFont::kArial, ttf::StandardFont::kArialBold, ttf::StandardFont::kTimesNewRoman}) {
        ttf::Font font;
        CHECK(!ttf::loadStandardFont(which, font));
        CHECK(font.has('H') && !font.has(0x3042));
        CHECK(font.width("H", font.sizeForPoints(kEm * 72.0f / 96.0f)) == 1479);
    }
}

void testGothic() {
    ttf::Font font;
    CHECK(!ttf::loadStandardFont(ttf::StandardFont::kMsGothic, font));
    // A line is as high as the em, a half-width letter half as wide, a
    // full-width one as wide.
    for (const int size : {12, 16, 20, 40}) {
        const auto pixels = float(size);
        CHECK(font.lineHeight(pixels) == size);
        CHECK(font.width("A", pixels) * 2 == size);
        CHECK(font.width("\xef\xbd\xb1", pixels) * 2 == size); // U+FF71, half-width katakana
        CHECK(font.width("\xe3\x81\x82", pixels) == size);     // U+3042, hiragana
        CHECK(font.width("\xe8\xa1\xa8", pixels) == size);     // U+8868, kanji
    }
    // Every character of the code page, but control codes and those for a
    // program's own use.
    int missing = 0;
    int characters = 0;
    for (uint32_t code = 0x20; code < 0x10000; ++code) {
        const uint32_t codePoint = text::codePointOf(text::CodePage::kJapanese, uint16_t(code));
        const bool own = codePoint >= 0xe000 && codePoint < 0xf900;
        const bool control = code == 0x7f || code == 0x80;
        if (control || own || text::codeOf(text::CodePage::kJapanese, codePoint) != code)
            continue;
        ++characters;
        missing += !font.has(codePoint);
    }
    CHECK(characters > 7000);
    CHECK(missing == 0);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.standard_fonts",
                                        {
                                            {"western", [](const std::filesystem::path &) { testWestern(); }},
                                            {"gothic", [](const std::filesystem::path &) { testGothic(); }},
                                        });
