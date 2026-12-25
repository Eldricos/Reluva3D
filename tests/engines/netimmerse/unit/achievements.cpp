// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What LEGO Alpha Team's achievements are judged by, in missions made up in
// the program's memory, the set earned by them, and what fair play refuses.
//
//   reluva-tests netimmerse.unit.achievements

#include "common/achievements.h"
#include "common/fs.h"
#include "engines/achievement_sets.h"
#include "engines/netimmerse/alphateam/game_process.h"
#include "engines/netimmerse/alphateam/mission_progress.h"
#include "engines/netimmerse/alphateam/play_files.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::netimmerse::alphateam;

namespace {

// The interface code's memory as the program has it, the game's own set judged on it.
class Game {
public:
    explicit Game(bool there = true) {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("netimmerse", "legoalphateam", set))
            test::fail(err.message);
        _session = std::make_unique<achievements::Session>(
            "netimmerse/legoalphateam", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
        if (there) {
            cpu.write16(kInterface, 0x5a4d);
            cpu.write32(kInterface + 0x3c, 0x100);
            cpu.write32(kInterface + 0x100, 0x4550);
            cpu.write32(kInterface + 0x108, 0x39a1ff91);
            cpu.write32(kInterface + 0x150, 0xb5000);
            cpu.write32(kInterface + 0x9f674, kBehaviours);
            cpu.write32(kBehaviours + 0x43c + 4, kHead);
            cpu.write32(kBehaviours + 0x43c + 0xc, 1);
            cpu.write32(kHead, kNode);
            cpu.write32(kNode + 0x10, kEntry);
            closeMenu();
        }
        load("MM");
    }

    void load(const std::string &space) {
        closeMenu();
        text(kSpaceName, space);
        cpu.write32(kInterface + 0x9ee5c, kSpaceName);
        cpu.write32(kInterface + 0x9ef30, ++_spaces);
        judge(); // GO stays given until the space is ready
        stop();
    }
    void go() { run(true); }
    void stop() { run(false); }
    void menu(const std::string &name) {
        text(kMenuName, name);
        cpu.write32(kEntry + 0x6c0, kMenuName);
        cpu.write8(kEntry + 0x6b9, 0);
        judge();
    }
    void closeMenu() { cpu.write8(kEntry + 0x6b9, 1); }
    // What the menu that is up is asked for.
    void ask(const std::string &what) {
        text(kAskedName, what);
        cpu.write32(kEntry + 0x6b0, kAskedName);
        judge();
    }
    void hint() {
        const uint32_t left = cpu.read32(kInterface + 0x9f03c);
        cpu.write8(kEntry + 0x8b, 1);
        judge();
        cpu.write32(kInterface + 0x9f03c, left - 1);
        cpu.write8(kEntry + 0x8b, 0);
        judge();
    }
    void replay() {
        closeMenu();
        stop();
        cpu.write8(kEntry + 0x88, 1);
        go();
        cpu.write8(kEntry + 0x88, 0);
        judge();
        menu("RewardMenu");
    }
    // A mission loaded, played with this many GOs and hints, and solved.
    void solve(int mission, int gos = 1, int hints = 0) {
        load("M" + std::string(mission < 1000 ? "00" : "") + std::to_string(mission));
        for (int i = 0; i < hints; ++i)
            hint();
        for (int i = 0; i < gos; ++i) {
            stop();
            go();
        }
        if (mission == 4070)
            load("CREDITS");
        else
            menu("RewardMenu");
        closeMenu();
        judge();
    }
    int64_t fact(const char *name) const { return progress.fact(name).value_or(-1); }

    x86::Cpu cpu{16u << 20};
    MissionProgress progress{cpu};
    std::set<std::string> earned;

private:
    static constexpr uint32_t kInterface = 0x670000;
    static constexpr uint32_t kBehaviours = 0x800000;
    static constexpr uint32_t kHead = 0x801000;
    static constexpr uint32_t kNode = 0x802000;
    static constexpr uint32_t kEntry = 0x803000;
    static constexpr uint32_t kSpaceName = 0x804000;
    static constexpr uint32_t kMenuName = 0x804100;
    static constexpr uint32_t kAskedName = 0x804200;

    void run(bool running) {
        cpu.write8(kInterface + 0x9f03a, running);
        judge();
    }
    void text(uint32_t at, const std::string &text) {
        for (size_t i = 0; i <= text.size(); ++i)
            cpu.write8(at + uint32_t(i), uint8_t(text.c_str()[i]));
    }
    void judge() {
        progress.update();
        _session->tick([&](const std::string &name) { return progress.fact(name); });
    }

