// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: a world map's gates, levels' exits that lead
// somewhere of their own, and what Check says of them
// (docs/engines/platformer/systems/objects.md#the-world-map).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"

#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <tuple>
#include <set>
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

// A map 30 x 20 of open ground, the player's start at (3, 3).
Level mapLevel() {
    Level map;
    map.kind = LevelKind::kMap;
    map.create(30, 20);
    map.objects.push_back({"start", 3, 3, 1, 1, {}});
    return map;
}

// A level 10 x 5 with a start and an exit.
Level plainLevel() {
    Level level;
    level.create(10, 5);
    level.objects.push_back({"start", 1, 1, 1, 1, {}});
    level.objects.push_back({"exit", 3, 0, 1, 2, {}});
    return level;
}

// A gate opens once all it names is done, enough levels are, and enough goal items are collected; one that needs
// nothing never does. Exits' marks don't count as levels.
void testGateNeeds() {
    CHECK(markName("secret-way") && markName("north_2") && !markName("caves.lvl") && !markName("Caves.LVL"));
    CHECK(!markName("") && !markName("two words") && !markName("../up"));
    CHECK(levelsDone({"a.lvl", "b.lvl", "secret-way"}) == 2);

    const LevelObject both = object("gate", 0, 0, {{"level", "a.lvl"}, {"needs", "b.lvl, secret-way"}});
    CHECK((gateNeeds(both) == std::vector<std::string>{"a.lvl", "b.lvl", "secret-way"}));
    CHECK(!gateOpen(both, {"a.lvl", "b.lvl"}, 0));
    CHECK(gateOpen(both, {"a.lvl", "b.lvl", "secret-way"}, 0));

    const LevelObject counted = object("gate", 0, 0, {{"levels_done", "2"}});
    CHECK(!gateOpen(counted, {"a.lvl", "secret-way"}, 0));
    CHECK(gateOpen(counted, {"a.lvl", "b.lvl"}, 0));

    const LevelObject goals = object("gate", 0, 0, {{"goals", "3"}, {"needs", "a.lvl"}});
    CHECK(!gateOpen(goals, {"a.lvl"}, 2) && !gateOpen(goals, {}, 3) && gateOpen(goals, {"a.lvl"}, 3));

    CHECK(!gateOpen(object("gate", 0, 0), {"a.lvl"}, 99));
}

// On the map, a gate's front tiles go as the map starts once it's open: by goal items carried, by the count of
// levels done.
void testGateOnMap() {
    for (const auto &[props, done, goals, open] :
         std::vector<std::tuple<std::map<std::string, std::string>, std::set<std::string>, int, bool>>{
             {{{"goals", "2"}}, {}, 1, false},
             {{{"goals", "2"}}, {}, 2, true},
             {{{"levels_done", "1"}}, {"mark"}, 0, false},
             {{{"levels_done", "1"}}, {"a.lvl"}, 0, true},
             {{{"level", "a.lvl"}, {"needs", "mark"}}, {"a.lvl"}, 0, false},
             {{{"level", "a.lvl"}, {"needs", "mark"}}, {"a.lvl", "mark"}, 0, true},
         }) {
        Level map = mapLevel();
        map.setTile(kFrontPlane, 6, 3, tile::kMapGate);
        map.objects.push_back(object("gate", 6, 3, props));
        const Project project;
        Carried carried;
        carried.goals = goals;
        const World world(map, "map.lvl", builtinTiles(), project, kNormal, carried, {}, done);
        CHECK((world.level().tile(kFrontPlane, 6, 3) == 0) == open);
    }
}

// The entrance the player stands on, for its name to show; an object named by an exit's Arrive At, for the player
// to be put on.
void testEntranceHere() {
    Level map = mapLevel();
    map.objects.push_back(object("entrance", 3, 3, {{"level", "a.lvl"}, {"id", "west"}}));
    map.objects.push_back(object("entrance", 20, 10, {{"level", "b.lvl"}, {"id", "east"}}));
    const Project project;
    World world(map, "map.lvl", builtinTiles(), project, kNormal, Carried{}, {}, {"a.lvl"});
    const Actor *here = world.entranceHere();
    CHECK(here && here->text == "a.lvl" && !here->on);
    CHECK(world.placeAt("east"));
    CHECK(world.player().x == 20 * kTileUnits + kTileUnits / 2 && world.player().y == 11 * kTileUnits);
    CHECK(world.player().state == PlayerState::kMap);
    here = world.entranceHere();
    CHECK(here && here->text == "b.lvl" && here->on);
    CHECK(!world.placeAt("north") && !world.placeAt(""));
    CHECK(world.player().x == 20 * kTileUnits + kTileUnits / 2);
    world.placeAt("west");
    world.placePlayer(10 * kTileUnits, 10 * kTileUnits);
    CHECK(!world.entranceHere());
}

