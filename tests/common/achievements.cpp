// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/achievements.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace {
using namespace reluva;
using namespace reluva::achievements;

constexpr const char *kGame = "test/racer";

constexpr const char *kSet = R"(# A made-up racing game's.
[first-win]
title=First Win
description=Win a race
points=5
when=race.finished becomes 1 and race.place = 1

[rich]
title=Rich
description=Have 1000 or more
points=10
hidden=1
when=money reaches 1000
)";

AchievementSet readSet() {
    AchievementSet set;
    const Error err = parseSet(kSet, set);
    CHECK(!err);
    return set;
}

// A game whose facts the test sets, and what its session has told the player.
struct FakeGame {
    std::map<std::string, int64_t> facts;
    std::vector<Event> events;
    int64_t time = 100;
    Session session;

    FakeGame(UnlockStore &store, Play play)
        : session(
              kGame, readSet(), play, store,
              [this](const std::string &name) {
                  const auto fact = facts.find(name);
                  return fact == facts.end() ? std::nullopt : std::optional(fact->second);
              },
              [this](const Event &event) { events.push_back(event); }, [this] { return time; }) {}

    void tick(const std::map<std::string, int64_t> &now) {
        facts = now;
        session.tick();
    }
    bool unlocked(size_t event, const std::string &id, Play play) const {
        return event < events.size() && events[event].kind == Event::Kind::kUnlocked &&
               events[event].achievement->id == id && events[event].play == play && !events[event].saved;
    }
};

void testParse() {
    const AchievementSet set = readSet();
    CHECK(set.achievements.size() == 2);
    CHECK((set.facts == std::vector<std::string>{"race.finished", "race.place", "money"}));
    CHECK(set.achievements[0].id == "first-win" && set.achievements[0].title == "First Win");
    CHECK(set.achievements[0].points == 5 && !set.achievements[0].hidden);
    CHECK(set.achievements[0].when.size() == 2 && set.achievements[0].when[1].fact == 1);
    CHECK(set.achievements[1].hidden && set.achievements[1].when[0].test == Test::kReaches);
    CHECK(set.achievements[1].when[0].number == 1000);

    AchievementSet none;
    CHECK(!parseSet("", none) && none.achievements.empty());
    std::string windows = kSet;
    for (size_t at = 0; (at = windows.find('\n', at)) != std::string::npos; at += 2)
        windows.insert(at, "\r");
    CHECK(!parseSet(windows, none) && none.achievements.size() == 2);
    CHECK(none.achievements[0].title == "First Win");
}

void testParseErrors() {
    const std::string start = "[a]\ntitle=A\ndescription=A\npoints=1\n";
    const auto rejects = [](const std::string &text, const std::string &expected) {
        AchievementSet set = readSet();
        const Error err = parseSet(text, set);
        const bool ok = err && err.message.find(expected) != std::string::npos && set.achievements.size() == 2;
        if (!ok)
            test::fail("expected \"" + expected + "\", got \"" + err.message + "\"");
    };
    rejects("title=A\n", "Line 1");
    rejects("[A]\n", "Line 1");
    rejects("[]\n", "Line 1");
    rejects("[a\n", "Line 1");
    rejects(start, "Line 1: a has no when");
    rejects("[a]\n[b]\n", "Line 1: a has no title");
    rejects(start + "when=x becomes 1\n[a]\n", "Line 6: there are two");
    rejects(start + "title=B\n", "Line 5: title is given twice");
    rejects(start + "colour=1\n", "no key \"colour\"");
    rejects(start + "hidden=yes\n", "hidden is 0 or 1");
    rejects("[a]\npoints=-1\n", "points are");
    rejects("[a]\npoints=5x\n", "points are");
    rejects("[a]\ntitle=\n", "title is empty");
    rejects(start + "when=x becomes\n", "a condition is");
    rejects(start + "when=x equals 1\n", "isn't a test");
    rejects(start + "when=x becomes one\n", "isn't a whole number");
    rejects(start + "when=x becomes 99999999999999999999\n", "isn't a whole number");
    rejects(start + "when=X becomes 1\n", "isn't a fact's name");
    rejects(start + "when=x becomes 1 or y = 1\n", "joined by \"and\"");
    rejects(start + "when=x becomes 1 and\n", "joined by \"and\"");
    rejects(start + "when=x = 1\n", "has to be a \"becomes\"");
}

