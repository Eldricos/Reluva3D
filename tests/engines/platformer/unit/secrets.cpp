// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: secrets made of parts. A collection that works
// its target once every item of its set is taken, and an exit hidden till
// something shows it; kept in a level's state, counted at the level's end,
// and what Check says of them
// (docs/engines/platformer/systems/objects.md#secrets-made-of-parts).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

// A level 40 x 16 with a grass floor whose top is row 12, the player's start at column 3, and an exit at column 36.
Level flatLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 36, 10, {}, 1, 2));
    return level;
}

// flatLevel with three points of the set "gems" on the way, a door of stone at column 20 its collection opens, and
// the collection.
Level gemLevel(std::map<std::string, std::string> counter = {}) {
    Level level = flatLevel();
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kStone);
    level.objects.push_back(object("door", 20, 9, {{"id", "d1"}}, 1, 3));
    for (const int x : {6, 9, 12})
        level.objects.push_back(object("points", x, 11, {{"set", "gems"}}));
    counter["id"] = "gems";
    counter.emplace("target", "d1");
    level.objects.push_back(object("counter", 1, 1, std::move(counter)));
    return level;
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, int skill = kNormal)
        : world(level, "secrets.lvl", builtinTiles(), project, skill, Carried{}) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    void up() {
        Controls in;
        in.up = true;
        world.tick(in);
        world.tick({});
    }
    // Walks right till the player is at column `tx`.
    void walkTo(int tx) {
        Controls in;
        in.right = true;
        for (int i = 0; i < 2000 && world.player().x < tx * kTileUnits + kTileUnits / 2; ++i)
            world.tick(in);
        world.tick({});
    }
    const Actor *find(ActorType type) const {
        for (const Actor &a : world.actors())
            if (a.alive && a.type == type)
                return &a;
        return nullptr;
    }
    bool doorShut() const { return world.level().tile(kFrontPlane, 20, 10) != 0; }
};

// Every item of the set taken, its collection opens the door, once, with its message and a sound; the items taken
// before the last open nothing.
void testOpens() {
    Level level = gemLevel({{"text", "All three!"}});
    Play play(level);
    play.walkTo(10);
    CHECK(play.doorShut() && play.find(ActorType::kCounter)->on);
    std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kSecret) == 0);
    CHECK(play.world.takeMessage().empty());
    play.walkTo(13);
    CHECK(!play.doorShut() && !play.find(ActorType::kCounter)->on);
    sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kSecret) == 1);
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kDoor) == 1);
    CHECK(play.world.takeMessage() == "All three!");
    // Through the door it opened, to the exit.
    play.walkTo(36);
    play.up();
    play.run(60);
    CHECK(play.world.outcome() == Outcome::kExited);

    // An item of no set, or of another, doesn't count; the set is the collection's name.
    Level other = gemLevel();
    other.objects.push_back(object("points", 15, 11, {{"set", "else"}}));
    other.objects.push_back(object("points", 16, 11));
    Play more(other);
    more.walkTo(17);
    CHECK(!more.doorShut());
}

// With Shows Count, each item taken shows how many of the set are, rising from it, above its own points.
void testCount() {
    Play play(gemLevel({{"count", "on"}}));
    std::vector<std::string> seen;
    Controls in;
    in.right = true;
    for (int i = 0; i < 400; ++i) {
        play.world.tick(in);
        for (const Actor &a : play.world.actors())
            if (a.alive && a.type == ActorType::kPopup && !a.text.empty() && a.timer == 40)
                seen.push_back(a.text);
    }
    CHECK((seen == std::vector<std::string>{"1/3", "2/3", "3/3"}));
    // Without it, none.
    Play plain(gemLevel());
    bool words = false;
    for (int i = 0; i < 400; ++i) {
        plain.world.tick(in);
        for (const Actor &a : plain.world.actors())
            words = words || (a.alive && a.type == ActorType::kPopup && !a.text.empty());
    }
    CHECK(!words);
}

