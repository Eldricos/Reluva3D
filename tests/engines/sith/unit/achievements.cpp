// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the Sith games' achievements are judged by, in a game made up in the
// program's memory, the sets earned by it, and what fair play takes out or
// refuses.
//
//   reluva-tests sith.unit.achievements

#include "common/achievements.h"
#include "common/fs.h"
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
constexpr int kLevels = 14; // Mysteries of the Sith's

enum Screen { kMainMenu = 3, kPlay = 5, kPauseMenu = 6, kCutScene = 8, kPowers = 9, kSide = 11 };

constexpr uint32_t kNone = 0xffffffff;

struct Step {
    uint32_t number;
    uint32_t kind; // 0 a level, 1 a cut scene, 2 the choice of a side
    const char *file;
    uint32_t next;
    uint32_t other; // where a level lost goes, and the dark side
};

// A game, and where its program keeps what is read.
struct Program {
    const char *gameId;
    const char *name;
    uint32_t multiplayer;
    uint32_t player;
    uint32_t inventory;
    uint32_t difficulty;
    uint32_t episode;
    uint32_t state;
    uint32_t levelRunning;
    std::vector<Step> steps;
};

const Program &mysteries() {
    static const Program kMysteries = [] {
        Program program{"mots", "JKM.EXE", 0x8d4d28, 0x8d40a0, 0x9aa028, 0x9d3a10, 0x5ad3f8, 0x5ad418, 0x5ad424, {}};
        for (uint32_t level = 1; level <= kLevels; ++level) {
            const uint32_t after = level == kLevels ? kNone : level * 10 + 10;
            program.steps.push_back(
                {level * 10, 0, level == 1 ? "s1l1_RebelBase.jkl" : "a.jkl", level * 10 + 1, level * 10});
            program.steps.push_back({level * 10 + 1, 1, "a.san", after, after});
        }
        return program;
    }();
    return kMysteries;
}

// Two levels before the choice of a side and two after it in place of fourteen and seven, the first of a side's lost
// into a cut scene of its own.
const Program &jediKnight() {
    static const Program kJediKnight = {"jk",
                                        "JK.EXE",
                                        0x832628,
                                        0x83199c,
                                        0x8c4d28,
                                        0x8ee670,
                                        0x552b68,
                                        0x552b88,
                                        0x552b94,
                                        {{10, 1, "03-04a.smk", 11, kNone},
                                         {11, 0, "01narshadda.jkl", 20, kNone},
                                         {20, 0, "02narshadda.jkl", 21, kNone},
                                         {21, 1, "38a.smk", 22, kNone},
                                         {22, 2, "38a.smk", 30, 60},
                                         {30, 0, "16aescapeship.jkl", 40, 31},
                                         {31, 1, "41da.smk", 30, kNone},
                                         {40, 0, "21ajerec.jkl", 41, 40},
                                         {41, 1, "52-53a.smk", kNone, kNone},
                                         {60, 0, "16bescapeship.jkl", 70, 61},
                                         {61, 1, "41da.smk", 60, kNone},
                                         {70, 0, "21bjerec.jkl", 71, 70},
                                         {71, 1, "57a.smk", kNone, kNone}}};
    return kJediKnight;
}

// A game's memory as its program has it, its own set judged on it.
class Game {
public:
    explicit Game(const Program &program = mysteries()) : progress(cpu, program.name), _program(program) {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("sith", program.gameId, set))
            test::fail(err.message);
        _session = std::make_unique<achievements::Session>(
            std::string("sith/") + program.gameId, std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
        cpu.write32(program.episode, 1);
        cpu.write32(program.episode + 12, kSteps);
        setSteps(program.steps);
        cpu.write32(program.difficulty, 1); // medium
        show(kMainMenu);
    }

