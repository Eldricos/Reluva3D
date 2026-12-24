// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// StarCraft's unit tests: its files' formats, and checking an install's, on files made in code.

#include "common/bytes.h"
#include "common/stream.h"
#include "engines/registry.h"
#include "engines/starcraft/formats/data_table.h"
#include "engines/starcraft/formats/game_files.h"
#include "engines/starcraft/formats/pictures.h"
#include "engines/starcraft/formats/scenario.h"
#include "engines/starcraft/formats/tileset.h"

#include "tests/support/mpq_writer.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::starcraft;

namespace {

using Bytes = std::vector<uint8_t>;

void add16(Bytes &to, std::initializer_list<unsigned> values) {
    for (const unsigned value : values) {
        to.push_back(uint8_t(value));
        to.push_back(uint8_t(value >> 8));
    }
}

void add32(Bytes &to, uint32_t value) {
    add16(to, {value & 0xffff, value >> 16});
}

void add(Bytes &to, const Bytes &bytes) {
    to.insert(to.end(), bytes.begin(), bytes.end());
}

Bytes text(const std::string &s) {
    return {s.begin(), s.end()};
}

/** A .tbl of these texts. */
Bytes makeStrings(const std::vector<std::string> &strings) {
    Bytes out;
    add16(out, {unsigned(strings.size())});
    unsigned at = 2 + unsigned(strings.size()) * 2;
    for (const std::string &s : strings) {
        add16(out, {at});
        at += unsigned(s.size()) + 1;
    }
    for (const std::string &s : strings) {
        add(out, text(s));
        out.push_back(0);
    }
    return out;
}

Bytes section(const char *name, const Bytes &data) {
    Bytes out = text(name);
    add32(out, uint32_t(data.size()));
    add(out, data);
    return out;
}

/** A map of 2 by 2 tiles with one unit, without the section `without`. */
Bytes makeScenario(const std::string &without = {}) {
    Bytes size;
    add16(size, {2, 2});
    Bytes names;
    add16(names, {2, 1});
    Bytes tiles;
    add16(tiles, {16, 17, 18, 19});
    Bytes unit(36);
    writeLE16(&unit[4], 40);
    writeLE16(&unit[6], 24);
    writeLE16(&unit[8], 7);
    unit[16] = 3;
    const std::vector<std::pair<std::string, Bytes>> sections = {
        {"VER ", {59, 0}}, {"ERA ", {4, 0}},
        {"DIM ", size},    {"OWNR", {6, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 7}},
        {"SPRP", names},   {"STR ", makeStrings({"About it", "\x04The Name"})},
        {"MTXM", tiles},   {"UNIT", unit},
    };
    Bytes out;
    for (const auto &[name, data] : sections)
        if (name != without)
            add(out, section(name.c_str(), data));
    return out;
}

void testPcx() {
    Bytes file(128);
    file[0] = 10;
    file[1] = 5;
    file[2] = 1;
    file[3] = 8;
    writeLE16(&file[8], 4);
    writeLE16(&file[10], 1);
    file[65] = 1;
    writeLE16(&file[66], 6);
    // Five pixels a row and one to spare; 0xc1 before a value that would be read as a count.
    add(file, {0xc4, 7, 1, 9, 0xc1, 0xc8, 0xc5, 2});
    file.push_back(12);
    Bytes colours(768);
    colours[7 * 3 + 1] = 200;
    add(file, colours);
    IndexedImage picture;
    Palette palette = {};
    CHECK(!readPcx(file, picture, palette));
    CHECK(picture.w == 5 && picture.h == 2);
    CHECK(picture.pixels == (Bytes{7, 7, 7, 7, 1, 0xc8, 2, 2, 2, 2}));
    const image::Image shown = colour(picture, palette);
    CHECK(shown.pixel(0, 0)[1] == 200 && shown.pixel(0, 0)[3] == 255);

    Bytes cut = file;
    cut.erase(cut.begin() + 128, cut.begin() + 130);
    CHECK(readPcx(cut, picture, palette));
    file[65] = 3;
    CHECK(readPcx(file, picture, palette));
    CHECK(readPcx(Bytes(20), picture, palette));
}

void testGrp() {
    // A frame of 4 by 2 at (1, 1) on a canvas of 6 by 4: a skip and a run; then pixels as they are.
    Bytes file;
    add16(file, {1, 6, 4});
    add(file, {1, 1, 4, 2});
    add32(file, 14);
    add16(file, {4, 7});
    add(file, {0x81, 0x43, 5, 4, 1, 2, 3, 4});
    Grp grp;
    CHECK(!grp.open(file));
    CHECK(grp.frames() == 1 && grp.width() == 6 && grp.height() == 4);
    const Bytes expected = {0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 5, 0, 0, 1, 2, 3, 4, 0, 0, 0, 0, 0, 0, 0};
    CHECK(grp.frame(0).pixels == expected);
    Palette palette = {};
    const image::Image shown = colour(grp.frame(0), palette, true);
    CHECK(shown.pixel(0, 0)[3] == 0 && shown.pixel(2, 1)[3] == 255);

    Bytes cut(file.begin(), file.end() - 1);
    CHECK(grp.open(cut));
    Bytes outside = file;
    outside[6] = 3;
    CHECK(grp.open(outside));

    // Not packed: the frame's pixels end the file.
    Bytes stored(file.begin(), file.begin() + 14);
    add(stored, {9, 8, 7, 6, 5, 4, 3, 2});
    CHECK(!grp.open(stored));
    CHECK(grp.frame(0).pixels[7] == 9 && grp.frame(0).pixels[16] == 2);
}

void testTerrain() {
    std::map<std::string, Bytes> files;
    // The second group's first tile is the second picture, whose first two squares are the same, the second mirrored.
    Bytes &groups = files["tileset/jungle.cv5"];
    groups.resize(104);
    writeLE16(&groups[52 + 20], 1);
    Bytes &squares = files["tileset/jungle.vx4"];
    squares.resize(64);
    writeLE16(&squares[32], 1 << 1);
    writeLE16(&squares[34], 1 << 1 | 1);
    Bytes &flags = files["tileset/jungle.vf4"];
    flags.resize(64);
    writeLE16(&flags[32 + 2], Tileset::kWalkable);
    Bytes &pixels = files["tileset/jungle.vr4"];
    pixels.resize(128);
    pixels[64] = 5;
    files["tileset/jungle.wpe"] = Bytes(1024);
    files["tileset/jungle.wpe"][5 * 4 + 2] = 77;
    const auto read = [&](const std::string &name, Bytes &out) {
        const auto found = files.find(name);
        if (found == files.end())
            return Error::fail(name + " isn't there");
        out = found->second;
        return Error::success();
    };
    Tileset tileset;
    CHECK(!tileset.open("jungle", read));
    CHECK(tileset.groups() == 2 && tileset.palette()[5 * 3 + 2] == 77);
    IndexedImage out = {40, 40, Bytes(1600)};
    tileset.draw(16, out, 4, 2);
    CHECK(out.pixels[2 * 40 + 4] == 5 && out.pixels[2 * 40 + 4 + 15] == 5 && out.pixels[2 * 40 + 4 + 8] == 0);
    // Partly outside, and one there isn't.
    tileset.draw(16, out, -20, -20);
    tileset.draw(999, out, 0, 0);
    CHECK(tileset.square(16, 1) == Tileset::kWalkable && tileset.square(16, 0) == 0 && tileset.square(999, 0) == 0);

    CHECK(Tileset::nameOf(4) == "jungle" && Tileset::nameOf(12) == "jungle" && Tileset::nameOf(5).empty());
    files["tileset/jungle.vf4"].resize(32);
    CHECK(tileset.open("jungle", read));
    files.erase("tileset/jungle.vf4");
    CHECK(tileset.open("jungle", read));
}

void testStrings() {
    std::vector<std::string> strings;
    CHECK(!readStrings(makeStrings({"one", "", "\x03three\x01!\n"}), strings));
    CHECK(strings.size() == 4 && strings[0].empty() && strings[1] == "one" && strings[2].empty());
    CHECK(plainText(strings[3]) == "three!\n");
    CHECK(readStrings(Bytes{1}, strings));
    CHECK(readStrings(Bytes{9, 0, 1, 0}, strings));
}

void testScenario() {
    Scenario map;
    CHECK(!map.open(makeScenario()));
    CHECK(plainText(map.name) == "The Name" && map.description == "About it");
    CHECK(map.width == 2 && map.height == 2 && map.version == 59 && map.tileset == 4);
    CHECK(map.tiles == (std::vector<uint16_t>{16, 17, 18, 19}));
    CHECK(map.count(Scenario::kHuman) == 1 && map.count(Scenario::kComputer) == 2);
    CHECK(map.units.size() == 1 && map.units[0].type == 7 && map.units[0].player == 3 && map.units[0].x == 40);

    for (const char *needed : {"ERA ", "DIM ", "OWNR", "SPRP", "STR ", "MTXM"})
        CHECK(map.open(makeScenario(needed)));
    CHECK(map.open({}));

    // A later section goes over an earlier one's start, but units add up.
    Bytes more = makeScenario();
    add(more, section("MTXM", {1, 0}));
    add(more, section("UNIT", Bytes(36)));
    CHECK(!map.open(more) && map.tiles[0] == 1 && map.tiles[1] == 17 && map.units.size() == 2);

    // A size that goes back to where it's been ends the map.
    Bytes back = makeScenario();
    const uint32_t before = uint32_t(back.size()) + 8;
    add(back, text("JUMP"));
    add32(back, 0u - before);
    CHECK(!map.open(back) && map.units.size() == 1);
}

void testTables() {
    DataTable table;
    CHECK(DataTable::kinds().size() == 11);
    Bytes units(19876);
    units[0] = 78;                   // the first unit's flingy
    writeLE16(&units[228], 5);       // its subunit
    writeLE16(&units[228 + 912], 9); // the fourth column, which starts at row 106
    CHECK(!table.open("units", units));
    CHECK(table.rows() == 228 && table.columns().size() == 54);
    CHECK(table.value("flingy", 0) == 78 && table.value("subunit", 0) == 5);
    CHECK(table.value(3, 106) == 9 && table.value(3, 0) == 0 && table.value(3, 202) == 0);
    CHECK(table.value("no such column", 0) == 0 && table.value(99, 0) == 0);
    CHECK(table.open("units", Bytes(19192)));
    CHECK(table.open("nothing", units));
}

void testNames() {
    const Bytes program = text(std::string("\x01glue\\title\\title.pcx\0junk\0\"a b.got\"\0.x\0name.toolong\0", 53));
    CHECK(namesIn(program) == (std::vector<std::string>{"glue\\title\\title.pcx", "a b.got"}));
    CHECK(isPlayersOwn("Font\\FONT.ccd") && isPlayersOwn("font/font.gid") && !isPlayersOwn("font/font10.fnt"));
}

/** An install of made-up files. */
void makeInstall(const std::filesystem::path &dir) {
    using test::MpqEntry;
    std::filesystem::create_directories(dir / "maps");
    CHECK(writeFile(dir / "StarCraft.exe", text("rez\\named.txt")));
    CHECK(writeFile(dir / "storm.dll", text("a library")));
    CHECK(writeFile(dir / "StarDat.mpq",
                    test::makeMpq({
                        {"ARR\\IMAGES.TBL", makeStrings({"terran\\made.grp"}), MpqEntry::Packing::kImploded},
                        {"UNIT\\TERRAN\\MADE.GRP", {1, 2, 3}},
                        {"REZ\\NAMED.TXT", text("the first")},
                    })));
    CHECK(writeFile(dir / "patch_rt.mpq", test::makeMpq({{"REZ\\NAMED.TXT", text("the patch's")}})));
    CHECK(writeFile(dir / "maps" / "Made.scm",
                    test::makeMpq({{"(LISTFILE)", text("staredit\\scenario.chk\r\n")},
                                   {"STAREDIT\\SCENARIO.CHK", makeScenario(), MpqEntry::Packing::kCompressed, true}})));
}

void testGameFiles(const std::filesystem::path &tmp) {
    makeInstall(tmp);
    GameFiles game;
    CHECK(!game.open(tmp));
    CHECK(game.archives().size() == 2);
    Bytes data;
    CHECK(!game.read("rez/named.txt", data) && data == text("the patch's"));
    CHECK(!game.read("unit\\terran\\made.grp", data) && data.size() == 3);
    CHECK(game.read("rez/other.txt", data));
    CHECK(game.archives()[1].list().size() == 3);
    CHECK(mapFault(tmp / "maps" / "Made.scm").empty());
    CHECK(!mapFault(tmp / "patch_rt.mpq").empty());

    std::filesystem::remove(tmp / "patch_rt.mpq");
    CHECK(!game.open(tmp) && game.archives().size() == 1);
    std::filesystem::remove(tmp / "StarDat.mpq");
    CHECK(game.open(tmp));
}

void testVerify(const std::filesystem::path &tmp) {
    makeInstall(tmp / "one");
    test::checkVerifyGameFiles("starcraft", "starcraft", tmp / "one", "storm.dll", "StarDat.mpq", "maps/Made.scm");
    makeInstall(tmp / "two");
    test::checkVerifyGameFiles("starcraft", "starcraft", tmp / "two", "StarCraft.exe", "maps/Made.scm", "StarDat.mpq");
    // A file there in one language only isn't missing.
    test::MpqEntry list{"(LISTFILE)", {'a', '.', 't', 'x', 't'}};
    list.language = 0x416;
    CHECK(writeFile(tmp / "three.mpq", test::makeMpq({list, {"A.TXT", {'a'}}})));
    CHECK(archiveFault(tmp / "three.mpq").empty());
}

const test::Suite kSuite("starcraft.unit.formats",
                         {
                             {"pcx", [](const std::filesystem::path &) { testPcx(); }},
                             {"grp", [](const std::filesystem::path &) { testGrp(); }},
                             {"terrain", [](const std::filesystem::path &) { testTerrain(); }},
                             {"strings", [](const std::filesystem::path &) { testStrings(); }},
                             {"map", [](const std::filesystem::path &) { testScenario(); }},
                             {"tables", [](const std::filesystem::path &) { testTables(); }},
                             {"names", [](const std::filesystem::path &) { testNames(); }},
                             {"archives", testGameFiles},
                             {"verify", testVerify},
                         });

} // namespace
