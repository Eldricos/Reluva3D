// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Map scripts: compiling them, and each problem found on its own line;
// their events, steps and runs in play; a save in the middle of a wait;
// and the editor's checks of a script against its map.

#include "common/random.h"
#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/script.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

// Three rooms from x 0, each 128 deep: a big one, one tagged 7 east of it, and a closed door tagged 9 east of
// that. The wall between the first two sets off the script's trigger 5, walked over.
struct Play {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
    Level level;
    std::unique_ptr<World> world;

    Play(const std::string &script, std::vector<Thing> placed) {
        std::string error;
        edit::SectorStyle s;
        s.sector.ceilZ = 128;
        s.sector.floorTex = textures.find("FLOOR_TILE");
        s.sector.ceilTex = textures.find("CEIL_TILE");
        s.wall = textures.find("TECH");
        CHECK(edit::drawRectangle(level, {0, 0}, {256, 128}, s, error) != kNone);
        CHECK(edit::drawRectangle(level, {256, 0}, {384, 128}, s, error) != kNone);
        CHECK(edit::drawRectangle(level, {384, 0}, {400, 128}, s, error) != kNone);
        level.rebuild();
        const int middle = level.sectorAt({300, 64});
        const int door = level.sectorAt({392, 64});
        level.sectors[size_t(middle)].tag = 7;
        level.sectors[size_t(door)].tag = 9;
        level.sectors[size_t(door)].ceilZ = 0;
        for (Wall &w : level.walls)
            if (w.twoSided() && (w.front == middle || w.back == middle) && w.front != door && w.back != door) {
                w.special = {Trigger::kWalkRepeat, Action::kScript};
                w.tag = 5;
            }
        level.things = std::move(placed);
        level.script = script;
        start();
    }

    void start() {
        world = std::make_unique<World>(level, things, textures, kStandard, Inventory(), 99);
        world->deafMonsters = true;
    }

    void run(int ticks, TickInput in = {}) const {
        for (int i = 0; i < ticks; ++i)
            world->tick(in);
    }

    void at(float x, float y) const { world->placePlayer({x, y}, 0); }
    int var(const char *name) const { return world->scriptVariable(name); }
};

Thing thingAt(const char *type, float x, float y, int tag = 0) {
    Thing t;
    t.type = type;
    t.pos = {x, y};
    t.tag = tag;
    return t;
}

// What a script compiles to, or the line and words of the error compiling it found.
std::string compiled(const std::string &text) {
    ThingCatalog things;
    Script s;
    if (const auto e = compileScript(text, things, s))
        return std::to_string(e->line) + ": " + e->message;
    return "ok";
}

