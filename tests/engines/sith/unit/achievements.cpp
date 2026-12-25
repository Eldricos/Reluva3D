// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the Sith games' achievements are judged by, in a game made up in the
// program's memory, the sets earned by it, and what fair play takes out or
// refuses.
//
//   reluva-tests sith.unit.achievements

#include "common/achievements.h"
#include "emulation/x86/win32.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "engines/sith/games.h"
#include "engines/sith/host/episode_progress.h"
#include "engines/sith/host/fair_play.h"
#include "engines/sith/host/game_process.h"
#include "engines/sith/host/play_files.h"
#include "tests/support/test.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::sith;

namespace {

constexpr const char *kProgram = "JKM.EXE";
constexpr int kLevels = 14;

enum Screen { kMainMenu = 3, kPlay = 5, kPauseMenu = 6, kCutScene = 8, kPowers = 9 };

// Mysteries of the Sith's memory as the program has it, its own set judged on it.
class Game {
public:
    Game() {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("sith", "mots", set))
            test::fail(err.message);
        _session = std::make_unique<achievements::Session>(
            "sith/mots", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
        cpu.write32(kEpisode, 1);
        cpu.write32(kEpisode + 4, 2 * kLevels);
        cpu.write32(kEpisode + 12, kSteps);
        for (uint32_t i = 0; i < 2 * kLevels; ++i)
            cpu.write32(kSteps + i * 0x40 + 12, i % 2); // a level, then its cut scene
        firstLevel("s1l1_RebelBase.jkl");
        cpu.write32(0x9d3a10, 1); // medium
        show(kMainMenu);
    }

    void firstLevel(const char *name) {
        for (size_t i = 0; i <= std::strlen(name); ++i)
            cpu.write8(kSteps + 16 + uint32_t(i), uint8_t(name[i]));
    }
    void show(Screen screen) {
        cpu.write32(0x5ad418, screen);
        judge();
    }
    void has(uint32_t bin, float count) {
        uint32_t bits = 0;
        std::memcpy(&bits, &count, sizeof bits);
        cpu.write32(0x9aa028 + bin * 24, bits);
        judge();
    }
    // A level loaded and ready to play.
    void start(int level, float secrets) {
        cpu.write32(0x5ad424, 0);
        show(kPlay);
        cpu.write32(kEpisode + 8, uint32_t(level - 1) * 2);
        has(70, 0);
        has(71, secrets);
        for (uint32_t goal = 0; goal < 4; ++goal)
            has(100 + goal, 1); // shown, not done
        cpu.write32(0x5ad424, 1);
        judge();
    }
    void finish() {
        cpu.write32(kEpisode + 8, cpu.read32(kEpisode + 8) + 1);
        show(kCutScene);
        cpu.write32(0x5ad424, 0);
        judge();
    }
    void loading(bool starts) {
        progress.setLoading(starts);
        _session->interrupt();
    }
    void judge() {
        _session->tick([this](const std::string &name) { return progress.fact(name); });
    }
    int64_t fact(const char *name) const { return progress.fact(name).value_or(-1); }

