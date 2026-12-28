// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: the pictures' packed bytes unpacked, and
// their pixels drawn, from bytes built here.
//
//   reluva-tests scoobydoo.unit.pictures

#include "engines/scoobydoo/formats/pictures.h"

#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

std::vector<uint8_t> bytes(const std::string &s) {
    return {s.begin(), s.end()};
}

// The copy from no distance that ends a stream.
const std::vector<uint8_t> kEnd = {0x11, 0, 0};

std::vector<uint8_t> join(std::vector<uint8_t> a, const std::vector<uint8_t> &b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

void testUnpack(const stdfs::path &) {
    // Five literals, by the first byte, then four bytes copied from five
    // back, overlapping nothing.
    std::vector<uint8_t> out;
    CHECK(!unpackPicture(join(join({22}, bytes("ABCDE")), join({0x70, 0}, kEnd)), 9, out));
    CHECK(out == bytes("ABCDEABCD"));

    // A long literal run (0, then 2 more than 15, and 3), a copy of ten
    // from one back that overlaps itself, and one trailing literal.
    std::vector<uint8_t> packed = {0, 2};
    const std::vector<uint8_t> twenty = bytes("abcdefghijklmnopqrst");
    packed = join(packed, twenty);
    packed = join(packed, {0x28, 0x01, 0x00, 'Z'});
    packed = join(packed, kEnd);
    CHECK(!unpackPicture(packed, 31, out));
    CHECK(out == join(twenty, bytes("ttttttttttZ")));

    // Too far back, cut short, or not the size the table says.
    CHECK(unpackPicture(join(join({22}, bytes("ABCDE")), join({0x70, 1}, kEnd)), 9, out));
    CHECK(out.empty());
    CHECK(unpackPicture({22, 'A', 'B'}, 5, out));
    CHECK(unpackPicture(join(join({22}, bytes("ABCDE")), join({0x70, 0}, kEnd)), 10, out));
}

// A palette whose colour n is see-through by n, red n, green 2n, blue 3n.
std::vector<uint8_t> palette() {
    std::vector<uint8_t> p;
    for (int n = 0; n < 256; n++)
        p.insert(p.end(), {uint8_t(n), uint8_t(n), uint8_t(2 * n), uint8_t(3 * n)});
    return p;
}

void be16(std::vector<uint8_t> &out, uint16_t v) {
    out.insert(out.end(), {uint8_t(v >> 8), uint8_t(v)});
}

bool pixelIs(const image::Image &img, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const uint8_t *p = img.pixel(x, y);
    return p[0] == r && p[1] == g && p[2] == b && p[3] == a;
}

void testRuns(const stdfs::path &) {
    // 3 by 2: row 0 skips one and draws two, row 1 is all skipped. The
    // five offsets: each row's runs, then each row's pixels.
    std::vector<uint8_t> data = palette();
    for (uint16_t o : {10, 12, 13, 15, 15})
        be16(data, o);
    data.insert(data.end(), {1, 2, 3, 5, 0});
    const PictureInfo info{41, kPicturePalette | kPictureRuns, 3, 2, 0, 1};
    image::Image img;
    CHECK(!decodePicture(info, data, img));
    CHECK(img.w == 3 && img.h == 2);
    CHECK(pixelIs(img, 0, 0, 0, 0, 0, 0));
    CHECK(pixelIs(img, 1, 0, 5, 10, 15, 250));
    CHECK(pixelIs(img, 2, 0, 0, 0, 0, 255));
    CHECK(pixelIs(img, 2, 1, 0, 0, 0, 0));

    // A row that runs past its width, or draws more pixels than it has.
    std::vector<uint8_t> wide = data;
    wide[1024 + 10 + 1] = 3;
    CHECK(decodePicture(info, wide, img));
    std::vector<uint8_t> few = data;
    few[1024 + 7] = 14; // row 0's pixels end a byte early
    CHECK(decodePicture(info, few, img));
}

void testDirect(const stdfs::path &) {
    // 2 by 1 with no palette, as IPropePixel: the row's whole width
    // skipped, and a byte after it that only pads the pixels to 4.
    const std::vector<uint8_t> data = {0, 6, 0, 8, 0, 8, 2, 1};
    image::Image img;
    CHECK(!decodePicture({32, kPictureRuns, 2, 1, 0, 0}, data, img));
    CHECK(pixelIs(img, 0, 0, 0, 0, 0, 0) && pixelIs(img, 1, 0, 0, 0, 0, 0));

    // Whole rows of 4-byte pixels.
    const std::vector<uint8_t> plain = {0, 9, 8, 7, 255, 1, 2, 3};
    CHECK(!decodePicture({32, 0, 1, 2, 0, 0}, plain, img));
    CHECK(pixelIs(img, 0, 0, 9, 8, 7, 255) && pixelIs(img, 0, 1, 1, 2, 3, 0));
}

void testPaddedRows(const stdfs::path &) {
    // 3 by 2 palette pixels: each row padded to 4 bytes.
    std::vector<uint8_t> data = palette();
    data.insert(data.end(), {1, 2, 3, 0, 4, 5, 6, 0});
    const PictureInfo info{1, kPicturePalette, 3, 2, 0, 1};
    image::Image img;
    CHECK(!decodePicture(info, data, img));
    CHECK(pixelIs(img, 2, 0, 3, 6, 9, 252) && pixelIs(img, 0, 1, 4, 8, 12, 251));
    data.pop_back();
    CHECK(decodePicture(info, data, img));
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.pictures",
                                        {
                                            {"unpack", [](const stdfs::path &tmp) { testUnpack(tmp); }},
                                            {"runs", [](const stdfs::path &tmp) { testRuns(tmp); }},
                                            {"direct", [](const stdfs::path &tmp) { testDirect(tmp); }},
                                            {"padded rows", [](const stdfs::path &tmp) { testPaddedRows(tmp); }},
                                        });