    void setSteps(const std::vector<Step> &steps) {
        cpu.write32(_program.episode + 4, uint32_t(steps.size()));
        for (uint32_t i = 0; i < steps.size(); ++i) {
            const uint32_t at = kSteps + i * 0x40;
            cpu.write32(at, steps[i].number);
            cpu.write32(at + 12, steps[i].kind);
            for (size_t c = 0; c <= std::strlen(steps[i].file); ++c)
                cpu.write8(at + 16 + uint32_t(c), uint8_t(steps[i].file[c]));
            cpu.write32(at + 0x38, steps[i].next);
            cpu.write32(at + 0x3c, steps[i].other);
        }
    }
    void show(Screen screen) {
        cpu.write32(_program.state, screen);
        judge();
    }
    void has(uint32_t bin, float count) {
        uint32_t bits = 0;
        std::memcpy(&bits, &count, sizeof bits);
        cpu.write32(_program.inventory + bin * 24, bits);
        judge();
    }
    // To the step of that number, as the program goes from one to the next.
    void goTo(uint32_t number, Screen screen) {
        for (uint32_t i = 0; i < _program.steps.size(); ++i)
            if (_program.steps[i].number == number)
                cpu.write32(_program.episode + 8, i);
        cpu.write32(_program.levelRunning, 0);
        show(screen);
    }
    // A level loaded and ready to play.
    void startStep(uint32_t number, float secrets) {
        goTo(number, kPlay);
        has(70, 0);
        has(71, secrets);
        for (uint32_t goal = 0; goal < 5; ++goal)
            has(100 + goal, 1); // shown, not done
        cpu.write32(_program.levelRunning, 1);
        judge();
    }
    void start(int level, float secrets) { startStep(uint32_t(level) * 10, secrets); }
    void finish() {
        cpu.write32(_program.episode + 8, cpu.read32(_program.episode + 8) + 1);
        show(kCutScene);
        cpu.write32(_program.levelRunning, 0);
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
    EpisodeProgress progress;
    std::set<std::string> earned;

private:
    static constexpr uint32_t kSteps = 0xa00000;

    const Program &_program;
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
    game.setSteps({{10, 0, "mylevel.jkl", kNone, kNone}});
    CHECK(nothingKnown(game.progress));
    game.setSteps(mysteries().steps);
    CHECK(game.fact("level") == 6);
    game.cpu.write32(0x8d4d28, 1);
    CHECK(nothingKnown(game.progress));
    // Of the second player's, whose number this is, nothing is held yet.
    game.cpu.write32(0x8d4d28, 0);
    game.cpu.write32(0x8d40a0, 1);
    CHECK(game.fact("powers") == 0);

    CHECK(nothingKnown(EpisodeProgress(game.cpu, "OTHER.EXE")));
}

// The two sides, and what else is Jedi Knight's own.
void testSides() {
    Game game(jediKnight());
    CHECK(nothingKnown(game.progress));
    game.goTo(10, kCutScene);
    CHECK(game.fact("levels-done") == 0 && game.fact("side") == 0 && !game.progress.fact("level"));
    game.startStep(20, 3);
    CHECK(game.fact("level") == 2 && game.fact("levels-done") == 1 && game.fact("side") == 0);
    game.goTo(22, kSide);
    CHECK(game.fact("levels-done") == 2 && game.fact("side") == 0);
    for (const bool dark : {false, true}) {
        const uint32_t from = dark ? 60 : 30;
        const int64_t side = dark ? 2 : 1;
        game.startStep(from, 1);
        CHECK(game.fact("side") == side && game.fact("level") == 3 && game.fact("levels-done") == 2);
        game.goTo(from + 1, kCutScene); // lost
        CHECK(!game.progress.fact("levels-done") && !game.progress.fact("side"));
        game.startStep(from + 10, 0);
        CHECK(game.fact("side") == side && game.fact("level") == 4);
        game.goTo(from + 11, kCutScene);
        CHECK(game.fact("side") == side && game.fact("levels-done") == 4);
    }

    game.startStep(11, 6);
    game.has(33, 1); // Destruction
    game.has(29, 4); // Protection, which no star is spent on
    CHECK(game.fact("powers") == 1 && game.fact("mastered") == 0 && game.fact("pure-power") == 1);
    game.has(29, 0);
    game.has(34, 4); // Deadly Sight
    CHECK(game.fact("pure-power") == 1);
    game.has(34, 0);
    CHECK(game.fact("pure-power") == 0);
    game.has(9, 1);
    game.has(10, 1); // the lightsaber
    CHECK(game.fact("guns") == 1);
    game.has(104, 3);
    CHECK(game.fact("goal-4") == 0 && game.fact("goal-5") == 1);
}

// Jedi Knight's own episode, by its shape: the choice after 14 levels, and 7 on each side.
Program wholeJediKnight() {
    Program program = jediKnight();
    program.steps.clear();
    for (uint32_t level = 1; level <= 28; ++level) {
        const uint32_t number = level * 10;
        const bool last = level == 21 || level == 28;
        program.steps.push_back({number, 0, level == 1 ? "01narshadda.jkl" : "a.jkl", number + 1, number + 2});
        program.steps.push_back({number + 1, 1, "a.smk", last ? kNone : level == 14 ? number + 3 : number + 10, kNone});
        program.steps.push_back({number + 2, 1, "41da.smk", number, kNone});
        if (level == 14)
            program.steps.push_back({number + 3, 2, "a.smk", 150, 220});
    }
    return program;
}

void testJediKnightEarned() {
    constexpr int kSecrets[21] = {6, 8, 8, 6, 6, 1, 0, 5, 10, 6, 0, 4, 7, 0, 1, 0, 6, 7, 8, 0, 0};
    const Program program = wholeJediKnight();
    Ids earned;
    for (const bool dark : {false, true}) {
        Game game(program);
        game.cpu.write32(program.difficulty, dark ? 1 : 2);
        for (int level = 1; level <= 21; ++level) {
            const uint32_t number = uint32_t(dark && level > 14 ? level + 7 : level) * 10;
            const float secrets = float(kSecrets[level - 1]);
            const auto before = game.earned.size();
            game.startStep(number, secrets);
            game.goTo(number + 2, kCutScene); // lost once
            game.startStep(number, secrets);
            CHECK(game.earned.size() == before);
            game.has(70, secrets);
            CHECK(game.earned.size() == before + (secrets > 0));
            if (dark && level == 3)
                game.has(72, 1);
            game.goTo(number + 1, kCutScene);
            if (level == 14)
                game.goTo(number + 3, kSide);
        }
        CHECK(game.earned.contains(dark ? "dark-side" : "light-side"));
        CHECK(!game.earned.contains(dark ? "light-side" : "dark-side"));
        CHECK(game.earned.contains("clean-hands") == !dark && game.earned.contains("hard") == !dark);
        earned.merge(game.earned);
    }
    Game game(program);
    game.start(1, 6);
    for (const uint32_t gun : {2u, 3u, 5u, 6u, 7u, 9u}) {
        CHECK(!game.earned.contains("armed"));
        game.has(gun, 1);
    }
    game.show(kPowers);
    for (uint32_t power = 21; power < 29; ++power) {
        CHECK(!game.earned.contains("many-powers"));
        game.has(power, 4);
    }
    CHECK(!game.earned.contains("pure-power"));
    game.has(29, 4);
    earned.merge(game.earned);
    achievements::AchievementSet set;
    CHECK(!builtInAchievements("sith", "jk", set));
    for (const achievements::Achievement &achievement : set.achievements)
        if (!earned.contains(achievement.id))
            test::fail(achievement.id + " wasn't earned");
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

// Where each program tests what looking a cheat up found, how far on the jump past the cheat goes, what restores a saved
// game, and the calls of it.
struct Places {
    const char *program;
    uint32_t cheatFound;
    uint8_t past;
    uint32_t restore;
    std::vector<uint32_t> calls;
};
const std::vector<Places> kPlaces = {
    {"JK.EXE", 0x41fdec, 0x24, 0x4dab70, {0x4da75b, 0x4da9dd, 0x4dab47}},
    {"JKM.EXE", 0x4232a7, 0x25, 0x529ee0, {0x529a0b, 0x529d4d, 0x529eb7}},
};

void testCheats() {
    for (const Places &at : kPlaces) {
        x86::Cpu cpu(16u << 20);
        CHECK(leaveOutCheats(cpu, at.program));
        put(cpu, at.cheatFound, {0x85, 0xf6, 0x74, at.past}); // TEST ESI, ESI; JE
        CHECK(leaveOutCheats(cpu, "OTHER.EXE"));
        CHECK(cpu.read8(at.cheatFound + 2) == 0x74);
        CHECK(!leaveOutCheats(cpu, fs::toLower(at.program)));
        CHECK(cpu.read8(at.cheatFound + 2) == 0xeb && cpu.read8(at.cheatFound + 3) == at.past); // JMP
    }
}

void testLoading() {
    for (const Places &at : kPlaces) {
        x86::Cpu cpu(16u << 20);
        x86::Win32Process process(cpu, at.program, true, true);
        std::vector<bool> told;
        const auto loading = [&told](bool starts) { told.push_back(starts); };
        CHECK(watchLoading(cpu, process, at.program, loading));

        // What restores a saved game, MOV EAX, [ESP+4]; RET, and a caller of it: PUSH 42; CALL; ADD ESP, 4; RET.
        put(cpu, at.restore, {0x8b, 0x44, 0x24, 0x04, 0xc3});
        for (const uint32_t call : at.calls) {
            CHECK(watchLoading(cpu, process, at.program, loading)); // not every call is there yet
            put(cpu, call - 2, {0x6a, 42, 0xe8, 0, 0, 0, 0, 0x83, 0xc4, 0x04, 0xc3});
            cpu.write32(call + 1, at.restore - (call + 5));
        }
        CHECK(!watchLoading(cpu, process, at.program, loading));
        for (const uint32_t call : at.calls) {
            told.clear();
            uint32_t result = 0;
            CHECK(!cpu.call(call - 2, {}, result));
            CHECK(result == 42);
            CHECK((told == std::vector<bool>{true, false}));
        }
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

static const test::Suite
    kSuite("sith.unit.achievements",
           {
               {"facts", [](const std::filesystem::path &) { testFacts(); }},
               {"the light and the dark side", [](const std::filesystem::path &) { testSides(); }},
               {"achievements earned", [](const std::filesystem::path &) { testEarned(); }},
               {"Jedi Knight's achievements earned", [](const std::filesystem::path &) { testJediKnightEarned(); }},
               {"the cheats", [](const std::filesystem::path &) { testCheats(); }},
               {"a saved game loaded", [](const std::filesystem::path &) { testLoading(); }},
               {"fair play", testFairPlay},
               {"players in the game's own folder", testEarlierPlayers},
           });
