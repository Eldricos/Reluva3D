// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: the bitmap fonts, from ones built in
// the test.

#include "common/stream.h"
#include "engines/sparkal/formats/font.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/test.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::sparkal;
using namespace reluva::sparkal::testdata;

namespace {

void testRead() {
    BitmapFont f;
    const Error e = f.read(fontDef("test.bmp"));
    CHECK(!e);
    if (e)
        return;
    CHECK(f.name() == "TestSans" && f.pitch() == 1 && f.height() == 8 && f.first() == 65);
    CHECK(f.bitmapName() == "test.bmp" && f.glyphs().size() == 3);
    CHECK(f.glyph('B') && f.glyph('B')->left == 4 && f.glyph('B')->width() == 4 && f.glyph('B')->height() == 7);
    CHECK(!f.glyph('@') && !f.glyph('D'));
    CHECK(f.width("ABBA") == 16 && f.width("AxC") == 8);
    // Keys in any case, a section twice: the first of a key wins.
    CHECK(!f.read("[header]\nname=X\npitch=0\n[DETAIL 1]\nHEIGHT=3\nstartcharacter=48\ncharactercount=1\n"
                  "fontimagefilename=x.bmp\nrectchars=0,0,1,1\n[Header]\nName=Y\n") &&
          f.name() == "X" && f.glyphs().size() == 1);
}

void testDamaged() {
    BitmapFont f;
    CHECK(f.read("[Header]\nName=X\n")); // no [Detail 1]
    std::string def = fontDef("t.bmp");
    def.replace(def.find("4,0,8,7,"), 8, "4,0,8,"); // a number short
    CHECK(f.read(def));
    def = fontDef("t.bmp");
    def.replace(def.find("4,0,8,7"), 7, "4,0,4,7"); // an empty rectangle
    CHECK(f.read(def));
    def = fontDef("t.bmp");
    def.replace(def.find("Height=8"), 8, "Height=x");
    CHECK(f.read(def));
    def = fontDef("t.bmp");
    def.replace(def.find("StartCharacter=65"), 17, "StartCharacter=254");
    CHECK(f.read(def)); // past 255
}

void testOpen(const std::filesystem::path &tmp) {
    CHECK(writeFile(tmp / "TEST.DEF", std::vector<uint8_t>(fontDef("test.bmp").begin(), fontDef("test.bmp").end())));
    BitmapFont f;
    CHECK(f.open(tmp / "TEST.DEF")); // its bitmap isn't there
    CHECK(writeFile(tmp / "TEST.BMP", windowsBitmap(12, 7)));
    const Error e = f.open(tmp / "TEST.DEF");
    CHECK(!e && f.bitmap().surface.w == 12 && f.bitmap().indexed());
    CHECK(writeFile(tmp / "TEST.BMP", windowsBitmap(10, 7)));
    CHECK(f.open(tmp / "TEST.DEF")); // C past the bitmap's edge
}

} // namespace

static const reluva::test::Suite
    kSuite("sparkal.unit.font", {
                                    {"a font", [](const std::filesystem::path &) { testRead(); }},
                                    {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                    {"with its bitmap", [](const std::filesystem::path &tmp) { testOpen(tmp); }},
                                });
