// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What LEGO Island's achievements are judged by, in a game made up in the
// program's memory, the set earned by it, and what fair play takes out or
// refuses.
//
//   reluva-tests legoisland.unit.achievements

#include "common/achievements.h"
#include "common/fs.h"
#include "emulation/x86/win32.h"
#include "engines/achievement_sets.h"
#include "engines/legoisland/host/fair_play.h"
#include "engines/legoisland/host/game_process.h"
#include "engines/legoisland/host/island_progress.h"
#include "engines/legoisland/host/play_files.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::legoisland;

namespace {

constexpr uint32_t kDll = 0x400000;

enum Job { kPizza, kTowing, kAmbulance, kJetskiRace, kCarRace, kJobs };
enum Character { kPepper, kMama, kPapa, kNick, kLaura, kCharacters };
enum Vehicle { kSkateboard, kBicycle, kMotorcycle, kAmbulanceCar, kTowTruck, kDuneBuggy, kJetski, kHelicopter };

// The game's memory as the program has it, its own set judged on it.
class Game {
public:
    explicit Game(bool there = true) {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("legoisland", "legoisland", set))
            test::fail(err.message);
        _session = std::make_unique<achievements::Session>(
            "legoisland/legoisland", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
        if (there) {
            cpu.write32(kDll + 0x3c, 0x100);
            cpu.write32(kDll + 0x108, 0x33eff23c);
            cpu.write32(kDll + 0x150, 0x121000);
            cpu.write32(kDll + 0x101590, kProgram);
            cpu.write32(kProgram + 0x9c, kState);
            cpu.write32(kProgram + 0x88, kDriven);
            cpu.write32(kState + 8, kParts);
        }
        judge();
    }

    // A part the game makes when it's first needed, where its class is in the DLL.
    uint32_t add(uint32_t dllOffset) {
        const uint16_t count = cpu.read16(kState + 4);
        const uint32_t part = kFirstPart + count * 0x100u;
        cpu.write32(kParts + count * 4u, part);
        cpu.write32(part, kDll + dllOffset);
        cpu.write16(kState + 4, uint16_t(count + 1));
        return part;
    }
    void signIn() {
        cpu.write32(add(0xd93b0) + 0x78, 1);
        judge();
    }
    void drive(Vehicle vehicle) {
        static constexpr uint32_t kClasses[] = {0xd55f0, 0xd9810, 0xd7090, 0xd71a8, 0xd7ee0, 0xd8fa0, 0xd9ed0, 0xd40f8};
        cpu.write32(kDriven, kDll + kClasses[vehicle]);
        judge();
        cpu.write32(kDriven, kDll + 0xd1000); // on foot again
        judge();
    }
    void score(Job job, Character character, int16_t score) {
        static constexpr struct {
            uint32_t part;
            uint32_t score;
            uint32_t each;
        } kPlaces[] = {
            {0xd7408, 0x28, 0x20}, {0xd7fd8, 0x1c, 2}, {0xd72a0, 0x1a, 2}, {0xd48c0, 0xc, 6}, {0xd54c0, 0xc, 6}};
        if (!_jobs[job])
            _jobs[job] = add(kPlaces[job].part);
        cpu.write16(_jobs[job] + kPlaces[job].score + uint32_t(character) * kPlaces[job].each, uint16_t(score));
        judge();
    }
    uint32_t startBuilding(const std::string &name) {
        const uint32_t part = add(0xd66e0);
        const uint32_t text = part + 0x80;
        for (size_t i = 0; i <= name.size(); ++i)
            cpu.write8(text + uint32_t(i), uint8_t(name.c_str()[i]));
        cpu.write32(part + 0x40, text);
        judge();
        return part;
    }
    void build(const std::string &name) {
        cpu.write8(startBuilding(name) + 0x4d, 1);
        judge();
    }
    void act(uint32_t act) {
        cpu.write32(kState + 0x10, act - 1);
        judge();
    }
    void end(uint32_t act, uint32_t outcome) {
        cpu.write32(add(act == 2 ? 0xd5438 : 0xd5138) + 8, outcome);
        judge();
    }
    int64_t fact(const char *name) const { return progress.fact(name).value_or(-1); }
    void interrupt() { _session->interrupt(); }
    void judge() {
        _session->tick([this](const std::string &name) { return progress.fact(name); });
    }

    x86::Cpu cpu{16u << 20};
    IslandProgress progress{cpu, kDll};
    std::set<std::string> earned;

private:
    static constexpr uint32_t kProgram = 0x800000;
    static constexpr uint32_t kState = 0x801000;
    static constexpr uint32_t kDriven = 0x802000;
    static constexpr uint32_t kParts = 0x803000;
    static constexpr uint32_t kFirstPart = 0x804000;

