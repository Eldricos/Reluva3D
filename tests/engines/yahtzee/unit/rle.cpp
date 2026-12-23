// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/bytes.h"
#include "engines/viewer_registry.h"
#include "engines/yahtzee/pages/rle.h"

#include "tests/support/test.h"

using namespace reluva;

namespace {

void testFrames() {
    constexpr size_t kRecordAt = 16 + 256 * 4;
    std::vector<uint8_t> data(kRecordAt);
    writeLE32(data.data(), 4);
    writeLE32(data.data() + 4, 2);
    writeLE16(data.data() + 8, 8);
    writeLE16(data.data() + 12, 2);
    writeLE16(data.data() + 14, 1);
    data[22] = 90;
    data[25] = 120;
    data[28] = 160;
    data.insert(data.end(), {13, 0, 0, 0, 0, 0xfc, 0xff, 1, 4, 2, 3, 0, 1});
    data.insert(data.end(), {12, 0, 0, 0, 0, 1, 1, 3, 0xfe, 0xfe, 1, 2});

    yahtzee::RleImage rle;
    CHECK(!rle.load(data) && rle.frameCount() == 2 && rle.depth() == 8);
    image::Image image;
    CHECK(!rle.frame(0, image) && image.w == 4 && image.h == 2);
    if (image.rgba.size() != 32)
        return;
    CHECK(image.pixel(1, 0)[0] == 90 && image.pixel(1, 1)[2] == 160);
    CHECK(!rle.frame(1, image));
    if (image.rgba.size() != 32)
        return;
    CHECK(image.pixel(0, 0)[0] == 90 && image.pixel(1, 0)[2] == 160);
    CHECK(image.pixel(1, 1)[0] == 90 && image.pixel(2, 1)[1] == 120 && image.pixel(3, 1)[0] == 90);

    data[kRecordAt + 13 + 5] = 127;
    CHECK(!rle.load(data) && rle.frame(1, image) && image.rgba.empty());
    data.pop_back();
    CHECK(rle.load(data) && rle.frameCount() == 0);
}

void testOverlay() {
    std::vector<uint8_t> data(16);
    writeLE32(data.data(), 2);
    writeLE32(data.data() + 4, 1);
    writeLE16(data.data() + 8, 24);
    writeLE16(data.data() + 12, 2);
    data.insert(data.end(), {10, 0, 0, 0, 0, 1, 1, 10, 20, 30});
    yahtzee::RleImage rle;
    CHECK(!rle.load(std::move(data)) && rle.frameCount() == 1);
    image::Image image;
    CHECK(!rle.frame(0, image));
    CHECK((image.rgba == std::vector<uint8_t>{0, 0, 0, 0, 30, 20, 10, 255}));
}

} // namespace

static const reluva::test::Suite
    kSuite("yahtzee.unit.rle",
           {{"viewer registration", [](const std::filesystem::path &) { CHECK(findViewer("yahtzee") != nullptr); }},
            {"base and delta frames", [](const std::filesystem::path &) { testFrames(); }},
            {"overlay transparency", [](const std::filesystem::path &) { testOverlay(); }}});