    x86::Cpu cpu{16u << 20};
    EpisodeProgress progress{cpu, kProgram};
    std::set<std::string> earned;

private:
    static constexpr uint32_t kEpisode = 0x5ad3f8;
    static constexpr uint32_t kSteps = 0xa00000;

    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

using Ids = std::set<std::string>;

bool nothingKnown(const EpisodeProgress &progress) {
    for (const std::string &name : EpisodeProgress::facts())
        if (progress.fact(name))
            return false;
    return true;
}

void testFacts() {
    Game game;
    CHECK(nothingKnown(game.progress)); // the main menu
    game.start(3, 5);
    for (const std::string &name : EpisodeProgress::facts())
        CHECK(game.progress.fact(name).has_value());
    CHECK(!game.progress.fact("weather"));
    CHECK(game.fact("level") == 3 && game.fact("levels-done") == 2 && game.fact("difficulty") == 2);
    game.has(70, 2);
    CHECK(game.fact("secrets") == 2 && game.fact("secrets-left") == 3);
    game.has(72, 0.5f); // a droid
    CHECK(game.fact("bystanders") == 1);
    game.has(21, 1);
    game.has(39, 4);
    game.has(30, 4); // not a power
    CHECK(game.fact("powers") == 2 && game.fact("mastered") == 1);
    game.has(122, 1);
    game.has(131, 1); // the lightsaber
    CHECK(game.fact("guns") == 1);
    game.has(101, 3);
    CHECK(game.fact("goal-1") == 0 && game.fact("goal-2") == 1);

    game.show(kPauseMenu);
    CHECK(game.fact("level") == 3);
    game.loading(true);
    CHECK(nothingKnown(game.progress));
    game.loading(false);
    game.show(kPowers);
    CHECK(!game.progress.fact("level") && !game.progress.fact("secrets-left") && game.fact("powers") == 2);

    // A level without secret areas.
    game.start(6, 0);
    CHECK(game.fact("secrets") == 0 && !game.progress.fact("secrets-left"));
    // An episode of the player's own, and a multiplayer game.
    game.firstLevel("mylevel.jkl");
    CHECK(nothingKnown(game.progress));
    game.firstLevel("s1l1_rebelbase.jkl");
    CHECK(game.fact("level") == 6);
    game.cpu.write32(0x8d4d28, 1);
    CHECK(nothingKnown(game.progress));
    // Of the second player's, whose number this is, nothing is held yet.
    game.cpu.write32(0x8d4d28, 0);
    game.cpu.write32(0x8d40a0, 1);
    CHECK(game.fact("powers") == 0);

    CHECK(nothingKnown(EpisodeProgress(game.cpu, "OTHER.EXE")));
}

void testEarned() {
    constexpr int kSecrets[kLevels] = {6, 6, 1, 2, 3, 0, 11, 4, 7, 4, 2, 8, 5, 4};
    Game game;
    game.cpu.write32(0x9d3a10, 2);
    for (int level = 1; level <= kLevels; ++level) {
        const auto before = game.earned.size();
        game.start(level, float(kSecrets[level - 1]));
        CHECK(game.earned.size() == before); // for nothing but a level started
        for (int found = 1; found <= kSecrets[level - 1]; ++found) {
            CHECK(game.earned.size() == before);
            game.has(70, float(found));
        }
        CHECK(game.earned.size() == before + (kSecrets[level - 1] > 0));
        if (level == 8) {
            game.has(101, 3);
            CHECK(game.earned.contains("rancor"));
        }
        CHECK(!game.earned.contains("hard"));
        game.finish();
    }
    game.start(1, 6);
    for (const uint32_t gun : {122u, 123u, 126u, 127u}) {
        game.has(gun, 1);
        CHECK(!game.earned.contains("armed"));
    }
    game.has(132, 1);
    game.show(kPowers);
    for (uint32_t power = 21; power < 26; ++power) {
        CHECK(!game.earned.contains("five-masteries"));
        game.has(power, 4);
    }
    CHECK(game.earned.contains("five-masteries") && !game.earned.contains("many-powers"));
    for (const uint32_t power : {26u, 27u, 28u, 29u, 31u})
        game.has(power, 1);
    achievements::AchievementSet set;
    CHECK(!builtInAchievements("sith", "mots", set));
    for (const achievements::Achievement &achievement : set.achievements)
        if (!game.earned.contains(achievement.id))
            test::fail(achievement.id + " wasn't earned");

    // On Medium, with a bystander killed.
    Game rougher;
    rougher.start(7, 11);
    rougher.has(72, 1);
    rougher.finish();
    rougher.start(14, 4);
    rougher.finish();
    CHECK((rougher.earned == Ids{"katraasii-hideout", "lower-temple"}));

    // Nothing is earned for what a saved game brings with it.
    Game loaded;
    loaded.start(1, 6);
    loaded.loading(true);
    loaded.start(5, 3);
    loaded.has(70, 3);
    loaded.has(21, 4);
    loaded.loading(false);
    loaded.judge();
    CHECK(loaded.earned.empty());
    loaded.finish();
    CHECK((loaded.earned == Ids{"palace"}));
}

void put(x86::Cpu &cpu, uint32_t at, std::initializer_list<uint8_t> bytes) {
    for (const uint8_t byte : bytes)
        cpu.write8(at++, byte);
}

void testCheats() {
    constexpr uint32_t kFound = 0x4232a7;
    x86::Cpu cpu(16u << 20);
    CHECK(leaveOutCheats(cpu, kProgram));
    put(cpu, kFound, {0x85, 0xf6, 0x74, 0x25}); // TEST ESI, ESI; JE +0x25
    CHECK(leaveOutCheats(cpu, "OTHER.EXE"));
    CHECK(cpu.read8(kFound + 2) == 0x74);
    CHECK(!leaveOutCheats(cpu, "jkm.exe"));
    CHECK(cpu.read8(kFound + 2) == 0xeb && cpu.read8(kFound + 3) == 0x25); // JMP +0x25
}

void testLoading() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu, kProgram, true, true);
    std::vector<bool> told;
    const auto loading = [&told](bool starts) { told.push_back(starts); };
    CHECK(watchLoading(cpu, process, kProgram, loading));

