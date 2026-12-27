// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Midtown Madness 2's text for a translation pack (T28): mmlang.dll's
// strings, the cities' and races' names and the cars' names and colours
// it finds and writes in, and the letters Reluva's font draws for them.
//
//   reluva-tests age.unit.translation

#include "common/archive.h"
#include "common/pe.h"
#include "common/stream.h"
#include "engines/age/translation.h"
#include "graphics/font.h"
#include "graphics/font_letters.h"
#include "graphics/truetype.h"
#include "tests/support/program_writer.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::age;

namespace {

std::vector<uint8_t> bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

// A city's tune file as the game's are: CRLF lines, a race list longer
// than its count, a name with spaces after it.
const std::string kCity = "[City]\r\nLocalizedName=London\r\nBlitzCount=1\r\nBlitzNames=Blitz One  |Blitz Two\r\n"
                          "CircuitCount=0\r\nCircuitNames=Lap\r\nMapName=london\r\n";
const std::string kCar = "Description=Beetle\r\nColors=Red|Blue\r\nBaseName=vpbug\r\n";

// mmlang.dll's first table: words, a font's name, and nothing.
std::vector<uint8_t> stringsDll() {
    std::array<std::u16string, 16> strings;
    strings[1] = u"Hello";
    strings[2] = u"Gill Sans MT, 10, 16, 0, 400";
    strings[3] = u"Player";
    return test::stringTableProgram(1, strings);
}

void writeGame(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir / "tune" / "old");
    std::filesystem::create_directories(dir / "race");
    CHECK(writeFile(dir / "mmlang.dll", stringsDll()));
    CHECK(writeFile(dir / "tune" / "london.cinfo", bytesOf(kCity)));
    CHECK(writeFile(dir / "tune" / "vpbug.info", bytesOf(kCar)));
    // Not tune files: below tune/, or elsewhere.
    CHECK(writeFile(dir / "tune" / "old" / "vpold.info", bytesOf(kCar)));
    CHECK(writeFile(dir / "race" / "vpbug.info", bytesOf(kCar)));
}

void testFontNames(const std::filesystem::path &) {
    CHECK(fontSpecification("Gill Sans MT, 10, 16, 0, 400"));
    CHECK(fontSpecification("Arial Bold,20,40,0,400"));
    CHECK(!fontSpecification("Hello"));
    CHECK(!fontSpecification("Opp.%d"));
    CHECK(!fontSpecification("Laps, 1, 2, 3"));
    CHECK(!fontSpecification("Laps, 1, 2, 3, 4, 5"));
    CHECK(!fontSpecification(", 1, 2, 3, 4"));
    CHECK(!fontSpecification("Time, 1, 2, 3, x"));
    CHECK(!fontSpecification("Time, 1, 2, , 4"));
}

void testText(const std::filesystem::path &tmp) {
    writeGame(tmp / "game");
    DirectoryArchive files;
    CHECK(!files.open(tmp / "game"));
    const auto adapter = translationAdapter();
    std::map<std::string, std::string> found;
    for (const TranslatableText &line : adapter->text(files)) {
        CHECK(line.font == kTranslationFont && line.key.column.empty());
        found[line.key.file + "|" + line.key.key] = line.english;
    }
    const std::map<std::string, std::string> expected = {
        {"mmlang.dll|1", "Hello"},
        {"mmlang.dll|3", "Player"},
        {"tune/london.cinfo|LocalizedName", "London"},
        {"tune/london.cinfo|BlitzNames 1", "Blitz One"},
        {"tune/vpbug.info|Description", "Beetle"},
        {"tune/vpbug.info|Colors 1", "Red"},
        {"tune/vpbug.info|Colors 2", "Blue"},
    };
    CHECK(found == expected);
    CHECK(adapter->table("mmlang.dll") == "strings.tsv");
    CHECK(adapter->table("tune/london.cinfo") == "cities.tsv");
    CHECK(adapter->table("tune/vpbug.info") == "cars.tsv");
}

