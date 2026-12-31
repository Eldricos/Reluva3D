// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: demos (docs/engines/platformer/formats/demo.md),
// their file, played back the same, the engine's own player against a plain
// one and giving up, and one recorded in the editor's try.

#include "common/random.h"
#include "common/stream.h"
#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/demo.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/support/test.h"

#if RELUVA_PLATFORMER_EDITOR
#include "engines/platformer/editor/editor.h"
#include "tests/engines/platformer/unit/editing.h"
#endif

#include <algorithm>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
#if RELUVA_PLATFORMER_EDITOR
using namespace reluva::platformer::editing;
#endif

namespace {

// A demo's file: its presses as runs, read back the same; a damaged one is refused.
void testFile() {
    Demo demo;
    demo.level = "meadow.lvl";
    demo.skill = 2;
    demo.ticks.assign(30, kPressRight);
    demo.ticks.insert(demo.ticks.end(), 12, DemoTick(kPressRight | kPressJump));
    demo.ticks.insert(demo.ticks.end(), 5, 0);
    demo.ticks.push_back(DemoTick(kPressLeft | kPressUp | kPressDown | kPressPogo | kPressShoot));
    const std::string text = writeDemo(demo);
    CHECK(text.find("[presses]\n30 R\n12 RJ\n5 -\n1 LUDPS\n") != std::string::npos);
    Demo back;
    CHECK(!parseDemo(text, back) && back == demo);
    demo.fromSpot = true;
    demo.startX = 1000;
    demo.startY = 2048;
    CHECK(!parseDemo(writeDemo(demo), back) && back == demo);

    for (const char *bad : {"[presses]\n3 R\n", "[demo]\nlevel=../x.lvl\n", "[demo]\nlevel=a.lvl\nskill=3\n",
                            "[demo]\nlevel=a.lvl\nstart=1\n", "[demo]\nlevel=a.lvl\n[presses]\n3 Q\n",
                            "[demo]\nlevel=a.lvl\n[presses]\n0 R\n", "[demo]\nlevel=a.lvl\n[presses]\n3\n",
                            "[demo]\nlevel=a.lvl\n[presses]\n36000 R\n36000 R\n"})
        CHECK(parseDemo(bad, back) && back == Demo());
    // The presses and the controls are one for one.
    for (int bits = 0; bits < 1024; ++bits)
        CHECK(demoPresses(demoControls(DemoTick(bits))) == bits);
}

World meadow(const Project &project) {
    const auto levels = sampleLevels();
    return World(levels[1].second, levels[1].first, builtinTiles(), project, kNormal, Carried{});
}

// A recorded demo plays the same each time, and ends with its presses; the engine's own player gets on through the
// level, the same each time, and stops after its twenty seconds.
void testPlay() {
    const Project project = sampleProject("");
    std::vector<DemoTick> presses;
    for (int t = 0; t < 600; ++t)
        presses.push_back(DemoTick(kPressRight | (t % 40 < 12 ? kPressJump : 0) | (t % 90 == 0 ? kPressShoot : 0)));
    const auto run = [&](const std::vector<DemoTick> &p) {
        DemoPlay play(meadow(project), p);
        int ticks = 0;
        while (play.tick())
            ++ticks;
        return std::pair{ticks, play.world().saveState()};
    };
    const auto first = run(presses);
    CHECK(first.first == 600 && first == run(presses));
    World by = meadow(project);
    for (const DemoTick p : presses) {
        by.tick(demoControls(p));
        if (by.outcome() == Outcome::kDied)
            by.respawn();
    }
    CHECK(first.second == by.saveState());

    const auto own = run({});
    CHECK(own.first == kOwnDemoTicks && own == run({}));
    DemoPlay play(meadow(project), {});
    const int startX = play.world().player().x;
    for (int t = 0; t < 10 * kTicksPerSecond; ++t)
        play.tick();
    CHECK(play.world().player().x > startX + 20 * kTileUnits);
}

// A plain player to measure the engine's against: right all the way, jumping at walls, gaps and enemies close
// ahead and when held up a while, shooting at enemies further on.
class PlainPlayer {
public:
    Controls next(const World &world) {
        const Player &p = world.player();
        Controls in;
        in.right = true;
        _stuck = p.x == _lastX ? _stuck + 1 : 0;
        _lastX = p.x;
        const int ahead = (p.x + kPlayerHalfWidth + kTileUnits / 2) >> 8;
        bool wall = false;
        for (int ty = (p.y - kPlayerHeight) >> 8; ty <= (p.y - 1) >> 8; ++ty)
            wall = wall || (world.tileAt(ahead, ty).solid & side::kLeft) != 0;
        const bool gap = !(world.tileAt(ahead, p.y >> 8).solid & side::kTop) &&
                         !(world.tileAt(ahead, (p.y >> 8) + 1).solid & side::kTop);
        bool near = false;
        bool far = false;
        for (const Actor &a : world.actors()) {
            if (!a.alive || a.state == kStunned || !isEnemyType(a.type) || a.x < p.x ||
                std::abs(a.y - p.y) > kTileUnits)
                continue;
            near = near || a.x - p.x < 3 * kTileUnits;
            far = far || a.x - p.x < 8 * kTileUnits;
        }
        _shootWait = std::max(0, _shootWait - 1);
        if (far && _shootWait == 0) {
            in.shoot = true;
            _shootWait = 40;
        }
        if (_jumpLeft > 0) {
            --_jumpLeft;
            in.jump = true;
        } else if (!_jumped && p.state == PlayerState::kGround && (wall || gap || near || _stuck > 20)) {
            _jumpLeft = 13;
            in.jump = true;
            _stuck = 0;
        }
        _jumped = in.jump;
        return in;
    }

private:
    int _jumpLeft = 0;
    bool _jumped = false;
    int _shootWait = 0;
    int _lastX = 0;
    int _stuck = 0;
};

// How a player got on in a level over the engine's demo time: the furthest right it got, whether it got out at the
// exit, the lives it lost, and the ticks it played.
struct Run {
    int furthest = 0;
    bool exited = false;
    int died = 0;
    int ticks = 0;