// Items left out at the difficulty played don't count; with none of its items there, the collection is done before
// play, quietly: the door open from the start, without a sound or a message.
void testSkill() {
    Level level = gemLevel({{"text", "Done"}});
    for (LevelObject &o : level.objects)
        if (o.type == "points" && o.x == 12)
            o.props["skill"] = "hard";
    Play normal(level);
    normal.walkTo(10);
    CHECK(!normal.doorShut());
    Play hard(level, kHard);
    hard.walkTo(10);
    CHECK(hard.doorShut());

    for (LevelObject &o : level.objects)
        if (o.type == "points")
            o.props["skill"] = "hard";
    Play none(level);
    CHECK(!none.doorShut() && !none.find(ActorType::kCounter)->on);
    CHECK(none.world.takeSounds().empty() && none.world.takeMessage().empty());
}

// A collection set as A Secret counts with the level's secret areas, at its end: found once its items are taken.
void testSecretTally() {
    Play play(gemLevel({{"secret", "on"}}));
    CHECK(play.world.tally().secrets == 1 && play.world.tally().secretsFound == 0);
    play.walkTo(13);
    CHECK(play.world.tally().secretsFound == 1);
    CHECK(play.world.tally().secretBonus == play.world.project().secretBonus);
    // Not a secret, it isn't counted; nor is one done before play.
    CHECK(Play(gemLevel()).world.tally().secrets == 0 && !Play(gemLevel()).world.tally().shown());
    Level empty = gemLevel({{"secret", "on"}});
    std::erase_if(empty.objects, [](const LevelObject &o) { return o.type == "points"; });
    CHECK(Play(empty).world.tally().secrets == 0);
}

// An exit hidden isn't drawn and can't be gone in at, till what's worked shows it: then it's there for good, with a
// sound, even for a timed switch that goes back.
void testHiddenExit() {
    Level level = flatLevel();
    level.objects[1] = object("exit", 3, 10, {{"id", "way"}, {"hidden", "yes"}}, 1, 2);
    level.objects.push_back(object("switch", 3, 11, {{"target", "way"}, {"ticks", "30"}}));
    Play play(level);
    const Actor *exit = play.find(ActorType::kExit);
    CHECK(exit && exit->on && actorFrame(*exit, 0).empty());
    play.world.takeSounds();
    // Up works the switch, the exit being hidden; then the exit, shown.
    play.up();
    CHECK(play.world.outcome() == Outcome::kPlaying && !play.find(ActorType::kExit)->on);
    CHECK(actorFrame(*play.find(ActorType::kExit), 0) == "exit");
    const std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kSecret) == 1);
    play.run(60);
    CHECK(!play.find(ActorType::kExit)->on);
    play.up();
    play.run(60);
    CHECK(play.world.outcome() == Outcome::kExited);

    // Collect all, and the secret way out is there.
    Level all = gemLevel();
    all.objects[1] = object("exit", 15, 10, {{"id", "way"}, {"hidden", "yes"}}, 1, 2);
    for (LevelObject &o : all.objects)
        if (o.type == "counter")
            o.props["target"] = "way";
    Play collect(all);
    collect.walkTo(10);
    CHECK(collect.find(ActorType::kExit)->on);
    collect.walkTo(15);
    CHECK(!collect.find(ActorType::kExit)->on);
    collect.up();
    collect.run(60);
    CHECK(collect.world.outcome() == Outcome::kExited);

    // An exit that isn't hidden is as before: shown from the start, its state as an exit's always was.
    Play plain(flatLevel());
    CHECK(!plain.find(ActorType::kExit)->on && plain.find(ActorType::kExit)->id.empty());
}

