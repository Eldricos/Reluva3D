// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows' code pages (common/code_page.h). The Japanese text is made up
// here, around characters whose second byte is a backslash, a letter or a
// brace.
//
//   reluva-tests common.unit.code_page

#include "common/code_page.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

using namespace reluva;
using text::CodePage;

namespace {

constexpr CodePage kJapanese = CodePage::kJapanese;
constexpr CodePage kWestern = CodePage::kWestern;

struct Sample {
    const char *narrow;
    const char *utf8;
};
constexpr Sample kSamples[] = {
    {"plain \\ text", "plain \\ text"},
    // Software, table, ability: each has a character ending in 0x5c.
    {"\x83\x5c\x83\x74\x83\x67", "ソフト"},
    {"\x95\x5c\x8e\xa6", "表示"},
    {"\x8b\x40\x94\x5c", "機能"},
    {"a\x83\x7b\x83\x5e\x83\x93z", "aボタンz"},                 // 0x7b is a brace
    {"\xb6\xde\xb2\xc4\xde", "ｶﾞｲﾄﾞ"},                          // half-width katakana, a byte each
    {"\x82\x60\x82\x9a\x82\x4f\x81\x40", "Ａｚ０\xe3\x80\x80"}, // full-width letters, digit and space
    {"\x87\x40\x87\x54", "①Ⅰ"},                                 // NEC's
    {"\xfb\xfc", "髙"},                                         // IBM's
    {"\x81\x60\x81\x7c", "～－"},                               // Windows' choice for these two
    {"\xf0\x40", "\xee\x80\x80"},                               // the first of the user's own, U+E000
};

void testBothWays() {
    for (const Sample &s : kSamples) {
        CHECK(text::toUtf8(kJapanese, s.narrow) == s.utf8);
        CHECK(text::fromUtf8(kJapanese, s.utf8) == s.narrow);
    }
    CHECK(text::toUtf8(kWestern, "caf\xe9 \x80") == "café €" && text::fromUtf8(kWestern, "café €") == "caf\xe9 \x80");
    CHECK(text::fromUtf8(kJapanese, "caf\xc3\xa9") == "caf?" && text::fromUtf8(kWestern, "表?") == "??");
    // Every code that stands for a character: back to itself, or to the one
    // Windows prefers. As many as Microsoft's table has.
    int characters = 0;
    int others = 0;
    for (uint32_t code = 0; code < 0x10000; ++code) {
        const uint32_t codePoint = text::codePointOf(kJapanese, uint16_t(code));
        if (codePoint == 0xfffd)
            continue;
        ++characters;
        const auto back = text::codeOf(kJapanese, codePoint);
        CHECK(back && text::codePointOf(kJapanese, *back) == codePoint);
        others += back != code;
    }
    CHECK(characters == 7915 + 5 + 1880 && others == 398);
}

void testDoubles() {
    // The same sign from JIS's rows, NEC's and IBM's; then one of IBM's that NEC copied.
    CHECK(text::codePointOf(kJapanese, 0x81ca) == 0xffe2 && text::codePointOf(kJapanese, 0xeef9) == 0xffe2 &&
          text::codePointOf(kJapanese, 0xfa54) == 0xffe2 && text::codeOf(kJapanese, 0xffe2) == 0x81ca);
    CHECK(text::codePointOf(kJapanese, 0xed40) == 0x7e8a && text::codeOf(kJapanese, 0x7e8a) == 0xfa5c);
    CHECK(text::codePointOf(kJapanese, 0x8754) == 0x2160 && text::codeOf(kJapanese, 0x2160) == 0x8754);
}

void testSteps() {
    CHECK(text::isLeadByte(kJapanese, 0x81) && text::isLeadByte(kJapanese, 0x9f) && !text::isLeadByte(kJapanese, 0xa0));
    CHECK(!text::isLeadByte(kJapanese, 0xdf) && text::isLeadByte(kJapanese, 0xe0) && text::isLeadByte(kJapanese, 0xfc));
    CHECK(!text::isLeadByte(kJapanese, 0x80) && !text::isLeadByte(kJapanese, 0xfd) &&
          !text::isLeadByte(kWestern, 0x95));

    // Two bytes after a lead byte whatever the second is, but at the end or before a NUL.
    const std::string bad("\x95\x20\x81\0\x95", 5);
    size_t i = 0;
    CHECK(text::nextCharacter(kJapanese, bad, i) == 0xfffd && i == 2);
    CHECK(text::nextCharacter(kJapanese, bad, i) == 0xfffd && i == 3);
    CHECK(text::nextCharacter(kJapanese, bad, i) == 0 && i == 4);
    CHECK(text::nextCharacter(kJapanese, bad, i) == 0xfffd && i == 5);
    CHECK(text::characterBytes(kWestern, "\x95\x5c", 0) == 1);
}

// Looking for a character of one byte, and changing case: neither is fooled
// by a second byte. ソ is 0x83 0x5c and ア 0x83 0x41.
void testSearches() {
    const std::string path = text::fromUtf8(kJapanese, "C:\\ソ\\表");
    CHECK(text::firstOf(kJapanese, path, '\\') == 2 && text::firstOf(kJapanese, path, '\\', 3) == 5);
    CHECK(text::lastOf(kJapanese, path, '\\') == 5 && text::lastOf(kWestern, path, '\\') == 7);
    CHECK(text::firstOf(kJapanese, path, '/') == std::string::npos && text::lastOf(kJapanese, "", 'a') + 1 == 0);
    CHECK(!text::endsWith(kJapanese, path, '\\') && text::endsWith(kWestern, path, '\\'));
    CHECK(text::endsWith(kJapanese, path + "\\", '\\') && !text::endsWith(kJapanese, "", '\\'));

    CHECK(text::toLower(kJapanese, text::fromUtf8(kJapanese, "アＡBΩЯЁⅣ")) == text::fromUtf8(kJapanese, "アａbωяёⅳ"));
    CHECK(text::toLower(kWestern, "A\x83\x41\xc9") == "a\x83\x61\xc9");
    CHECK(text::toLower(kJapanese, "\x81\xad\x81") == "\x81\xad\x81"); // stands for nothing: left as it is
    for (uint32_t codePoint = 0; codePoint < 0x10000; ++codePoint) {
        const uint32_t lower = text::lowerCase(codePoint);
        CHECK(lower == codePoint || (text::upperCase(lower) == codePoint && text::codeOf(kJapanese, lower)));
    }
}

} // namespace

static const test::Suite kSuite("common.unit.code_page",
                                {
                                    {"both_ways", [](const std::filesystem::path &) { testBothWays(); }},
                                    {"doubles", [](const std::filesystem::path &) { testDoubles(); }},
                                    {"steps", [](const std::filesystem::path &) { testSteps(); }},
                                    {"searches", [](const std::filesystem::path &) { testSearches(); }},
                                });