void testComparisons() {
    struct Row {
        const char *test;
        bool below; // whether it holds with the fact at 4, 5 and 6, against 5
        bool equal;
        bool above;
    };
    for (const Row &row : {Row{"=", false, true, false}, Row{"!=", true, false, true}, Row{"<", true, false, false},
                           Row{"<=", true, true, false}, Row{">", false, false, true}, Row{">=", false, true, true}}) {
        const auto earns = [&](int64_t value) {
            AchievementSet set;
            CHECK(!parseSet("[a]\ntitle=A\ndescription=A\npoints=1\nwhen=go becomes 1 and x " + std::string(row.test) +
                                " 5\n",
                            set));
            UnlockStore store;
            int64_t go = 0;
            int count = 0;
            Session session(
                kGame, set, Play::kFair, store,
                [&](const std::string &name) { return std::optional(name == "go" ? go : value); },
                [&](const Event &) { ++count; }, [] { return int64_t(1); });
            session.tick();
            go = 1;
            session.tick();
            return count == 1;
        };
        CHECK(earns(4) == row.below && earns(5) == row.equal && earns(6) == row.above);
    }
}

void testEarning(const std::filesystem::path &tmp) {
    UnlockStore store;
    CHECK(!store.load(tmp / "achievements.ini"));
    FakeGame game(store, Play::kFair);
    game.tick({{"race.finished", 0}, {"race.place", 1}, {"money", 999}});
    CHECK(game.events.empty());
    game.tick({{"race.finished", 1}, {"race.place", 2}, {"money", 999}});
    CHECK(game.events.empty()); // finished, but second
    game.tick({{"race.finished", 1}, {"race.place", 1}, {"money", 1500}});
    CHECK(game.events.size() == 1 && game.unlocked(0, "rich", Play::kFair)); // past 1000 counts as reaching it
    game.tick({{"race.finished", 0}, {"race.place", 1}, {"money", 0}});
    game.time = 200;
    game.tick({{"race.finished", 1}, {"race.place", 1}, {"money", 2000}});
    CHECK(game.events.size() == 2 && game.unlocked(1, "first-win", Play::kFair)); // rich isn't earned again
    CHECK(store.earned(kGame, "rich", Play::kFair) == 100);
    CHECK(store.earned(kGame, "first-win", Play::kFair) == 200);
    CHECK(!store.earned(kGame, "rich", Play::kCasual) && !store.earned("test/other", "rich", Play::kFair));
}

// What a loaded save brings isn't the player's doing.
void testStartingState(const std::filesystem::path &tmp) {
    UnlockStore store;
    CHECK(!store.load(tmp / "achievements.ini"));
    FakeGame game(store, Play::kFair);
    game.tick({{"money", 5000}}); // there from the first tick
    CHECK(game.events.empty());
    game.tick({{"money", 10}});
    game.session.interrupt();
    game.tick({{"money", 5000}}); // a save loaded
    CHECK(game.events.empty());
    game.tick({{"money", 10}});
    game.tick({});
    game.tick({{"money", 5000}}); // no value in between, as in the menus
    CHECK(game.events.empty());
    game.tick({{"money", 10}});
    game.tick({{"money", 1000}});
    CHECK(game.events.size() == 1 && game.unlocked(0, "rich", Play::kFair));
}