    uint32_t _spaces = 0;
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

void testFacts() {
    Game none(false);
    for (const std::string &name : MissionProgress::facts())
        CHECK(!none.progress.fact(name));

    Game game;
    for (const std::string &name : MissionProgress::facts())
        CHECK(game.fact(name.c_str()) == 0);
    CHECK(!game.progress.fact("weather"));

    game.load("M1030");
    CHECK(game.fact("mission") == 1030);
    game.hint();
    game.go();
    CHECK(game.fact("tries") == 1 && game.fact("hints") == 1 && game.fact("solved") == 0);
    game.menu("AbortMenu");
    CHECK(game.fact("failed") == 1);
    game.closeMenu();
    // Started over, or left and come back to, it keeps what was tried.
    game.load("M1030");
    CHECK(game.fact("failed") == 0 && game.fact("tries") == 1 && game.fact("hints") == 1);
    game.load("MM");
    game.load("M1040");
    CHECK(game.fact("tries") == 0 && game.fact("hints") == 0);
    game.load("M1030");
    game.go();
    game.menu("RewardMenu");
    CHECK(game.fact("solved") == 1030 && game.fact("tries") == 2 && game.fact("hints") == 1);
    // A replay isn't another try.
    game.replay();
    CHECK(game.fact("solved") == 1030 && game.fact("tries") == 2);
    // Solved, it starts afresh.
    game.closeMenu();
    game.load("M1030");
    CHECK(game.fact("solved") == 0 && game.fact("tries") == 0 && game.fact("hints") == 0);

    // A new mission with fewer hints than the last one had left isn't a hint taken.
    game.cpu.write32(0x670000 + 0x9f03c, 1);
    game.stop();
    CHECK(game.fact("hints") == 0);
}

void testTraining() {
    // Its tour goes on by itself: to HQ, or to an Adventure's first mission.
    Game game;
    game.ask("ExitViaPortal"); // HQ's menu, which led here
    game.load("M0010");
    game.menu("MainMenu");
    game.ask("ExitFromMenus");
    game.closeMenu();
    game.go();
    game.load("MM");
    CHECK(game.fact("solved") == 10 && game.fact("tries") == 1 && game.earned.contains("basic-training"));

    Game adventure;
    adventure.load("M0010");
    adventure.go();
    adventure.stop();
    adventure.go();
    adventure.load("M1010");
    CHECK(adventure.earned.contains("basic-training"));
    CHECK(adventure.fact("mission") == 1010 && adventure.fact("solved") == 0 && adventure.fact("tries") == 0);

    // Skipped, or left, by the menu, whether GO was given or not.
    for (const bool going : {false, true}) {
        Game skipped;
        skipped.load("M0010");
        if (going)
            skipped.go();
        skipped.menu("MainMenu");
        skipped.ask("ExitViaPortal");
        skipped.closeMenu();
        skipped.load("M1010");
        CHECK(skipped.earned.empty());
    }

    // It has no part in the streak.
    Game streak;
    streak.solve(1010);
    streak.solve(20);
    CHECK(streak.fact("streak") == 1);
    streak.solve(30, 3, 1);
    CHECK(streak.fact("streak") == 1);
}

void testStreak() {
    Game game;
    game.solve(1010);
    game.solve(1020);
    CHECK(game.fact("streak") == 2);
    game.solve(1020); // not a different one
    CHECK(game.fact("streak") == 2);
    game.load("M1030");
    game.go();
    CHECK(game.fact("streak") == 2);
    game.stop();
    game.go();
    CHECK(game.fact("streak") == 0);
    game.solve(1040);
    CHECK(game.fact("streak") == 1);
    game.load("M1050");
    game.hint();
    CHECK(game.fact("streak") == 0);
}

void testEarned() {
    using Ids = std::set<std::string>;
    const auto earnedBy = [](int mission, int gos, int hints) {
        Game game;
        game.solve(mission, gos, hints);
        return game.earned;
    };
    CHECK(earnedBy(1020, 1, 0).empty());
    CHECK((earnedBy(1020, 10, 0) == Ids{"never-give-up"}));
    CHECK((earnedBy(1060, 1, 0) == Ids{"high-and-low-first-go"}));
    CHECK(earnedBy(1060, 2, 0).empty());
    CHECK(earnedBy(1060, 1, 1).empty());
    CHECK((earnedBy(1140, 3, 0) == Ids{"ogel-island", "ogel-island-unaided"}));
    CHECK((earnedBy(1140, 3, 1) == Ids{"ogel-island"}));
    CHECK((earnedBy(4070, 2, 0) == Ids{"victory-party", "mission-control-unaided"}));
    // The credits come only from having solved the last mission.
    Game other;
    other.load("M4060");
    other.load("CREDITS");
    CHECK(other.earned.empty());

    // The whole set, in one sitting.
    Game all;
    all.load("M1010");
    all.go();
    all.menu("AbortMenu");
    all.closeMenu();
    all.solve(1010, 9);
    all.replay();
    for (const int mission : {10, 20, 30, 40, 1060, 1070, 1130, 1140, 2050, 2090, 2130, 2160, 3050, 3080, 3100, 4060})
        all.solve(mission);
    all.solve(4070);
    achievements::AchievementSet set;
    CHECK(!builtInAchievements("netimmerse", "legoalphateam", set));
    for (const achievements::Achievement &achievement : set.achievements)
        if (!all.earned.contains(achievement.id))
            test::fail(achievement.id + " wasn't earned");
}

void put(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void testFairPlay(const std::filesystem::path &tmp) {
    GameTarget target;
    target.engineId = "netimmerse";
    target.gameId = "legoalphateam";
    target.path = tmp / "game";
    target.savePath = tmp / "save";
    put(target.path / "LEGOATeam.exe", "the program");
    put(target.path / "Etc.pac", "the puzzles");
    put(target.path / "readme.txt", "PuzzleEditor 1");
    std::filesystem::create_directories(target.savePath);
    const auto problems = [&target] { return findEngine("netimmerse")->fairPlayProblems(target).size(); };
    // Only a release's own files are known, which can't be made up here: the game-files test has the real ones.
    const size_t unknown = problems();
    CHECK(unknown == 2);

    // The installer's settings, however they're spelled, and comments.
    put(target.path / "Config.txt", "## Config.txt\r\n\r\nDiscPath  D:\\\r\nDISPLAYGUID\t{0}\r\n# PuzzleEditor 1\r\n");
    CHECK(problems() == unknown);
    put(target.path / "Config.txt", "DiscPath D:\\\r\n  PuzzleEditor  1\r\nUIFile\tother.txt\r\n");
    CHECK((makersSettings(target.path, target.savePath) == std::vector<std::string>{"PuzzleEditor", "UIFile"}));
    CHECK(problems() == unknown + 2);
    // The save folder's is read instead of the game's.
    put(target.savePath / "config.txt", "DiscPath D:\\\r\n");
    CHECK(problems() == unknown);
    put(target.savePath / "config.txt", "Hints 0");
    CHECK(problems() == unknown + 1);
    std::filesystem::remove(target.savePath / "config.txt");
    std::filesystem::remove(target.path / "Config.txt");

    put(target.path / "m1010.PUZ", "another puzzle");
    put(target.savePath / "UILayout.txt", "another layout");
    CHECK(problems() == unknown + 2);
    std::filesystem::remove(target.path / "m1010.PUZ");
    std::filesystem::remove(target.savePath / "UILayout.txt");

    // Any archive or DLL counts, and the save folder's come first.
    const auto digests = [&target] {
        const auto files = playFiles(target.path, target.savePath);
        return std::vector<std::string>{files[0].digest, files[1].digest};
    };
    const auto before = digests();
    put(target.path / "New.pac", "more puzzles");
    put(target.path / "PE0300.dll", "another interface");
    CHECK(digests()[0] != before[0] && digests()[1] != before[1]);
    std::filesystem::remove(target.path / "New.pac");
    std::filesystem::remove(target.path / "PE0300.dll");
    CHECK(digests() == before);
    put(target.savePath / "etc.pac", "other puzzles");
    CHECK(digests()[0] == before[0] && digests()[1] != before[1]);
}

void testEarlierProgress(const std::filesystem::path &tmp) {
    put(tmp / "game/Game.txt", "P0Space M4070");
    std::filesystem::create_directories(tmp / "save");
    GameProcess game(tmp / "game", 16);
    game.setSaveFolder(tmp / "save");
    const std::string file = std::string(GameProcess::kInstallFolder) + "GAME.TXT";
    CHECK(game.process().mapPath(file, false) == tmp / "game/Game.txt");
    game.leaveOutEarlierProgress();
    CHECK(!game.process().mapPath(file, false));
    put(tmp / "save/Game.txt", "P0Space M1010");
    CHECK(game.process().mapPath(file, false) == tmp / "save/Game.txt");
}

} // namespace

static const test::Suite kSuite("netimmerse.unit.achievements",
                                {
                                    {"facts", [](const std::filesystem::path &) { testFacts(); }},
                                    {"training", [](const std::filesystem::path &) { testTraining(); }},
                                    {"streak", [](const std::filesystem::path &) { testStreak(); }},
                                    {"achievements earned", [](const std::filesystem::path &) { testEarned(); }},
                                    {"fair play", testFairPlay},
                                    {"progress in the game's own folder", testEarlierProgress},
                                });
