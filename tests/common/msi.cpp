// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows Installer databases (common/msi.h), built by the test.

#include "common/msi.h"

#include "tests/support/damage.h"
#include "tests/support/msi_writer.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using test::MsiCell;
using test::MsiTableData;

// Column types as a setup's database has them.
constexpr uint16_t kKey = 0x2d48;   // a key, text of up to 72
constexpr uint16_t kText = 0x0d48;  // text
constexpr uint16_t kNamed = 0x0fff; // localizable text
constexpr uint16_t kOptional = 0x1d48;
constexpr uint16_t kLong = 0x0104;  // a 32-bit number
constexpr uint16_t kShort = 0x0502; // a 16-bit one
constexpr uint16_t kShortKey = 0x2502;
constexpr uint16_t kStream = 0x0900; // a stream's marker

// A game's setup: its folder under Program Files, two folders in it (one
// named "." and so the same), and a file in the system's folder.
std::vector<MsiTableData> setupTables() {
    const MsiCell null;
    return {
        {"Property", {{"Property", kKey}, {"Value", 0x0f00}}, {{"ProductName", "A Game"}, {"ProductCode", "{X}"}}},
        {"Directory",
         {{"Directory", kKey}, {"Directory_Parent", kOptional}, {"DefaultDir", kNamed}},
         {{"TARGETDIR", null, "SourceDir"},
          {"ProgramFilesFolder", "TARGETDIR", ".:PROGRA~1|program files"},
          {"MAKER", "ProgramFilesFolder", "MAKER~1|The Maker"},
          {"GAMEDIR", "MAKER", "AGAME~1|A Game:SOURCE"},
          {"INSTALLDIR", "GAMEDIR", "."},
          {"DATA", "INSTALLDIR", "Data"},
          {"SAME", "DATA", "."},
          {"SOUNDS", "SAME", "SOUNDS~1|Sound Files"},
          {"SystemFolder", "TARGETDIR", ".:System32"}}},
        {"Component",
         {{"Component", kKey},
          {"ComponentId", 0x1d26},
          {"Directory_", kText},
          {"Attributes", kShort},
          {"Condition", 0x1dff},
          {"KeyPath", kOptional}},
         {{"Main", "{A}", "INSTALLDIR", 0, null, "game.exe"},
          {"Sounds", "{B}", "SOUNDS", 0, "Language=1033", null},
          {"Data", "{C}", "SAME", 0, null, null},
          {"System", "{D}", "SystemFolder", 0, null, null}}},
        {"File",
         {{"File", kKey},
          {"Component_", kText},
          {"FileName", kNamed},
          {"FileSize", kLong},
          {"Version", 0x1d48},
          {"Language", 0x1d14},
          {"Attributes", 0x1502},
          {"Sequence", kShort}},
         {{"_GAME", "Main", "GAME~1.EXE|game.exe", 70000, "1.0.0.0", "1033", 0x4000, 1},
          {"_HELLO", "Sounds", "HELLO~1.WAV|Hello There.wav", 12, null, null, 0x4000, 3},
          {"_MAP", "Data", "map.dat", 0, null, null, 0x4000, 2},
          {"_SYS", "System", "helper.dll", 5, "2.0", null, 0x4000, 4}}},
        {"Media",
         {{"DiskId", kShortKey},
          {"LastSequence", kShort},
          {"DiskPrompt", 0x1f40},
          {"Cabinet", 0x1dff},
          {"VolumeLabel", 0x1d20},
          {"Source", kOptional}},
         {{2, 4, null, "Data2.cab", "DISK1", null}, {1, 2, null, "Data1.cab", "DISK1", null}}},
        {"MsiFileHash",
         {{"File_", kKey},
          {"Options", kShort},
          {"HashPart1", kLong},
          {"HashPart2", kLong},
          {"HashPart3", kLong},
          {"HashPart4", kLong}},
         {{"_HELLO", 0, int32_t(0x04030201), int32_t(0x08070605), int32_t(0x0c0b0a09), int32_t(0x800f0e0d)}}},
        {"Binary", {{"Name", kKey}, {"Data", kStream}}, {{"Icon", 1}}},
        {"Registry", {{"Registry", kKey}, {"Value", 0x1fff}}, {}, true},
        {"Numbers",
         {{"Key", kShortKey}, {"Long", 0x1104}, {"Text", 0x1fff}},
         {{-5, -2000000000, "caf\xe9"}, {7, null, null}}},
    };
}

