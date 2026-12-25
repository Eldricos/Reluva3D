// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What The Fallen's achievements are judged by, on levels made up here, the
// set earned by it, and what fair play keeps or refuses.
//
//   reluva-tests unreal.unit.achievements

#include "common/achievements.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "engines/unreal/formats/package_set.h"
#include "engines/unreal/game/play_files.h"
#include "engines/unreal/game/story_progress.h"
#include "engines/unreal/vm/vm.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::unreal;

namespace {

using Ids = std::set<std::string>;
using How = StoryProgress::How;

// A story being played, the game's own set judged on it.
class Game {
public:
    explicit Game(Character character) {
        level.character = character;
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("unreal", "ds9fallen", set))
            test::fail(err.message);
        for (const achievements::Achievement &achievement : set.achievements)
            all.insert(achievement.id);
        _session = std::make_unique<achievements::Session>(
            "unreal/ds9fallen", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
    }

    void go(const std::string &url, How how = How::kTravel) {
        level.map = url.substr(0, url.find('/'));
        begin(url, how);
    }
    void restart() { begin("?RESTART", How::kRestart); }
    void load(const std::string &map) {
        level.map = map;
        begin("?LOAD=QuickSave.dsa", How::kLoad);
    }
    void objective(size_t number, int state) {
        level.objectives[number] = state;
        judge();
    }
    void beacons(int off) {
        level.beaconsOff = off;
        judge();
    }
    std::optional<int64_t> fact(const char *name) const { return _progress.fact(level, name); }

    StoryProgress::Level level;
    Ids earned;
    Ids all;

private:
    void begin(const std::string &url, How how) {
        level.beaconsOff = 0;
        level.objectives.assign(15, std::nullopt);
        for (size_t k = 1; k < 10; ++k)
            level.objectives[k] = 0;
        if (!_progress.begin(how, url, level))
            _session->interrupt();
        judge();
    }
    void judge() {
        _session->tick([this](const std::string &name) { return fact(name.c_str()); });
    }

