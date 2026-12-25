// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: demos (docs/engines/platformer/formats/demo.md),
// their file, played back the same, the engine's own player, and one
// recorded in the editor's try.

#include "common/stream.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/demo.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/engines/platformer/unit/editing.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
using namespace reluva::platformer::editing;

namespace {

// A demo's file: its presses as runs, read back the same; a damaged one is refused.
void testFile() {
    Demo demo;
    demo.level = "meadow.lvl";
    demo.skill = 2;
    demo.ticks.assign(30, kPressRight);
    demo.ticks.insert(demo.ticks.end(), 12, uint8_t(kPressRight | kPressJump));
    demo.ticks.insert(demo.ticks.end(), 5, 0);
    demo.ticks.push_back(uint8_t(kPressLeft | kPressUp | kPressDown | kPressPogo | kPressShoot));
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
    for (int bits = 0; bits < 128; ++bits)
        CHECK(demoPresses(demoControls(uint8_t(bits))) == bits);
}

World meadow(const Project &project) {
    const auto levels = sampleLevels();
    return World(levels[1].second, levels[1].first, builtinTiles(), project, kNormal, Carried{});
}

// A recorded demo plays the same each time, and ends with its presses; the engine's own player gets on through the
// level, the same each time, and stops after its twenty seconds.
void testPlay() {
    const Project project = sampleProject("");
    std::vector<uint8_t> presses;
    for (int t = 0; t < 600; ++t)
        presses.push_back(uint8_t(kPressRight | (t % 40 < 12 ? kPressJump : 0) | (t % 90 == 0 ? kPressShoot : 0)));
    const auto run = [&](const std::vector<uint8_t> &p) {
        DemoPlay play(meadow(project), p);
        int ticks = 0;
        while (play.tick())
            ++ticks;
        return std::pair{ticks, play.world().saveState()};
    };
    const auto first = run(presses);
    CHECK(first.first == 600 && first == run(presses));
    World by = meadow(project);
    for (const uint8_t p : presses) {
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

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.demo",
                                        {
                                            {"file", [](const std::filesystem::path &) { testFile(); }},
                                            {"play", [](const std::filesystem::path &) { testPlay(); }},
                                            {"record", [](const std::filesystem::path &tmp) { testRecord(tmp); }},
                                        });
