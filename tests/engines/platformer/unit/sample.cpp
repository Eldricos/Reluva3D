// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the sample game, Skyseed Valley, can be won. Each
// level is played through at Normal by presses as a demo has them, and the
// world map opens land by land as its levels are done
// (docs/engines/platformer/systems/sample-game.md).

#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/demo.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"
#include "engines/platformer/sample/sample_game.h"

#include "common/stream.h"
#include "image/image.h"
#include "tests/support/test.h"

#include <algorithm>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

Level sampleLevel(const std::string &file) {
    const auto levels = sampleLevels();
    const auto it = std::find_if(levels.begin(), levels.end(), [&](const auto &entry) { return entry.first == file; });
    CHECK(it != levels.end());
    return it->second;
}

// What a game starts with, as the front end gives it.
Carried startCarried(const Project &project) {
    Carried carried;
    carried.lives = project.lives;
    carried.ammo = project.ammo;
    carried.nextLife = project.extraLife;
    return carried;
}

// A level played by a demo's presses from its start: it must end at an exit with no life lost.
// @return The exit taken, and the world as it ended.
World play(const Demo &demo) {
    const Project project = sampleProject("");
    const Level level = sampleLevel(demo.level);
    World world(level, demo.level, builtinTiles(), project, demo.skill, startCarried(project));
    for (const uint8_t press : demo.ticks) {
        world.tick(demoControls(press));
        if (world.player().state == PlayerState::kDead)
            reluva::test::fail(demo.level + ": the player dies at tick " + std::to_string(world.ticks()));
        if (world.outcome() != Outcome::kPlaying)
            break;
    }
    if (world.outcome() != Outcome::kExited)
        reluva::test::fail(demo.level + ": the presses run out before the exit");
    return world;
}

Demo route(const std::string &level, const std::string &presses) {
    Demo demo;
    CHECK(!parseDemo("[demo]\nlevel=" + level + "\nskill=1\n\n[presses]\n" + presses, demo));
    return demo;
}