    StoryProgress _progress;
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

void testFacts() {
    Game game(Character::kKira);
    CHECK(!game.fact("mission") && !game.fact("level") && !game.fact("training"));
    game.go("CM_GlobalSpace/CM01_A_Kira01");
    CHECK(game.fact("character") == 2 && !game.fact("mission") && !game.fact("unbroken"));
    game.go("M01_KiraL1A");
    CHECK(game.fact("mission") == 0 && game.fact("level") == 23 && game.fact("unbroken") == 1);
    CHECK(game.fact("objective-1") == 0 && game.fact("objectives-done") == 0);
    CHECK(!game.fact("objective-12") && !game.fact("objective-99") && !game.fact("objective-") &&
          !game.fact("beacons-off") && !game.fact("no such fact"));
    game.objective(3, -1);
    CHECK(game.fact("objective-3") == 0);
    game.objective(3, 2); // marked done twice over, as some levels do
    CHECK(game.fact("objective-3") == 1 && game.fact("objectives-done") == 1);

    // On through a mission, and what the next one starts with.
    game.go("M01_KiraL2");
    CHECK(game.fact("mission") == 0);
    game.go("CM_GlobalSpace/CM01_B_Kira01");
    CHECK(game.fact("mission") == 1 && !game.fact("level") && !game.fact("objective-1"));
    game.go("DS9_Ops/Ops_Kira01?Class=PLYR.DS9_Kira");
    CHECK(game.fact("mission") == 1);
    game.go("M07_KiraL1");
    CHECK(game.fact("mission") == 5); // she has no sixth
    game.go("CM_SpaceStation/CM07_C_Kira01");
    CHECK(game.fact("mission") == 5); // not where the seventh ends

    Game worf(Character::kWorf);
    worf.go("M07_WorfL1");
    CHECK(worf.fact("mission") == 6);
    worf.go("m05_worfl1");
    CHECK(worf.fact("beacons-off") == 0 && worf.fact("level") == 41);
}

void testStory() {
    Game game(Character::kWorf);
    game.go("CM01a_SW/CM01_A_Worf01");
    game.go("M01_WorfL1");
    CHECK(game.earned.empty());
    game.go("CM01b_SW/CM01_B_Worf01");
    CHECK((game.earned == Ids{"mission-1", "unbroken-1"}));
    game.go("M05_WorfL2");
    game.earned.clear();
    game.go("M06_WorfL1A"); // straight on
    CHECK((game.earned == Ids{"mission-5"}));
    game.go("M06_WorfL1C");
    game.go("CM06_SW_Capture.dsm/CM06_A_Worf01");
    CHECK((game.earned == Ids{"mission-5", "mission-6"}));
    game.go("CM11_LabRitual/CM11_W_Labritual");
    game.go("M11_WorfL1");
    game.earned.clear();
    game.go("GCM11End_WraithOBK/GCM11_W_Start");
    CHECK(game.earned.empty());
    game.go("CM_Worf_Endgame/CMEnd_A_Worf01");
    CHECK((game.earned == Ids{"worf", "unbroken-11"}));
}

void testGoingBack() {
    // A saved game earns nothing by what it brings, but playing on does,
    // though not what asks for a mission without going back.
    Game game(Character::kSisko);
    game.go("M01_SiskoL1A");
    game.load("M07_SiskoL3B");
    CHECK(game.earned.empty() && game.fact("unbroken") == 0);
    game.go("CM_ArdPrison/CM07_B_Sisko01");
    CHECK((game.earned == Ids{"mission-7"}));

    // The next mission starts anew, till a level is restarted.
    game.go("M10_SiskoL1A");
    CHECK(game.fact("unbroken") == 1);
    game.restart();
    game.go("M10_SiskoL1B");
    CHECK(game.fact("unbroken") == 0);

    // A load between missions says nothing of how far the story is.
    game.load("DS9_Ops");
    CHECK(!game.fact("mission"));
    game.earned.clear();
    game.go("M11_SiskoL1a");
    CHECK(game.earned.empty() && game.fact("mission") == 10 && game.fact("unbroken") == 1);

    // Another's story is not the same one going on.
    game.level.character = Character::kKira;
    game.go("CM_GlobalSpace/CM10_C_Kira01");
    CHECK(!game.fact("mission"));

    // Nor is a level picked by hand.
    game.go("M10_KiraL2", How::kPicked);
    CHECK(game.earned.empty() && game.fact("unbroken") == 0);
}

void testWholeSet() {
    Ids earned;
    Ids all;
    struct Task {
        const char *level;
        size_t objective;
    };
    const auto play = [&](Character character, const std::vector<const char *> &urls, const std::vector<Task> &tasks) {
        Game game(character);
        for (const char *url : urls) {
            game.go(url);
            for (const Task &task : tasks)
                if (std::string(task.level) == url)
                    game.objective(task.objective, 1);
            if (game.fact("beacons-off"))
                game.beacons(3);
        }
        earned.insert(game.earned.begin(), game.earned.end());
        all = game.all;
    };
    play(Character::kSisko,
         {"TrainingRoom",
          "CM_Spacestation/Intro",
          "M01_SiskoL1B",
          "CM01b_SW/CM01_B_Sisko01",
          "M03_SiskoL2",
          "CM_GlobalSpace/CM03_C_Sisko01",
          "M04_SiskoL1",
          "CM_SpaceStation/CM04_B_Sisko01",
          "M05_SiskoL2",
          "M06_Siskol1a",
          "M06_SiskoL1B",
          "M06_SiskoL1C",
          "CM06_SW_Capture.dsm/CM06_A_Sisko01",
          "M07_SiskoL2",
          "M07_SiskoL3B",
          "CM_ArdPrison/CM07_B_Sisko01",
          "M10_SiskoL1B",
          "CM10_SWK_L3/CM10_D_Sisko01",
          "CM_GlobalSpace/CM10_E_Sisko01",
          "M11_SiskoL1b",
          "GCM11End_WraithOBK/GCM11_S_Start",
          "DS9_Ops/CMEnd_A_Sisko01"},
         {{"M01_SiskoL1B", 1}, {"M06_SiskoL1B", 4}, {"M07_SiskoL2", 1}, {"M10_SiskoL1B", 3}});
    play(Character::kKira,
         {"M01_KiraL2", "M05_KiraL1", "M07_KiraL1", "M07_KiraL2", "M10_KiraL1B", "M11_KiraL1",
          "GCM11End_WraithOBK/GCM11_K_Start", "DS9_Promenade/CMEnd_A_Kira01"},
         {{"M01_KiraL2", 6}, {"M05_KiraL1", 4}, {"M07_KiraL1", 1}, {"M07_KiraL2", 3}, {"M10_KiraL1B", 1}});
    play(Character::kWorf,
         {"M01_WorfL1", "M05_WorfL1", "M06_WorfL1C", "M07_WORFL2B", "M10_WorfL2", "M11_WorfL1",
          "GCM11End_WraithOBK/GCM11_W_Start", "CM_Worf_Endgame/CMEnd_A_Worf01"},
         {{"M01_WorfL1", 8},
          {"M06_WorfL1C", 2},
          {"M07_WORFL2B", 2},
          {"M10_WorfL2", 1},
          {"M10_WorfL2", 2},
          {"M10_WorfL2", 3}});
    for (const std::string &id : all)
        if (!earned.count(id))
            test::fail("not earned: " + id);
    CHECK(!all.empty() && earned == all);
}

void write(const std::filesystem::path &path, const std::string &text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string setting(Vm &vm, const char *section, const char *key) {
    const std::string *value = vm.configSetting(section, key);
    return value ? *value : "none";
}

void testRules(const std::filesystem::path &tmp) {
    const std::string paths = "[Core.System]\r\nPaths=..\\System\\*.u\r\n";
    write(tmp / "System/Core.u", "a package");
    write(tmp / "System/Default.ini", paths);
    write(tmp / "System/DS9.ini", paths + "[DS9.DS9_GameInfo]\r\nbNoMonsters=True\r\n");
    write(tmp / "System/DefUser.ini", "[Engine.PlayerPawn]\r\nMyAutoAim=10.0\r\nBob=0.016\r\n");
    write(tmp / "config/User.ini", "[Engine.PlayerPawn]\r\nMyAutoAim=500.0\r\nBob=0.5\r\n");
    write(tmp / "config/DS9.ini", "[Engine.GameInfo]\r\nGameSpeed=0.5\r\n");
    PackageSet packages;
    if (Error err = packages.open(tmp, "DS9.ini"))
        test::fail(err.message);
    Vm vm(packages);
    vm.setConfigFolder(tmp / "config");
    CHECK(setting(vm, "Engine.GameInfo", "GameSpeed") == "0.5");
    CHECK(setting(vm, "DS9.DS9_GameInfo", "bNoMonsters") == "True");
    CHECK(setting(vm, "Engine.PlayerPawn", "MyAutoAim") == "500.0");
    vm.keepRules(true);
    vm.setConfig("Engine.GameInfo", "GameSpeed", "0.1");
    CHECK(setting(vm, "Engine.GameInfo", "GameSpeed") == "none");
    CHECK(setting(vm, "DS9.DS9_GameInfo", "bNoMonsters") == "none");
    CHECK(setting(vm, "engine.playerpawn", "myautoaim") == "10.0");
    CHECK(setting(vm, "Engine.PlayerPawn", "Bob") == "0.5"); // the player's to choose
}

void testFairPlay(const std::filesystem::path &tmp) {
    const MetaEngine &engine = *findEngine("unreal");
    GameTarget target;
    target.gameId = "ds9fallen";
    target.path = tmp / "game";
    write(target.path / "System/Default.ini",
          "[Core.System]\r\nPaths=..\\System\\*.u\r\nPaths=..\\Maps\\*.dsm\r\nPaths=..\\Textures\\*.utx\r\n");
    write(target.path / "System/DefUser.ini", "[Engine.Input]\r\n");
    write(target.path / "System/DS9.u", "scripts");
    write(target.path / "Maps/Title.dsm", "a level");
    write(target.path / "Textures/Walls.utx", "a wall");
    write(target.path / "int/M01_KiraL2.int", "[Objective_1]\r\n");
    // Of no release: none of the four kinds.
    CHECK(engine.fairPlayProblems(target).size() == 4);

    const auto files = [&target] {
        PackageSet packages;
        if (Error err = packages.open(target.path, "DS9.ini"))
            test::fail(err.message);
        return playFiles(packages);
    };
    const auto changed = [before = files(), &files] {
        std::set<std::string> what;
        const auto now = files();
        for (size_t k = 0; k < now.size(); ++k)
            if (now[k].digest != before[k].digest)
                what.insert(now[k].what);
        return what;
    };
    CHECK(files().size() == 4 && files()[1].count == 1);

    // The player's settings, the words said and the pictures don't matter.
    write(target.path / "System/User.ini", "[Engine.Input]\r\nJ=Jump\r\n");
    write(target.path / "int/M01_Dialogue.txt", "said");
    write(target.path / "Textures/Walls.utx", "another wall");
    CHECK(changed().empty());

    write(target.path / "int/m01_kiral2.int", "[Objective_2]\r\n");
    write(target.path / "Maps/Shortcut.dsm", "another level");
    CHECK((changed() == Ids{"levels", "objectives"}));
    // Scripts from a folder the game's own settings name instead.
    write(target.path / "Mod/DS9.u", "other scripts");
    write(target.path / "System/DS9.ini", "[Core.System]\r\nPaths=..\\Mod\\*.u\r\nPaths=..\\Maps\\*.dsm\r\n");
    CHECK((changed() == Ids{"scripts", "levels", "objectives"}));

    std::filesystem::remove_all(target.path / "System");
    CHECK(engine.fairPlayProblems(target).size() == 1);
}

const test::Suite kSuite("unreal.unit.achievements",
                         {
                             {"facts", [](const std::filesystem::path &) { testFacts(); }},
                             {"the story", [](const std::filesystem::path &) { testStory(); }},
                             {"going back", [](const std::filesystem::path &) { testGoingBack(); }},
                             {"the whole set", [](const std::filesystem::path &) { testWholeSet(); }},
                             {"the game's rules", testRules},
                             {"fair play", testFairPlay},
                         });

} // namespace
