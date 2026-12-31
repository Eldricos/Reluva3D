// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa's unit tests: importing Galaxy Angel from its CDs, on four made
// here. Their cabinet has setup's groups and the game's names, and the
// sizes the game is known by, but made-up contents, so what's imported
// isn't recognised after.

#include "engines/registry.h"

#include "tests/support/installshield_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
namespace fs = std::filesystem;

namespace {

// Shift-JIS, as setup has them.
constexpr const char *kPrograms =
    "\xb1\xcc\xdf\xd8\xb9\xb0\xbc\xae\xdd\x8e\xc0\x8d\x73\x89\xc2\x94\x5c\xcc\xa7\xb2\xd9";
constexpr const char *kVoices = "\x83\x7b\x83\x43\x83\x58";
constexpr const char *kLargeMovies = "\x83\x80\x81\x5b\x83\x72\x81\x5b\x81\x69\x8d\x82\x95\x69\x8e\xbf\x81\x6a";
constexpr const char *kSmallMovies = "\x83\x80\x81\x5b\x83\x72\x81\x5b\x81\x69\x92\xca\x8f\xed\x81\x6a";

std::vector<uint8_t> readAll(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The four CDs, as folders cd1 to cd4: two voices, and two movies in each
// size, one of the large ones over CDs 3 and 4 and one on CD 4.
void makeDiscs(const fs::path &tmp, size_t programSize = 970813) {
    std::vector<test::CabinetFile> files;
    const auto add = [&](const char *folder, const char *name, std::vector<uint8_t> data, int volume) {
        files.push_back({folder, name, std::move(data), true, volume});
    };
    add("", "setup.inx", {1, 2, 3}, 1);
    add("", "GA.exe", std::vector<uint8_t>(programSize, 1), 2);
    add("", "IksBase.dll", std::vector<uint8_t>(213053, 2), 2);
    add("Dat", "gadat000.pak", std::vector<uint8_t>(404, 3), 2);
    add("Dat", "gadat001.pak", std::vector<uint8_t>(3968, 4), 2);
    add("", "gadat011.pak", {5, 5}, 2);
    add("", "gadat011.p00", {6, 6, 6}, 2);
    files[5].loose = files[6].loose = true;
    add("", "gadat101.pak", test::toBytes("small one"), 4);
    add("", "gadat102.pak", test::toBytes("small two"), 4);
    add("", "gadat101.pak", test::toBytes("the large one"), 4);
    files.back().split = true;
    add("", "gadat102.pak", test::toBytes("the large two"), 5);
    test::writeCabinet(
        {tmp / "cd1", tmp / "cd1", tmp / "cd2", tmp / "cd3", tmp / "cd4"}, files,
        {{"<Support>Script", 0, 0}, {kPrograms, 1, 4}, {kVoices, 5, 6}, {kSmallMovies, 7, 8}, {kLargeMovies, 9, 10}},
        0x0100600c);
    // The voices' number is their CD's.
    for (const char *name : {"gadat011.pak", "gadat011.p00"})
        fs::rename(tmp / "cd1" / name, tmp / "cd2" / name);
}

void makeImages(const fs::path &tmp, const fs::path &out) {
    for (const std::string cd : {"cd1", "cd2", "cd3", "cd4"})
        test::writeFile(out / (cd + ".iso"), test::makeIsoImage(test::isoEntriesIn(tmp / cd), "GA_" + cd));
}

// The import's files, and that they're what an install has.
void checkImported(const ImportPlan &plan, const fs::path &dest, const char *movieOne, const char *movieTwo) {
    CHECK(plan.incomplete.empty() && plan.files.size() == 8);
    CHECK(!runImport(plan, dest, nullptr));
    const std::map<std::string, std::vector<uint8_t>> wanted = {
        {"GA.exe", std::vector<uint8_t>(970813, 1)},
        {"IksBase.dll", std::vector<uint8_t>(213053, 2)},
        {"Dat/gadat000.pak", std::vector<uint8_t>(404, 3)},
        {"Dat/gadat001.pak", std::vector<uint8_t>(3968, 4)},
        {"Dat/gadat011.pak", {5, 5}},
        {"Dat/gadat011.p00", {6, 6, 6}},
        {"Dat/gadat101.pak", test::toBytes(movieOne)},
        {"Dat/gadat102.pak", test::toBytes(movieTwo)},
    };
    size_t count = 0;
    for (const auto &entry : fs::recursive_directory_iterator(dest))
        count += entry.is_regular_file();
    CHECK(count == wanted.size());
    for (const auto &[name, data] : wanted)
        CHECK(readAll(dest / name) == data);
}

const MetaEngine &engine() {
    return *findEngine("ikusa");
}

// All four beside each other, as folders and as images.
void testTogether(const fs::path &tmp) {
    makeDiscs(tmp / "folders");
    makeImages(tmp / "folders", tmp / "images");
    for (const char *kind : {"folders", "images"}) {
        const auto plans = engine().planImport(tmp / kind);
        CHECK(plans.size() == 1);
        if (plans.size() != 1)
            continue;
        const DetectedGame &game = plans[0].game;
        CHECK(game.engineId == "ikusa" && game.gameId == "galaxyangel" && game.language == "ja");
        checkImported(plans[0], tmp / "to" / kind, "the large one", "the large two");
    }
}

// One at a time, some as images: the plan says which are still wanted, and
// nothing is added twice.
void testOneByOne(const fs::path &tmp) {
    makeDiscs(tmp / "folders");
    makeImages(tmp / "folders", tmp / "images");
    CHECK(engine().planImport(tmp / "folders/cd3").empty()); // no header there
    auto plans = engine().planImport(tmp / "images/cd1.iso");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.files.size() == 4 && plan.incomplete.find("CD 2, CD 3 and CD 4:") != std::string::npos);
    std::string message;
    CHECK(engine().addToImport(plan, tmp / "folders/cd4", message));
    CHECK(plan.files.size() == 5 && plan.incomplete.find("CD 2 and CD 3:") != std::string::npos);
    CHECK(!engine().addToImport(plan, tmp / "folders/cd4", message) && !message.empty());
    CHECK(engine().addToImport(plan, tmp / "images/cd2.iso", message));
    CHECK(plan.files.size() == 7 && plan.incomplete.find("add CD 3:") != std::string::npos);
    CHECK(engine().addToImport(plan, tmp / "folders/cd3", message));
    checkImported(plan, tmp / "to", "the large one", "the large two");
}

// The smaller movies are all on CD 3, so CD 4 isn't asked for; the choice
// can be made at any time, and gone back on.
void testSmallerMovies(const fs::path &tmp) {
    makeDiscs(tmp);
    auto plans = engine().planImport(tmp / "cd1");
    CHECK(plans.size() == 1 && plans[0].choice && plans[0].choice->options.size() == 2);
    if (plans.size() != 1 || !plans[0].choice)
        return;
    ImportPlan &plan = plans[0];
    engine().chooseInImport(plan, 1);
    CHECK(plan.choice->chosen == 1 && plan.incomplete.find("CD 2 and CD 3:") != std::string::npos);
    std::string message;
    CHECK(engine().addToImport(plan, tmp / "cd2", message) && engine().addToImport(plan, tmp / "cd3", message));
    CHECK(plan.incomplete.empty() && plan.choice->chosen == 1);
    engine().chooseInImport(plan, 0);
    CHECK(plan.files.size() == 6 && plan.incomplete.find("add CD 4:") != std::string::npos);
    engine().chooseInImport(plan, 2); // not one of them
    CHECK(plan.choice->chosen == 0);
    engine().chooseInImport(plan, 1);
    checkImported(plan, tmp / "to", "small one", "small two");
}

// Another game's cabinet isn't taken for this one's, nor is a CD that has
// the voices' names and not their sizes.
void testOthers(const fs::path &tmp) {
    makeDiscs(tmp / "other", 970814);
    CHECK(engine().planImport(tmp / "other").empty());
    CHECK(engine().planImport(tmp / "other/cd1").empty());
    makeDiscs(tmp / "game");
    auto plans = engine().planImport(tmp / "game/cd1");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    test::writeFile(tmp / "damaged/gadat011.pak", {5});
    std::string message;
    CHECK(!engine().addToImport(plans[0], tmp / "damaged", message) && !message.empty());
}

// An install without its voices or movies says so, and is still one.
void testMissingContent(const fs::path &tmp) {
    const auto missing = [&] { return engine().missingContent("galaxyangel", tmp); };
    CHECK(missing().find("voices") != std::string::npos && missing().find("29 of its 29 movies") != std::string::npos);
    for (const char *part : {"pak", "p00", "p01", "p02", "p03", "p04"})
        test::writeFile(tmp / "Dat" / (std::string("gadat011.") + part), {1});
    CHECK(missing().find("voices") == std::string::npos);
    for (int n = 101; n <= 132; ++n)
        test::writeFile(tmp / "Dat" / ("gadat" + std::to_string(n) + ".pak"), {1});
    CHECK(missing().empty());
    // Not the game's own contents: every file is named.
    const Error wrong = engine().verifyGameFiles("galaxyangel", tmp);
    CHECK(wrong && wrong.message.find("GA.exe is missing") != std::string::npos &&
          wrong.message.find("Dat/gadat011.p04: 1 bytes") != std::string::npos &&
          wrong.message.find("Dat/gadat132.pak: 1 bytes") != std::string::npos);
}

} // namespace

static const test::Suite kSuite("ikusa.unit.import", {
                                                         {"four CDs together", testTogether},
                                                         {"one by one", testOneByOne},
                                                         {"the smaller movies", testSmallerMovies},
                                                         {"other discs", testOthers},
                                                         {"missing content", testMissingContent},
                                                     });
