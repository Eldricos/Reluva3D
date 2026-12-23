// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/headless_system.h"
#include "engines/achievement_run.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "gui/launcher_parts.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace {
using namespace reluva;
using achievements::Play;

// Each set can be read, and is for a game that gives every fact it uses;
// and each game that gives facts has a set.
void testSets(const std::filesystem::path &) {
    const auto games = gamesWithAchievements();
    CHECK(!games.empty());
    for (const auto &[engineId, gameId] : games) {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements(engineId, gameId, set))
            test::fail(engineId + "/" + gameId + ": " + err.message);
        CHECK(!set.achievements.empty());
        const MetaEngine *engine = findEngine(engineId);
        if (!engine)
            continue; // not in this build
        const auto known = engine->gameplayCapabilities(gameId).achievementFacts;
        for (const std::string &fact : set.facts)
            if (std::find(known.begin(), known.end(), fact) == known.end())
                test::fail(engineId + "/" + gameId + " doesn't give " + fact);
    }
    achievements::AchievementSet none;
    CHECK(builtInAchievements("testbed", "missing", none));
}

// Plays the testbed: its tone at the second key, its cursor at the fourth,
// and its cheat at the sixth if asked.
class TestbedPlayer : public HeadlessSystem {
public:
    explicit TestbedPlayer(uint64_t endMillis, bool cheat = false) : _endMillis(endMillis), _cheat(cheat) {}
    bool pollEvent(Event &event) override {
        event = Event{};
        if (getMillis() >= _endMillis) {
            event.type = EventType::kQuit;
            return true;
        }
        _sent = !_sent;
        if (!_sent)
            return false;
        ++_polls;
        event.type = EventType::kKeyDown;
        event.key = _polls == 2             ? key::kSpace
                    : _polls == 4           ? uint32_t('c')
                    : _polls == 6 && _cheat ? uint32_t('k')
                                            : uint32_t('x');
        return true;
    }

private:
    uint64_t _endMillis;
    bool _cheat;
    int _polls = 0;
    bool _sent = false;
};

GameTarget testbedTarget(bool fair) {
    GameTarget target;
    target.target = target.engineId = target.gameId = "testbed";
    if (fair)
        target.settings[kFairPlaySetting] = "1";
    return target;
}

std::unique_ptr<AchievementRun> startRun(System &system, GameTarget &target, const std::filesystem::path &tmp) {
    std::unique_ptr<AchievementRun> run;
    CHECK(!AchievementRun::start(system, target, tmp, {}, run));
    return run;
}

const std::string kCasualStart = "Casual Play\nAchievements are earned as casual ones.";
const std::string kFairStart = "Fair Play\nCheating ends it. Its saves are kept apart.";

void testTestbed(const std::filesystem::path &tmp) {
    {
        TestbedPlayer system(12000);
        GameTarget target = testbedTarget(false);
        const auto run = startRun(system, target, tmp);
        CHECK(target.achievements && target.achievements->play() == Play::kCasual);
        CHECK(target.savePath == tmp / "games" / "testbed" && !std::filesystem::exists(target.savePath));
        CHECK(!findEngine("testbed")->create(system, target)->run());
        CHECK(run->finish().empty());
        CHECK((
            system.messages() ==
            std::vector<std::string>{
                kCasualStart,
                "Achievement Unlocked\nFirst Note (5 points)\nTurn on the test tone\nEarned in casual play",
                "Achievement Unlocked\nNew Pointer (5 points)\nSwitch to the testbed's own cursor\nEarned in casual play",
                "Achievement Unlocked\nAll Together (10 points)\nHave the test tone and the testbed's cursor on at the "
                "same time, ten seconds or more into the run\nEarned in casual play"}));
    }
    achievements::UnlockStore read;
    CHECK(!read.load(achievementsPath(tmp)));
    CHECK(read.earned("testbed/testbed", "first-note", Play::kCasual));
    CHECK(!read.earned("testbed/testbed", "first-note", Play::kFair));
    CHECK(!read.earned("testbed/testbed", "patience", Play::kCasual));

    TestbedPlayer again(1000);
    GameTarget target = testbedTarget(false);
    const auto run = startRun(again, target, tmp);
    CHECK(!findEngine("testbed")->create(again, target)->run());
    CHECK(again.messages() == std::vector<std::string>{kCasualStart}); // told once
}

// Earned fairly up to the cheat, casually after it.
void testCheating(const std::filesystem::path &tmp) {
    TestbedPlayer system(12000, true);
    GameTarget target = testbedTarget(true);
    const auto run = startRun(system, target, tmp);
    CHECK(target.achievements && target.achievements->play() == Play::kFair);
    CHECK(target.savePath == tmp / "games" / "testbed" / "fair-play" / "saves");
    std::ofstream(target.savePath / "slot") << "fair";
    CHECK(!findEngine("testbed")->create(system, target)->run());
    std::ofstream(target.savePath / "slot") << "after cheating";
    const std::string saved = run->finish();
    CHECK(saved.find("from-fair-play-") != std::string::npos);
    CHECK(run->finish().empty());
    CHECK(std::filesystem::file_size(target.savePath / "slot") == 4);

    const auto &messages = system.messages();
    CHECK(messages.size() == 5 && messages[0] == kFairStart);
    CHECK(messages[1].ends_with("\nEarned in fair play") && messages[2].ends_with("\nEarned in fair play"));
    CHECK(messages[3] == "Casual Play\nThe testbed's cheat key was pressed.\nFair play has ended. What you save from "
                         "now on is kept apart from your fair saves.");
    CHECK(messages[4].ends_with("\nEarned in casual play"));
    achievements::UnlockStore read;
    CHECK(!read.load(achievementsPath(tmp)));
    CHECK(read.earned("testbed/testbed", "new-pointer", Play::kFair));
    CHECK(!read.earned("testbed/testbed", "all-together", Play::kFair));
    CHECK(read.earned("testbed/testbed", "all-together", Play::kCasual));
}

