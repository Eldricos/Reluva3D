// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What achievements are judged by, in mysteries made up in the program's
// memory, the set earned by them, and what fair play refuses.
//
//   reluva-tests scoobydoo.unit.achievements

#include "common/achievements.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "engines/scoobydoo/formats/saves.h"
#include "engines/scoobydoo/host/game_process.h"
#include "engines/scoobydoo/host/mystery_progress.h"
#include "engines/scoobydoo/host/play_files.h"
#include "engines/scoobydoo/host/preferences.h"
#include "engines/scoobydoo/host/progress_watch.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

enum Place : uint32_t {
    kCamp = 12,
    kStall = 19,
    kRugGame = 23,
    kBottleGame = 25,
    kPrizeMachine = 26,
    kFishPuzzle = 29,
    kDoorPuzzle = 32,
    kSphinxRear = 33,
    kComputer = 37,
};

// A mystery laid out as the program has it, the game's own set judged on it.
class Mystery {
public:
    Mystery() {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("scoobydoo", "jinx", set))
            test::fail(err.message);
        _session = std::make_unique<achievements::Session>(
            "scoobydoo/jinx", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) {
                if (event.achievement)
                    earned.insert(event.achievement->id);
            },
            [] { return 1; });
    }

    // A player signed in, whose mystery isn't set up yet.
    void signIn() {
        _session->interrupt();
        progress.signingIn(kStage);
        cpu.write32(kStage + 0x180, kState);
        cpu.write32(kState + 0x20, kFlags);
        cpu.write32(kState + 0x2c, kVariables);
        for (uint32_t i = 0; i < 91; ++i)
            cpu.write8(kFlags + i, 0);
        for (uint32_t i = 0; i < 26; ++i)
            set(i, 0);
        go(5);
    }
    void start(int level, int culprit) {
        signIn();
        set(kSnacks, 1);
        set(kLevel, level);
        set(kCulprit, culprit);
        set(8, 5);
        set(kFinalClue, 8);
        go(kCamp);
    }
    void go(uint32_t place) {
        cpu.write32(kStage + 0x184, place);
        judge();
    }
    void set(uint32_t variable, int value) { cpu.write32(kVariables + variable * 4, uint32_t(value)); }
    void flag(uint32_t number, bool on = true) {
        cpu.write8(kFlags + number, on);
        judge();
    }
    // A puzzle come into, with this many mistakes made in it, and won.
    void win(uint32_t place, Puzzle puzzle, int mistakes, uint32_t variable) {
        go(place);
        for (int i = 0; i < mistakes; ++i)
            progress.mistake(puzzle);
        set(variable, 1);
        judge();
        go(kCamp);
        set(variable, 2);
        judge();
    }
    void judge() {
        progress.update();
        _session->tick([&](const std::string &name) { return progress.fact(name); });
    }
    int64_t fact(const char *name) const { return progress.fact(name).value_or(-1); }

    x86::Cpu cpu{16u << 20};
    MysteryProgress progress{cpu};
    std::set<std::string> earned;

private:
    static constexpr uint32_t kStage = 0x500000;
    static constexpr uint32_t kState = 0x501000;
    static constexpr uint32_t kFlags = 0x502000;
    static constexpr uint32_t kVariables = 0x503000;

    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
};

void testFacts() {
    Mystery mystery;
    for (const std::string &name : MysteryProgress::facts())
        CHECK(!mystery.progress.fact(name));
    // Nor while the level is being chosen, when no suspect named and no culprit look alike.
    mystery.signIn();
    for (const std::string &name : MysteryProgress::facts())
        CHECK(!mystery.progress.fact(name));

    mystery.start(1, 3);
    for (const std::string &name : MysteryProgress::facts())
        CHECK((name == "fruit") != mystery.progress.fact(name).has_value());
    CHECK(!mystery.progress.fact("weather"));
    CHECK(mystery.fact("level") == 1 && mystery.fact("snacks") == 1 && mystery.fact("solved") == 0);
    mystery.flag(kFirstClueFound);
    mystery.flag(kFirstClueFound + 4);
    CHECK(mystery.fact("clues") == 2 && mystery.fact("final-clue") == 0);
    mystery.flag(kFirstClueFound + 5); // the treasure's isn't one of the five
    CHECK(mystery.fact("clues") == 2 && mystery.fact("final-clue") == 1);
    mystery.flag(kFirstSuspectMet + 4);
    CHECK(mystery.fact("suspects") == 1);
    mystery.set(8, 2);
    CHECK(mystery.fact("solved") == 0);
    mystery.set(8, 3);
    CHECK(mystery.fact("solved") == 1);

    // Fruit is what this visit to the stall has added.
    mystery.set(kSnacks, 7);
    mystery.go(kStall);
    CHECK(mystery.fact("fruit") == 0);
    mystery.set(kSnacks, 10);
    CHECK(mystery.fact("fruit") == 3 && mystery.fact("snacks") == 10);
    mystery.go(kCamp);
    CHECK(!mystery.progress.fact("fruit"));

    // Mistakes are of the last time a puzzle was come into.
    mystery.go(kRugGame);
    mystery.progress.mistake(Puzzle::kRugs);
    CHECK(mystery.fact("rugs.mistakes") == 1 && mystery.fact("door.mistakes") == 0);
    mystery.go(kCamp);
    CHECK(mystery.fact("rugs.mistakes") == 1);
    mystery.go(kRugGame);
    CHECK(mystery.fact("rugs.mistakes") == 0);
}