    bool operator==(const Run &) const = default;
};

Run plainRun(World world) {
    PlainPlayer player;
    Run run;
    for (; run.ticks < kOwnDemoTicks && world.outcome() != Outcome::kExited; ++run.ticks) {
        world.tick(player.next(world));
        if (world.outcome() == Outcome::kDied) {
            world.respawn();
            ++run.died;
        }
        run.furthest = std::max(run.furthest, world.player().x);
    }
    run.exited = world.outcome() == Outcome::kExited;
    return run;
}

// The engine's player, never off the level's left edge.
Run ownRun(World world) {
    DemoPlay play(std::move(world), {});
    Run run;
    for (bool going = true; going;) {
        going = play.tick();
        ++run.ticks;
        const Player &p = play.world().player();
        run.furthest = std::max(run.furthest, p.x);
        // DemoPlay puts it back at once, safe a while.
        run.died += p.safeTicks == kRespawnSafeTicks ? 1 : 0;
        CHECK(p.x - kPlayerHalfWidth >= 0);
    }
    run.exited = play.world().outcome() == Outcome::kExited;
    return run;
}

// A level of the genre's simplest kind, made from `seed`: a floor 100 tiles long, right to an exit, broken by gaps
// to jump, steps up and down, spikes and walkers, and a wall that only the pogo stick's high bounce gets over.
Level madeLevel(uint32_t seed) {
    std::mt19937 rng(seed);
    Level level;
    level.create(100, 20);
    level.name = "Made";
    const auto column = [&](int x, int top) {
        for (int y = top; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == top ? tile::kGrass : tile::kDirt);
    };
    int top = 14;
    int x = 0;
    for (; x < 8; ++x)
        column(x, top);
    level.objects.push_back({"start", 2, top - 1, 1, 1, {}});
    bool walled = false;
    while (x < 90) {
        const uint32_t kind = random::below(rng, 6);
        if (kind == 0 || kind == 5) {
            // A gap of two or three.
            x += 2 + int(random::below(rng, 2));
        } else if (kind == 1) {
            // A step up or down of one to three.
            const int by = 1 + int(random::below(rng, 3));
            top = std::clamp(top + (random::below(rng, 2) ? by : -by), 9, 16);
        } else if (kind == 2) {
            column(x, top);
            column(x + 1, top);
            level.setTile(kFrontPlane, x, top - 1, tile::kSpikes);
            level.setTile(kFrontPlane, x + 1, top - 1, tile::kSpikes);
            x += 2;
        } else if (kind == 3) {
            level.objects.push_back({"walker", x + 3, top - 1, 1, 1, {}});
        } else if (kind == 4 && !walled) {
            walled = true;
            column(x, top);
            column(x + 1, top);
            for (int y = top - 4; y < top; ++y)
                level.setTile(kFrontPlane, x + 1, y, tile::kStone);
            column(x + 2, top);
            x += 3;
        }
        for (const int end = x + 4; x < end; ++x)
            column(x, top);
    }
    for (; x < level.width; ++x)
        column(x, top);
    level.objects.push_back({"exit", 95, top - 2, 1, 2, {}});
    return level;
}

World worldOf(const Level &level, const std::string &file, const Project &project) {
    return World(level, file, builtinTiles(), project, kNormal, Carried{});
}

// The engine's player against a plain one, in the sample's levels and in made ones: it gets well further in the
// sample's first, out of the one it can see the way through, and out of most of the made ones, or further than
// the plain one; the same each time.
void testFurther() {
    const Project project = sampleProject("");
    const auto levels = sampleLevels();
    const auto level = [&](const std::string &file) {
        for (const auto &[f, l] : levels)
            if (f == file)
                return worldOf(l, f, project);
        CHECK(!"a level of the sample's");
        return worldOf(levels[1].second, levels[1].first, project);
    };
    const Run first = ownRun(level("meadow.lvl"));
    CHECK(first.furthest >= plainRun(level("meadow.lvl")).furthest + 20 * kTileUnits);
    CHECK(first == ownRun(level("meadow.lvl")));
    CHECK(ownRun(level("grotto.lvl")).exited);
    int exited = 0;
    for (uint32_t seed = 1; seed <= 8; ++seed) {
        const Level made = madeLevel(seed);
        const Run own = ownRun(worldOf(made, "made.lvl", project));
        const Run plain = plainRun(worldOf(made, "made.lvl", project));
        CHECK(own.exited || own.furthest >= plain.furthest + 10 * kTileUnits);
        CHECK(own == ownRun(worldOf(made, "made.lvl", project)));
        exited += own.exited ? 1 : 0;
    }
    CHECK(exited >= 6);
}

// With the exit behind a wall it can't get over, it gives up well before its time, having lost no life.
void testStuck() {
    const Project project = sampleProject("");
    Level level;
    level.create(40, 20);
    level.name = "Shut";
    for (int x = 0; x < level.width; ++x)
        for (int y = 14; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, tile::kDirt);
    for (int y = 0; y < 14; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kStone);
    level.objects.push_back({"start", 2, 13, 1, 1, {}});
    level.objects.push_back({"exit", 30, 12, 1, 2, {}});
    const Run run = ownRun(worldOf(level, "shut.lvl", project));
    CHECK(run.ticks < kOwnDemoTicks / 2 && !run.exited && run.died == 0);
    CHECK(run.furthest >= 18 * kTileUnits);
}

#if RELUVA_PLATFORMER_EDITOR
// F9 in the editor's try starts the level again and records it; F9 again saves it in demos/, named for the level,
// and it plays back to where the trial got to. Esc saves one being recorded.
void testRecord(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    e.sys.key(key::kF1 + 4);
    CHECK(ed.step());
    for (int i = 0; i < 50; ++i)
        ed.step();
    e.sys.key(key::kF1 + 8);
    CHECK(ed.step() && ed.recording());
    Event down;
    down.type = EventType::kKeyDown;
    down.key = key::kRight;
    e.sys.events.push_back(down);
    for (int i = 0; i < 1500; ++i)
        ed.step();
    const std::vector<std::string> reached = ed.trial()->saveState();
    e.sys.key(key::kF1 + 8);
    CHECK(ed.step() && !ed.recording() && ed.testing());
    std::string text;
    Demo demo;
    CHECK(readText(e.target.path / kDemosFolder / "level1.txt", text) && !parseDemo(text, demo));
    CHECK(demo.level == "level1.lvl" && demo.skill == kNormal && !demo.fromSpot && demo.ticks.size() > 100);
    CHECK(demo.ticks.back() == kPressRight);
    Project project;
    CHECK(!loadProject(e.target.path, project));
    Carried carried;
    carried.lives = project.lives;
    carried.ammo = project.ammo;
    carried.nextLife = project.extraLife;
    DemoPlay play(World(e.level(), "level1.lvl", builtinTiles(), project, demo.skill, carried), demo.ticks);
    while (play.tick()) {}
    CHECK(play.world().saveState() == reached);

    // Recording again, then Esc: saved over it, and said to be.
    e.sys.key(key::kF1 + 8);
    CHECK(ed.step() && ed.recording());
    for (int i = 0; i < 100; ++i)
        ed.step();
    e.sys.key(key::kEscape);
    CHECK(ed.step() && !ed.testing());
    CHECK(ed.status() == "Back from trying the level; Demo saved as demos/level1.txt");
    Demo again;
    CHECK(readText(e.target.path / kDemosFolder / "level1.txt", text) && !parseDemo(text, again) && again != demo);
    CHECK((demoFiles(e.target.path) == std::vector<std::string>{"level1.txt"}));

    // With the level changed and not saved, none is recorded: the title screen would play it on the level as saved.
    e.sys.click(200, 150);
    CHECK(ed.step() && ed.dirty());
    e.sys.key(key::kF1 + 4);
    CHECK(ed.step() && ed.testing());
    e.sys.key(key::kF1 + 8);
    CHECK(ed.step() && !ed.recording());
    e.sys.key(key::kEscape);
    CHECK(ed.step() && ed.status() == "Back from trying the level");
    std::string after;
    CHECK(readText(e.target.path / kDemosFolder / "level1.txt", after) && after == text);
}

// A game without weapons or items records none of their presses, whatever's pressed, so that its demo is as one
// from before there were any; one with them records them.
void testRecordGameControls(const std::filesystem::path &tmp) {
    Controls all;
    all.weapon = all.item = all.nextItem = all.jump = true;
    CHECK(demoPresses(all, Project{}) == kPressJump);
    Project armed;
    armed.weapons.push_back(Weapon{});
    armed.items.push_back(ItemType{});
    CHECK(demoPresses(all, armed) == (kPressJump | kPressWeapon | kPressItem | kPressNextItem));

    Editing e(tmp);
    Editor &ed = e.ed();
    e.sys.key(key::kF1 + 4);
    CHECK(ed.step());
    e.sys.key(key::kF1 + 8);
    CHECK(ed.step() && ed.recording());
    for (const uint32_t k : {uint32_t(key::kRShift), uint32_t('b'), uint32_t(key::kTab)}) {
        Event down;
        down.type = EventType::kKeyDown;
        down.key = k;
        e.sys.events.push_back(down);
    }
    for (int i = 0; i < 60; ++i)
        ed.step();
    e.sys.key(key::kF1 + 8);
    CHECK(ed.step() && !ed.recording());
    std::string text;
    Demo demo;
    CHECK(readText(e.target.path / kDemosFolder / "level1.txt", text) && !parseDemo(text, demo));
    CHECK(!demo.ticks.empty() && std::none_of(demo.ticks.begin(), demo.ticks.end(), [](DemoTick t) {
        return (t & (kPressWeapon | kPressItem | kPressNextItem)) != 0;
    }));
}
#endif

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.demo",
           {
               {"file", [](const std::filesystem::path &) { testFile(); }},
               {"play", [](const std::filesystem::path &) { testPlay(); }},
#if RELUVA_PLATFORMER_EDITOR
               {"record", [](const std::filesystem::path &tmp) { testRecord(tmp); }},
               {"record game controls", [](const std::filesystem::path &tmp) { testRecordGameControls(tmp); }},
#endif
               {"further", [](const std::filesystem::path &) { testFurther(); }},
               {"stuck", [](const std::filesystem::path &) { testStuck(); }},
           });
