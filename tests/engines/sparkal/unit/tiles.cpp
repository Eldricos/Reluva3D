// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: SCURK's tile set, and the palette in
// its program, from ones built in the test.

#include "common/bytes.h"
#include "engines/sparkal/formats/tiles.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/test.h"

#include <array>
#include <vector>

using namespace reluva;
using namespace reluva::sparkal;
using namespace reluva::sparkal::testdata;

namespace {

// A diamond of 8 by 4, three colours, with a gap in its middle row and
// an empty row; listed one row taller than it is, as many of SCURK's are.
TestTile diamond(uint16_t id, bool endInRow) {
    return {id,
            8,
            6,
            {{0, 0, 0, 5, 5, 0, 0, 0}, {0, 6, 6, 6, 6, 6, 6, 0}, {7, 7, 0, 0, 0, 7, 7}, {}, {0, 0, 0, 9}},
            endInRow};
}

void testRead() {
    TileSet set;
    const Error e = set.read(tileSet({diamond(3, false), diamond(503, true)}));
    CHECK(!e);
    if (e)
        return;
    CHECK(set.tiles().size() == 2);
    for (const Tile &t : set.tiles()) {
        CHECK(t.width == 8 && t.height == 6 && t.unknown == 0xdeadbeef);
        const Texture &p = t.picture;
        CHECK(p.width == 8 && p.height == 5);
        CHECK(p.at(2, 0) == 0 && p.at(3, 0) == 5 && p.at(4, 0) == 5 && p.at(5, 0) == 0);
        CHECK(p.at(1, 1) == 6 && p.at(6, 1) == 6 && p.at(7, 1) == 0);
        CHECK(p.at(1, 2) == 7 && p.at(2, 2) == 0 && p.at(5, 2) == 7 && p.at(7, 2) == 0);
        CHECK(p.at(3, 3) == 0 && p.at(3, 4) == 9);
    }
    CHECK(set.tiles()[0].id == 3 && set.tiles()[1].id == 503);
    CHECK(!set.read({0, 0}) && set.tiles().empty());
}

void testDamaged() {
    TileSet set;
    const std::vector<uint8_t> good = tileSet({diamond(3, false)});
    const size_t data = 2 + 10 + 4;
    std::vector<uint8_t> bytes = good;
    bytes.push_back(0); // a byte after the last tile
    CHECK(set.read(bytes));
    bytes = good;
    writeLE16(bytes.data(), 2); // two tiles listed, the tables then past the end
    CHECK(set.read(bytes));
    bytes = good;
    writeLE16(bytes.data() + 2 + 8, 4); // narrower than its rows
    CHECK(set.read(bytes));
    bytes = good;
    bytes[data + 1] = 5; // a row of an unknown kind
    CHECK(set.read(bytes));
    bytes = good;
    bytes[data + 3] = 7; // a run of an unknown kind
    CHECK(set.read(bytes));
    bytes = good;
    bytes.resize(bytes.size() - 2); // no end mark
    writeLE32(bytes.data() + 12, readLE32(bytes.data() + 12) - 2);
    CHECK(set.read(bytes));
    bytes = good;
    writeLE32(bytes.data() + 12, readLE32(bytes.data() + 12) + 1); // its size past the file's end
    CHECK(set.read(bytes));
}

void testPalette() {
    std::array<Color, 256> palette{};
    std::vector<uint8_t> exe = scurkProgram();
    CHECK(!readScurkPalette(exe, palette));
    CHECK(palette[0].r == 0 && palette[0].g == 255 && palette[0].b == 0);
    CHECK(palette[200].r == 200 && palette[200].g == 55 && palette[200].b == 100);
    exe[0x200 + 0x100 + 14] = 4; // bitmap 125 of 16 colours
    CHECK(readScurkPalette(exe, palette));
    CHECK(readScurkPalette({'M', 'Z'}, palette));
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.tiles",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                            {"palette", [](const std::filesystem::path &) { testPalette(); }},
                                        });
