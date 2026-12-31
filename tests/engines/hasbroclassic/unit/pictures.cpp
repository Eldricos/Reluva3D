// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: the card games' palette, pictures and
// fonts (formats/pictures.h, formats/fonts.h), from bytes made here.

#include "common/bytes.h"
#include "engines/hasbroclassic/formats/fonts.h"
#include "engines/hasbroclassic/formats/pictures.h"

#include "tests/support/test.h"

#include <vector>

using namespace reluva;
using namespace reluva::hasbroclassic;

namespace {

using Bytes = std::vector<uint8_t>;

struct MadePicture {
    PictureInfo at;
    Bytes rows;
};

void add32(Bytes &to, uint32_t v) {
    to.resize(to.size() + 4);
    writeLE32(to.data() + to.size() - 4, v);
}

Bytes makeFile(const std::vector<MadePicture> &pictures) {
    Bytes table;
    Bytes data;
    for (const MadePicture &p : pictures) {
        add32(table, uint32_t(data.size()));
        add32(table, uint32_t(0x18 + p.rows.size()));
        Bytes header(0x18);
        writeLE16(header.data(), uint16_t(p.at.x));
        writeLE16(header.data() + 2, uint16_t(p.at.y));
        writeLE16(header.data() + 4, uint16_t(p.at.w));
        writeLE16(header.data() + 6, uint16_t(p.at.h));
        writeLE32(header.data() + 0x0c, uint32_t(p.rows.size()));
        data.insert(data.end(), header.begin(), header.end());
        data.insert(data.end(), p.rows.begin(), p.rows.end());
    }
    Bytes file;
    add32(file, uint32_t(pictures.size()));
    add32(file, 0x20);
    add32(file, uint32_t(table.size()));
    add32(file, uint32_t(0x20 + table.size()));
    add32(file, uint32_t(data.size()));
    file.resize(0x20);
    file.insert(file.end(), table.begin(), table.end());
    file.insert(file.end(), data.begin(), data.end());
    return file;
}

// Each colour is its own number, so a pixel's red says which it is.
Palette numbered() {
    Palette p;
    for (size_t i = 0; i < p.size(); ++i)
        p[i] = {uint8_t(i), 0, 0};
    return p;
}

void testPalette() {
    Bytes file(776);
    writeLE32(file.data(), 776);
    writeLE16(file.data() + 4, 0xb123);
    file[8 + 3 * 255] = 1;
    file[8 + 3 * 255 + 1] = 2;
    file[8 + 3 * 255 + 2] = 3;
    Palette p;
    CHECK(!readPalette(file, p));
    CHECK(p[255].r == 1 && p[255].g == 2 && p[255].b == 3);
    file.pop_back();
    CHECK(readPalette(file, p));
    file.resize(776);
    file[4] = 0;
    CHECK(readPalette(file, p));
}

void testRuns() {
    // Two see-through, three of colour 9, then a colour each; and a row of one run.
    const Bytes rows = {0x80, 2, 3, 9, 0x82, 4, 5, 0, 7, 6, 0};
    PictureFile file;
    CHECK(!file.open(makeFile({{{10, 20, 7, 2}, rows}, {{0, 0, 0, 1}, {0x81, 0, 0}}})));
    CHECK(file.pictures().size() == 2);
    CHECK(file.pictures()[0].x == 10 && file.pictures()[0].y == 20);
    image::Image img;
    CHECK(!file.decode(0, numbered(), img));
    CHECK(img.w == 7 && img.h == 2);
    CHECK(img.pixel(1, 0)[3] == 0);
    CHECK(img.pixel(2, 0)[3] == 255 && img.pixel(2, 0)[0] == 9 && img.pixel(4, 0)[0] == 9);
    CHECK(img.pixel(5, 0)[0] == 4 && img.pixel(6, 0)[0] == 5);
    CHECK(img.pixel(0, 1)[0] == 6 && img.pixel(6, 1)[0] == 6);
    // An empty picture has a pixel in its row all the same.
    CHECK(!file.decode(1, numbered(), img));
    CHECK(img.w == 0 && img.rgba.empty());
    CHECK(file.decode(2, numbered(), img));
}

void testBadPictures() {
    image::Image img;
    for (const Bytes &rows : {
             Bytes{5, 1, 0},       // longer than the width
             Bytes{4, 1},          // no end
             Bytes{4},             // a run with no colour
             Bytes{0x80},          // a gap with no length
             Bytes{0x84, 1, 2, 3}, // fewer colours than it says
         }) {
        PictureFile file;
        CHECK(!file.open(makeFile({{{0, 0, 4, 1}, rows}})));
        CHECK(file.decode(0, numbered(), img));
        CHECK(img.rgba.empty());
    }
    PictureFile file;
    CHECK(file.open({}));
    CHECK(file.open(makeFile({{{0, 0, 801, 1}, {0}}})));
    Bytes cut = makeFile({{{0, 0, 4, 1}, {4, 1, 0}}});
    cut.pop_back();
    CHECK(file.open(cut));
    Bytes many = makeFile({});
    writeLE32(many.data(), 0xffffffff);
    CHECK(file.open(many));
}

void testFontMap() {
    FontMap map;
    CHECK(!readFontMap("some.spr\r\n\r\nr 65 66 3 4 A-B\r\nv 97 0\r\ndone\r\n", map));
    CHECK(map.pictures == "some.spr");
    CHECK(map.letters['A'] == 3 && map.letters['B'] == 4 && map.letters['a'] == 0 && map.letters['C'] == -1);
    CHECK(readFontMap("", map));
    CHECK(readFontMap("some.spr\nr 65 66 3 4\n", map));   // no end
    CHECK(readFontMap("some.spr\nx 1 2\ndone\n", map));   // no such line
    CHECK(readFontMap("some.spr\nr 65\ndone\n", map));    // too few numbers
    CHECK(readFontMap("some.spr\nr 65 300 0\nd\n", map)); // past the last character
    CHECK(readFontMap("some.spr\nr -1 3 0\nd\n", map));
}

void testFont() {
    PictureFile file;
    CHECK(!file.open(makeFile({{{0, 0, 2, 1}, {2, 7, 0}}, {{0, 0, 1, 2}, {1, 8, 0, 0x80, 1, 0}}})));
    FontMap map;
    CHECK(!readFontMap("x.spr\nr 65 67 0\ndone\n", map)); // C is past the pictures
    Font font;
    CHECK(!font.open(map, file, numbered()));
    CHECK(font.measure("ABC?") == 3 && font.height() == 2);
    Surface s;
    s.create(8, 4, PixelFormat::kRGBA32);
    font.draw(s, 1, 1, "AB");
    CHECK(s.row(1)[1 * 4] == 7 && s.row(1)[2 * 4] == 7 && s.row(1)[3 * 4] == 8 && s.row(2)[3 * 4] == 0);
    font.draw(s, 1, 1, "A", Color{50, 60, 70});
    CHECK(s.row(1)[1 * 4] == 50 && s.row(1)[1 * 4 + 2] == 70);
}

} // namespace

static const test::Suite kSuite("hasbroclassic.unit.pictures",
                                {
                                    {"palette", [](const std::filesystem::path &) { testPalette(); }},
                                    {"runs", [](const std::filesystem::path &) { testRuns(); }},
                                    {"bad pictures", [](const std::filesystem::path &) { testBadPictures(); }},
                                    {"font map", [](const std::filesystem::path &) { testFontMap(); }},
                                    {"font", [](const std::filesystem::path &) { testFont(); }},
                                });