// Up at an exit, the world says which one the player went in at.
void testExitTaken() {
    // A floor at row 3, the start's exit and another a little way on standing on it.
    Level level = plainLevel();
    for (int x = 0; x < level.width; ++x)
        level.setTile(kFrontPlane, x, 3, tile::kGrass);
    level.objects[1].x = 1;
    level.objects[1].y = 1;
    level.objects.push_back(object("exit", 6, 1, {{"to", "b.lvl"}}));
    const Project project;
    World world(level, "a.lvl", builtinTiles(), project, kNormal, Carried{});
    for (int i = 0; i < 60; ++i)
        world.tick({});
    CHECK(world.exitObject() == -1);
    Controls up;
    up.up = true;
    world.tick(up);
    for (int i = 0; i < 60; ++i)
        world.tick({});
    CHECK(world.outcome() == Outcome::kExited && world.exitObject() == 1);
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

// What Check says of gates that can't open, exits' marks and arrivals, and the ways exits lead.
void testCheckLinks() {
    Level map = mapLevel();
    map.objects.push_back(object("entrance", 5, 3, {{"level", "a.lvl"}, {"id", "west"}}));
    map.objects.push_back(object("entrance", 9, 3, {{"level", "b.lvl"}}));
    const auto gate = [&](std::map<std::string, std::string> props) {
        map.setTile(kFrontPlane, int(map.objects.size()), 10, tile::kMapGate);
        map.objects.push_back(object("gate", int(map.objects.size()), 10, std::move(props)));
    };
    gate({});                                             // 3: nothing
    gate({{"needs", "secret-way b.lvl"}});                // 4: fine
    gate({{"needs", "lost-way"}});                        // 5: a mark no exit makes
    gate({{"needs", "gone.lvl"}});                        // 6: no such level
    gate({{"levels_done", "3"}, {"goals", "1"}});         // 7: more levels than there are, more goal items
    gate({{"level", "world.lvl"}, {"levels_done", "2"}}); // 8: a map
    Level a = plainLevel();
    a.objects[1].props = {{"mark", "secret-way"}, {"arrive", "west"}};
    a.objects.push_back(object("exit", 6, 0, {{"mark", "bad.lvl"}, {"arrive", "north"}}));
    a.objects.push_back(object("exit", 8, 0, {{"to", "b.lvl"}, {"arrive", "west"}}));
    Level b = plainLevel();
    b.final = true;
    const std::vector<std::pair<std::string, Level>> levels = {{"world.lvl", map}, {"a.lvl", a}, {"b.lvl", b}};
    Project project;
    project.start = "world.lvl";
    // The game's files: its levels, and those of the other games here.
    const std::set<std::string> files = {"levels/world.lvl", "levels/a.lvl",   "levels/b.lvl",
                                         "levels/one.lvl",   "levels/two.lvl", "levels/three.lvl"};
    const auto all = [&](const std::string &file) { return files.count(file) > 0; };
    const std::vector<std::string> found = lines(checkGame(project, levels, all));
    CHECK(has(found, "world.lvl: The Gate at 3,10 needs nothing to open, so it never does"));
    CHECK(has(found, "world.lvl: The Gate at 5,10 needs lost-way, which no Exit Door marks done"));
    CHECK(has(found, "world.lvl: The Gate at 6,10 needs gone.lvl, which isn't a level in the game"));
    CHECK(has(found, "world.lvl: The Gate at 7,10 needs 3 levels done, but the game has 2"));
    CHECK(has(found, "world.lvl: The Gate at 7,10 needs 1 goal items, but the levels have 0"));
    CHECK(has(found, "world.lvl: The Gate at 8,10 needs world.lvl, a world map, which can't be finished"));
    CHECK(has(found, "a.lvl: The Exit Door at 6,0 marks bad.lvl done, which can't be a mark: letters, digits, '-', "
                     "'_' and '.', and not ending in .lvl"));
    CHECK(has(found, "a.lvl: The Exit Door at 6,0 arrives at north, which isn't the name of anything on the map it "
                     "goes to"));
    CHECK(has(found, "a.lvl: The Exit Door at 8,0 arrives at west, but leads to a level, not a map"));
    CHECK(found.size() == 9);

    // A level played from the map by way of another's Leads To goes back to that map: its Arrive At is on it.
    Level home = mapLevel();
    home.objects.push_back(object("entrance", 5, 3, {{"level", "a.lvl"}, {"id", "west"}}));
    Level first = plainLevel();
    first.objects[1].props = {{"to", "b.lvl"}};
    Level second = plainLevel();
    second.final = true;
    second.objects[1].props = {{"arrive", "west"}};
    second.objects.push_back(object("exit", 6, 0, {{"arrive", "north"}}));
    const std::vector<std::string> onward =
        lines(checkGame(project, {{"world.lvl", home}, {"a.lvl", first}, {"b.lvl", second}}, all));
    CHECK((onward == std::vector<std::string>{"b.lvl: The Exit Door at 6,0 arrives at north, which isn't the name of "
                                              "anything on the map it goes to"}));

    // Without a map: a level whose every exit leads somewhere of its own needs no Next Level, and what they lead
    // to is reached, so asked about too.
    Level one = plainLevel();
    one.objects[1].props = {{"to", "two.lvl"}};
    Level two = plainLevel();
    two.objects[1].props = {{"to", "three.lvl"}};
    two.objects.push_back(object("exit", 6, 0));
    Level three = plainLevel();
    Project chain;
    chain.start = "one.lvl";
    const std::vector<std::string> said =
        lines(checkGame(chain, {{"one.lvl", one}, {"two.lvl", two}, {"three.lvl", three}}, all));
    const std::string noNext = ": It has no Next Level and doesn't win the game, so finishing it ends the game without "
                               "ending.txt";
    CHECK((said == std::vector<std::string>{"two.lvl" + noNext, "three.lvl" + noNext}));
    // An exit's Leads To that isn't there.
    one.objects[1].props = {{"to", "four.lvl"}};
    CHECK(has(lines(checkGame(chain, {{"one.lvl", one}}, all)),
              "one.lvl: The Exit Door at 3,0's level four.lvl isn't in the game"));
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.worldmap", {
                                           {"gate needs", [](const std::filesystem::path &) { testGateNeeds(); }},
                                           {"gate on map", [](const std::filesystem::path &) { testGateOnMap(); }},
                                           {"entrance here", [](const std::filesystem::path &) { testEntranceHere(); }},
                                           {"exit taken", [](const std::filesystem::path &) { testExitTaken(); }},
                                           {"check links", [](const std::filesystem::path &) { testCheckLinks(); }},
                                       });