// A level saved part way through a collection, and with its exit shown, plays on the same.
void testState() {
    Level level = gemLevel({{"count", "on"}});
    level.objects[1] = object("exit", 15, 10, {{"id", "way"}, {"hidden", "yes"}}, 1, 2);
    level.objects.push_back(object("counter", 2, 1, {{"id", "two"}, {"target", "way"}}));
    level.objects.push_back(object("drop", 5, 11, {{"set", "two"}}));
    level.objects.push_back(object("ammo", 7, 11, {{"set", "two"}}));
    Play play(level);
    play.walkTo(8);
    CHECK(!play.find(ActorType::kExit)->on && play.doorShut());
    Play loaded(level);
    CHECK(loaded.world.loadState(play.world.saveState()));
    CHECK(loaded.world.saveState() == play.world.saveState());
    play.walkTo(13);
    loaded.walkTo(13);
    CHECK(!loaded.doorShut());
    CHECK(loaded.world.saveState() == play.world.saveState());
}

std::vector<std::string> lines(const std::vector<Problem> &problems) {
    std::vector<std::string> out;
    for (const Problem &p : problems)
        out.push_back(p.line());
    return out;
}

bool has(const std::vector<std::string> &found, const std::string &line) {
    return std::find(found.begin(), found.end(), line) != found.end();
}

bool all(const std::string &) {
    return true;
}

// What Check says: a collection without items, or that does nothing; an item whose collection isn't one; a hidden
// exit nothing shows; a plate showing an exit for good. A collection may work any switch's target, an exit among them.
void testCheck() {
    CHECK(lines(checkLevel(gemLevel(), all)).empty());
    Level level = gemLevel();
    level.objects.push_back(object("counter", 2, 1, {{"id", "lonely"}, {"target", "d1"}})); // no items
    level.objects.push_back(object("counter", 3, 1, {{"id", "idle"}}));                     // does nothing
    level.objects.push_back(object("key", 4, 11, {{"set", "idle"}, {"color", "blue"}}));
    level.objects.push_back(object("goal", 5, 11, {{"set", "d1"}}));                          // not a collection
    level.objects.push_back(object("exit", 30, 10, {{"id", "x2"}, {"hidden", "yes"}}, 1, 2)); // nothing shows it
    level.objects.push_back(object("exit", 32, 10, {{"id", "x3"}, {"hidden", "yes"}}, 1, 2));
    level.objects.push_back(object("plate", 33, 11, {{"target", "x3"}}));                      // for good
    level.objects.push_back(object("counter", 4, 1, {{"id", "msg"}, {"text", "Well found"}})); // fine
    level.objects.push_back(object("drop", 6, 10, {{"set", "msg"}}));
    const std::vector<std::string> found = lines(checkLevel(level, all));
    CHECK(has(found, "The Collection at 2,1 has no items: none has it as its Collection, so it's done as the level "
                     "starts"));
    CHECK(has(found, "The Collection at 3,1 has no target, no message and isn't a secret, so it does nothing once "
                     "its items are taken"));
    CHECK(has(found, "The Goal Item at 5,11's Collection d1 isn't a Collection, so taking it counts for nothing"));
    CHECK(has(found, "The Exit Door at 30,10 is hidden, and no switch, plate, holder, collection or enemy shows it"));
    CHECK(has(found, "The Floor Plate at 33,11 shows its Exit Door for good: once shown, it stays"));
    CHECK(found.size() == 5);
}

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.secrets",
                                        {
                                            {"opens", [](const std::filesystem::path &) { testOpens(); }},
                                            {"count", [](const std::filesystem::path &) { testCount(); }},
                                            {"skill", [](const std::filesystem::path &) { testSkill(); }},
                                            {"secret tally", [](const std::filesystem::path &) { testSecretTally(); }},
                                            {"hidden exit", [](const std::filesystem::path &) { testHiddenExit(); }},
                                            {"state", [](const std::filesystem::path &) { testState(); }},
                                            {"check", [](const std::filesystem::path &) { testCheck(); }},
                                        });
