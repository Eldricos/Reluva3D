// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What NFS III's achievements are judged by, in made-up memory, and the
// files fair play checks, in an install in miniature.
//
//   reluva-tests nfs.unit.progress

#include "engines/nfs/nfs3/play_files.h"
#include "engines/nfs/nfs3/progress.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <bit>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::nfs::nfs3;

namespace {

constexpr uint32_t kCar = 0x5e1120 + 0x9ac; // the second of the cars

void testRace() {
    x86::Cpu cpu(16u << 20);
    Progress progress(cpu);
    auto fact = [&](const char *name) { return progress.fact(name).value_or(-1); };
    cpu.write32(0x5efa48, kCar);
    cpu.write32(kCar + 0x2c4, 3);
    // Left over from a race before: nothing until one is run.
    CHECK(fact("race.finished") == -1 && fact("race.type") == -1 && fact("pursuit.arrests") == -1);
    progress.stepped();
    CHECK(fact("race.finished") == 1);
    cpu.write32(kCar + 0x2c4, 4); // arrested for good
    CHECK(fact("race.finished") == 0);
    cpu.write32(kCar + 0x2bc, 2);
    cpu.write32(0x6fd520, 7);
    cpu.write32(0x6fd4c8, 1);
    CHECK(fact("race.place") == 2 && fact("race.opponents") == 7 && fact("race.night") == 1);
    cpu.write32(kCar + 0x2b8, std::bit_cast<uint32_t>(100.0f));
    CHECK(fact("race.top-speed") == 360);

    // Redrock Ridge's record, against the laps run so far.
    cpu.write32(0x6fd4ac, 1);
    CHECK(fact("race.lap-record") == 0); // the laps not run are 0 long
    cpu.write32(kCar + 0x234, 1);
    cpu.write32(kCar + 0x240, 9579);
    CHECK(fact("race.lap-record") == 0);
    cpu.write32(kCar + 0x234, 2);
    cpu.write32(kCar + 0x244, 9578);
    CHECK(fact("race.lap-record") == 1);
    cpu.write32(0x6fd4ac, 0); // Hometown's is quicker
    CHECK(fact("race.lap-record") == 0);

    CHECK(fact("pursuit.cop") == 0);
    cpu.write32(kCar + 0x200, 0x25);
    cpu.write32(kCar + 0x2c8, 2);
    cpu.write32(kCar + 0x2cc, 3);
    CHECK(fact("pursuit.cop") == 1 && fact("pursuit.tickets") == 2 && fact("pursuit.arrests") == 3);

    CHECK(!progress.fact("race.weight"));
    for (const std::string &name : Progress::facts())
        CHECK(progress.fact(name));
    progress.raceOver();
    CHECK(fact("race.finished") == -1 && fact("pursuit.tracks-won") == 0);

    // No car of the game's.
    progress.stepped();
    for (const uint32_t car : {0u, kCar + 4, 0x5e1120u + 16 * 0x9ac, 0xfffffff0u}) {
        cpu.write32(0x5efa48, car);
        CHECK(!progress.fact("race.finished"));
    }
}

void testSeries() {
    x86::Cpu cpu(16u << 20);
    Progress progress(cpu);
    auto fact = [&](const char *name) { return progress.fact(name).value_or(-1); };
    CHECK(fact("tournament.level") == 0 && fact("knockout.level") == 0);
    progress.cupWon(Cup::kTournament);
    progress.raceOver();
    CHECK(fact("tournament.level") == 1 && fact("knockout.level") == 0);
    progress.stepped();
    CHECK(fact("tournament.level") == 0);
    cpu.write32(0x6fd470, 1);
    progress.cupWon(Cup::kKnockout);
    CHECK(fact("tournament.level") == 0 && fact("knockout.level") == 2);

    // A bit for each track, the two kept side by side.
    cpu.write16(0x6fd2b0, 0x1ff);
    cpu.write16(0x6fd2b2, 0x011);
    CHECK(fact("pursuit.tracks-cleared") == 9 && fact("pursuit.tracks-won") == 2);
    // With others on this machine or over a link.
    for (const uint32_t kind : {1u, 4u}) {
        cpu.write32(0x6fd3b0, kind);
        for (const std::string &name : Progress::facts())
            CHECK(!progress.fact(name));
    }

    CHECK(!progress.cheating());
    cpu.write32(0x6fd4fc, 0x10);
    CHECK(progress.cheating());
}

void put(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void makeInstall(const std::filesystem::path &dir, const std::string &music = "D:") {
    put(dir / "nfs3.exe", "the program");
    put(dir / "eacsnd.dll", "its sound");
    put(dir / "voodoo2a.dll", "a renderer");
    put(dir / "GameData/Tracks/trk000/tr00.frd", "a road");
    put(dir / "GameData/Tracks/trk000/sky.fsh", "a sky");
    put(dir / "GameData/CarModel/Corv/car.viv", "a car");
    put(dir / "GameData/CarModel/Corv/ipspche.viv", "speech");
    put(dir / "install.win", "english\r\nlocal\r\n.\\GameData\\Tracks\\\r\n" + music + "\\GameData\\Audio\\pc\\\r\n");
}

void testPlayFiles(const std::filesystem::path &tmp) {
    makeInstall(tmp / "known");
    std::vector<PlayRelease> releases = {{"known", {}}};
    for (const PlayFiles &files : playFiles(tmp / "known"))
        releases[0].digests.push_back(files.digest);
    CHECK(releases[0].digests.size() == 5);
    for (const PlayRelease &release : playReleases())
        CHECK(release.digests.size() == 5);

    int game = 0;
    // What a change to a copy of the install is found to be.
    auto altered = [&](auto change) {
        const auto copy = tmp / std::to_string(++game);
        makeInstall(copy);
        change(copy);
        std::string kinds;
        const auto files = playFiles(copy);
        for (size_t i = 0; i < files.size(); ++i)
            if (files[i].digest != releases[0].digests[i])
                kinds += files[i].what + ";";
        CHECK(kinds.empty() == alteredPlayFiles(files, releases).empty());
        return kinds;
    };
    CHECK(altered([](const auto &) {}).empty());
    CHECK(altered([](const auto &copy) {
              std::filesystem::rename(copy / "nfs3.exe", copy / "NFS3.EXE");
              std::filesystem::rename(copy / "GameData", copy / "gamedata");
          }).empty());
    // The looks, the sounds, another language, and the music in the install.
    CHECK(altered([](const auto &copy) {
              put(copy / "GameData/Tracks/trk000/sky.fsh", "stars");
              put(copy / "GameData/CarModel/Corv/ipspche.viv", "Sprache");
          }).empty());
    CHECK(altered([](const auto &copy) {
              makeInstall(copy, ".");
              std::string text = "german\r\nlocal\r\n.\\GameData\\Tracks\\\r\n.\\GameData\\Audio\\pc\\\r\n";
              put(copy / "install.win", text);
          }).empty());
    CHECK(altered([](const auto &copy) { put(copy / "nfs3.exe", "The program"); }) == "programs;");
    CHECK(altered([](const auto &copy) { put(copy / "voodooa.dll", "another"); }) == "renderers;");
    CHECK(altered([](const auto &copy) { put(copy / "GameData/Tracks/trk000/tr00.frd", "a rOad"); }) == "tracks;");
    // A file the game would read beside a car's own.
    CHECK(altered([](const auto &copy) { put(copy / "GameData/CarModel/Corv/carp.txt", "fast"); }) == "cars;");
    CHECK(altered([](const auto &copy) { std::filesystem::remove(copy / "GameData/CarModel/Corv/car.viv"); }) ==
          "cars;");
    // Tracks read from elsewhere, or no list at all.
    CHECK(altered([](const auto &copy) {
              put(copy / "install.win", "english\r\nlocal\r\nD:\\GameData\\Tracks\\\r\nD:\\GameData\\Audio\\pc\\\r\n");
          }) == "list of folders;");
    CHECK(altered([](const auto &copy) { std::filesystem::remove(copy / "install.win"); }) == "list of folders;");
}

void testEarlierProgress(const std::filesystem::path &tmp) {
    // The records are left out as well once they aren't the release's own.
    const auto with = [&](const char *records) {
        put(tmp / "played/FeData/stats/records.dat", records);
        return earlierProgress(tmp / "played");
    };
    CHECK(earlierProgress(tmp / "none").size() == 2);
    const auto changed = with("quick laps");
    CHECK(changed.size() == 3 && changed.back() == "fedata\\stats\\records.dat");
}

void testFairPlay(const std::filesystem::path &tmp) {
    makeInstall(tmp / "fair");
    GameTarget target;
    target.gameId = "nfs3";
    target.path = tmp / "fair";
    const MetaEngine *engine = findEngine("nfs");
    CHECK(engine);
    if (!engine)
        return;
    const auto problems = engine->fairPlayProblems(target);
    CHECK(problems.size() == 5);
    target.settings["glidedll"] = "other.dll";
    CHECK(engine->fairPlayProblems(target).size() == 6);
    // Only NFS III has been looked into.
    target.gameId = "nfs2se";
    CHECK(engine->fairPlayProblems(target).size() == 1);
    CHECK(engine->gameplayCapabilities("nfs3").achievementsRestriction.empty());
    CHECK(engine->gameplayCapabilities("nfs2se").achievementFacts.empty());
}

const reluva::test::Suite kSuite("nfs.unit.progress",
                                 {{"a race", [](const std::filesystem::path &) { testRace(); }},
                                  {"a series of races", [](const std::filesystem::path &) { testSeries(); }},
                                  {"files fair play checks", testPlayFiles},
                                  {"what was won before", testEarlierProgress},
                                  {"fair play", testFairPlay}});

} // namespace