std::vector<uint8_t> setupDatabase(bool longIndexes = false) {
    return test::makeMsi(setupTables(), {1252, longIndexes, {{"Binary.Icon", {1, 2, 3}}, {"Data1.cab", {4, 5}}}});
}

void testTables() {
    for (const bool longIndexes : {false, true}) {
        MsiDatabase db;
        CHECK(!db.open(setupDatabase(longIndexes)));
        CHECK(db.tables().size() == 9 && db.tables()[0] == "Property");
        CHECK(db.property("ProductName") == "A Game" && !db.property("Missing"));
        MsiTable t;
        CHECK(!db.table("Numbers", t) && t.rows.size() == 2 && t.columns.size() == 3);
        CHECK(t.column("Text") == 2 && t.column("text") < 0 && t.columns[0].key() && t.columns[1].nullable() &&
              !t.columns[1].isString() && t.columns[2].isString());
        if (t.rows.size() == 2) {
            CHECK(t.rows[0][0].number == -5 && t.rows[0][1].number == -2000000000 && t.rows[0][2].text == "caf\u00e9");
            CHECK(!t.rows[1][0].null && t.rows[1][1].null && t.rows[1][2].null);
        }
        // A table with no rows has no stream.
        CHECK(!db.table("Registry", t) && t.rows.empty() && t.columns.size() == 2);
        CHECK(db.table("Shortcut", t));
        // A stream column, and the streams beside the tables.
        CHECK(!db.table("Binary", t) && t.rows.size() == 1 && t.columns[1].isStream() && !t.rows[0][1].null);
        std::vector<uint8_t> bytes;
        CHECK(!db.stream("Binary.Icon", bytes) && bytes == std::vector<uint8_t>({1, 2, 3}));
        CHECK(!db.stream("Data1.cab", bytes) && bytes == std::vector<uint8_t>({4, 5}) && db.stream("Data2.cab", bytes));
    }
}

void testInstalledFiles() {
    MsiDatabase db;
    CHECK(!db.open(setupDatabase()));
    std::vector<MsiFile> files;
    size_t elsewhere = 0;
    CHECK(!msiInstalledFiles(db, "INSTALLDIR", files, &elsewhere));
    CHECK(files.size() == 3 && elsewhere == 1);
    if (files.size() == 3) {
        CHECK(files[0].path == "game.exe" && files[0].key == "_GAME" && files[0].size == 70000 &&
              files[0].version == "1.0.0.0" && files[0].sequence == 1 && files[0].attributes == 0x4000);
        CHECK(files[1].path == "Data/map.dat" && files[1].size == 0 && files[1].version.empty());
        CHECK(files[2].path == "Data/Sound Files/Hello There.wav" && files[2].component == "Sounds");
    }
    // From the top: Program Files' and the system's folders' names are ".", which Windows sets.
    CHECK(!msiInstalledFiles(db, "TARGETDIR", files) && files.size() == 4 && files[3].path == "helper.dll" &&
          files[0].path == "The Maker/A Game/game.exe");

    std::vector<MsiMedia> media;
    CHECK(!msiMedia(db, media) && media.size() == 2 && media[0].diskId == 1 && media[0].lastSequence == 2 &&
          media[0].cabinet == "Data1.cab" && media[1].cabinet == "Data2.cab" && media[1].volumeLabel == "DISK1");
    std::map<std::string, std::array<uint8_t, 16>> hashes;
    const std::array<uint8_t, 16> md5 = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0x80};
    CHECK(!msiFileHashes(db, hashes) && hashes.size() == 1 && hashes["_HELLO"] == md5);

    // A name that would leave the folder, and folders inside each other.
    std::vector<MsiTableData> tables = setupTables();
    tables[3].rows[1][2] = "x|..";
    CHECK(!db.open(test::makeMsi(tables)) && msiInstalledFiles(db, "INSTALLDIR", files));
    tables = setupTables();
    tables[1].rows[5][2] = "a/b";
    CHECK(!db.open(test::makeMsi(tables)) && msiInstalledFiles(db, "INSTALLDIR", files));
    tables = setupTables();
    tables[1].rows[1][1] = "MAKER";
    CHECK(!db.open(test::makeMsi(tables)) && msiInstalledFiles(db, "INSTALLDIR", files));
    tables = setupTables();
    tables[3].rows[0][1] = "Nothing";
    CHECK(!db.open(test::makeMsi(tables)) && msiInstalledFiles(db, "INSTALLDIR", files));
}

