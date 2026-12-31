// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's files as its data viewer reads them, on made-up ones.
//
//   reluva-tests simfarm.unit.formats

#include "engines/simfarm/formats/archive.h"
#include "engines/simfarm/formats/crop.h"
#include "engines/simfarm/formats/farm.h"
#include "engines/simfarm/formats/pictures.h"
#include "engines/viewer_registry.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::simfarm;

namespace {

using Bytes = std::vector<uint8_t>;

void write(Bytes &to, size_t at, std::string_view text) {
    std::ranges::copy(text, to.begin() + std::ptrdiff_t(at));
}

void testArchive(const std::filesystem::path &) {
    Bytes index(60);
    write(index, 0, std::string_view("one.dat\0t", 9)); // what follows a name's end is left over
    write(index, 20, "two.txt");
    index[36] = 3;
    write(index, 40, "two.txt");
    index[56] = 5;
    const Bytes archive{'a', 'b', 'c', 'd', 'e'};
    std::vector<ArchiveFile> files;
    CHECK(!readArchive(index, archive, files) && files.size() == 2);
    CHECK(findIn(files, "one.dat") && findIn(files, "one.dat")->data == Bytes({'a', 'b', 'c'}));
    CHECK(findIn(files, "two.txt") && findIn(files, "two.txt")->data == Bytes({'d', 'e'}));
    CHECK(!findIn(files, "three.dat"));
    CHECK(readArchive(index, {archive.data(), 4}, files) && readArchive({index.data(), 59}, archive, files));

    CHECK((readableLines("Fence~~@@\r\n@@@@@\r\nKeeps@@\r\n@@@@\r\n\x1a") ==
           std::vector<std::string>{"Fence", "", "Keeps"}));
}

void testPictures(const std::filesystem::path &) {
    // The first dot in planes 0 and 3, the last in plane 1.
    Bytes tiles(256);
    tiles[0] = 0x80;
    tiles[96] = 0x80;
    tiles[63] = 1;
    tiles[128] = 0x40;
    const Picture sheet = readTiles(tiles, 2);
    CHECK(sheet.w == 32 && sheet.h == 16 && sheet.dot(0, 0) == 9 && sheet.dot(15, 15) == 2 && sheet.dot(17, 0) == 1);
    CHECK(readTiles(tiles, 1).h == 32);
    const image::Image red = toImage(sheet);
    CHECK(red.pixel(0, 0)[0] == 255 && red.pixel(0, 0)[1] == 0 && red.pixel(0, 0)[3] == 255);

    Bytes file(20 + 2 * (2 + 112)); // two pictures of two rows
    file[18] = 2;
    file[20] = 112;
    file[22] = 0x9f;
    file[20 + 114] = 112;
    std::vector<Picture> pictures;
    CHECK(!readPictures(file, pictures) && pictures.size() == 2);
    if (pictures.size() == 2)
        CHECK(pictures[0].w == 112 && pictures[0].h == 2 && pictures[0].dot(0, 0) == 9 && pictures[0].dot(1, 0) == 15);
    file.pop_back();
    CHECK(readPictures(file, pictures) && readPictures(Bytes(19), pictures));
}

void testCrop(const std::filesystem::path &) {
    Bytes file(5890);
    file[128] = 0x80;  // the second stage
    file[1024] = 0x80; // the close-up
    file[4608 + 384] = 0x80;
    write(file, 5376, "Kiwi           ");
    write(file, 5504, "Kiwi~@@@@@@@@@\r\nGrows.");
    write(file, 5632, "Rain: some");
    Crop crop;
    CHECK(!readCrop(file, crop) && crop.name == "Kiwi");
    CHECK(crop.stages.w == 128 && crop.stages.dot(16, 0) == 1 && crop.closeUp.w == 112 && crop.closeUp.dot(0, 0) == 1);
    CHECK(crop.icon.w == 32 && crop.icon.h == 32 && crop.icon.dot(16, 16) == 1 && crop.buttons.w == 32);
    CHECK((crop.advice == std::vector<std::string>{"Kiwi", "", "Grows."}) && crop.needs.size() == 1);
    file.pop_back();
    CHECK(readCrop(file, crop));
}

void testFarm(const std::filesystem::path &) {
    constexpr size_t kCells = 0x152c4;
    Bytes file(139072);
    write(file, 0x21193 + 14, std::string_view("kiwi.crp\0X", 10));
    const auto cell = [&](int x, int y, uint32_t ground, uint32_t object) {
        uint8_t *at = &file[kCells + size_t(x * 96 + y) * 5];
        at[0] = uint8_t(ground);
        at[1] = uint8_t(ground >> 8);
        at[2] = uint8_t(object);
        at[3] = uint8_t(object >> 8);
    };
    cell(1, 0, 0x8003, 0);                 // tile 3, with a flag
    cell(0, 1, 688 + 8 + 2, 0x800);        // the second crop's third stage, nothing on it
    cell(95, 95, 3, 0x4000 | 0x800 | 850); // something standing on tile 3
    Farm farm;
    CHECK(!readFarm(file, farm) && farm.crops[1] == "kiwi.crp" && farm.crops[0].empty());
    if (farm.cells.empty())
        return;
    CHECK(farm.at(1, 0).ground == 3 && farm.at(0, 1).ground == 698 && farm.at(0, 1).object == 0);
    CHECK(farm.at(95, 95).object == 850);

    Picture tiles(640, 544);
    const auto paint = [&](int tile, int x, uint8_t dot) { tiles.dot(tile % 40 * 16 + x, tile / 40 * 16) = dot; };
    paint(3, 0, 6);
    paint(3, 1, 6);
    paint(850 + 32, 1, 9); // drawn over, where its mask is black
    paint(850 + 232, 0, 15);
    std::array<Picture, kFarmCrops> stages;
    stages[1] = Picture(128, 16);
    stages[1].dot(2 * 16, 0) = 10;
    Picture drawn;
    CHECK(!drawFarm(farm, tiles, stages, drawn) && drawn.w == 1536 && drawn.h == 1536);
    if (drawn.w == 1536) {
        CHECK(drawn.dot(16, 0) == 6 && drawn.dot(0, 16) == 10);
        CHECK(drawn.dot(95 * 16, 95 * 16) == 6 && drawn.dot(95 * 16 + 1, 95 * 16) == 9);
    }
    CHECK(drawFarm(farm, Picture(16, 16), stages, drawn));

    Bytes dots(1920);
    dots[3] = 0x12;
    dots[320 + 3] = 0x34;
    dots[4 * 320 + 58] = 0x56; // tile 698, in the third row of tiles
    CHECK(!drawOverview(farm, dots, drawn) && drawn.w == 192);
    if (drawn.w == 192) {
        CHECK(drawn.dot(2, 0) == 1 && drawn.dot(3, 0) == 2 && drawn.dot(2, 1) == 3 && drawn.dot(3, 1) == 4);
        CHECK(drawn.dot(0, 2) == 5 && drawn.dot(1, 2) == 6);
    }
    CHECK(drawOverview(farm, Bytes(100), drawn));
    file.pop_back();
    CHECK(readFarm(file, farm));
}

} // namespace

static const reluva::test::Suite
    kSuite("simfarm.unit.formats",
           {
               {"archive", testArchive},
               {"pictures", testPictures},
               {"crop", testCrop},
               {"farm", testFarm},
               {"viewer registration", [](const std::filesystem::path &) { CHECK(findViewer("simfarm") != nullptr); }},
           });