    // What restores a saved game, MOV EAX, [ESP+4]; RET, and a caller of it: PUSH 42; CALL; ADD ESP, 4; RET.
    constexpr uint32_t kRestore = 0x529ee0;
    put(cpu, kRestore, {0x8b, 0x44, 0x24, 0x04, 0xc3});
    for (const uint32_t call : {0x529a0bu, 0x529d4du, 0x529eb7u}) {
        CHECK(watchLoading(cpu, process, kProgram, loading)); // not every call is there yet
        put(cpu, call - 2, {0x6a, 42, 0xe8, 0, 0, 0, 0, 0x83, 0xc4, 0x04, 0xc3});
        cpu.write32(call + 1, kRestore - (call + 5));
    }
    CHECK(!watchLoading(cpu, process, kProgram, loading));
    for (const uint32_t call : {0x529a0bu, 0x529d4du, 0x529eb7u}) {
        told.clear();
        uint32_t result = 0;
        CHECK(!cpu.call(call - 2, {}, result));
        CHECK(result == 42);
        CHECK((told == std::vector<bool>{true, false}));
    }
}

void write(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void testFairPlay(const std::filesystem::path &tmp) {
    GameTarget target;
    target.engineId = "sith";
    target.gameId = "mots";
    target.path = tmp / "game";
    target.savePath = tmp / "save";
    write(target.path / kProgram, "the program");
    write(target.path / "Episode/JKM.GOO", "the episode");
    write(target.path / "Resource/JKMRES.GOO", "its data");
    std::filesystem::create_directories(target.savePath);
    const MetaEngine &engine = *findEngine("sith");
    // Only a release's own files are known, which can't be made up here: the game-files test has the real ones.
    CHECK(engine.fairPlayProblems(target).size() == 3);

    // Settings that open the makers' menus.
    target.settings["levelselect"] = "off";
    CHECK(engine.fairPlayProblems(target).size() == 3);
    target.settings["levelselect"] = "on";
    target.settings["commandline"] = "-devMode";
    CHECK(engine.fairPlayProblems(target).size() == 5);
    target.settings.clear();

    const auto changed = [&target, before = playFiles(findFolders(target.path, {}), target.savePath)] {
        Ids kinds;
        const auto now = playFiles(findFolders(target.path, {}), target.savePath);
        for (size_t i = 0; i < now.size(); ++i)
            if (now[i].digest != before[i].digest)
                kinds.insert(now[i].what);
        return kinds;
    };
    write(target.path / "README.TXT", "read me");
    write(target.path / "Controls/MY STICK.CTM", "a joystick's keys");
    write(target.path / "player/mara/mara.plr", "a player");
    CHECK(changed().empty() && looseData(findFolders(target.path, {}), target.savePath).empty());
    write(target.path / "Episode/MYLEVELS.GOO", "another episode");
    CHECK((changed() == Ids{"episodes"}));
    std::filesystem::remove(target.path / "Episode/MYLEVELS.GOO");
    write(target.savePath / "resource/jkmres.goo", "other data"); // which comes first
    CHECK((changed() == Ids{"archives"}));
    std::filesystem::remove(target.savePath / "resource/jkmres.goo");
    write(target.path / kProgram, "another program");
    CHECK((changed() == Ids{"program"}));

    write(target.path / "cog/kyle_m.cog", "a script");
    write(target.path / "Resource/misc/items.dat", "the items");
    write(target.savePath / "episode/JKM/jkl/s1l1_rebelbase.jkl", "a level");
    std::filesystem::create_directories(target.path / "3do"); // empty
    write(target.path / "episode.jk", "the levels' order");
    CHECK((looseData(findFolders(target.path, {}), target.savePath) ==
           std::vector<std::string>{"Episode/JKM", "Resource/misc", "cog", "episode.jk"}));
}

void testEarlierPlayers(const std::filesystem::path &tmp) {
    write(tmp / "game" / kProgram, "the program");
    write(tmp / "game/player/mara/mara.plr", "from before");
    write(tmp / "game/Resource/player/mara/mara.plr", "from before");
    write(tmp / "game/README.TXT", "read me");
    GameProcess game(findFolders(tmp / "game", {}), tmp / "save");
    const auto there = [&game](const std::string &name) {
        const auto file = game.process().mapPath("C:\\" + name, false);
        return file && std::filesystem::exists(*file);
    };
    CHECK(there("player\\mara\\mara.plr") && there("resource\\player\\mara\\mara.plr"));
    game.setFairPlay(true);
    CHECK(!there("Player\\mara\\mara.plr") && !there("resource\\player\\mara\\mara.plr") && there("README.TXT"));
    write(tmp / "save/player/mara/mara.plr", "the session's own");
    CHECK(there("player\\mara\\mara.plr"));
}

} // namespace

static const test::Suite kSuite("sith.unit.achievements",
                                {
                                    {"facts", [](const std::filesystem::path &) { testFacts(); }},
                                    {"achievements earned", [](const std::filesystem::path &) { testEarned(); }},
                                    {"the cheats", [](const std::filesystem::path &) { testCheats(); }},
                                    {"a saved game loaded", [](const std::filesystem::path &) { testLoading(); }},
                                    {"fair play", testFairPlay},
                                    {"players in the game's own folder", testEarlierPlayers},
                                });