void testEarned() {
    const auto earnedBy = [](auto play) {
        Mystery mystery;
        play(mystery);
        return mystery.earned;
    };
    using Ids = std::set<std::string>;
    // The wrong suspect, and one named as the level is still being chosen.
    CHECK(earnedBy([](Mystery &m) {
              m.start(2, 0);
              m.set(8, 1);
              m.judge();
              m.signIn();
              m.start(0, 0);
          }).empty());
    CHECK((earnedBy([](Mystery &m) {
               m.start(0, 0);
               m.set(8, 0);
               m.judge();
           }) == Ids{"mystery-solved"}));
    CHECK((earnedBy([](Mystery &m) {
               m.start(0, 4);
               m.win(kRugGame, Puzzle::kRugs, 9, 24);
               m.win(kBottleGame, Puzzle::kBottles, 1, 21);
               m.win(kComputer, Puzzle::kComputer, 0, 22);
           }) == Ids{"tall-order"}));
    CHECK((earnedBy([](Mystery &m) {
               m.start(2, 4);
               m.win(kRugGame, Puzzle::kRugs, 8, 24);
           }) == Ids{"pulling-no-wool"}));
    // What a mystery loaded already had isn't earned again.
    CHECK(earnedBy([](Mystery &m) {
              m.signIn();
              m.set(kFinalClue, 8);
              m.cpu.write8(0x502000 + kFirstClueFound, 1);
              m.judge();
          }).empty());

    // The whole set, in one mystery.
    Mystery all;
    all.start(2, 4);
    for (const uint32_t flag : {1, 2, 4, 5, 86, 87})
        all.flag(flag);
    all.flag(kDaphneLost);
    all.flag(kDaphneLost, false);
    all.win(kComputer, Puzzle::kComputer, 0, 22);
    all.win(kRugGame, Puzzle::kRugs, 5, 24);
    all.win(kFishPuzzle, Puzzle::kFish, 0, 23);
    all.win(kBottleGame, Puzzle::kBottles, 0, 21);
    all.go(kDoorPuzzle);
    all.flag(kDoorOpen);
    all.go(kSphinxRear);
    all.go(kPrizeMachine);
    for (uint32_t prize = 80; prize < 84; ++prize)
        all.flag(prize);
    all.go(kStall);
    for (int snacks = 1; snacks <= 25; ++snacks) {
        all.set(kSnacks, snacks);
        all.judge();
    }
    for (uint32_t i = 0; i < 5; ++i) {
        all.flag(kFirstClueFound + i);
        all.flag(kFirstSuspectMet + i);
    }
    all.flag(kFirstClueFound + 5);
    all.set(8, 4);
    all.judge();
    achievements::AchievementSet set;
    CHECK(!builtInAchievements("scoobydoo", "jinx", set));
    for (const achievements::Achievement &achievement : set.achievements)
        if (!all.earned.contains(achievement.id))
            test::fail(achievement.id + " wasn't earned");
}

void put(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void testWatch(const std::filesystem::path &tmp) {
    // A program with nothing where Scooby.exe has its calls.
    GameProcess game(tmp);
    MysteryProgress progress(game.cpu());
    CHECK(watchProgress(game.cpu(), game.process(), progress, [] {}));
}

void testFairPlay(const std::filesystem::path &tmp) {
    GameTarget target;
    target.engineId = "scoobydoo";
    target.gameId = "jinx";
    target.path = tmp / "game";
    target.savePath = tmp / "save";
    put(target.path / "Scooby.exe", "the program");
    put(target.path / "Mummy.mms", "the scripts");
    const auto problems = [&target] { return findEngine("scoobydoo")->fairPlayProblems(target).size(); };
    // Only a release's own files are known, which can't be made up here: the game-files test has the real ones.
    const size_t unknown = problems();
    CHECK(unknown > 0);

    // The save folder's scripts would be read before the game's.
    const auto scripts = [&target] { return playFiles(target.path, target.savePath)[1].digest; };
    const std::string before = scripts();
    put(target.savePath / "mummy.mms", "other scripts");
    CHECK(scripts() != before);
    std::filesystem::remove(target.savePath / "mummy.mms");
    CHECK(scripts() == before);

    target.settings["culprit"] = "SUSPECT_JOSEPH";
    CHECK(problems() == unknown + 1);
    target.settings["starting_scene"] = "SCENE_FINALE";
    CHECK(problems() == unknown + 2);
    target.settings.clear();
    put(target.path / "scooby.INI", "[Preferences]\r\nCulprit=SUSPECT_JOSEPH\r\n");
    CHECK(problems() == unknown + 1);

    // One left in the save folder goes, however it's spelled.
    put(target.savePath / "scooby.ini", "[Preferences]\r\n");
    CHECK(!writePreferences(target.savePath, {{"Culprit", ""}}));
    CHECK(std::filesystem::is_empty(target.savePath));
}

} // namespace

static const test::Suite kSuite("scoobydoo.unit.achievements",
                                {
                                    {"facts", [](const std::filesystem::path &) { testFacts(); }},
                                    {"achievements earned", [](const std::filesystem::path &) { testEarned(); }},
                                    {"a program that isn't known", testWatch},
                                    {"fair play", testFairPlay},
                                });