// Each level by a way through it at Normal, found by trying it: the sky seed taken where there's one, the exit
// reached. The meadow's is the game's own demo; the caves have a second, to their second way out.
void testRoutes() {
    const auto exitMark = [](const World &world) {
        CHECK(world.exitObject() >= 0);
        const LevelObject &exit = world.level().objects[size_t(world.exitObject())];
        CHECK(exit.type == "exit");
        return objectProp(exit, "mark");
    };
    const auto seed = [](const World &world, int x, int y) {
        return world.taken().count(world.file() + "#" + std::to_string(x) + "," + std::to_string(y)) > 0;
    };

    const World meadow = play(sampleDemo());
    CHECK(meadow.file() == "meadow.lvl" && seed(meadow, 108, 16) && exitMark(meadow).empty());
    // The hidden room's points, and its life: the secret was found.
    CHECK(meadow.carried().lives > sampleProject("").lives);

    const World caves = play(route("caves.lvl", "135 R\n1 S\n40 -\n150 R\n46 RJ\n1 R\n46 RJ\n1 R\n"
                                                "46 RJ\n32 R\n20 J\n15 RJ\n18 RU\n210 U\n6 LJ\n30 L\n"
                                                "1 -\n1 LS\n40 -\n400 L\n400 R\n20 RJ\n200 R\n25 RJ\n"
                                                "20 R\n30 -\n20 L\n20 LJ\n10 L\n35 -\n1 RS\n30 -\n"
                                                "20 R\n20 RJ\n20 R\n10 -\n14 R\n5 U\n5 -\n228 R\n"
                                                "5 U\n80 -\n"));
    CHECK(seed(caves, 68, 20) && exitMark(caves).empty());
    const World secondWay = play(route("caves.lvl", "135 R\n1 S\n40 -\n150 R\n46 RJ\n1 R\n46 RJ\n1 R\n"
                                                    "46 RJ\n32 R\n20 J\n15 RJ\n18 RU\n210 U\n6 LJ\n30 L\n"
                                                    "1 -\n1 LS\n40 -\n400 L\n50 R\n1 P\n30 -\n1 P\n"
                                                    "30 -\n20 L\n2 U\n60 -\n"));
    CHECK(exitMark(secondWay) == "crystal-way");

    const World base = play(route("base.lvl", "20 R\n1 S\n15 -\n1 S\n30 -\n150 R\n1 S\n5 -\n"
                                              "30 RJ\n20 R\n30 RJ\n30 R\n35 RJ\n10 R\n20 -\n45 R\n"
                                              "20 -\n14 L\n3 U\n63 -\n130 R\n8 RJ\n6 R\n180 -\n"
                                              "30 RJ\n10 R\n20 -\n40 R\n1 -\n100 R\n1 S\n14 -\n"
                                              "1 S\n14 -\n1 S\n14 -\n1 S\n14 -\n1 S\n14 -\n"
                                              "1 S\n14 -\n1 S\n14 -\n1 S\n14 -\n1 S\n14 -\n"
                                              "1 S\n14 -\n1 S\n14 -\n35 R\n190 U\n6 RJ\n270 R\n"
                                              "2 U\n60 -\n"));
    CHECK(seed(base, 86, 7) && exitMark(base).empty());

    const World clouds = play(route("clouds.lvl", "90 R\n30 RJ\n10 R\n20 -\n20 R\n30 RJ\n10 R\n20 -\n"
                                                  "30 RJ\n25 R\n15 -\n18 R\n25 RJ\n21 R\n30 RJ\n20 R\n"
                                                  "1 -\n30 RJ\n50 R\n10 -\n1 S\n240 -\n45 R\n20 RJ\n"
                                                  "20 R\n205 -\n30 RJ\n20 R\n10 -\n5 U\n30 -\n1 S\n"
                                                  "30 -\n100 R\n1 -\n12 RJ\n10 R\n140 -\n20 RJ\n20 R\n"
                                                  "20 -\n9 R\n30 RJ\n25 R\n15 -\n3 R\n35 RJ\n25 R\n"
                                                  "15 -\n60 R\n20 -\n20 RJ\n20 R\n40 -\n25 RJ\n25 R\n"
                                                  "55 -\n10 R\n3 -\n1 DS\n14 D\n1 DS\n40 -\n20 R\n"
                                                  "2 U\n60 -\n"));
    CHECK(seed(clouds, 105, 16) && exitMark(clouds).empty());

    const World grotto = play(route("grotto.lvl", "50 R\n30 RJ\n25 R\n15 -\n15 R\n30 RJ\n25 R\n15 -\n"
                                                  "9 R\n35 RJ\n25 R\n15 -\n51 R\n30 RJ\n25 R\n15 -\n"
                                                  "6 R\n35 RJ\n25 R\n16 -\n1 P\n60 R\n1 P\n30 -\n"
                                                  "1 LS\n20 -\n130 R\n2 U\n60 -\n"));
    CHECK(exitMark(grotto).empty() && grotto.tally().par == 30);
}

// The entrances the player can walk to on the map with these levels and marks done: a walk over the tiles that
// aren't solid, from the start, and through the teleporters.
std::set<std::string> reachable(const std::set<std::string> &done) {
    const Project project = sampleProject("");
    const Level map = sampleLevel("world.lvl");
    const World world(map, "world.lvl", builtinTiles(), project, kNormal, startCarried(project), {}, done);
    std::map<std::pair<int, int>, std::pair<int, int>> teleports;
    std::map<std::string, std::pair<int, int>> named;
    std::pair<int, int> start;
    for (const LevelObject &o : map.objects) {
        if (o.type == "start")
            start = {o.x, o.y};
        if (!o.prop("id").empty())
            named[o.prop("id")] = {o.x, o.y};
    }
    for (const LevelObject &o : map.objects)
        if (o.type == "teleport")
            teleports[{o.x, o.y}] = named.at(o.prop("target"));
    std::set<std::pair<int, int>> seen = {start};
    std::deque<std::pair<int, int>> next = {start};
    const auto visit = [&](std::pair<int, int> at) {
        if (at.first >= 0 && at.second >= 0 && at.first < map.width && at.second < map.height &&
            world.tileAt(at.first, at.second).solid == 0 && seen.insert(at).second)
            next.push_back(at);
    };
    while (!next.empty()) {
        const auto [x, y] = next.front();
        next.pop_front();
        visit({x + 1, y});
        visit({x - 1, y});
        visit({x, y + 1});
        visit({x, y - 1});
        if (const auto it = teleports.find({x, y}); it != teleports.end())
            visit(it->second);
    }
    std::set<std::string> entrances;
    for (const LevelObject &o : map.objects)
        if (o.type == "entrance" && seen.count({o.x, o.y}))
            entrances.insert(objectProp(o, "level"));
    return entrances;
}

