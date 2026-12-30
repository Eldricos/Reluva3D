// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: .mgp pictures and their
// compression, made up as docs/engines/surfacethunder/formats/mgp.md lays
// them out.

#include "engines/surfacethunder/formats/picture.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstring>
#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

std::vector<uint8_t> makeHeader(uint32_t w, uint32_t h, uint32_t pitch, uint32_t flags) {
    std::vector<uint8_t> file(0x40, 0);
    std::memcpy(file.data(), "lz77", 4);
    writeLE32(file.data() + 0x04, w);
    writeLE32(file.data() + 0x08, h);
    writeLE32(file.data() + 0x0c, 2);
    writeLE32(file.data() + 0x10, pitch);
    writeLE32(file.data() + 0x14, 0x7c1f);
    writeLE32(file.data() + 0x18, flags);
    return file;
}

void add(std::vector<uint8_t> &to, const std::vector<uint8_t> &bytes) {
    to.insert(to.end(), bytes.begin(), bytes.end());
}

// Each kind of block: literals, a short run, a long run, a copy.
void testBlocks() {
    // 4 x 3, 8 bytes a row: 24 bytes.
    std::vector<uint8_t> file = makeHeader(4, 3, 8, 4);
    add(file, {0xc4, 0x00, 0x7c, 0xe0, 0x03}); // 4 literals: red, green
    add(file, {0x44, 0x1f});                   // 4 of 0x1f: blue, blue
    add(file, {0x00, 0x00, 0x08});             // the 8 bytes from 0 again: row 1 as row 0
    add(file, {0x80, 0x08, 0xff});             // 8 of 0xff: row 2 white
    Picture pic;
    CHECK(!parsePicture(file, pic));
    CHECK(pic.w == 4 && pic.h == 3 && pic.colorKey == 0x7c1f && pic.alpha.empty());
    const std::vector<uint16_t> row = {0x7c00, 0x03e0, 0x1f1f, 0x1f1f};
    CHECK(std::vector<uint16_t>(pic.pixels.begin(), pic.pixels.begin() + 4) == row);
    CHECK(std::vector<uint16_t>(pic.pixels.begin() + 4, pic.pixels.begin() + 8) == row);
    CHECK(pic.pixels[8] == 0xffff && pic.pixels[11] == 0xffff);

    const image::Image img = pictureToImage(pic);
    CHECK(img.w == 4 && img.pixel(0, 0)[0] == 255 && img.pixel(0, 0)[1] == 0 && img.pixel(0, 0)[3] == 255);
    CHECK(img.pixel(1, 0)[1] == 255 && img.pixel(1, 0)[0] == 0);
}

// A row's bytes past its pixels are read and dropped; an alpha plane is a
// stream of its own; rows can be stored as they are.
void testPitchAlphaRaw() {
    std::vector<uint8_t> file = makeHeader(1, 2, 4, 0x20004);
    add(file, {0xc8, 0x34, 0x12, 0xaa, 0xbb, 0x78, 0x56, 0xcc, 0xdd});
    add(file, {0xc2, 0x80, 0xff});
    Picture pic;
    size_t at = 0;
    CHECK(!parsePicture(file, at, pic));
    CHECK(at == file.size());
    CHECK(pic.pixels == std::vector<uint16_t>({0x1234, 0x5678}));
    CHECK(pic.alpha == std::vector<uint8_t>({0x80, 0xff}));
    CHECK(pictureToImage(pic).pixel(0, 0)[3] == 0x80);

    std::vector<uint8_t> raw = makeHeader(2, 1, 4, 0x5);
    add(raw, {0x01, 0x00, 0x02, 0x00});
    CHECK(!parsePicture(raw, pic) && pic.pixels == std::vector<uint16_t>({1, 2}));
}

// An .m2d: a count, then the pictures one after another.
void testList() {
    std::vector<uint8_t> file(4, 0);
    writeLE32(file.data(), 2);
    for (uint8_t v : {0x11, 0x22}) {
        add(file, makeHeader(1, 1, 2, 0x5));
        add(file, {v, 0x00});
    }
    std::vector<Picture> pics;
    CHECK(!parsePictureList(file, pics));
    CHECK(pics.size() == 2 && pics[0].pixels[0] == 0x11 && pics[1].pixels[0] == 0x22);

    std::vector<uint8_t> extra = file;
    extra.push_back(0);
    CHECK(parsePictureList(extra, pics));
    CHECK(parsePictureList(std::vector<uint8_t>(file.begin(), file.end() - 1), pics));
    writeLE32(file.data(), 3);
    CHECK(parsePictureList(file, pics));
}

