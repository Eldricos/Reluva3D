// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the games' achievements are judged by, in made-up memory, and the
// files fair play checks, in installs in miniature.
//
//   reluva-tests nfs.unit.progress

#include "engines/nfs/nfs2se/play_files.h"
#include "engines/nfs/nfs2se/progress.h"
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
using reluva::nfs::Cup;
namespace se = reluva::nfs::nfs2se;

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

// NFS II SE's, in either of its programs: the 3dfx one's data is `shift` later.
void testNfs2seRace(const std::string &program, uint32_t shift) {
    x86::Cpu cpu(16u << 20);
    const auto progress = nfs::makeProgress(cpu, program);
    auto fact = [&](const char *name) { return progress->fact(name).value_or(-1); };
    auto set = [&](uint32_t address, uint32_t value) { cpu.write32(address + shift, value); };
    constexpr uint32_t kSeCar = 0x964400;
    constexpr uint32_t kSetup = 0x900000;
    set(0x4dcde8, kSeCar);
    cpu.write32(kSeCar + 0x21c, kSetup);
    cpu.write32(kSeCar + 0x280, 2);
    CHECK(fact("race.finished") == -1 && fact("race.type") == -1 && fact("tournament.cars") == 0);
    progress->stepped();
    CHECK(fact("race.finished") == 1);
    cpu.write32(kSeCar + 0x280, 1); // left before the end
    CHECK(fact("race.finished") == 0);

    cpu.write32(kSeCar + 0x278, 3);
    cpu.write32(kSetup, 14);
    set(0x4dd30c, 1);
    CHECK(fact("race.place") == 3 && fact("race.car") == 14 && fact("race.mirrored") == 1);
    // One person, seven opponents and four cars of traffic.
    set(0x4dd340, 12);
    set(0x4dd344, 1);
    set(0x4dd348, 7);
    CHECK(fact("race.opponents") == 7 && fact("race.traffic") == 4);
    set(0x4dd2e0, 1);
    CHECK(fact("race.skill") == 1);
    // Simulation, Arcade, Wild.
    CHECK(fact("race.style") == 0);
    set(0x4dd2e4, 1);
    CHECK(fact("race.style") == 2);
    set(0x4dd310, 1);
    CHECK(fact("race.style") == 1);
    // The second lap the quicker: 100 m/s.
    cpu.write32(kSeCar + 0x258, 90 << 16);
    cpu.write32(kSeCar + 0x25c, 100 << 16);
    CHECK(fact("race.top-speed") == 360);

    // The Outback's record, against the laps run so far.
    set(0x4dd2fc, 2);
    CHECK(fact("race.lap-record") == 0); // the laps not run are 0 long
    cpu.write32(kSeCar + 0x230, 1);
    cpu.write32(kSeCar + 0x238, 5654);
    CHECK(fact("race.lap-record") == 0);
    cpu.write32(kSeCar + 0x238, 5653);
    CHECK(fact("race.lap-record") == 1);
    set(0x4dd2fc, 0); // Proving Grounds' is quicker
    CHECK(fact("race.lap-record") == 0);

    CHECK(!progress->fact("race.weight"));
    for (const std::string &name : progress->names())
        CHECK(progress->fact(name));

    CHECK(!progress->cheating());
    set(0x4dd2f8, 4);
    CHECK(progress->cheating());
    // A replay of a race driven with a code on, and no race of the player's.
    set(0x4dd2f4, 2);
    progress->stepped();
    CHECK(!progress->cheating() && fact("race.finished") == -1);
    set(0x4dd2f4, 0);

    progress->stepped();
    progress->raceOver();
    CHECK(fact("race.finished") == -1);
    progress->cupWon(Cup::kTournament, 2);
    CHECK(fact("tournament.cars") == 2 && fact("knockout.won") == 0);
    progress->stepped();
    CHECK(fact("tournament.cars") == 0);
    progress->cupWon(Cup::kKnockout, 0);
    CHECK(fact("tournament.cars") == 0 && fact("knockout.won") == 1);

    // With others on this machine or over a link.
    for (const uint32_t kind : {1u, 4u}) {
        set(0x4dd2e8, kind);
        for (const std::string &name : progress->names())
            CHECK(!progress->fact(name));
    }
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

void testNfs2sePlayFiles(const std::filesystem::path &tmp) {
    // Installed from a CD whose drive is `drive`, the CD's files in `cd`.
    auto make = [&](const std::string &name, const char *drive) {
        nfs::GameFolders folders{tmp / name / "game", tmp / name / "cd", ""};
        put(folders.install / "nfs2sen.exe", "the program");
        put(folders.install / "eacsnd.dll", "its sound");
        put(folders.install / "GameData/Sim/CarData/cardata.viv", "cars");
        put(folders.install / "GameData/Tracks/Speeds/TR00.SPD", "speeds");
        put(folders.install / "GameData/CarModel/pc/MCF1.QFS", "paint");
        put(folders.install / "install.win", std::string("4nnenglish\r\n4nnlocal\r\n0rn.\\GameData\\Sim\\AI\\\r\n3rn") +
                                                 drive + "\\GameData\\Tracks\\se\\\r\n");
        put(folders.cd / "NFS2SEA.EXE", "the 3dfx program");
        put(folders.cd / "GAMEDATA/TRACKS/SE/TR00.TRK", "a road");
        put(folders.cd / "GAMEDATA/TRACKS/SE/TR000.QFS", "pictures");
        return folders;
    };
    std::vector<PlayRelease> releases = {{"known", {}}};
    for (const PlayFiles &files : se::playFiles(make("se", "D:")))
        releases[0].digests.push_back(files.digest);
    CHECK(releases[0].digests.size() == 4);
    for (const PlayRelease &release : se::playReleases())
        CHECK(release.digests.size() == 4);

    int game = 0;
    auto altered = [&](const char *drive, auto change) {
        const auto folders = make("se" + std::to_string(++game), drive);
        change(folders);
        std::string kinds;
        const auto files = se::playFiles(folders);
        for (size_t i = 0; i < files.size(); ++i)
            if (files[i].digest != releases[0].digests[i])
                kinds += files[i].what + ";";
        return kinds;
    };
    const auto nothing = [](const nfs::GameFolders &) {};
    CHECK(altered("D:", nothing).empty());
    CHECK(altered("F:", nothing).empty()); // another machine's CD drive
    CHECK(altered(".", nothing) == "list of folders;");
    CHECK(altered("D:", [](const auto &f) {
              put(f.install / "GameData/CarModel/pc/MCF1.QFS", "red paint");
              put(f.cd / "GAMEDATA/TRACKS/SE/TR000.QFS", "other pictures");
          }).empty());
    CHECK(altered("D:", [](const auto &f) { put(f.cd / "NFS2SEA.EXE", "another"); }) == "programs;");
    CHECK(altered("D:", [](const auto &f) { put(f.cd / "GAMEDATA/TRACKS/SE/TR00.TRK", "a rOad"); }) == "tracks;");
    CHECK(altered("D:", [](const auto &f) { put(f.install / "GameData/Tracks/Speeds/TR00.SPD", "slow"); }) ==
          "tracks;");
    CHECK(altered("D:", [](const auto &f) { put(f.install / "GameData/Sim/CarData/PMCF1.QDA", "fast"); }) == "cars;");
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
    // Another game's files.
    target.settings.clear();
    target.gameId = "nfs2se";
    CHECK(engine->fairPlayProblems(target).size() == 4);
    for (const char *game : {"nfs3", "nfs2se"}) {
        CHECK(engine->gameplayCapabilities(game).achievementsRestriction.empty());
        CHECK(!engine->gameplayCapabilities(game).achievementFacts.empty());
    }
}

const reluva::test::Suite kSuite("nfs.unit.progress",
                                 {{"a race", [](const std::filesystem::path &) { testRace(); }},
                                  {"a series of races", [](const std::filesystem::path &) { testSeries(); }},
                                  {"NFS II SE: a race, and the cups",
                                   [](const std::filesystem::path &) {
                                       testNfs2seRace("nfs2sen.exe", 0);
                                       testNfs2seRace("NFS2SEA.EXE", 0x32cf0);
                                   }},
                                  {"files fair play checks", testPlayFiles},
                                  {"NFS II SE: files fair play checks", testNfs2sePlayFiles},
                                  {"what was won before", testEarlierProgress},
                                  {"fair play", testFairPlay}});

} // namespace
