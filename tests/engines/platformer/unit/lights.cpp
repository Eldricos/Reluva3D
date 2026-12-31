// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: a dark level's lights switched, the darkness
// itself switched, lamps carried by platforms, kept in a level's state,
// and what Check says of them (docs/engines/platformer/systems/objects.md#effects).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/effects.h"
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

// A dark level 40 x 16 with a grass floor whose top is row 12, the player's start and a switch at column 3, and an
// exit; the player's own light off, so that only the objects' are counted.
Level darkLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 35, 10, {}, 1, 2));
    level.effects.dark = 80;
    level.effects.light = 0;
    return level;
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level) : world(level, "dark.lvl", builtinTiles(), project, kNormal, Carried{}) {}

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
    std::vector<Light> lights() const { return worldLights(world, builtinTiles(), Camera{}, 640, 256); }
};

// A switch turns the whole level's darkness off and on; a timed one turns it back on after its ticks. One that
// starts off has the level lit till it's switched on.
void testDarkness() {
    Level level = darkLevel();
    level.objects.push_back(object("darkness", 0, 0, {{"id", "dark"}}));
    level.objects.push_back(object("switch", 3, 11, {{"target", "dark"}}));
    Play play(level);
    play.run(10);
    CHECK(play.world.dark());
    play.up();
    CHECK(!play.world.dark());
    play.up();
    CHECK(play.world.dark());

    level.objects.back().props["ticks"] = "60";
    Play timed(level);
    timed.run(10);
    timed.up();
    CHECK(!timed.world.dark());
    timed.run(50);
    CHECK(!timed.world.dark());
    timed.run(20);
    CHECK(timed.world.dark());

    level.objects[2].props["on"] = "off";
    level.objects.back().props.erase("ticks");
    Play lit(level);
    CHECK(!lit.world.dark());
    lit.run(10);
    lit.up();
    CHECK(lit.world.dark());

    // A level that isn't dark is never dark, whatever its darkness.
    Level plain = darkLevel();
    plain.effects.dark = 0;
    CHECK(!Play(plain).world.dark() && Play(darkLevel()).world.dark());
}

// Drawn with its darkness off, a dark level is drawn as the same level lit; the drawing changes nothing of the world.
void testDrawn() {
    Level level = darkLevel();
    level.objects.push_back(object("darkness", 0, 0, {{"id", "dark"}, {"on", "off"}}));
    Level lit = level;
    lit.effects.dark = 0;
    Play dark(level);
    Play plain(lit);
    const Art art;
    Surface a;
    a.create(320, 200, PixelFormat::kRGBA32);
    Surface b = a;
    Surface c = a;
    const std::vector<std::string> before = dark.world.saveState();
    drawWorld(a, dark.world, art, Camera{});
    drawWorld(b, plain.world, art, Camera{});
    CHECK(a.pixels == b.pixels && dark.world.saveState() == before);
    Level on = level;
    on.objects.back().props.erase("on");
    drawWorld(c, Play(on).world, art, Camera{});
    CHECK(c.pixels != b.pixels);
}

// A light with a name is switched off and on, and one off at first lights only once switched on; a light without
// one isn't in the world at all, so that a level with one plays as it did before lights could be switched.
void testSwitchedLight() {
    Level level = darkLevel();
    level.objects.push_back(object("light", 10, 5, {{"id", "lamp"}, {"on", "off"}, {"radius", "40"}}));
    level.objects.push_back(object("light", 20, 5));
    level.objects.push_back(object("switch", 3, 11, {{"target", "lamp"}}));
    Play play(level);
    play.run(10);
    const Light lamp = {10 * kTileSize + kTileSize / 2, 5 * kTileSize + kTileSize / 2, 40};
    const Light fixed = {20 * kTileSize + kTileSize / 2, 5 * kTileSize + kTileSize / 2, 48};
    CHECK((play.lights() == std::vector<Light>{fixed}));
    play.up();
    CHECK((play.lights() == std::vector<Light>{lamp, fixed}));
    play.up();
    CHECK((play.lights() == std::vector<Light>{fixed}));

    // Without a name: no thing in the world, the same state as the level without it.
    Level without = darkLevel();
    Level with = darkLevel();
    with.objects.push_back(object("light", 20, 5));
    Play a(without);
    Play b(with);
    CHECK(a.world.actors().size() == b.world.actors().size() && a.world.saveState() == b.world.saveState());

    // The editor's, as the level begins: one off at first isn't lit.
    CHECK((objectLights(level) == std::vector<Light>{fixed}));
}

// A moving platform's lamp lights round its middle wherever it has got to; it's drawn alone, so the platform moves
// as one without.
void testPlatformLamp() {
    Level level = darkLevel();
    level.objects.push_back(object("platform", 10, 6, {{"light", "60"}, {"dir", "right"}, {"speed", "16"}}));
    Play play(level);
    CHECK((objectLights(level) == std::vector<Light>{{11 * kTileSize, 6 * kTileSize + kTileSize / 4, 60}}));
    CHECK((play.lights() == std::vector<Light>{{11 * kTileSize, 6 * kTileSize + kTileSize / 4, 60}}));
    play.run(32);
    CHECK((play.lights() == std::vector<Light>{{11 * kTileSize + 32, 6 * kTileSize + kTileSize / 4, 60}}));
    Level plain = level;
    plain.objects.back().props.erase("light");
    Play without(plain);
    without.run(32);
    CHECK(without.world.saveState() == play.world.saveState());
}

