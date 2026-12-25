// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: its tiles, rooms and libraries of pictures.

#include "engines/paganitzu/formats/bsave.h"
#include "engines/paganitzu/formats/picture_library.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/formats/rooms.h"

#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::paganitzu;

namespace {

void testBsave() {
    const std::vector<uint8_t> memory{1, 2, 3};
    std::vector<uint8_t> file = test::makeBsave(memory);
    std::vector<uint8_t> out;
    CHECK(!readBsave(file, out) && out == memory);
    file.pop_back(); // the last byte isn't counted
    CHECK(!readBsave(file, out) && out == memory);
    file.pop_back();
    CHECK(readBsave(file, out) && out.empty());
    file[0] = 0;
    CHECK(readBsave(file, out));
    CHECK(readBsave({}, out));
}

void testEgaPictures() {
    std::vector<uint8_t> tile = test::makeEgaTile(9);
    tile[4 + 1] &= 0xfe;     // the first row's last pixel, blue
    tile[4 + 8 + 6] |= 0x40; // the second row's second one, intensity: it's there already
    tile[4 + 8 + 4] |= 0x40; // and red
    test::FileWriter digit;
    digit.u16(5).u16(6).u8(0x08).padTo(34);
    std::vector<Surface> out;
    CHECK(!readPictures(test::makeBsave(test::FileWriter().add(tile).add(digit.data).data), Display::kEga, out));
    CHECK(out.size() == 2);
    if (out.size() != 2)
        return;
    CHECK(out[0].w == 16 && out[0].h == 16);
    CHECK(out[0].row(0)[14] == 9 && out[0].row(0)[15] == 8 && out[0].row(1)[1] == 13 && out[0].row(15)[15] == 9);
    CHECK(out[1].w == 5 && out[1].h == 6 && out[1].row(0)[4] == 1 && out[1].row(0)[3] == 0);

    const Surface sheet = pictureSheet(out, 2);
    CHECK(sheet.w == 32 && sheet.h == 16 && sheet.row(0)[0] == 9 && sheet.row(0)[20] == 1 && sheet.row(8)[16] == 0);
}

void testCgaPictures() {
    test::FileWriter tile;
    tile.u16(32).u16(16).u8(0x1b).padTo(4 + 4).u8(0xc0).padTo(138);
    std::vector<Surface> out;
    CHECK(!readPictures(test::makeBsave(tile.data), Display::kCga, out) && out.size() == 1);
    if (out.size() != 1)
        return;
    CHECK(out[0].w == 16 && out[0].h == 16);
    CHECK(out[0].row(0)[0] == 0 && out[0].row(0)[1] == 1 && out[0].row(0)[2] == 2 && out[0].row(0)[3] == 3);
    CHECK(out[0].row(1)[0] == 3 && out[0].row(1)[1] == 0);
}

void testDamagedPictures() {
    std::vector<Surface> out;
    std::vector<uint8_t> tile = test::makeEgaTile(1);
    // CGA's tiles are read as CGA's alone, and EGA's as EGA's.
    CHECK(readPictures(test::makeBsave(test::FileWriter().u16(32).u16(16).padTo(138).data), Display::kEga, out));
    tile.pop_back();
    CHECK(readPictures(test::makeBsave(tile), Display::kEga, out));
    tile.resize(3);
    CHECK(readPictures(test::makeBsave(tile), Display::kEga, out));
    CHECK(readPictures(test::makeBsave(test::FileWriter().u16(17).u16(16).padTo(138).data), Display::kEga, out));
}

void testRooms() {
    Room first{};
    first[0] = 29;
    first[17] = 300;
    std::vector<uint8_t> memory = test::makeRooms({Room{}, first});
    Rooms rooms;
    CHECK(!rooms.read(test::makeBsave(memory)));
    CHECK(rooms.size() == 24);
    CHECK(!rooms.room(0) && !rooms.room(2) && !rooms.room(21) && !rooms.room(23) && !rooms.room(24));
    CHECK(rooms.room(1) && *rooms.room(1) == first);
    CHECK(rooms.drawOrder()[0] == 1 && rooms.drawOrder()[1] == 0 && rooms.drawOrder()[191] == 190);

    memory[(21 * 193 + 1) * 2] = 3; // a cell drawn twice, and one never
    CHECK(rooms.read(test::makeBsave(memory)));
    CHECK(rooms.size() == 0);
    memory = test::makeRooms({});
    memory[(22 * 193 + 1) * 2] = 0;
    CHECK(rooms.read(test::makeBsave(memory)));
    memory = test::makeRooms({});
    memory.resize(memory.size() - 2);
    CHECK(rooms.read(test::makeBsave(memory)));
    memory.resize(size_t(20) * 193 * 2);
    CHECK(rooms.read(test::makeBsave(memory)));
}

void testTiles() {
    // One thing has another number, and another tile, in each part: a gem.
    CHECK(tileOf(1, 10) == 30 && tileOf(2, 27) == 46 && tileOf(3, 29) == 25);
    CHECK(tileOf(1, 0) == 27 && tileOf(2, 0) == 99 && tileOf(3, 0) == 99);
    // What Part 1 hides looks like the floor.
    CHECK(tileOf(1, 71) == tileOf(1, 0) && tileOf(1, 82) == tileOf(1, 0));
    CHECK(!tileOf(1, 50) && !tileOf(1, 83) && !tileOf(2, 92) && !tileOf(3, 57) && !tileOf(1, -1) && !tileOf(4, 0));

    test::FileWriter tiles;
    for (int tile = 0; tile < 100; ++tile)
        tiles.add(test::makeEgaTile(tile % 16));
    std::vector<Surface> pictures;
    CHECK(!readPictures(test::makeBsave(tiles.data), Display::kEga, pictures));
    Room room{};
    room[17] = 47;
    room[18] = 1000;
    const Surface drawn = drawRoom(1, room, pictures);
    CHECK(drawn.w == 256 && drawn.h == 192);
    CHECK(drawn.row(0)[0] == 27 % 16 && drawn.row(16)[16] == 25 % 16 && drawn.row(16)[32] == 0);
    CHECK(drawn.row(15)[16] == 27 % 16 && drawn.row(191)[255] == 27 % 16);
}

void testLibrary() {
    PictureLibrary library;
    CHECK(!library.open(test::makeLibrary()));
    CHECK(library.entries().size() == 2 && !library.find("SKULL.PCC"));
    const PictureLibrary::Entry *ega = library.find("skulle.pcc");
    const PictureLibrary::Entry *cga = library.find("SKULLC.PCC");
    CHECK(ega && cga);
    if (!ega || !cga)
        return;
    CHECK(!library.isCga(*ega) && library.isCga(*cga));
    Surface out;
    CHECK(!library.read(*ega, out) && out.w == 8 && out.h == 1);
    CHECK(out.pixels == std::vector<uint8_t>({1, 1, 1, 1, 3, 3, 3, 11}));
    CHECK(!library.read(*cga, out) && out.pixels == std::vector<uint8_t>({0, 1, 2, 3, 3, 2, 1, 0}));
}

void testDamagedLibrary() {
    std::vector<uint8_t> file = test::makeLibrary();
    PictureLibrary library;
    file.pop_back();
    CHECK(library.open(file));
    file.resize(122 + 84 + test::makePcx(false).size() + 20);
    CHECK(library.open(file));
    file.resize(20);
    CHECK(library.open(file));
    CHECK(library.open({}));
    file = test::makeLibrary();
    file[0] = 'P';
    CHECK(library.open(file));
    file = test::makeLibrary();
    file[122 + 84] = 0; // its first picture isn't one
    Surface out;
    CHECK(!library.open(file) && library.read(library.entries()[0], out) && out.pixels.empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("paganitzu.unit.pictures",
           {
               {"bsave", [](const std::filesystem::path &) { testBsave(); }},
               {"ega", [](const std::filesystem::path &) { testEgaPictures(); }},
               {"cga", [](const std::filesystem::path &) { testCgaPictures(); }},
               {"damaged", [](const std::filesystem::path &) { testDamagedPictures(); }},
               {"rooms", [](const std::filesystem::path &) { testRooms(); }},
               {"tiles", [](const std::filesystem::path &) { testTiles(); }},
               {"library", [](const std::filesystem::path &) { testLibrary(); }},
               {"damaged library", [](const std::filesystem::path &) { testDamagedLibrary(); }},
           });
