// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: importing Parker Brothers Classic Card
// Games, on a made-up CD, its image and an install.

#include "common/fs.h"
#include "engines/registry.h"

#include "tests/engines/hasbroclassic/classiccard_fixture.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

std::vector<uint8_t> contents(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

size_t filesIn(const stdfs::path &dir) {
    return size_t(std::count_if(stdfs::recursive_directory_iterator(dir), {},
                                [](const stdfs::directory_entry &e) { return e.is_regular_file(); }));
}

// Every file the game uses is there, whole, and nothing else: its own, and the CD's when `cd`.
void checkImport(const ImportPlan &plan, const stdfs::path &dest, bool cd) {
    CHECK(plan.incomplete.empty());
    CHECK(!runImport(plan, dest, {}));
    const auto &files = hasbroclassic::classicCardFiles();
    size_t whole = 0;
    for (const FileSignature &f : files)
        whole += contents(dest / f.name) == test::named(f.name);
    CHECK(whole == files.size());
    CHECK(filesIn(dest) == files.size() + (cd ? 3 : 0));
    CHECK(stdfs::exists(dest / "cd" / "Classic.pal") == cd);
    CHECK(stdfs::exists(dest / "cd" / "Ace Smacks" / "ClassicIntro.smk") == cd);
    // An install's Wav folder and the CD's stay apart.
    CHECK(contents(dest / "cd" / "Wav" / "BoogieMan.wav") ==
          (cd ? test::named("Wav/BoogieMan.wav") : std::vector<uint8_t>{}));
    CHECK(!stdfs::exists(dest / "Wav" / "BoogieMan.wav"));
}

const MetaEngine &engine() {
    return *findEngine("hasbroclassic");
}

void testFromCd(const stdfs::path &tmp) {
    test::writeClassicCardCd(tmp / "cd");
    const auto plans = engine().planImport(tmp / "cd");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    CHECK(plans[0].game.gameId == "classiccard" && plans[0].game.description.find("unknown") != std::string::npos);
    checkImport(plans[0], tmp / "out", true);
    CHECK(engine().detect(tmp / "out").size() == 1);
}

void testFromImage(const stdfs::path &tmp) {
    std::vector<test::IsoEntry> files = test::classicCardCd();
    test::writeFile(tmp / "cards.iso", test::makeIsoImage(files, "PBCLASSIC"));
    for (const auto &source : {tmp, tmp / "cards.iso"}) {
        const auto plans = engine().planImport(source);
        CHECK(plans.size() == 1);
        if (plans.size() == 1)
            checkImport(plans[0], tmp / "out" / source.filename(), true);
    }
}

// An install plays without the CD's movies and music; the CD adds them.
void testFromInstall(const stdfs::path &tmp) {
    test::writeClassicCardInstall(tmp / "install");
    auto plans = engine().planImport(tmp / "install");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    CHECK(plans[0].notes.size() == 1 && plans[0].notes[0].find("movies and music") != std::string::npos);
    checkImport(plans[0], tmp / "alone", false);

    std::string message;
    CHECK(!engine().addToImport(plans[0], tmp / "nothing", message) && !message.empty());
    test::writeClassicCardCd(tmp / "disc");
    CHECK(engine().addToImport(plans[0], tmp / "disc", message));
    checkImport(plans[0], tmp / "both", true);
    CHECK(!engine().addToImport(plans[0], tmp / "disc", message) && message.find("already") != std::string::npos);

    // Side by side in one folder, and out of a folder it was imported to.
    test::writeClassicCardInstall(tmp / "beside" / "install");
    test::writeFile(tmp / "beside" / "cards.iso", test::makeIsoImage(test::classicCardCd(), "PBCLASSIC"));
    for (const auto &[source, to] : {std::pair("beside", "from-beside"), std::pair("both", "again")}) {
        plans = engine().planImport(tmp / source);
        CHECK(plans.size() == 1);
        if (plans.size() == 1)
            checkImport(plans[0], tmp / to, true);
    }
}

// A copy of the CD with a cabinet cut short isn't imported until the rest is added.
void testDamagedCd(const stdfs::path &tmp) {
    test::writeClassicCardCd(tmp / "cd");
    test::writeFile(tmp / "cd" / "Shared" / "data1.cab", test::named("cut short"));
    auto plans = engine().planImport(tmp / "cd");
    CHECK(plans.size() == 1 && !plans[0].incomplete.empty());
    if (plans.size() != 1)
        return;
    test::writeClassicCardInstall(tmp / "install");
    std::string message;
    CHECK(engine().addToImport(plans[0], tmp / "install", message));
    checkImport(plans[0], tmp / "out", true);
}

// The board games' CD has the shared files, but not these games.
void testOtherCd(const stdfs::path &tmp) {
    test::writeClassicCardCd(tmp / "cd");
    stdfs::remove_all(tmp / "cd" / "Card");
    CHECK(engine().planImport(tmp / "cd").empty());
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.unit.import", {
                                                                         {"from the CD", testFromCd},
                                                                         {"from its image", testFromImage},
                                                                         {"from an install", testFromInstall},
                                                                         {"a damaged CD", testDamagedCd},
                                                                         {"another CD", testOtherCd},
                                                                     });
