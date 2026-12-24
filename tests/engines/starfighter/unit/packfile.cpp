// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: the packfiles' directory.

#include "engines/starfighter/formats/packfile.h"

#include "tests/engines/starfighter/install.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void testRead(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> bytes = test::makePackfile({{"cat\\a.catalog", "first"}, {"b.tga", ""}});
    test::writeFile(tmp / "a.pak", bytes);
    starfighter::Packfile pak;
    CHECK(!pak.open(tmp / "a.pak") && pak.entries().size() == 2);
    const starfighter::Packfile::Entry &entry = pak.entries()[0];
    CHECK(entry.name == "cat\\a.catalog" && entry.size == 5 && entry.time == 1000000000);
    CHECK(std::string(bytes.begin() + entry.offset, bytes.begin() + entry.offset + entry.size) == "first");
    test::writeFile(tmp / "none.pak", test::makePackfile({}));
    CHECK(!pak.open(tmp / "none.pak") && pak.entries().empty());
}

// Damage anywhere it reads fails, however the numbers are wrong.
void testDamaged(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> whole = test::makePackfile({{"a", "first"}, {"b", "second"}});
    starfighter::Packfile pak;
    CHECK(pak.open(tmp / "missing.pak"));
    const auto fails = [&](const std::vector<uint8_t> &bytes) {
        test::writeFile(tmp / "bad.pak", bytes);
        return bool(pak.open(tmp / "bad.pak"));
    };
    const auto changed = [&](size_t at, uint8_t to) {
        std::vector<uint8_t> bytes = whole;
        bytes[at] = to;
        return bytes;
    };
    CHECK(!fails(whole));
    CHECK(fails(changed(0, 'X')) && fails(changed(18, 5)));                          // the mark, the version
    CHECK(fails(changed(24, 0xff)) && fails(changed(28, 0xff)));                     // the directory's place, its size
    CHECK(fails(changed(29, 3)) && fails(changed(29, 1)));                           // too many files, too few
    const size_t directory = 41 + 11;                                                // after both files' data
    CHECK(fails(changed(directory, 0xff)) && fails(changed(directory + 2, 'x')));    // a name's length, its NUL
    CHECK(fails(changed(directory + 6, 0xff)) && fails(changed(directory + 10, 1))); // a file's place, its size
    for (size_t n = 0; n < whole.size(); ++n)
        CHECK(fails({whole.begin(), whole.begin() + std::ptrdiff_t(n)}));
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.unit.packfile",
                                        {
                                            {"read", [](const std::filesystem::path &tmp) { testRead(tmp); }},
                                            {"damaged", [](const std::filesystem::path &tmp) { testDamaged(tmp); }},
                                        });