// A hand-edited Lamp past the furthest a light reaches is held to it, as a Reach is; one below 0 is none. A speed
// past the editor's 64 is held to it too, so that the platform doesn't skip past an arrow's tile.
void testLampRange() {
    Level level = darkLevel();
    level.objects.push_back(object("platform", 10, 6, {{"light", "5000"}, {"dir", "stop"}}));
    level.objects.push_back(object("light", 30, 5, {{"radius", "5000"}}));
    CHECK((Play(level).lights() ==
           std::vector<Light>{{30 * kTileSize + kTileSize / 2, 5 * kTileSize + kTileSize / 2, kMaxLight},
                              {11 * kTileSize, 6 * kTileSize + kTileSize / 4, kMaxLight}}));
    CHECK((objectLights(level) ==
           std::vector<Light>{{30 * kTileSize + kTileSize / 2, 5 * kTileSize + kTileSize / 2, kMaxLight},
                              {11 * kTileSize, 6 * kTileSize + kTileSize / 4, kMaxLight}}));
    level.objects[2].props["light"] = "-40";
    level.objects.pop_back();
    CHECK(Play(level).lights().empty() && objectLights(level).empty());

    Level fast = darkLevel();
    fast.objects.push_back(object("platform", 10, 6, {{"dir", "right"}, {"speed", "1000"}}));
    Play play(fast);
    const Actor *platform = nullptr;
    for (const Actor &a : play.world.actors())
        platform = a.type == ActorType::kPlatform ? &a : platform;
    if (!platform)
        return test::fail("no platform");
    const int from = platform->x;
    play.run(1);
    CHECK(platform->x == from + 64);
}

// A light the difficulty leaves out isn't drawn, named or not, and a switch naming one works nothing.
void testSkill() {
    Level level = darkLevel();
    level.objects.push_back(object("light", 10, 5, {{"id", "lamp"}, {"skill", "hard"}}));
    level.objects.push_back(object("light", 20, 5, {{"skill", "hard"}}));
    level.objects.push_back(object("light", 30, 5, {{"skill", "normal"}}));
    level.objects.push_back(object("switch", 3, 11, {{"target", "lamp"}}));
    Play play(level);
    play.run(10);
    const Light normal = {30 * kTileSize + kTileSize / 2, 5 * kTileSize + kTileSize / 2, 48};
    CHECK((play.lights() == std::vector<Light>{normal}));
    play.up();
    CHECK((play.lights() == std::vector<Light>{normal}));

    Project project;
    World hard(level, "dark.lvl", builtinTiles(), project, kHard, Carried{});
    CHECK(worldLights(hard, builtinTiles(), Camera{}, 640, 256).size() == 3);
}

// Saved in a level, the darkness and the lights are as they were: a switched darkness, a light held off by a plate.
void testState() {
    Level level = darkLevel();
    level.objects.push_back(object("darkness", 0, 0, {{"id", "dark"}}));
    level.objects.push_back(object("light", 10, 5, {{"id", "lamp"}}));
    level.objects.push_back(object("switch", 3, 11, {{"target", "dark"}}));
    level.objects.push_back(object("plate", 3, 11, {{"target", "lamp"}}));
    Play play(level);
    play.run(10);
    play.up();
    CHECK(!play.world.dark() && play.lights().empty());
    Play loaded(level);
    CHECK(loaded.world.loadState(play.world.saveState()));
    CHECK(!loaded.world.dark() && loaded.lights().empty());
    CHECK(loaded.world.saveState() == play.world.saveState());
    play.run(30);
    loaded.run(30);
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

// What Check says: a darkness or a lamp in a level that isn't dark, a darkness nothing switches, a light off that
// nothing switches on; and a switch may work a light or the darkness.
void testCheck() {
    Level level = darkLevel();
    level.objects.push_back(object("darkness", 0, 0, {{"id", "dark"}}));              // 2: fine
    level.objects.push_back(object("darkness", 1, 0));                                // 3: nothing switches it
    level.objects.push_back(object("light", 10, 5, {{"id", "lamp"}, {"on", "off"}})); // 4: fine
    level.objects.push_back(object("light", 12, 5, {{"on", "off"}}));                 // 5: never lit
    level.objects.push_back(object("switch", 3, 11, {{"target", "dark"}}));           // 6: fine
    level.objects.push_back(object("plate", 6, 11, {{"target", "lamp"}}));            // 7: fine
    level.objects.push_back(object("platform", 20, 6, {{"light", "40"}}));            // 8: fine
    const std::vector<std::string> found = lines(checkLevel(level, all));
    CHECK(has(found, "The Darkness at 1,0 is switched by nothing, so the level stays as it starts"));
    CHECK(has(found, "The Light at 12,5 is off, and nothing switches it on, so it never lights"));
    CHECK(found.size() == 2);

    level.effects.dark = 0;
    const std::vector<std::string> lit = lines(checkLevel(level, all));
    CHECK(has(lit, "The Darkness at 0,0 does nothing: the level isn't dark"));
    CHECK(has(lit, "The Moving Platform at 20,6's Lamp lights nothing: the level isn't dark"));
    CHECK(has(lit, "The Light at 10,5 lights nothing: the level isn't dark"));
    CHECK(lit.size() == 7);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.lights", {
                                         {"darkness", [](const std::filesystem::path &) { testDarkness(); }},
                                         {"drawn", [](const std::filesystem::path &) { testDrawn(); }},
                                         {"switched light", [](const std::filesystem::path &) { testSwitchedLight(); }},
                                         {"platform lamp", [](const std::filesystem::path &) { testPlatformLamp(); }},
                                         {"lamp range", [](const std::filesystem::path &) { testLampRange(); }},
                                         {"skill", [](const std::filesystem::path &) { testSkill(); }},
                                         {"state", [](const std::filesystem::path &) { testState(); }},
                                         {"check", [](const std::filesystem::path &) { testCheck(); }},
                                     });
