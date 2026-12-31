// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech's unit tests: the .REZ archive, read and damaged.
//
//   reluva-tests lithtech.unit.rez_archive

#include "engines/lithtech/formats/rez_archive.h"

#include "tests/engines/lithtech/made_up_game.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

void testReads(const stdfs::path &tmp) {
    test::writeFile(tmp / "a.rez", test::makeRez());
    lithtech::RezArchive rez;
    CHECK(!rez.open(tmp / "a.rez"));
    // The extension's letters are stored in reverse: "TXT" reads the same.
    CHECK(rez.list() == std::vector<std::string>({"NOTE.TXT", "ART/FACE.DTX"}));
    std::vector<uint8_t> data;
    CHECK(!rez.read("note.txt", data) && data == test::toBytes("a note"));
    CHECK(rez.has("Art\\Face.dtx") && !rez.read("Art\\Face.dtx", data) && data == test::toBytes("a face"));
    CHECK(!rez.has("ART") && rez.read("ART/NONE.DTX", data));
}

// Cut short or with any byte changed, it opens or it fails; it never reads
// past its end or goes round for ever.
void testDamaged(const stdfs::path &tmp) {
    const std::vector<uint8_t> whole = test::makeRez();
    const stdfs::path file = tmp / "a.rez";
    lithtech::RezArchive rez;
    std::vector<uint8_t> data;
    for (size_t size = 0; size < whole.size(); ++size) {
        test::writeFile(file, {whole.begin(), whole.begin() + std::ptrdiff_t(size)});
        CHECK(rez.open(file));
    }
    for (size_t at = 0; at < whole.size(); ++at)
        for (const uint8_t value : {0x00, 0x01, 0x7f, 0xff}) {
            std::vector<uint8_t> damaged = whole;
            damaged[at] = value;
            test::writeFile(file, damaged);
            if (!rez.open(file))
                for (const std::string &name : rez.list())
                    CHECK(!rez.read(name, data));
        }
    // The folder ART, its position and size made the root's: inside itself.
    std::vector<uint8_t> loop = whole;
    const std::vector<uint8_t> name = {'A', 'R', 'T', 0};
    const auto art = std::search(loop.begin() + 168, loop.end(), name.begin(), name.end());
    CHECK(art != loop.end());
    if (art == loop.end())
        return;
    std::copy(loop.begin() + 131, loop.begin() + 139, art - 12);
    test::writeFile(file, loop);
    CHECK(rez.open(file));
}

} // namespace

static const reluva::test::Suite kSuite("lithtech.unit.rez_archive", {
                                                                         {"reads", testReads},
                                                                         {"damaged", testDamaged},
                                                                     });