void testFairPlay(const std::filesystem::path &tmp) {
    UnlockStore store;
    CHECK(!store.load(tmp / "achievements.ini"));
    {
        FakeGame game(store, Play::kFair);
        game.tick({{"money", 0}});
        game.session.becomeCasual("A cheat was used.");
        game.session.becomeCasual("Another was.");
        CHECK(game.session.play() == Play::kCasual);
        CHECK(game.events.size() == 1 && game.events[0].kind == Event::Kind::kBecameCasual &&
              game.events[0].reason == "A cheat was used.");
        game.tick({{"money", 1000}});
        CHECK(game.events.size() == 2 && game.unlocked(1, "rich", Play::kCasual));
    }
    CHECK(!store.earned(kGame, "rich", Play::kFair));
    {
        FakeGame game(store, Play::kCasual);
        game.tick({{"money", 0}});
        game.tick({{"money", 1000}});
        game.session.becomeCasual("A cheat was used.");
        CHECK(game.events.empty()); // earned casually already, and never fair
    }
    {
        FakeGame game(store, Play::kFair);
        game.tick({{"money", 0}});
        game.tick({{"money", 1000}});
        CHECK(game.events.size() == 1 && game.unlocked(0, "rich", Play::kFair)); // the fair one is still to earn
    }
    CHECK(store.earned(kGame, "rich", Play::kFair) && store.earned(kGame, "rich", Play::kCasual));
    FakeGame game(store, Play::kCasual);
    game.tick({{"race.finished", 0}, {"race.place", 1}});
    game.tick({{"race.finished", 1}, {"race.place", 1}});
    CHECK(game.events.size() == 1 && game.unlocked(0, "first-win", Play::kCasual));
}

void testStore(const std::filesystem::path &tmp) {
    const auto path = tmp / "achievements.ini";
    UnlockStore first;
    UnlockStore second;
    CHECK(!first.load(path) && !second.load(path));
    CHECK(!first.add(kGame, "a", Play::kFair, 10));
    CHECK(!first.add(kGame, "a", Play::kFair, 20));    // the first time is kept
    CHECK(!second.add(kGame, "b", Play::kCasual, 30)); // a second copy of Reluva, started before
    CHECK(second.earned(kGame, "a", Play::kFair) == 10);
    CHECK(!second.add(kGame, "a", Play::kFair, 40));
    UnlockStore read;
    CHECK(!read.load(path));
    CHECK(read.earned(kGame, "a", Play::kFair) == 10 && read.earned(kGame, "b", Play::kCasual) == 30);

    std::ofstream(path, std::ios::trunc) << "[" << kGame << "]\na.fair=soon\n";
    CHECK(!read.load(path) && read.earned(kGame, "a", Play::kFair) == 0);
}

void testStoreFailure(const std::filesystem::path &tmp) {
    // A file where the store's folder should be: nothing can be saved.
    const auto folder = tmp / "data";
    std::ofstream(folder) << "in the way";
    UnlockStore store;
    store.load(folder / "achievements.ini");
    CHECK(store.add(kGame, "a", Play::kFair, 10));
    CHECK(store.earned(kGame, "a", Play::kFair) == 10);
    CHECK(store.save());

    UnlockStore blocked;
    const auto later = tmp / "later";
    CHECK(!blocked.load(later / "achievements.ini"));
    CHECK(blocked.add(kGame, "a", Play::kFair, 10)); // no such folder yet
    std::filesystem::create_directory(later);
    CHECK(!blocked.add(kGame, "b", Play::kFair, 20));
    UnlockStore read;
    CHECK(!read.load(later / "achievements.ini"));
    CHECK(read.earned(kGame, "a", Play::kFair) == 10 && read.earned(kGame, "b", Play::kFair) == 20);
}

const test::Suite kSuite("common.unit.achievements",
                         {{"a set's text", [](const std::filesystem::path &) { testParse(); }},
                          {"a set's errors", [](const std::filesystem::path &) { testParseErrors(); }},
                          {"comparisons", [](const std::filesystem::path &) { testComparisons(); }},
                          {"earning", testEarning},
                          {"starting state", testStartingState},
                          {"fair play", testFairPlay},
                          {"the store", testStore},
                          {"a store that can't save", testStoreFailure}});
} // namespace