    uint32_t _jobs[kJobs] = {};
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

using Ids = std::set<std::string>;

void testFacts() {
    Game none(false);
    for (const std::string &name : IslandProgress::facts())
        CHECK(!none.progress.fact(name));

    Game game;
    for (const std::string &name : IslandProgress::facts())
        CHECK(game.fact(name.c_str()) == (name == "act" ? 1 : 0));
    CHECK(!game.progress.fact("weather"));

    game.score(kPizza, kLaura, 2);
    game.score(kPizza, kPepper, -1); // not tried yet
    CHECK(game.fact("pizza") == 2 && game.fact("scored") == 1 && game.fact("red") == 0);
    game.score(kTowing, kLaura, 3);
    game.score(kTowing, kNick, 3);
    game.score(kAmbulance, kLaura, 3);
    CHECK(game.fact("scored") == 4 && game.fact("red") == 3);
    CHECK(game.fact("scored-by-one") == 3 && game.fact("red-by-one") == 2);

    // Each build is told by its name.
    game.startBuilding("LegoJetskiBuildState");
    CHECK(game.fact("jetski") == 0 && game.fact("built") == 0);
    game.build("LegoRaceCarBuildState");
    CHECK(game.fact("racecar") == 1 && game.fact("jetski") == 0 && game.fact("built") == 1);
}

void testEarned() {
    Game game;
    game.signIn();
    CHECK((game.earned == Ids{"in-the-book"}));
    game.score(kPizza, kPepper, 1);
    CHECK(game.earned.contains("pizza-to-go") && !game.earned.contains("piping-hot"));
    game.score(kPizza, kPepper, 3);
    CHECK(game.earned.contains("piping-hot"));
    for (const Vehicle vehicle : {kSkateboard, kBicycle, kMotorcycle, kHelicopter})
        game.drive(vehicle);
    for (const char *build :
         {"LegoJetskiBuildState", "LegoCopterBuildState", "LegoDuneCarBuildState", "LegoRaceCarBuildState"}) {
        CHECK(!game.earned.contains("master-builder"));
        game.build(build);
    }
    for (int character = 0; character < kCharacters; ++character)
        for (int job = 0; job < kJobs; ++job) {
            CHECK(!game.earned.contains("everybody-works"));
            game.score(Job(job), Character(character), 3);
        }
    game.act(2);
    game.end(2, 0x68);
    CHECK(game.earned.contains("nothing-left-standing") && !game.earned.contains("back-behind-bars"));
    game.act(3);
    game.end(3, 2);
    achievements::AchievementSet set;
    CHECK(!builtInAchievements("legoisland", "legoisland", set));
    for (const achievements::Achievement &achievement : set.achievements)
        if (!game.earned.contains(achievement.id))
            test::fail(achievement.id + " wasn't earned");

    // The third act has a bad ending of its own, and its helicopter isn't flown over the island for pleasure.
    Game lost;
    lost.act(3);
    lost.drive(kHelicopter);
    lost.end(3, 3);
    CHECK((lost.earned == Ids{"brick-by-brick", "nothing-left-standing"}));

    // Nothing is earned again by a saved player taken up.
    Game loaded;
    loaded.interrupt();
    loaded.score(kPizza, kPepper, 3);
    CHECK(loaded.earned.empty());
    loaded.score(kTowing, kPepper, 1);
    CHECK((loaded.earned == Ids{"on-the-hook"}));
}

// The keys the makers left, as LEGO1.DLL has them, its word and what each of them does.
void writeKeys(x86::Cpu &cpu) {
    const std::string word = "OGEL";
    for (size_t i = 0; i <= word.size(); ++i)
        cpu.write8(kDll + 0xf66c0 + uint32_t(i), uint8_t(word.c_str()[i]));
    constexpr uint32_t kPause = 0x56634;
    for (uint32_t i = 0; i < 0x69; ++i)
        cpu.write8(kDll + kPause + i, 7);
    cpu.write8(kDll + kPause, 0);
    cpu.write8(kDll + kPause + 'Z' - 0x13, 3);
    cpu.write8(kDll + kPause + 0x6b - 0x13, 4);
    cpu.write8(kDll + kPause + 0x6d - 0x13, 5);
}

void testMakersKeys() {
    x86::Cpu cpu(16u << 20);
    CHECK(leaveOutMakersKeys(cpu, kDll));
    writeKeys(cpu);
    CHECK(!leaveOutMakersKeys(cpu, kDll));
    CHECK(int8_t(cpu.read8(kDll + 0xf66c0)) < 0); // which no key is
    CHECK(cpu.read8(kDll + 0x56634) == 0);        // Pause, the game's own
    for (const uint32_t key : {0x5au, 0x6bu, 0x6du})
        CHECK(cpu.read8(kDll + 0x56634 + key - 0x13) == 7);
    // One that does something else is left as it is.
    writeKeys(cpu);
    cpu.write8(kDll + 0x56634 + 0x6d - 0x13, 6);
    CHECK(leaveOutMakersKeys(cpu, kDll));
    CHECK(cpu.read8(kDll + 0xf66c0) == 'O' && cpu.read8(kDll + 0x56634 + 0x5a - 0x13) == 3);
}

void testLoading() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu, "ISLE.EXE", true, true);
    int told = 0;
    const auto loading = [&told] { ++told; };
    CHECK(watchLoading(cpu, process, kDll, loading));