// Each kind of mistake is found, on its own line; what's well written compiles, comments, quotes and all.
void testCompile(const std::filesystem::path &) {
    const std::pair<const char *, const char *> bad[] = {
        {"message \"hi\"", "1: \"message\" is outside an \"on\" block"},
        {"on start\n", "1: the \"on\" block starting here has no \"end\""},
        {"on start\n  if a\nend\n", "1: the \"on\" block starting here has no \"end\""},
        {"on nowhere\nend", "1: \"nowhere\" isn't an event"},
        {"on trigger 0\nend", "1: \"on trigger\" needs a tag"},
        {"on every 0\nend", "1: \"on every\" needs a time in seconds"},
        {"on start\non start\nend", "2: an \"on\" block starts inside another"},
        {"on start\n  wait 1.2345\nend", "2: \"wait\" needs a time in seconds"},
        {"on start\n  else\nend", "2: \"else\" with no \"if\" before it"},
        {"on start\n  frobnicate\nend", "2: \"frobnicate\" isn't a command"},
        {"on start\n  message \"open\nend", "2: a quote with no quote closing it"},
        {"on start\n  message hello\nend", "2: \"message\" needs its text in quotes"},
        {"on start\n  special exit 3\nend", "2: \"exit\" isn't an action a script can run on a tag"},
        {"on start\n  sound nope\nend", "2: \"nope\" isn't one of Strata's sounds"},
        {"on start\n  spawn nothing 1\nend", "2: \"nothing\" isn't a kind of thing"},
        {"on start\n  spawn teleport_dest 1\nend", "2: \"teleport_dest\" is a place"},
        {"on start\n  give grunt\nend", "2: \"grunt\" isn't something to pick up"},
        {"on start\n  set Big 1\nend", "2: \"Big\" isn't a variable's name"},
        {"on start\n  set a 2000000000\nend", "2: \"2000000000\" is neither a whole number"},
        {"on start\n  light 1 256\nend", "2: \"light\" needs a light from 0 to 255"},
        {"on start\n  if a ~ 1\nend\nend", "2: \"~\" isn't a comparison"},
        {"on start\n  exit now\nend", "2: \"exit\" takes 0 words after it"},
    };
    for (const auto &[text, error] : bad)
        if (compiled(text).rfind(error, 0) != 0)
            test::fail(std::string(text) + " gave " + compiled(text) + ", not " + error);

    ThingCatalog things;
    Script s;
    const std::string good = "# The door.\r\n"
                             "on every 0.5   # twice a second\n"
                             "  message \"Hello # there\"\n"
                             "  if a >= 2\n"
                             "    if not b\n"
                             "      set b a\n"
                             "    end\n"
                             "  else\n"
                             "    add a 1\n"
                             "  end\n"
                             "end\n";
    CHECK(!compileScript(good, things, s));
    CHECK(s.handlers.size() == 1 && s.handlers[0].event == ScriptEvent::kEvery && s.handlers[0].arg == 30);
    CHECK((s.variables == std::vector<std::string>{"a", "b"}) && s.handlers[0].steps.size() == 6);
    CHECK(s.handlers[0].steps[0].text == "Hello # there");
    CHECK(!compileScript("", things, s) && s.empty());
}

// Each event begins its handlers: the start, a tagged sector entered, a wall's trigger walked over, a tag's last
// monster killed, and a time come round; a wait holds its run, and one still going isn't begun twice.
void testEvents(const std::filesystem::path &) {
    Play p("on start\n  set started 1\n  message \"Go.\"\n  wait 1\n  set waited 1\nend\n"
           "on enter 7\n  add entered 1\nend\n"
           "on trigger 5\n  add crossed 1\n  wait 2\nend\n"
           "on killed 3\n  set killed 1\nend\n"
           "on every 0.5\n  add ticks 1\nend\n",
           {thingAt("player1", 64, 64), thingAt("grunt", 200, 100, 3)});
    p.run(1);
    CHECK(p.var("started") == 1 && p.var("waited") == 0 && p.world->playerState().message == "Go.");
    p.run(60);
    CHECK(p.var("waited") == 1);
    p.world->god = true;
    // Walked east over the trigger into the tagged room, back, and east again: the trigger's run waits two
    // seconds, so only the first crossing begins one; each entry is one.
    const auto walk = [&p](float forward, bool past(float)) {
        TickInput in;
        in.forward = forward;
        for (int i = 0; i < 2 * kTicRate && !past(p.world->player().pos.x); ++i)
            p.run(1, in);
    };
    walk(1, [](float x) { return x > 290; });
    CHECK(p.var("entered") == 1 && p.var("crossed") == 1);
    walk(-1, [](float x) { return x < 220; });
    walk(1, [](float x) { return x > 290; });
    CHECK(p.var("crossed") == 1 && p.var("entered") == 2);
    p.run(3 * kTicRate);
    walk(-1, [](float x) { return x < 220; });
    CHECK(p.var("crossed") == 2);
    CHECK(p.var("killed") == 0);
    p.world->killAll();
    p.run(1);
    CHECK(p.var("killed") == 1);
    CHECK(p.var("ticks") == int(p.world->time() / 30));
}