void testFillTune(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    const std::map<TranslationKey, std::string> applied = {
        {{"tune/london.cinfo", "LocalizedName", ""}, "\xd0\x9b\xd0\xbe\xd0\xbd\xd0\xb4\xd0\xbe\xd0\xbd"},
        {{"tune/london.cinfo", "BlitzNames 2", ""}, "Two|Three"}, // a list's mark: not written
        {{"tune/london.cinfo", "BlitzNames 1", ""}, "Eins"},
        {{"tune/vpbug.info", "Colors 2", ""}, "Blau"},
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill("tune/london.cinfo", bytesOf(kCity), applied, out, &filled));
    CHECK(filled == 2);
    CHECK(std::string(out.begin(), out.end()) ==
          "[City]\r\nLocalizedName=\xd0\x9b\xd0\xbe\xd0\xbd\xd0\xb4\xd0\xbe\xd0\xbd\r\nBlitzCount=1\r\n"
          "BlitzNames=Eins|Blitz Two\r\nCircuitCount=0\r\nCircuitNames=Lap\r\nMapName=london\r\n");
    CHECK(!adapter->fill("tune/vpbug.info", bytesOf(kCar), applied, out, &filled));
    CHECK(filled == 1 &&
          std::string(out.begin(), out.end()) == "Description=Beetle\r\nColors=Red|Blau\r\nBaseName=vpbug\r\n");
    // Another file passes as it is.
    CHECK(!adapter->fill("race/vpbug.info", bytesOf(kCar), applied, out, &filled));
    CHECK(filled == 0 && out == bytesOf(kCar));

    // What can't be written is told: a list's '|', a line's end anywhere.
    const std::vector<TranslatableText> text = {
        {{"tune/london.cinfo", "BlitzNames 2", ""}, "Blitz Two", std::string(kTranslationFont)},
        {{"tune/london.cinfo", "LocalizedName", ""}, "London", std::string(kTranslationFont)},
        {{"tune/vpbug.info", "Description", ""}, "Beetle", std::string(kTranslationFont)},
        {{"mmlang.dll", "1", ""}, "Hello", std::string(kTranslationFont)},
    };
    const std::map<TranslationKey, std::string> bad = {
        {{"tune/london.cinfo", "BlitzNames 2", ""}, "Two|Three"},
        {{"tune/london.cinfo", "LocalizedName", ""}, "Lon|don"},
        {{"tune/vpbug.info", "Description", ""}, "Bee\ntle"},
        {{"mmlang.dll", "1", ""}, "Hal\nlo"},
    };
    DirectoryArchive none;
    std::vector<std::string> told;
    for (const TranslationOverflow &o : adapter->overlong(none, text, bad))
        told.push_back(o.key.file + "|" + o.key.key);
    CHECK((told == std::vector<std::string>{"tune/london.cinfo|BlitzNames 2", "tune/vpbug.info|Description"}));
}

void testFillStrings(const std::filesystem::path &) {
    const auto adapter = translationAdapter();
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill(
        "mmlang.dll", stringsDll(),
        {{{"mmlang.dll", "3", ""}, "\xd0\x98\xd0\xb3\xd1\x80\xd0\xbe\xd0\xba"}, {{"other.dll", "1", ""}, "Not this"}},
        out, &filled));
    CHECK(filled == 1);
    PeImage pe;
    std::map<uint32_t, std::string> strings;
    CHECK(!parsePe(out, pe) && !readPeStrings(out, pe, strings));
    CHECK(strings[1] == "Hello" && strings[3] == "\xd0\x98\xd0\xb3\xd1\x80\xd0\xbe\xd0\xba" &&
          strings[2] == "Gill Sans MT, 10, 16, 0, 400");
    // A string the file hasn't a table for: the file isn't written.
    CHECK(adapter->fill("mmlang.dll", stringsDll(), {{{"mmlang.dll", "40", ""}, "x"}}, out, &filled));
}

// The ink of a letter as Reluva's font draws it, by its pixels.
std::vector<uint8_t> drawn(uint32_t letter) {
    Surface s;
    s.create(16, 16, PixelFormat::kRGBA32);
    std::string utf8;
    if (letter < 0x80) {
        utf8 = char(letter);
    } else {
        utf8 += char(0xc0 | (letter >> 6));
        utf8 += char(0x80 | (letter & 0x3f));
    }
    font::drawText(s, 0, 0, utf8, {255, 255, 255});
    return s.pixels;
}