void testRefusals(const std::filesystem::path &tmp) {
    FairPlayProgram program;
    program.developerFeatures = true;
    program.variables = {"RELUVA_CLIPS_ALWAYS", "RELUVA_NO_JIT"};
    GameTarget target = testbedTarget(true);
    CHECK((fairPlayProblems(target, program) ==
           std::vector<std::string>{"This build of Reluva has developer features in it.",
                                    "The environment variable RELUVA_CLIPS_ALWAYS is set."}));
    HeadlessSystem system;
    std::unique_ptr<AchievementRun> run;
    const Error refused = AchievementRun::start(system, target, tmp, program, run);
    CHECK(refused && !run && system.messages().empty());
    CHECK(refused.message.find("developer features") != std::string::npos &&
          refused.message.find("RELUVA_CLIPS_ALWAYS") != std::string::npos);
    CHECK(!std::filesystem::exists(tmp / "games"));
    CHECK(fairPlayProblems(target, {}).empty());

    // Casually, the same program is no bar.
    GameTarget casual = testbedTarget(false);
    CHECK(!AchievementRun::start(system, casual, tmp, program, run) && run);

    // An engine that says nothing of a game's cheats can't have it played fairly.
    class Unreviewed : public MetaEngine {
        const char *id() const override { return "unreviewed"; }
        const char *name() const override { return "Unreviewed"; }
        std::vector<DetectedGame> detect(const std::filesystem::path &) const override { return {}; }
        std::unique_ptr<Engine> create(System &, const GameTarget &) const override { return nullptr; }
    };
    const Unreviewed engine;
    const MetaEngine &meta = engine;
    CHECK(meta.fairPlayProblems(target).size() == 1);
}

void testUnsaved(const std::filesystem::path &tmp) {
    std::ofstream(tmp / "data") << "in the way";
    HeadlessSystem system;
    GameTarget target = testbedTarget(false);
    const auto run = startRun(system, target, tmp / "data");
    target.achievements->tick([](const std::string &) { return std::optional<int64_t>(0); });
    target.achievements->tick([](const std::string &name) { return std::optional<int64_t>(name == "tone"); });
    CHECK(system.messages().size() == 2 && system.messages()[1].ends_with("\nIt couldn't be saved yet"));
    // Nowhere for its saves: fair play doesn't start.
    GameTarget fair = testbedTarget(true);
    std::unique_ptr<AchievementRun> none;
    CHECK(AchievementRun::start(system, fair, tmp / "data", {}, none));
    CHECK(!none);
}

void testNone(const std::filesystem::path &tmp) {
    HeadlessSystem system;
    GameTarget target = testbedTarget(true);
    target.engineId = "missing"; // wanting fair play changes nothing for a game without achievements
    const auto run = startRun(system, target, tmp);
    CHECK(run && !target.achievements && system.messages().empty());
    CHECK(target.savePath == tmp / "games" / "testbed");
}

void testRows(const std::filesystem::path &tmp) {
    using namespace launcher_parts;
    const std::string game = achievementsName("testbed", "testbed");
    achievements::AchievementSet set;
    CHECK(!builtInAchievements("testbed", "testbed", set));
    achievements::UnlockStore store;
    CHECK(!store.load(achievementsPath(tmp)));
    auto rows = achievementRows(set, store, game);
    CHECK(rows.size() == 4 && rows[0].title == "First Note" && rows[0].status == "Locked" && !rows[0].earned);
    CHECK(rows[3].title == "Patience" && rows[3].description == "Hidden until it's unlocked.");
    CHECK(achievementTotals(rows) == "0 of 4 unlocked, 0 of 21 points");

    CHECK(!store.add(game, "first-note", Play::kCasual, 1000000));
    CHECK(!store.add(game, "new-pointer", Play::kCasual, 1000000));
    CHECK(!store.add(game, "new-pointer", Play::kFair, 2000000));
    CHECK(!store.add(game, "patience", Play::kCasual, 0)); // when isn't known
    rows = achievementRows(set, store, game);
    CHECK(rows[0].status == "Unlocked " + playedDate(1000000) + " in casual play");
    CHECK(rows[1].status == "Unlocked " + playedDate(2000000) + " in fair play");
    CHECK(rows[3].status == "Unlocked in casual play" && rows[3].description == "Watch the colours for a minute");
    CHECK(achievementTotals(rows) == "3 of 4 unlocked, 11 of 21 points");
}

const test::Suite kSuite("common.unit.achievement_sets", {{"sets built in", testSets},
                                                          {"the testbed's", testTestbed},
                                                          {"cheating", testCheating},
                                                          {"refusals", testRefusals},
                                                          {"an unlock that isn't saved", testUnsaved},
                                                          {"a game without any", testNone},
                                                          {"the launcher's list", testRows}});
} // namespace
