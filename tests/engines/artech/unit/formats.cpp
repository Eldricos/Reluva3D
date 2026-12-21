// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Artech's unit tests for its files: data archives, UAP sprites and
// puzzles, built here as the game's are laid out.

#include "engines/artech/formats/dat.h"
#include "engines/artech/formats/puzzles.h"
#include "engines/artech/formats/uap.h"

#include "tests/engines/artech/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <cstring>

using namespace reluva;
using namespace reluva::test::artech;

namespace {

void testDat(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> sprite(70000, 7); // past one stored block
    const auto bytes = buildDat({{artech::kTypeBmp, test::toBytes("BMhello")}, {artech::kTypeUap, sprite}});
    artech::DatHeader header;
    CHECK(!artech::parseDatHeader(bytes, header));
    CHECK(header.unknown == 0x12345678 && header.entries.size() == 2);
    CHECK(header.entries[1].type == artech::kTypeUap && header.entries[1].size == sprite.size());

    test::writeFile(tmp / "wheel.dat", bytes);
    artech::DatArchive archive;
    CHECK(!archive.open(tmp / "wheel.dat"));
    std::vector<uint8_t> out;
    CHECK(!archive.read(0, out) && out == test::toBytes("BMhello"));
    CHECK(!archive.read(1, out) && out == sprite);
    CHECK(archive.read(2, out));

    // Only "Artech" archives of version 2.3, their tables whole.
    auto other = bytes;
    other[0] = 'X';
    CHECK(artech::parseDatHeader(other, header));
    other = bytes;
    other[10] = 2;
    CHECK(artech::parseDatHeader(other, header));
    other.assign(bytes.begin(), bytes.begin() + 0x1c + 20);
    CHECK(artech::parseDatHeader(other, header));
    test::writeFile(tmp / "short.dat", other);
    CHECK(archive.open(tmp / "short.dat"));

    // An entry whose size isn't what it unpacks to.
    const artech::DatEntry entry{0, 3, 1, 0};
    const auto packed = zlibStored(test::toBytes("four"));
    CHECK(artech::unpackDatEntry(entry, packed.data(), packed.size(), out));

    CHECK(std::strcmp(artech::dataTypeName(artech::kTypeChunky), "Chunky") == 0);
    CHECK(std::strcmp(artech::dataTypeName(19), "?") == 0);
}

void testUap() {
    // Kind 6: index 0 clear, the rest from the palette with their alpha, the
    // colours stored times it; rows of 3 padded to 4.
    artech::Sprite sprite;
    const auto six = buildUap(6, 3, 2, 10, 20, {{255, 0, 0, 255}, {0, 0, 128, 128}}, {0, 1, 2, 2, 1, 0});
    CHECK(!artech::decodeUap(six, sprite));
    CHECK(sprite.x == 10 && sprite.y == 20 && sprite.kind == 6 && sprite.image.w == 3 && sprite.image.h == 2);
    CHECK((std::vector<uint8_t>(sprite.image.pixel(0, 0), sprite.image.pixel(0, 0) + 12) ==
           std::vector<uint8_t>{0, 0, 0, 0, 255, 0, 0, 255, 0, 0, 255, 128}));
    CHECK((std::vector<uint8_t>(sprite.image.pixel(0, 1), sprite.image.pixel(0, 1) + 4) ==
           std::vector<uint8_t>{0, 0, 255, 128}));

    // Kind 5: opaque, its palette from index 0.
    const auto five = buildUap(5, 2, 1, 0, 0, {{1, 2, 3, 0}, {4, 5, 6, 0}}, {1, 0});
    CHECK(!artech::decodeUap(five, sprite));
    CHECK((sprite.image.rgba == std::vector<uint8_t>{4, 5, 6, 255, 1, 2, 3, 255}));

    // A colour past the palette, a kind not seen, pixels cut short.
    CHECK(artech::decodeUap(buildUap(6, 1, 1, 0, 0, {{1, 2, 3, 255}}, {2}), sprite));
    CHECK(sprite.image.rgba.empty());
    auto other = six;
    other[8] = 7;
    CHECK(artech::decodeUap(other, sprite));
    other.assign(six.begin(), six.end() - 1);
    CHECK(artech::decodeUap(other, sprite));
}

void testPuzzles() {
    const auto bytes = buildPuzzles({
        {{"", "   ALUMINUM", "FOIL", ""}, 43, ""},
        {{"A LOCOMOTIVE", " OR PART OF A", " WEDDING DRESS", ""}, 19, "*TRAIN/TERRAIN/CABOOSE"},
        {{"", "COMES", "THE BRIDE", ""}, 17, "//"},
    });
    std::vector<artech::Puzzle> puzzles;
    CHECK(!artech::parsePuzzles(bytes, puzzles) && puzzles.size() == 3);
    if (puzzles.size() != 3)
        return;
    CHECK(puzzles[0].rows[1] == "   ALUMINUM   " && puzzles[0].rows[0] == std::string(12, ' '));
    CHECK(puzzles[0].solution() == "ALUMINUM FOIL" && puzzles[0].choices.empty() && puzzles[0].answer == -1);
    CHECK(std::strcmp(artech::puzzleCategoryName(puzzles[0].category), "Around the house") == 0);
    CHECK(puzzles[1].solution() == "A LOCOMOTIVE OR PART OF A WEDDING DRESS");
    CHECK((puzzles[1].choices == std::vector<std::string>{"TRAIN", "TERRAIN", "CABOOSE"}) && puzzles[1].answer == 0);
    CHECK(puzzles[2].choices.size() == 3 && puzzles[2].answer == -1);
    CHECK(std::strcmp(artech::puzzleCategoryName(53), "?") == 0);

    // The last record without its 2 unread bytes, as Regular.bin's; one
    // byte fewer is too few.
    const std::vector<uint8_t> unended(bytes.begin(), bytes.end() - 2);
    CHECK(!artech::parsePuzzles(unended, puzzles) && puzzles.size() == 3);
    const std::vector<uint8_t> cut(bytes.begin(), bytes.end() - 3);
    CHECK(artech::parsePuzzles(cut, puzzles));
}

} // namespace

static const reluva::test::Suite kSuite("artech.unit.formats",
                                        {
                                            {"data archives", [](const std::filesystem::path &tmp) { testDat(tmp); }},
                                            {"UAP sprites", [](const std::filesystem::path &) { testUap(); }},
                                            {"puzzles", [](const std::filesystem::path &) { testPuzzles(); }},
                                        });
