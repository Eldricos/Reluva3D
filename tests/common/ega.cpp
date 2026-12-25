// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// EGA colours and pictures in planes (graphics/ega.h).
//
//   reluva-tests common.unit.ega

#include "graphics/ega.h"
#include "tests/support/test.h"

#include <cstdint>
#include <vector>

using namespace reluva;

namespace {

bool same(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

void testColors() {
    const auto &colors = ega::standardColors();
    CHECK(same(colors[0], {0, 0, 0}));
    CHECK(same(colors[1], {0, 0, 170}));
    CHECK(same(colors[6], {170, 85, 0})); // brown, not dark yellow
    CHECK(same(colors[8], {85, 85, 85}));
    CHECK(same(colors[14], {255, 255, 85}));
    CHECK(same(colors[15], {255, 255, 255}));
    for (uint8_t i = 0; i < 8; ++i) {
        CHECK(same(ega::registerColor(i), colors[i]));
        CHECK(same(ega::registerColor(uint8_t(i | 0x10)), colors[i + 8]));
        CHECK(same(ega::registerColor(uint8_t(i | 0x28)), colors[i])); // the bits for no colour here
    }
}

void testPlanes() {
    // Two bytes to a plane and one of something else after each.
    const std::vector<uint8_t> data = {0x80, 0x01, 0xff, 0xc0, 0x00, 0xff, 0x80, 0x01, 0xff, 0x81, 0x00, 0xff};
    const std::vector<uint8_t> pixels = ega::readPlanes(data, 3, 2);
    CHECK((pixels == std::vector<uint8_t>{15, 2, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 5}));
    CHECK((ega::readPlanes(data, 3, 1, 2) == std::vector<uint8_t>{3, 2, 0, 0, 0, 0, 0, 0}));
    // The last plane needs no more than what's read of it.
    CHECK(ega::readPlanes(std::vector<uint8_t>(11), 3, 2).size() == 16);
    CHECK(ega::readPlanes(std::vector<uint8_t>(10), 3, 2).empty());
    CHECK(ega::readPlanes(data, 3, 2, 0).empty());
    CHECK(ega::readPlanes(data, 1, 1, 9).empty());
    CHECK(ega::readPlanes({}, 1, 1).empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.ega",
                                        {
                                            {"colours", [](const std::filesystem::path &) { testColors(); }},
                                            {"planes", [](const std::filesystem::path &) { testPlanes(); }},
                                        });