    // The call, then a return; and what is called: MOV EAX, [ESP+4]; RET 4.
    const uint32_t call = kDll + 0x3a40c;
    const uint32_t load = kDll + 0x399e0;
    const uint32_t caller = call - 2;
    cpu.write8(caller, 0x6a); // PUSH 42
    cpu.write8(caller + 1, 42);
    cpu.write8(call, 0xe8);
    cpu.write32(call + 1, load - (call + 5));
    cpu.write8(call + 5, 0xc3);
    const uint8_t loadCode[] = {0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00};
    for (uint32_t i = 0; i < sizeof loadCode; ++i)
        cpu.write8(load + i, loadCode[i]);
    CHECK(!watchLoading(cpu, process, kDll, loading));
    uint32_t result = 0;
    CHECK(!cpu.call(caller, {}, result));
    CHECK(result == 42 && told == 1);
}

void put(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void testFairPlay(const std::filesystem::path &tmp) {
    GameTarget target;
    target.engineId = "legoisland";
    target.gameId = "legoisland";
    target.path = tmp / "game";
    target.savePath = tmp / "save";
    put(target.path / "ISLE.EXE", "the program");
    put(target.path / "LEGO1.DLL", "its library");
    put(target.path / "lego/data/WORLD.WDB", "the worlds");
    put(target.path / "lego/Scripts/ISLE/ISLE.SI", "the island");
    std::filesystem::create_directories(target.savePath);
    // Only a release's own files are known, which can't be made up here: the game-files test has the real ones.
    CHECK(findEngine("legoisland")->fairPlayProblems(target).size() == 3);

    const auto changed = [&target, before = playFiles(target.path, target.savePath)] {
        std::set<std::string> kinds;
        const auto now = playFiles(target.path, target.savePath);
        for (size_t i = 0; i < now.size(); ++i)
            if (now[i].digest != before[i].digest)
                kinds.insert(now[i].what);
        return kinds;
    };
    // What plays no part, or isn't asked for by the game.
    put(target.path / "README.HLP", "read me");
    put(target.path / "lego/Scripts/OTHER.SI", "not one of its scripts");
    put(target.savePath / "LEGO1.DLL", "not where it is loaded from");
    CHECK(changed().empty());
    // The save folder's come first.
    put(target.savePath / "lego/scripts/isle/isle.si", "another island");
    CHECK((changed() == Ids{"scripts"}));
    std::filesystem::remove(target.savePath / "lego/scripts/isle/isle.si");
    put(target.path / "lego/data/NEWINF.DTA", "more animations");
    CHECK((changed() == Ids{"worlds"}));
    std::filesystem::remove(target.path / "lego/data/NEWINF.DTA");
    put(target.path / "LEGO1.DLL", "another library");
    CHECK((changed() == Ids{"programs"}));
}

void testEarlierPlayers(const std::filesystem::path &tmp) {
    for (const char *name : {"G0.GS", "Players.gsi", "History.gsi", "README.HLP"})
        put(tmp / "game" / name, "from before");
    std::filesystem::create_directories(tmp / "save");
    GameProcess game(tmp / "game", 16);
    game.setSaveFolder(tmp / "save");
    const auto opened = [&game](const std::string &name) {
        return game.process().mapPath(GameProcess::kInstallFolderShort + name, false);
    };
    CHECK(opened("G0.GS") == tmp / "game/G0.GS" && opened("Players.gsi"));
    game.setFairPlay(true);
    CHECK(!opened("G0.GS") && !opened("players.GSI") && !opened("History.gsi") && opened("README.HLP"));
    put(tmp / "save/G0.GS", "the session's own");
    CHECK(opened("G0.GS") == tmp / "save/G0.GS");
}

} // namespace

static const test::Suite kSuite("legoisland.unit.achievements",
                                {
                                    {"facts", [](const std::filesystem::path &) { testFacts(); }},
                                    {"achievements earned", [](const std::filesystem::path &) { testEarned(); }},
                                    {"the makers' keys", [](const std::filesystem::path &) { testMakersKeys(); }},
                                    {"a player loaded", [](const std::filesystem::path &) { testLoading(); }},
                                    {"fair play", testFairPlay},
                                    {"players in the game's own folder", testEarlierPlayers},
                                });
