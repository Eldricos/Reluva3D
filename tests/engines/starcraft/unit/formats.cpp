// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// StarCraft's unit tests: its files' formats, and checking an install's, on files made in code.

#include "common/bytes.h"
#include "common/stream.h"
#include "engines/registry.h"
#include "engines/starcraft/formats/data_table.h"
#include "engines/starcraft/formats/dialog.h"
#include "engines/starcraft/formats/game_files.h"
#include "engines/starcraft/formats/overlay.h"
#include "engines/starcraft/formats/pictures.h"
#include "engines/starcraft/formats/scenario.h"
#include "engines/starcraft/formats/scripts.h"
#include "engines/starcraft/formats/tileset.h"
#include "engines/starcraft/formats/trigger.h"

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

/** A trigger for player 1: if they have no more than 3 of unit 7, wait and show text 2. */
Bytes makeTrigger() {
    Bytes out(2400);
    writeLE32(&out[4], 13);
    writeLE32(&out[8], 3);
    writeLE16(&out[12], 7);
    out[14] = 1;
    out[15] = 2;
    writeLE32(&out[320 + 12], 500);
    out[320 + 26] = 4;
    writeLE32(&out[352 + 4], 2);
    out[352 + 26] = 9;
    out[2372] = 1;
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
        {"VER ", {59, 0}},       {"ERA ", {4, 0}},
        {"DIM ", size},          {"OWNR", {6, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 7}},
        {"SPRP", names},         {"STR ", makeStrings({"About it", "\x04The Name"})},
        {"MTXM", tiles},         {"UNIT", unit},
        {"TRIG", makeTrigger()},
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
    CHECK(map.triggers.size() == 1 && map.briefings.empty() && map.texts.size() == 3);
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

void testOverlay() {
    // Two frames of two places; the second frame has nothing at its second.
    Bytes file;
    for (const uint32_t value : {2, 2, 16, 20})
        add32(file, value);
    add(file, {3, 0xfe, 0, 5, 1, 2, 127, 127});
    Overlay overlay;
    CHECK(!overlay.open(file));
    CHECK(overlay.frames.size() == 2 && overlay.frames[0].size() == 2);
    CHECK(overlay.frames[0][0].x == 3 && overlay.frames[0][0].y == -2);
    CHECK(!overlay.frames[1][0].none() && overlay.frames[1][1].none());
    file.pop_back();
    CHECK(overlay.open(file));
    CHECK(overlay.open(Bytes(7)));
    file[3] = 0xff;
    CHECK(overlay.open(file));
}

void testDialog() {
    // A dialog, a button in it with a movie, and their texts.
    constexpr size_t kButton = 86;
    constexpr size_t kMovie = 172;
    constexpr size_t kTexts = 202;
    Bytes file(kTexts);
    writeLE32(&file[20], kTexts);
    writeLE32(&file[66], kButton);
    writeLE16(&file[kButton + 4], 10);
    writeLE16(&file[kButton + 6], 20);
    writeLE16(&file[kButton + 8], 109);
    writeLE16(&file[kButton + 10], 39);
    writeLE32(&file[kButton + 20], kTexts + 5);
    writeLE32(&file[kButton + 24], 0x218);
    writeLE16(&file[kButton + 32], 0xfffd);
    file[kButton + 34] = 14;
    writeLE32(&file[kButton + 66], kMovie);
    file[kMovie + 4] = 12;
    writeLE32(&file[kMovie + 10], kTexts + 11);
    file[kMovie + 18] = 6;
    file[kMovie + 20] = 7;
    add(file, text(std::string("Made\0cBack\0a.smk\0", 17)));
    file.push_back(0);
    Dialog dialog;
    CHECK(!dialog.open(file));
    CHECK(dialog.parts.size() == 2 && dialog.parts[0].text == "Made");
    const Dialog::Part &button = dialog.parts[1];
    CHECK(button.id == -3 && button.text == "cBack" && button.flags == 0x218);
    CHECK(button.place.left == 10 && button.place.top == 20 && button.place.right == 109 && button.place.bottom == 39);
    CHECK(button.movies.size() == 1 && button.movies[0].file == "a.smk");
    CHECK(button.movies[0].flags == 12 && button.movies[0].x == 6 && button.movies[0].y == 7);

    Bytes endless = file;
    writeLE32(&endless[kButton], kButton);
    CHECK(dialog.open(endless));
    endless = file;
    writeLE32(&endless[kMovie], kMovie);
    CHECK(dialog.open(endless));
    file[kButton + 34] = 15;
    CHECK(dialog.open(file));
    CHECK(dialog.open(Bytes(85)));
}

void testTriggers() {
    std::vector<Trigger> triggers;
    CHECK(!readTriggers(makeTrigger(), false, triggers) && triggers.size() == 1);
    CHECK(triggers[0].conditions.size() == 1 && triggers[0].actions.size() == 2);
    const Trigger::Condition &condition = triggers[0].conditions[0];
    CHECK(conditionName(condition.kind) == "commands" && condition.comparison == 1);
    CHECK(condition.group == 13 && condition.number == 3 && condition.unit == 7);
    CHECK(actionName(triggers[0].actions[0].kind, false) == "wait" && triggers[0].actions[0].time == 500);
    CHECK(actionName(triggers[0].actions[1].kind, false) == "show text" && triggers[0].actions[1].text == 2);
    CHECK(triggers[0].players[0] == 1 && triggers[0].players[1] == 0);
    CHECK(actionName(9, true) == "allow skipping" && actionName(10, true) == "?");

    Bytes unknown = makeTrigger();
    unknown[320 + 26] = 10;
    CHECK(!readTriggers(unknown, false, triggers) && readTriggers(unknown, true, triggers));
    unknown = makeTrigger();
    unknown[15] = 24;
    CHECK(readTriggers(unknown, false, triggers));
    CHECK(readTriggers(Bytes(2399), false, triggers));
}

void testGameKind() {
    Bytes file(97);
    file[0] = 3;
    file[1] = 'G';
    file[33] = 'M';
    file[65] = 7;
    file[67] = 2;
    file[69] = 30;
    GameKind game;
    CHECK(!game.open(file));
    CHECK(game.name == "G" && game.choice == "M" && game.kind == 7 && game.variant == 2 && game.value == 30);
    file[67] = 8;
    CHECK(game.open(file));
    file[67] = 2;
    file[0] = 2;
    CHECK(game.open(file));
    CHECK(game.open(Bytes(96)));
}

void testAnimations() {
    // Number 5: starts with a frame, waits and goes round; dies with one of two sounds.
    const Bytes script = {0, 17, 0, 5, 1, 7, 0, 0, 0x19, 2, 1, 0, 2, 0, 0x16};
    const auto make = [&](bool older) {
        const unsigned base = older ? 8 : 4;
        Bytes file;
        if (older)
            add16(file, {5, 8, 0xffff, 0});
        else
            add32(file, 4 + 12 + 15);
        add(file, text("SCPE"));
        add32(file, 1);
        add16(file, {base + 12, base + 12 + 8});
        add(file, script);
        writeLE16(&file[base + 12 + 6], uint16_t(base + 12));
        if (!older)
            add16(file, {5, 4, 0xffff, 0});
        return file;
    };
    for (const bool older : {false, true}) {
        const uint16_t at = older ? 20 : 16;
        ScriptFile file;
        CHECK(!file.open(make(older), ScriptFile::Kind::kAnimations));
        CHECK(file.scripts.size() == 1 && file.scripts[0].name == "5");
        CHECK(file.scripts[0].starts == (std::vector<uint16_t>{at, uint16_t(at + 8)}));
        CHECK(file.commands.size() == 5);
        CHECK(file.describe(file.commands[at]) == "frame 17");
        CHECK(file.describe(file.commands[uint16_t(at + 8)]) == "sound of 2 1 2");
    }
    CHECK(animationName(1) == "die" && animationName(28) == "?");

    ScriptFile file;
    Bytes damaged = make(false);
    damaged[16] = 69;
    CHECK(file.open(damaged, ScriptFile::Kind::kAnimations));
    damaged = make(false);
    damaged[22] = 17; // into the first command
    CHECK(file.open(damaged, ScriptFile::Kind::kAnimations));
    damaged = make(false);
    damaged[25] = 200; // more sounds than there's room for
    CHECK(file.open(damaged, ScriptFile::Kind::kAnimations));
    damaged = make(false);
    damaged.resize(damaged.size() - 4);
    CHECK(file.open(damaged, ScriptFile::Kind::kAnimations));
    CHECK(file.open(Bytes(3), ScriptFile::Kind::kAnimations));
}

void testComputerScripts() {
    // "Made" goes on at minute 6, or stops; "Else" is in the other file.
    Bytes file;
    add32(file, 10);
    add(file, {0x31, 6, 9, 0, 0x24, 0x24});
    add(file, text("Made"));
    for (const uint32_t value : {4, 1053, 3})
        add32(file, value);
    add(file, text("Else"));
    for (const uint32_t value : {0, 1054, 1, 0})
        add32(file, value);
    writeLE16(&file[6], 9);
    ScriptFile scripts;
    CHECK(!scripts.open(file, ScriptFile::Kind::kComputer));
    CHECK(scripts.scripts.size() == 2 && scripts.commands.size() == 3);
    CHECK(scripts.scripts[0].name == "Made" && scripts.scripts[0].title == 1053 && scripts.scripts[0].flags == 3);
    CHECK(scripts.scripts[1].starts[0] == 0);
    CHECK(scripts.describe(scripts.commands[4]) == "go to after minutes 6 9");

    Bytes shorter;
    add32(shorter, 5);
    shorter.push_back(0x24);
    add(shorter, text("Made"));
    add32(shorter, 4);
    add32(shorter, 0);
    CHECK(!scripts.open(shorter, ScriptFile::Kind::kBroodWar));
    CHECK(scripts.scripts.size() == 1 && scripts.describe(scripts.commands[4]) == "stop");
    shorter[4] = 113;
    CHECK(scripts.open(shorter, ScriptFile::Kind::kBroodWar));

    CHECK(scriptKind("scripts\\AIScript.bin") == ScriptFile::Kind::kComputer);
    CHECK(scriptKind("scripts/iscript.bin") == ScriptFile::Kind::kAnimations);
    CHECK(!scriptKind("rez/gluMain.bin"));
}

const test::Suite kSuite("starcraft.unit.formats",
                         {
                             {"pcx", [](const std::filesystem::path &) { testPcx(); }},
                             {"grp", [](const std::filesystem::path &) { testGrp(); }},
                             {"terrain", [](const std::filesystem::path &) { testTerrain(); }},
                             {"strings", [](const std::filesystem::path &) { testStrings(); }},
                             {"map", [](const std::filesystem::path &) { testScenario(); }},
                             {"tables", [](const std::filesystem::path &) { testTables(); }},
                             {"overlays", [](const std::filesystem::path &) { testOverlay(); }},
                             {"dialogs", [](const std::filesystem::path &) { testDialog(); }},
                             {"triggers", [](const std::filesystem::path &) { testTriggers(); }},
                             {"game-kinds", [](const std::filesystem::path &) { testGameKind(); }},
                             {"animations", [](const std::filesystem::path &) { testAnimations(); }},
                             {"computer", [](const std::filesystem::path &) { testComputerScripts(); }},
                             {"names", [](const std::filesystem::path &) { testNames(); }},
                             {"archives", testGameFiles},
                             {"verify", testVerify},
                         });

} // namespace
