// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa's unit tests: Galaxy Angel's archives and tables.

#include "engines/ikusa/galaxyangel/formats/pak.h"
#include "engines/ikusa/galaxyangel/formats/table.h"
#include "tests/engines/ikusa/data_writer.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;
namespace fs = std::filesystem;

namespace {

void testIds() {
    // The game's own, from its archive's index.
    CHECK(entryId("tbi_01.tbl") == 0x6f535039);
    CHECK(entryId("0190.scn") == 0x3cb047da);
    CHECK(entryId("TBI_01.TBL") == entryId("tbi_01.tbl"));
    CHECK(nameHash("AB") != nameHash("ab"));
    CHECK(nameHash("") == 0);
    // A byte over 0x7f counts as negative.
    CHECK(nameHash("\xff") >> 24 == 0xff);
}

void testArchive(const fs::path &tmp) {
    const std::vector<uint8_t> plain = {1, 2, 3};
    const std::vector<uint8_t> text = test::toBytes("some text, packed");
    std::vector<uint8_t> damaged = test::packed(text);
    damaged.back() ^= 1;
    test::writePak(tmp / "a.pak", {{"plain.bin", plain}, {"packed.txt", test::packed(text)}, {"bad.txt", damaged}});
    Pak pak;
    CHECK(!pak.open(tmp / "a.pak"));
    CHECK(pak.entries().size() == 3);
    CHECK(!pak.find("nothing.bin"));
    std::vector<uint8_t> data;
    CHECK(pak.find("PLAIN.bin") && !pak.read(*pak.find("PLAIN.bin"), data) && data == plain);
    CHECK(pak.find("packed.txt") && !pak.read(*pak.find("packed.txt"), data) && data == text);
    CHECK(pak.find("bad.txt") && pak.read(*pak.find("bad.txt"), data) && data.empty());

    // An entry past the volume's end, and a volume that isn't there.
    CHECK(pak.read({1, 0, 1000, 10}, data));
    CHECK(pak.read({1, 1, 0, 1}, data));

    // A movie has the same ending.
    std::ofstream(tmp / "movie.pak", std::ios::binary) << "not an index";
    CHECK(pak.open(tmp / "movie.pak"));
    std::ofstream(tmp / "short.pak", std::ios::binary) << std::string("IPF \x05\0\0\0 ", 9);
    CHECK(pak.open(tmp / "short.pak"));
    CHECK(pak.open(tmp / "none.pak"));
}

void testTable() {
    // "\x83\x5c" is a katakana whose second byte is a backslash.
    const std::vector<uint8_t> data = test::makeTable(
        {{"BASE", {{"1", "one"}, {"MOVIE", "movie.tbl"}, {"2", ""}}}, {"SPEAKER", {{"7", "\x83\x5c"}}}});
    Table table;
    CHECK(!readTable(data, table));
    CHECK(table.sections.size() == 2);
    CHECK(!table.find("NONE"));
    if (const Table::Section *base = table.find("BASE")) {
        CHECK(base->values.size() == 3);
        CHECK(base->text(1) == "one");
        CHECK(base->text(3).empty());
        CHECK(base->text("MOVIE") == "movie.tbl");
        CHECK(base->values[1].key() == "MOVIE" && base->values[2].key() == "2");
    } else {
        test::fail("no BASE section");
    }
    CHECK(table.find("SPEAKER") && table.find("SPEAKER")->text(7) == "\xe3\x82\xbd");

    for (size_t size = 0; size < data.size(); ++size)
        CHECK(readTable({data.begin(), data.begin() + std::ptrdiff_t(size)}, table));
    std::vector<uint8_t> wrong = data;
    wrong[8] ^= 1; // the first section's hash
    CHECK(readTable(wrong, table));
}

const test::Suite kSuite("ikusa.unit.archives", {
                                                    {"ids", [](const fs::path &) { testIds(); }},
                                                    {"archive", testArchive},
                                                    {"table", [](const fs::path &) { testTable(); }},
                                                });

} // namespace