void testNames() {
    // "AB" is one unit: A (10), then B (11) in the six bits above.
    CHECK(msiPackedName("AB", false) == std::u16string(1, char16_t(0x3800 + 10 + (11 << 6))));
    CHECK(msiPackedName("File", true) == test::packMsiName("File", true));
    CHECK(msiPackedName("x", false) == std::u16string(1, char16_t(0x4800 + 59)));
    for (const char *name : {"Binary.NewBinary1", "_StringPool", "a-b c", "Data1.cab"})
        CHECK(msiUnpackedName(msiPackedName(name, false)) == name &&
              msiUnpackedName(test::packMsiName(name, true)) == std::string("!") + name);
    CHECK(msiUnpackedName(u"\u0005SummaryInformation") == "\x05SummaryInformation");
}

void testRefused() {
    MsiDatabase db;
    CHECK(db.open({}) && db.open(test::makeCompoundFile({{u"other", {1, 2}, false, u""}})));
    // Strings in a code page not read, text that isn't in the pool, a long string.
    std::vector<MsiTableData> tables = setupTables();
    CHECK(db.open(test::makeMsi(tables, {932, false, {}})));
    tables[8].rows[0][2] = "cafe";
    CHECK(!db.open(test::makeMsi(tables, {932, false, {}})));
    tables[8].rows[0][2] = "";
    CHECK(db.open(test::makeMsi(tables)));
    const std::vector<uint8_t> file = test::makeMsi(setupTables());
    MsiTable t;
    // A table's stream not a whole number of rows, or naming a string not in the pool.
    tables = setupTables();
    tables[7].noStream = false;
    tables[7].stream = {1, 0, 2};
    CHECK(!db.open(test::makeMsi(tables)) && db.table("Registry", t) && !db.table("Directory", t));
    tables[7].stream = {1, 0, 0xff, 0x7f};
    CHECK(!db.open(test::makeMsi(tables)) && db.table("Registry", t));
    // A column of a width not known.
    tables = setupTables();
    tables[8].columns[1].second = 0x1103;
    CHECK(!db.open(test::makeMsi(tables)) && db.table("Numbers", t) && !db.table("File", t));
    test::eachDamaged(file, 300, [](const std::vector<uint8_t> &copy) {
        MsiDatabase damaged;
        if (damaged.open(copy))
            return;
        MsiTable table;
        for (const std::string &name : damaged.tables())
            static_cast<void>(damaged.table(name, table));
        std::vector<MsiFile> files;
        static_cast<void>(msiInstalledFiles(damaged, "INSTALLDIR", files));
    });
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.msi", {
                                  {"tables", [](const std::filesystem::path &) { testTables(); }},
                                  {"installed files", [](const std::filesystem::path &) { testInstalledFiles(); }},
                                  {"packed names", [](const std::filesystem::path &) { testNames(); }},
                                  {"damaged databases refused", [](const std::filesystem::path &) { testRefused(); }},
                              });