// Its steps: comparisons and else, a special and light on tagged sectors, a monster spawned at a destination
// (and not counted), things given, a sound, and the exit.
void testSteps(const std::filesystem::path &) {
    Play p("on start\n"
           "  set n 5\n"
           "  if n > 4\n    set big 1\n  else\n    set small 1\n  end\n"
           "  if n = 5\n    add n n\n  end\n"
           "  if not zero\n    set none 1\n  end\n"
           "  special door_open 9\n"
           "  light 7 40\n"
           "  spawn grunt 4\n"
           "  give field_kit\n"
           "  give medkit\n"
           "  sound secret\n"
           "  wait 2\n"
           "  exit\n"
           "  set after 1\n"
           "end\n",
           {thingAt("player1", 64, 64), thingAt("teleport_dest", 180, 30, 4)});
    CHECK(p.world->scriptError().empty());
    p.run(1);
    CHECK(p.var("big") == 1 && p.var("small") == 0 && p.var("n") == 10 && p.var("none") == 1);
    CHECK(p.level.sectors[size_t(p.level.sectorAt({300, 64}))].light == 40);
    CHECK(p.world->playerState().pack.size() == 1 && p.world->totalKills() == 0);
    int grunts = 0;
    for (const Actor &a : p.world->actors())
        grunts += !(a.flags & actorflag::kRemoved) && p.things[a.def].name == "grunt";
    CHECK(grunts == 1);
    p.run(kTicRate);
    CHECK(p.level.sectors[size_t(p.level.sectorAt({392, 64}))].ceilZ > 0 && p.world->exit() == Exit::kNone);
    p.run(kTicRate);
    CHECK(p.world->exit() == Exit::kNormal && p.var("after") == 1);
}

// A save in the middle of a wait goes on as the game saved; one of the map with its script changed isn't
// loaded; a script that won't compile is off, and says so, and the map plays without it.
void testSaveAndBroken(const std::filesystem::path &) {
    const std::string script = "on start\n  wait 1.5\n  set done 1\nend\non every 1\n  add n 1\nend\n";
    Play p(script, {thingAt("player1", 64, 64)});
    p.run(40);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    Play b(script, {thingAt("player1", 64, 64)});
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err() && b.world->checksum() == p.world->checksum());
    p.run(60);
    b.run(60);
    CHECK(b.var("done") == 1 && b.var("n") == p.var("n") && b.world->checksum() == p.world->checksum());

    Play changed(script + "# more\n", {thingAt("player1", 64, 64)});
    MemoryReadStream again(out.data());
    Serializer refuse(&again, nullptr);
    changed.world->sync(refuse);
    CHECK(refuse.err());

    Play broken("on start\n  frobnicate\nend\n", {thingAt("player1", 64, 64)});
    CHECK(broken.world->scriptError() == "Line 2: \"frobnicate\" isn't a command.");
    CHECK(broken.world->playerState().message.find("This map's script is off.") == 0);
    broken.run(10);
}

// The script is read from the file beside its map; the checks find what's wrong with it, and its tags that
// nothing has.
void testFileAndChecks(const std::filesystem::path &tmp) {
    Play p("", {thingAt("player1", 64, 64)});
    const auto map = tmp / "e1m1.smap";
    CHECK(!saveMap(map, p.level, p.textures));
    { std::ofstream(scriptFile(map)) << "on start\n  message \"From the file.\"\nend\n"; }
    Level read;
    CHECK(!loadMap(map, p.textures, read));
    CHECK(read.script == "on start\n  message \"From the file.\"\nend\n" && scriptFile(map) == tmp / "e1m1.script");
    std::filesystem::remove(scriptFile(map));
    CHECK(!loadMap(map, p.textures, read) && read.script.empty());

    const auto count = [&](const std::string &script, const char *text) {
        Level l = p.level;
        l.script = script;
        const std::vector<Problem> problems = checkMap(l, p.textures, p.things);
        return int(std::count_if(problems.begin(), problems.end(),
                                 [&](const Problem &x) { return x.text.find(text) != std::string::npos; }));
    };
    CHECK(count("on start\n  frobnicate\n", "The script's line 2: \"frobnicate\" isn't a command") == 1);
    CHECK(count("", "runs the script's \"on trigger 5\", which the script doesn't have") > 0);
    CHECK(count("on trigger 5\nend\n", "which the script doesn't have") == 0);
    CHECK(count("on trigger 6\nend\n", "is for trigger 6, but no wall's Run Script special has that tag") == 1);
    CHECK(count("on enter 8\nend\n", "is for entering tag 8, but no sector has that tag") == 1);
    CHECK(count("on enter 7\nend\n", "no sector has that tag") == 0);
    CHECK(count("on killed 3\nend\n", "but no monster has that tag") == 1);
    CHECK(count("on start\n  light 12 0\n  spawn grunt 4\nend\n", "but there are none") == 2);
}