// The lands open in turn: the meadow and the caves at first; Moon Base once both are done; the Cloud Tops after
// it; the grotto only by the caves' second way out, and none of it needs the grotto.
void testMapOpens() {
    using Set = std::set<std::string>;
    CHECK((reachable({}) == Set{"meadow.lvl", "caves.lvl"}));
    CHECK((reachable({"meadow.lvl"}) == Set{"meadow.lvl", "caves.lvl"}));
    CHECK((reachable({"caves.lvl"}) == Set{"meadow.lvl", "caves.lvl"}));
    CHECK((reachable({"meadow.lvl", "caves.lvl"}) == Set{"meadow.lvl", "caves.lvl", "base.lvl"}));
    CHECK((reachable({"meadow.lvl", "caves.lvl", "base.lvl"}) ==
           Set{"meadow.lvl", "caves.lvl", "base.lvl", "clouds.lvl"}));
    CHECK((reachable({"caves.lvl", "crystal-way"}) == Set{"meadow.lvl", "caves.lvl", "grotto.lvl"}));
    // Four sky seeds, one in each of the four lands; the grotto has none.
    int seeds = 0;
    for (const auto &[file, level] : sampleLevels())
        for (const LevelObject &o : level.objects)
            if (o.type == "goal") {
                CHECK(file != "grotto.lvl" && file != "world.lvl");
                ++seeds;
            }
    CHECK(seeds == sampleProject("").goalCount);
}

// As written: Check finds nothing in it, its texts and pictures included; its demo is the meadow's way through, and
// its backdrop pictures are the engine's, clear where they show nothing.
void testWritten(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "sky";
    CHECK(!writeNewGame(dir, "", false));
    Project project;
    std::string text;
    CHECK(readText(dir / kProjectFile, text) && !parseProject(text, project));
    for (const Problem &problem : checkGameFolder(dir, project, builtinTiles().count()))
        reluva::test::fail("the sample: " + problem.line());
    Art art;
    for (const std::string &problem : art.load(dir))
        reluva::test::fail("the sample's art: " + problem);
    for (const std::string &problem : mediaProblems(dir, art))
        reluva::test::fail("the sample: " + problem);

    Demo demo;
    CHECK(readText(dir / kDemosFolder / "meadow.txt", text) && !parseDemo(text, demo));
    CHECK(demo == sampleDemo() && demo.level == "meadow.lvl" && demo.skill == kNormal);

    for (const BackdropArt which :
         {BackdropArt::kMountains, BackdropArt::kHills, BackdropArt::kClouds, BackdropArt::kPlanet}) {
        std::vector<uint8_t> png;
        image::Image read;
        CHECK(readFile(dir / backdropArtFile(which), png) && !image::decode(png, read));
        const image::Image drawn = backdropArt(which);
        CHECK(read.w == drawn.w && read.h == drawn.h && read.rgba == drawn.rgba);
        CHECK(drawn.rgba[3] == 0);
    }
}

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.sample",
                                        {
                                            {"routes", [](const std::filesystem::path &) { testRoutes(); }},
                                            {"map opens", [](const std::filesystem::path &) { testMapOpens(); }},
                                            {"written", [](const std::filesystem::path &tmp) { testWritten(tmp); }},
                                        });
