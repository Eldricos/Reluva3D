// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's .rpk archives.
//
//   reluva-tests gamepp.unit.rpk

#include "engines/gamepp/formats/rpk.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "tests/engines/gamepp/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstring>

using namespace reluva;
using namespace reluva::gamepp;

namespace {

std::vector<uint8_t> bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

// Where the directory starts in an archive.
size_t directoryOf(const std::vector<uint8_t> &data) {
    return kRpkHeaderSize + readLE32(&data[sizeof(kRpkMark)]);
}

// What's wrong with `data` as an archive, "" for nothing.
std::string problem(const std::filesystem::path &tmp, const std::vector<uint8_t> &data) {
    CHECK(writeFile(tmp / "test.rpk", data));
    RpkArchive rpk;
    const Error err = rpk.open(tmp / "test.rpk");
    CHECK(!err || (rpk.entries().empty() && rpk.list().empty()));
    return err.message;
}

void testRead(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> data = test::makeRpk({{"top.txt", "at the top"},
                                                     {"Units/Walkers/code.bin", "script"},
                                                     {"Units/code.bin", ""},
                                                     {"Fonts/a.fnt", "f"}});
    CHECK(writeFile(tmp / "test.rpk", data));
    RpkArchive rpk;
    CHECK(!rpk.open(tmp / "test.rpk"));
    CHECK(rpk.list() ==
          std::vector<std::string>({"top.txt", "Units/Walkers/code.bin", "Units/code.bin", "Fonts/a.fnt"}));
    CHECK(rpk.folders() == 3 && rpk.describe() == "test.rpk");

    // Names are found with either separator and in any case.
    std::vector<uint8_t> out;
    CHECK(rpk.has("top.txt") && rpk.has("UNITS\\walkers\\Code.bin") && !rpk.has("Units/Walkers"));
    CHECK(!rpk.read("units/walkers/code.bin", out) && out == bytesOf("script"));
    CHECK(!rpk.read("Units/code.bin", out) && out.empty());
    CHECK(rpk.read("Units/other.bin", out));

    // One with nothing in it, as the program makes a new one.
    CHECK(problem(tmp, test::makeRpk({})).empty());
    // Of two files with one path, the first.
    CHECK(problem(tmp, test::makeRpk({{"A/x", "first"}, {"a/X", "second"}})).empty());
    CHECK(!rpk.open(tmp / "test.rpk") && !rpk.read("A/x", out) && out == bytesOf("first"));
}

void testOver(const std::filesystem::path &tmp) {
    CHECK(writeFile(tmp / "main.rpk", test::makeRpk({{"A/x", "old"}, {"A/y", "kept"}})));
    CHECK(writeFile(tmp / "over.rpk", test::makeRpk({{"a/X", "the new"}, {"B/z", "added"}, {"b/Z", "second"}})));
    RpkArchive rpk;
    RpkArchive over;
    CHECK(!rpk.open(tmp / "main.rpk") && !over.open(tmp / "over.rpk"));
    rpk.putOver(over);
    std::string all;
    for (const std::string &name : rpk.list()) {
        std::vector<uint8_t> out;
        CHECK(!rpk.read(name, out));
        all += name + "=" + std::string(out.begin(), out.end()) + ";";
    }
    CHECK(all == "A/x=the new;A/y=kept;B/z=added;" && rpk.describe() == "main.rpk");
    CHECK(rpk.entries()[0].size == 7);
}

void testBad(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> whole = test::makeRpk({{"A/B/c.txt", "text"}});
    CHECK(problem(tmp, whole).empty());
    CHECK(problem(tmp, bytesOf("Ronin")).find("too short") != std::string::npos);
    CHECK(problem(tmp, std::vector<uint8_t>(100, 'x')).find("isn't one") != std::string::npos);
    for (const size_t length : {whole.size() - 1, directoryOf(whole), size_t(kRpkHeaderSize)})
        CHECK(problem(tmp, {whole.begin(), whole.begin() + std::ptrdiff_t(length)}) == "is cut short");
    RpkArchive missing;
    CHECK(missing.open(tmp / "missing.rpk"));

    // A file's record is the directory's last: its offset and size, its folder and its name.
    const size_t record = whole.size() - kRpkTrailerSize - kRpkFileSize;
    const auto changed = [&](size_t at, uint32_t to) {
        std::vector<uint8_t> data = whole;
        writeLE32(&data[at], to);
        return problem(tmp, data);
    };
    CHECK(changed(record + 28, 5) == "its directory is damaged");          // past the files' end
    CHECK(changed(record + 24, 0xfffffff0) == "its directory is damaged"); // past 4 GB
    CHECK(changed(record + 12, 9) == "its directory is damaged");          // in no folder
    CHECK(changed(record + 8, 99) == "its directory is damaged");          // without a name
    CHECK(changed(record - 4, 0x7fffffff) == "its directory is damaged");  // more files than there's room for
    CHECK(changed(directoryOf(whole) + 4, 0x7fffffff) == "its directory is damaged");
    // Folder B in itself: no way up.
    const size_t folderB = record - 4 - kRpkFolderSize;
    CHECK(readLE32(&whole[folderB]) == 3);
    CHECK(changed(folderB + 16, 3) == "its directory is damaged");
}

void testDamaged(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> whole = test::makeRpk({{"A/B/c.txt", "text"}, {"A/d.txt", "more"}, {"e", "last"}});
    test::eachDamaged(whole, 400, [&](const std::vector<uint8_t> &data) {
        CHECK(writeFile(tmp / "test.rpk", data));
        RpkArchive rpk;
        if (rpk.open(tmp / "test.rpk"))
            return;
        std::vector<uint8_t> out;
        for (const std::string &name : rpk.list())
            CHECK(!rpk.read(name, out));
    });
}

} // namespace

static const reluva::test::Suite
    kSuite("gamepp.unit.rpk", {{"read", testRead}, {"over", testOver}, {"bad", testBad}, {"damaged", testDamaged}});