// Scripts of words drawn at random, from its own and odd ones: compiling never fails other than by an error, and
// each that compiles plays a few seconds without harm.
void testRandomWords(const std::filesystem::path &) {
    const char *const kWords[] = {"on",   "start", "trigger", "enter",  "killed",      "every", "end",   "if",
                                  "not",  "else",  "message", "\"hi\"", "special",     "door",  "light", "set",
                                  "add",  "wait",  "sound",   "secret", "spawn",       "grunt", "give",  "medkit",
                                  "exit", "stop",  "a",       "b",      "=",           "<",     ">=",    "0",
                                  "1",    "5",     "7",       "9",      "0.5",         "-3",    "\"",    "#",
                                  "\n",   "\n",    "\n",      "\n",     "999999999999"};
    Rng rng;
    rng.state = 12345;
    int played = 0;
    for (int round = 0; round < 200; ++round) {
        std::string text;
        if (round % 2 == 0) {
            const int count = random::between(rng, 1, 60);
            for (int i = 0; i < count; ++i) {
                text += kWords[random::below(rng, uint32_t(std::size(kWords)))];
                text += " ";
            }
        } else {
            // Blocks of commands that compile, in an order drawn: ifs closed, waits short.
            const char *const kEvents[] = {"start", "trigger 5", "enter 7", "every 0.25", "killed 3"};
            const char *const kSteps[] = {
                "message \"x\"", "special door_open 9", "light 7 10",     "set a 3",      "add a -1", "add b a",
                "wait 0.1",      "spawn grunt 5",       "give field_kit", "sound secret", "stop",     "exit"};
            const int blocks = random::between(rng, 1, 4);
            for (int b = 0; b < blocks; ++b) {
                text += std::string("on ") + kEvents[random::below(rng, uint32_t(std::size(kEvents)))] + "\n";
                const int steps = random::between(rng, 1, 8);
                for (int i = 0; i < steps; ++i) {
                    if (random::below(rng, 4) == 0) {
                        text += "if a < b\n";
                        text += std::string(kSteps[random::below(rng, uint32_t(std::size(kSteps)))]) + "\n";
                        text += "else\n";
                        text += std::string(kSteps[random::below(rng, uint32_t(std::size(kSteps)))]) + "\n";
                        text += "end\n";
                    } else {
                        text += std::string(kSteps[random::below(rng, uint32_t(std::size(kSteps)))]) + "\n";
                    }
                }
                text += "end\n";
            }
        }
        ThingCatalog things;
        Script s;
        const auto e = compileScript(text, things, s);
        CHECK(e ? s.empty() && e->line >= 1 && !e->message.empty() : true);
        if (e || s.empty())
            continue;
        ++played;
        Play p(text, {thingAt("player1", 64, 64), thingAt("teleport_dest", 180, 30, 5)});
        p.world->god = true;
        p.run(3 * kTicRate);
    }
    CHECK(played > 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.scripts",
           {
               {"compile", [](const std::filesystem::path &tmp) { testCompile(tmp); }},
               {"events", [](const std::filesystem::path &tmp) { testEvents(tmp); }},
               {"steps", [](const std::filesystem::path &tmp) { testSteps(tmp); }},
               {"save and broken", [](const std::filesystem::path &tmp) { testSaveAndBroken(tmp); }},
               {"file and checks", [](const std::filesystem::path &tmp) { testFileAndChecks(tmp); }},
               {"random words", [](const std::filesystem::path &tmp) { testRandomWords(tmp); }},
           });
