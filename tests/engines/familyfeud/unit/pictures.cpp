// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Pictures, .cut (docs/engines/familyfeud/formats/cut.md).

#include "engines/familyfeud/formats/pictures.h"
#include "tests/support/test.h"

#include <map>
#include <string>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

void testRows(const std::filesystem::path & /*tmp*/) {
    // Four rows of two bytes, after three that aren't its own: rows 0, 2, 1 and 3.
    const std::vector<uint8_t> file = {9, 9, 9, 0x1B, 0x00, 0x55, 0x00, 0xAA, 0x00, 0xFF, 0x01};
    Surface picture;
    CHECK(!readPicture(file, {3, 4, 2, 0, 0}, picture));
    CHECK(picture.w == 8 && picture.h == 4 && picture.format == PixelFormat::kCLUT8);
    const std::vector<uint8_t> expected = {0, 1, 2, 3, 0, 0, 0, 0,  // 0x1B, 0x00
                                           2, 2, 2, 2, 0, 0, 0, 0,  // 0xAA, 0x00
                                           1, 1, 1, 1, 0, 0, 0, 0,  // 0x55, 0x00
                                           3, 3, 3, 3, 0, 0, 0, 1}; // 0xFF, 0x01
    CHECK(picture.pixels == expected);
}

void testBounds(const std::filesystem::path & /*tmp*/) {
    const std::vector<uint8_t> file(8);
    Surface picture;
    CHECK(!readPicture(file, {0, 4, 2, 312, 196}, picture));
    // Past the file, off the screen, starting on an odd row, and of no size or an odd one.
    const PictureSpec wrong[] = {{1, 4, 2, 0, 0},   {size_t(-1), 4, 2, 0, 0}, {0, 4, 2, 316, 0}, {0, 4, 2, 0, 198},
                                 {0, 4, 2, 0, 101}, {0, 0, 2, 0, 0},          {0, 4, 0, 0, 0},   {0, 3, 2, 0, 0}};
    for (const PictureSpec &spec : wrong)
        CHECK(readPicture(file, spec, picture));
}

// Each fits the screen, and they fill their files with no gap or overlap.
void testFixed(const std::filesystem::path & /*tmp*/) {
    std::map<std::string, size_t> ends;
    for (size_t i = 0; i < size_t(PictureId::kCount); ++i) {
        const FixedPicture &fixed = fixedPicture(PictureId(i));
        CHECK(fixed.spec.fitsScreen() && fixed.spec.offset == ends[fixed.file]);
        ends[fixed.file] += fixed.spec.size();
    }
    CHECK(ends["logo.cut"] == 8064 && ends["board.cut"] == 10240 && ends["champ.cut"] == 4480);
    CHECK(ends["ban.cut"] == 3360 && ends["monox.cut"] == 768);
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.pictures",
                                {{"rows", testRows}, {"bounds", testBounds}, {"fixed pictures", testFixed}});
