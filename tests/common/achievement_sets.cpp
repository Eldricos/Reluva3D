// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/headless_system.h"
#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "gui/launcher_parts.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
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

// Plays the testbed: its tone at the first poll, its cursor at the third.
class TestbedPlayer : public HeadlessSystem {
public:
    explicit TestbedPlayer(uint64_t endMillis) : _endMillis(endMillis) {}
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
        event.key = _polls == 2 ? key::kSpace : _polls == 4 ? uint32_t('c') : uint32_t('x');
        return true;
    }

private:
    uint64_t _endMillis;
    int _polls = 0;
    bool _sent = false;
};

GameTarget testbedTarget(const std::filesystem::path &tmp) {
    GameTarget target;
    target.target = target.engineId = target.gameId = "testbed";
    target.savePath = tmp;
    return target;
}

void testTestbed(const std::filesystem::path &tmp) {
    achievements::UnlockStore unlocks;
    CHECK(!unlocks.load(achievementsPath(tmp)));
    TestbedPlayer system(12000);
    GameTarget target = testbedTarget(tmp);
    const auto session = startAchievements(system, target, unlocks);
    CHECK(session && session->play() == Play::kCasual);
    target.achievements = session.get();
    CHECK(!findEngine("testbed")->create(system, target)->run());
    CHECK(
        (system.messages() ==
         std::vector<std::string>{
             "Achievement Unlocked\nFirst Note (5 points)\nTurn on the test tone\nEarned in casual play",
             "Achievement Unlocked\nNew Pointer (5 points)\nSwitch to the testbed's own cursor\nEarned in casual play",
             "Achievement Unlocked\nAll Together (10 points)\nHave the test tone and the testbed's cursor on at the "
             "same time, ten seconds or more into the run\nEarned in casual play"}));

    achievements::UnlockStore read;
    CHECK(!read.load(achievementsPath(tmp)));
    CHECK(read.earned("testbed/testbed", "first-note", Play::kCasual));
    CHECK(!read.earned("testbed/testbed", "first-note", Play::kFair));
    CHECK(!read.earned("testbed/testbed", "patience", Play::kCasual));

    TestbedPlayer again(1000);
    const auto second = startAchievements(again, target, read);
    target.achievements = second.get();
    CHECK(!findEngine("testbed")->create(again, target)->run());
    CHECK(again.messages().empty()); // told once
}

void testUnsaved(const std::filesystem::path &tmp) {
    std::ofstream(tmp / "data") << "in the way";
    achievements::UnlockStore unlocks;
    unlocks.load(achievementsPath(tmp / "data"));
    HeadlessSystem system;
    const auto session = startAchievements(system, testbedTarget(tmp), unlocks);
    session->tick([](const std::string &) { return std::optional<int64_t>(0); });
    session->tick([](const std::string &name) { return std::optional<int64_t>(name == "tone"); });
    CHECK(system.messages().size() == 1 && system.messages()[0].ends_with("\nIt couldn't be saved yet"));
}

void testNone(const std::filesystem::path &tmp) {
    achievements::UnlockStore unlocks;
    HeadlessSystem system;
    GameTarget target = testbedTarget(tmp);
    target.gameId = "missing";
    CHECK(!startAchievements(system, target, unlocks));
    target.engineId = "missing";
    CHECK(!startAchievements(system, target, unlocks));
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
                                                          {"an unlock that isn't saved", testUnsaved},
                                                          {"a game without any", testNone},
                                                          {"the launcher's list", testRows}});
} // namespace