void testLetters(const std::filesystem::path &) {
    constexpr uint32_t kZhe = 0x416; // Ж: not a Latin letter's shape
    CHECK(font::fontGlyph('A').has_value());
    CHECK(!font::fontGlyph(kZhe).has_value());
    CHECK(!font::drawsLetter(kZhe, nullptr));

    // Of the font's own parts alone: no Ж; and none for a letter it has.
    const font::ExtraLetters built = font::translationLetters(nullptr);
    CHECK(!built('A').has_value() && !built(kZhe).has_value());

    // Made of a pack's font, sized by its H: a box, fitted to the cell,
    // with ink in it.
    std::vector<uint32_t> codes = test::asciiLetters();
    codes.push_back(kZhe);
    auto made = std::make_shared<ttf::Font>();
    CHECK(!made->load(test::boxFont(codes)));
    const font::ExtraLetters extra = font::translationLetters(made);
    const std::optional<font::Glyph> zhe = extra(kZhe);
    CHECK(zhe.has_value());
    if (zhe) {
        CHECK(std::any_of(zhe->begin(), zhe->end(), [](uint8_t row) { return row != 0; }));
        CHECK(std::all_of(zhe->begin(), zhe->end(), [](uint8_t row) { return row < (1u << font::kGlyphColumns); }));
    }
    CHECK(!extra('A').has_value()); // the font's own, kept

    // A letter wider than the cell: its columns squeezed in, both edges
    // kept (a bar at each, far apart).
    std::vector<test::TestGlyph> glyphs;
    for (size_t i = 0; i < codes.size(); ++i)
        glyphs.push_back({{{50, 0}, {50, 700}, {450, 700}, {450, 0}}, {3}, {}, 500});
    glyphs.back() = {
        {{0, 0}, {0, 700}, {150, 700}, {150, 0}, {1850, 0}, {1850, 700}, {2000, 700}, {2000, 0}}, {3, 7}, {}, 2000};
    auto wide = std::make_shared<ttf::Font>();
    CHECK(!wide->load(test::testFont(glyphs, {}, {}, {}, codes, 800, -200)));
    const std::optional<font::Glyph> squeezed = font::translationLetters(wide)(kZhe);
    CHECK(squeezed && std::any_of(squeezed->begin(), squeezed->end(), [](uint8_t row) { return row == 0x11; }));
    CHECK(font::drawsLetter(kZhe, extra));

    // Drawn everywhere once given, and as before once taken back.
    const std::vector<uint8_t> standIn = drawn(kZhe);
    font::setExtraLetters(extra);
    const std::vector<uint8_t> withPack = drawn(kZhe);
    const std::vector<uint8_t> a = drawn('A');
    font::setExtraLetters(nullptr);
    CHECK(withPack != standIn);
    CHECK(a == drawn('A'));
    CHECK(drawn(kZhe) == standIn);

    // The adapter's one font: Reluva's, by the same test.
    DirectoryArchive none;
    TranslationFonts fonts;
    CHECK(!translationAdapter()->letters(none, false, fonts));
    CHECK(fonts.size() == 1 && fonts.count(std::string(kTranslationFont)));
    if (fonts.size() == 1) {
        const auto &draws = fonts.begin()->second;
        CHECK(draws('A') && !draws(kZhe));
    }
}

void testColumns(const std::filesystem::path &) {
    CHECK(font::column("Abc", 5) == "Abc  ");
    CHECK(font::column("Abcdef", 3) == "Abc");
    CHECK(font::column("Abcdef", 3, false) == "Abcdef");
    // By letter: Лондон is twelve bytes and six letters.
    const std::string london = "\xd0\x9b\xd0\xbe\xd0\xbd\xd0\xb4\xd0\xbe\xd0\xbd";
    CHECK(font::column(london, 3) == "\xd0\x9b\xd0\xbe\xd0\xbd");
    CHECK(font::column(london, 8) == london + "  ");
    CHECK(font::length(font::column(london, 8)) == 8);
}

} // namespace

static const reluva::test::Suite kSuite("age.unit.translation", {
                                                                    {"font names", testFontNames},
                                                                    {"text", testText},
                                                                    {"fill tune files", testFillTune},
                                                                    {"fill strings", testFillStrings},
                                                                    {"letters", testLetters},
                                                                    {"columns", testColumns},
                                                                });