// A copy that reaches past the ring's end reads the mirror of its start, as
// the program's does.
void testRingEnd() {
    // Three rows of 4096 pixels: the first two the 0x4000 bytes that fill
    // the ring, the third from its start again.
    std::vector<uint8_t> file = makeHeader(4096, 3, 0x2000, 4);
    add(file, {0xbf, 0xff, 0x11}); // 0x3fff of 0x11
    add(file, {0x41, 0x11});       // 1 more: the ring full
    add(file, {0xc2, 0xaa, 0xbb}); // at the ring's start, and its mirror
    add(file, {0x3f, 0xfe, 0x04}); // from 0x3ffe: 0x11 0x11, then 0xaa 0xbb past the end
    add(file, {0x9f, 0xfa, 0x00}); // the rest of the row
    Picture pic;
    CHECK(!parsePicture(file, pic));
    CHECK(pic.pixels[0] == 0x1111 && pic.pixels[2 * 4096 - 1] == 0x1111);
    CHECK(pic.pixels[2 * 4096] == 0xbbaa && pic.pixels[2 * 4096 + 1] == 0x1111);
    CHECK(pic.pixels[2 * 4096 + 2] == 0xbbaa && pic.pixels[2 * 4096 + 3] == 0);
}

// A texture's kind: a byte a pixel into the palette after the header,
// whose 0x408 bytes are kept whatever it uses of them.
void testPalette() {
    std::vector<uint8_t> file = makeHeader(3, 1, 4, 0xc);
    writeLE32(file.data() + 0x0c, 1);
    std::vector<uint8_t> palette(0x408, 0xee);
    palette[0] = 2;
    writeLE16(palette.data() + 2, 2); // 2 entries
    writeLE16(palette.data() + 4, 1); // from index 1
    const std::vector<uint8_t> entries = {10, 20, 30, 40, 50, 60};
    std::copy(entries.begin(), entries.end(), palette.begin() + 8);
    add(file, palette);
    add(file, {0xc4, 1, 2, 0, 9});
    Picture pic;
    CHECK(!parsePicture(file, pic));
    CHECK(pic.depth == 1 && pic.pixels == std::vector<uint16_t>({1, 2, 0}));
    const image::Image img = pictureToImage(pic);
    CHECK(img.pixel(0, 0)[0] == 10 && img.pixel(0, 0)[2] == 30 && img.pixel(1, 0)[1] == 50);
    CHECK(img.pixel(2, 0)[0] == 0 && img.pixel(2, 0)[3] == 255);

    std::vector<uint8_t> kind = file;
    kind[0x40] = 1;
    CHECK(parsePicture(kind, pic));
    std::vector<uint8_t> past = file;
    writeLE16(past.data() + 0x40 + 4, 255);
    CHECK(parsePicture(past, pic));
}

// Not lz77, a kind not seen, cut short: refused.
void testDamaged() {
    Picture pic;
    std::vector<uint8_t> file = makeHeader(2, 1, 4, 4);
    add(file, {0xc4, 1, 2, 3, 4});
    CHECK(!parsePicture(file, pic));
    CHECK(parsePicture(std::vector<uint8_t>(file.begin(), file.end() - 1), pic));
    std::vector<uint8_t> other = file;
    other[0] = 'x';
    CHECK(parsePicture(other, pic));
    std::vector<uint8_t> deep = file;
    writeLE32(deep.data() + 0x0c, 1);
    CHECK(parsePicture(deep, pic));
    std::vector<uint8_t> palette = file;
    writeLE32(palette.data() + 0x18, 0xc);
    CHECK(parsePicture(palette, pic));
    std::vector<uint8_t> narrow = file;
    writeLE32(narrow.data() + 0x10, 2);
    CHECK(parsePicture(narrow, pic));
}

} // namespace

static const reluva::test::Suite
    kSuite("surfacethunder.unit.picture",
           {
               {"blocks", [](const std::filesystem::path &) { testBlocks(); }},
               {"pitch, alpha, raw", [](const std::filesystem::path &) { testPitchAlphaRaw(); }},
               {"ring end", [](const std::filesystem::path &) { testRingEnd(); }},
               {"palette", [](const std::filesystem::path &) { testPalette(); }},
               {"list", [](const std::filesystem::path &) { testList(); }},
               {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
           });
