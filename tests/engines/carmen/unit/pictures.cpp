// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's pictures: the five packings, the palettes, and how
// they're shown.

#include "engines/carmen/formats/picture.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::carmen;

namespace {

// A picture of 16 colours, packed.
std::vector<uint8_t> picture(int width, int height, int packing, const std::vector<uint8_t> &packed) {
    return test::joined({{uint8_t(height), 0, uint8_t(width), 0, 0, uint8_t(0xb0 | packing)}, packed});
}

void testPackings() {
    const std::vector<uint8_t> want = {1, 2, 3, 4, 5, 6, 7, 8};
    const std::vector<std::vector<uint8_t>> same = {
        picture(4, 2, 0, {0x12, 0x34, 0x56, 0x78}),       picture(4, 2, 1, {1, 0x12, 0x34, 1, 0x56, 0x78}),
        picture(4, 2, 2, {3, 0x12, 0x56, 0x34, 0x78}), // down each column of bytes
        picture(4, 2, 3, {0x0f, 0x12, 0x34, 0x56, 0x78}), picture(4, 2, 4, {0x0f, 0x12, 0x56, 0x34, 0x78}),
    };
    Picture read;
    for (size_t i = 0; i < same.size(); ++i) {
        CHECK(!readPicture(same[i], read) && read.pixels == want);
        CHECK(read.width == 4 && read.height == 2 && read.bits == 4 && read.packing == int(i));
        // Neither more nor less than it needs.
        std::vector<uint8_t> bad = same[i];
        bad.push_back(0);
        CHECK(readPicture(bad, read));
        for (size_t size = 0; size < same[i].size(); ++size)
            CHECK(readPicture(std::span(same[i]).first(size), read));
        test::eachDamaged(same[i], 2000, [](const std::vector<uint8_t> &damaged) {
            Picture any;
            (void)readPicture(damaged, any); // either will do, as long as it ends
        });
    }

    // A run is 256 less its code: 0xfd is three, one fewer than in PackBits.
    CHECK(!readPicture(picture(6, 1, 1, {0xfd, 0x11}), read) && read.pixels == std::vector<uint8_t>(6, 1));
    CHECK(readPicture(picture(4, 1, 1, {0xfd, 0x11}), read)); // past the end

    // Two bytes, then six copied from where the first went, 0x3be: the copy runs into itself.
    CHECK(!readPicture(picture(16, 1, 3, {3, 0x12, 0x34, 0x0f, 0xbe}), read));
    CHECK(read.pixels == std::vector<uint8_t>({1, 2, 3, 4, 1, 2, 3, 4, 1, 2, 3, 4, 1, 2, 3, 4}));
    // The window starts as zeros, and its end joins its start.
    CHECK(!readPicture(picture(6, 1, 3, {0, 0x03, 0xff}), read) && read.pixels == std::vector<uint8_t>(6, 0));
    CHECK(readPicture(picture(4, 1, 3, {0, 0x03, 0xff}), read)); // past the end
}

void testKinds() {
    Picture read;
    // An odd width's last pixel is in a byte's high half.
    CHECK(!readPicture(picture(3, 1, 0, {0x12, 0x3f}), read) && read.pixels == std::vector<uint8_t>({1, 2, 3}));
    // A shape: one bit a pixel.
    CHECK(!readPicture(std::vector<uint8_t>{1, 0, 9, 0, 0, 0, 0x80, 0x80}, read) && read.bits == 1);
    CHECK(read.pixels == std::vector<uint8_t>({1, 0, 0, 0, 0, 0, 0, 0, 1}));
    CHECK(readPicture(std::vector<uint8_t>{1, 0, 8, 0, 0, 0x90, 1, 1}, read)); // two bits
    CHECK(readPicture(picture(4, 1, 5, {0x12, 0x34}), read));                  // no such packing
    CHECK(readPicture(picture(0, 1, 0, {}), read) && readPicture(picture(4, 0, 0, {}), read));
    CHECK(readPicture(std::vector<uint8_t>{0xff, 0xff, 0xff, 0xff, 0, 0xb3, 0}, read)); // more than 64 KB
}

void testColors() {
    Colors colors;
    CHECK(!readPalette(test::makePalette(32), colors));
    // 0 to 63 is widened to 0 to 255.
    CHECK(colors[0].r == 0 && colors[15].r == 60 && colors[1].g == 130 && colors[1].b == 255);
    std::vector<uint8_t> bad = test::makePalette(64);
    CHECK(readPalette(bad, colors));
    bad = test::makePalette(1);
    bad[2] = 15;
    CHECK(readPalette(bad, colors));
    bad = test::makePalette(1);
    bad.pop_back();
    CHECK(readPalette(bad, colors));

    std::vector<Colors> two;
    CHECK(!readPalettes(test::joined({test::makePalette(1), test::makePalette(2)}), two) && two.size() == 2 &&
          two[1][0].g == 8);
    CHECK(readPalettes(test::joined({test::makePalette(1), {0}}), two) && readPalettes({}, two));

    PictureSet set;
    CHECK(!readPictureSet(test::joined({{3, 0}, test::makePalette(2)}), set) && set.count == 3 && set.colors);
    CHECK(!readPictureSet(std::vector<uint8_t>{7, 1}, set) && set.count == 7 && !set.colors);
    CHECK(readPictureSet(std::vector<uint8_t>{7, 0}, set) && readPictureSet(std::vector<uint8_t>{7}, set));

    Picture shown;
    CHECK(!readPicture(test::makePicture(), shown) && !readPalette(test::makePalette(3), colors));
    image::Image image = toImage(shown, colors, false);
    CHECK(image.w == 4 && image.h == 2 && image.pixel(0, 0)[3] == 255 && image.pixel(1, 1)[0] == (5 << 2));
    image = toImage(shown, colors, true);
    CHECK(image.pixel(0, 0)[3] == 0 && image.pixel(1, 0)[3] == 255);
    // A shape has no colour of its own.
    CHECK(!readPicture(std::vector<uint8_t>{1, 0, 2, 0, 0, 0, 0x40}, shown));
    image = toImage(shown, colors, true);
    CHECK(image.pixel(0, 0)[3] == 0 && image.pixel(1, 0)[0] == 255 && image.pixel(1, 0)[1] == 255);
}

} // namespace

static const test::Suite kSuite("carmen.unit.pictures",
                                {{"packings", [](const std::filesystem::path &) { testPackings(); }},
                                 {"kinds", [](const std::filesystem::path &) { testKinds(); }},
                                 {"colours", [](const std::filesystem::path &) { testColors(); }}});
