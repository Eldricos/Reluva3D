// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The tables in Avoid the Noid's program, on a made-up data segment.

#include "common/bytes.h"
#include "engines/noid/formats/program.h"
#include "tests/engines/noid/install.h"
#include "tests/support/test.h"

#include <initializer_list>
#include <span>

using namespace reluva;
using namespace reluva::noid;

namespace {

using Bytes = std::vector<uint8_t>;

void put(Bytes &data, size_t at, std::initializer_list<int> words) {
    for (const int word : words) {
        writeLE16(&data[at], uint16_t(word));
        at += 2;
    }
}

// Every table with little in it.
Bytes makeData() {
    Bytes data(0x6000);
    put(data, 0x0094, {0, 140, 80, 20});
    put(data, 0x03d0, {0, 1, 2});
    put(data, 0x03e8, {1, 3, -1, 2, 50, 8, 11, 1, 1, 5, 3, 12});
    put(data, 0x0a0a, {2});
    put(data, 0x0a0a + 28, {3});
    put(data, 0x0a0a + 56, {104});
    put(data, 0x0b92, {1, 1});
    put(data, 0x0b92 + 26, {128, 144});
    put(data, 0x0b92 + 52, {100, 10});
    data[0x0c1a + 6 + 1] = 1; // floor 1: the left door of the middle storey,
    data[0x0c1a + 6 + 3] = 1; // and the right one of the top
    put(data, 0x0c5c, {10, 70, 130});
    const uint8_t steps[] = {5, 1, 2, 2, 1};
    std::ranges::copy(steps, data.begin() + 0x0c62 + 3 * 40);
    data[0x104a + 24 * 40] = 9;
    for (int i = 1; i < 40; ++i) // to the end of its row, without an end
        data[size_t(0x104a + 24 * 40 + i)] = 1;
    put(data, 0x1432, {0, 10, 120, 12, -1});
    put(data, 0x1488, {10, 2, 44, 6});
    for (int i = 0; i < kSongs; ++i)
        put(data, size_t(0x57da + i * 4), {0x5900 + i * 12});
    for (int i = 0; i < kSongs; ++i)
        put(data, size_t(0x5900 + i * 12), {1000 + i, 4, 0, 2, 0, 0});
    return data;
}

void testTables(const std::filesystem::path &) {
    const Bytes data = makeData();
    ProgramTables t;
    CHECK(!readTables(data, t));
    CHECK(t.storeyY == (std::array<int, 3>{140, 80, 20}) && t.doorY == (std::array<int, 3>{125, 65, 5}));
    CHECK(t.player[3] == (Animation{4, 5, 5, 4}) && t.player[2].empty());
    CHECK(t.noids[24].size() == 39 && t.noids[24].back() == 8);

    const Floor &one = t.floors[1];
    CHECK(one.mostNoids == 1 && one.waves.size() == 1 && one.waves[0].storey == 3 && one.waves[0].fromLeft);
    CHECK(one.doors.shutLeft == (std::array<bool, 3>{false, true, false}));
    CHECK(one.doors.shutRight == (std::array<bool, 3>{false, false, true}));
    CHECK(one.keys.size() == 2 && one.keys[1].x == 144 && one.keys[1].y == 10);
    CHECK(t.floors[2].trapDoors.size() == 1 && t.floors[2].trapDoors[0].storey == 3 &&
          t.floors[2].trapDoors[0].x == 104);
    CHECK(t.floors[0].furniture.size() == 1 && t.floors[0].furniture[0].picture == 12);
    CHECK(t.floors[10].phones.size() == 1 && t.floors[10].phones[0].kind == PhoneKind::kComputer);
    const Wave &last = t.floors[11].waves.at(0);
    CHECK(!last.fromLeft && last.kind == NoidKind::kPlane && last.chance == 3 && last.speed == 12);
    // The end counts as a note of one tick.
    CHECK(t.tunes[12] == (std::vector<audio::SpeakerNote>{{1012, 4}, {0, 2}, {0, 1}}));

    CHECK(floorPictureFile(0) == "GROUND.XYZ" && floorPictureFile(1) == "FLOOR0.XYZ" &&
          floorPictureFile(10) == "FLOOR9.XYZ" && floorPictureFile(11) == "ROOF.XYZ");
}

void testDamaged(const std::filesystem::path &) {
    ProgramTables t;
    t.storeyY[0] = 7;
    const auto refused = [&](size_t at, std::initializer_list<int> words, const char *why) {
        Bytes data = makeData();
        put(data, at, words);
        CHECK(readTables(data, t).message == why);
    };
    refused(0x03e8, {12}, "its Noids make no sense");
    refused(0x03e8 + 2, {4}, "its Noids make no sense");
    refused(0x03e8 + 4, {0}, "its Noids make no sense");
    refused(0x03e8 + 6, {6}, "its Noids make no sense");
    refused(0x03e8 + 8, {0}, "its Noids make no sense");
    refused(0x1432, {-2}, "its furniture makes no sense");
    refused(0x1432 + 6, {0}, "its furniture makes no sense");
    refused(0x0b92, {13}, "its keys make no sense");
    refused(0x0b92, {1, 1, 1, 1}, "its keys make no sense");
    refused(0x0a0a, {-1}, "its trap doors make no sense");
    refused(0x0a0a + 28, {0}, "its trap doors make no sense");
    refused(0x1488 + 6, {9}, "its phones make no sense");
    refused(0x57da, {0x5ffe}, "its tunes make no sense");
    CHECK(t.storeyY[0] == 7); // left as it was
    CHECK(readTables(Bytes(0x5700), t).message == "cut short");
    // All set, none of the tables would end.
    CHECK(readTables(Bytes(0x6000, 0xff), t) && readTables(Bytes(0x6000, 1), t));

    // Another program, even a good one, isn't looked into.
    CHECK(readProgram(test::makeDosProgram(106292), t) && readProgram({}, t));
}

} // namespace

static const test::Suite kSuite("noid.unit.program", {{"tables", testTables}, {"damaged", testDamaged}});
