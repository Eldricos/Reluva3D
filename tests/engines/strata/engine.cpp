// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata as a whole, on a project of its own making: the basic engine
// test, run by ctest and CI. It plays the demo from the title through the
// menus into its first map, quicksaves and continues from it as the
// launcher would, then opens the level editor, draws a room, saves the
// map and undoes the room again, writing what happens into a record
// (tests/support/record.h), compared with
// tests/engines/strata/data/engine-record.txt.
//
//   reluva-tests strata.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/record.h"
#include "tests/support/test.h"

#include <utility>
#include <vector>

using namespace reluva;

namespace {

// No window: a script of events, each at its time, at 60 frames a second, and the window closed at the end.
class ScriptedSystem : public HeadlessSystem {
public:
    std::vector<std::pair<uint64_t, Event>> events;
    uint64_t quitAt = 0;

    bool pollEvent(Event &e) override {
        if (quitAt && getMillis() >= quitAt && !_quitSent) {
            _quitSent = true;
            e = {};
            e.type = EventType::kQuit;
            return true;
        }
        if (_next < events.size() && events[_next].first <= getMillis()) {
            e = events[_next++].second;
            return true;
        }
        return false;
    }
    void delayMillis(uint32_t) override { HeadlessSystem::delayMillis(16); }
    bool confirmQuit(const std::string &, bool, const std::string &) override { return true; }
    void setRelativeMouse(bool on) override { relative = on; }
    bool relative = false;

    // A key pressed at `at`, held for `hold`.
    void key(uint64_t at, uint32_t k, uint16_t mods = 0, uint64_t hold = 64) {
        Event e;
        e.type = EventType::kKeyDown;
        e.key = k;
        e.mods = mods;
        events.emplace_back(at, e);
        e.type = EventType::kKeyUp;
        events.emplace_back(at + hold, e);
    }
    void mouse(uint64_t at, EventType type, int x, int y) {
        Event e;
        e.type = type;
        e.button = MouseButton::kLeft;
        e.mouseX = x;
        e.mouseY = y;
        e.clicks = 1;
        events.emplace_back(at, e);
    }

private:
    size_t _next = 0;
    bool _quitSent = false;
};

GameTarget targetFor(const std::filesystem::path &dir, const std::filesystem::path &saves) {
    GameTarget t;
    t.target = "strata-test";
    t.engineId = "strata";
    t.gameId = "project";
    t.description = "Outpost Strata";
    t.path = dir;
    t.savePath = saves;
    return t;
}

int sectorsIn(const std::filesystem::path &dir, const char *map) {
    strata::Palette palette;
    strata::TextureSet textures(palette);
    strata::Project p;
    strata::Level level;
    if (strata::Project::load(dir, p) || strata::loadMap(p.mapFile(map), textures, level))
        return -1;
    return int(level.sectors.size());
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    const std::filesystem::path saves = tmp / "saves";
    test::Record rec;
    const MetaEngine *engine = findEngine("strata");
    if (!engine)
        return test::fail("strata isn't registered");
    rec.add("detect.empty", int64_t(engine->detect(tmp).size()));
    if (strata::writeStarterProject(dir, false))
        return test::fail("couldn't write the demo project");
    const auto found = engine->detect(dir);
    rec.add("detect.games", int64_t(found.size()));
    rec.add("detect.title", found.empty() ? "" : found[0].description);
    rec.add("verify", engine->verifyGameFiles("project", dir) ? "failed" : "ok");
    rec.add("saves.before", int64_t(engine->savedGames(targetFor(dir, saves)).size()));

    // The title, New Game, Standard issue, a walk, a quicksave, the window closed.
    {
        ScriptedSystem sys;
        sys.key(500, key::kReturn);
        sys.key(900, key::kReturn);
        sys.key(2000, 'w', 0, 800);
        sys.key(3200, key::kF1 + 5); // F6
        sys.quitAt = 4000;
        const GameTarget target = targetFor(dir, saves);
        auto game = engine->create(sys, target);
        const Error e = game->run();
        rec.add("play.run", e ? "failed: " + e.message : "ok");
        rec.add("play.size", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
        rec.add("play.title", sys.title());
        rec.add("play.frames", int64_t(sys.frames()));
    }
    const auto saved = engine->savedGames(targetFor(dir, saves));
    rec.add("saves.after", int64_t(saved.size()));
    rec.add("saves.first", saved.empty() ? "" : saved[0].id);

    // Continue Game: the quicksave, and one that isn't there.
    {
        ScriptedSystem sys;
        sys.quitAt = 1000;
        GameTarget target = targetFor(dir, saves);
        target.resumeSave = "quick";
        const Error e = engine->create(sys, target)->run();
        rec.add("resume.quick", e ? "failed: " + e.message : "ok");
        ScriptedSystem none;
        none.quitAt = 1000;
        target.resumeSave = "slot5";
        rec.add("resume.missing", engine->create(none, target)->run() ? "refused" : "ran");
    }

    // The editor: a rectangle drawn where map01 has nothing, saved, then undone and saved again.
    const int before = sectorsIn(dir, "map01");
    {
        ScriptedSystem sys;
        sys.key(400, 'r');
        sys.mouse(700, EventType::kMouseMove, 720, 640);
        sys.mouse(720, EventType::kMouseDown, 720, 640);
        sys.mouse(760, EventType::kMouseMove, 800, 700);
        sys.mouse(800, EventType::kMouseMove, 880, 740);
        sys.mouse(840, EventType::kMouseUp, 880, 740);
        sys.key(1000, 's', keymod::kCtrl);
        sys.quitAt = 1400;
        GameTarget target = targetFor(dir, saves);
        target.settings["strata_start"] = "editor";
        const Error e = engine->create(sys, target)->run();
        rec.add("editor.run", e ? "failed: " + e.message : "ok");
    }
    rec.add("editor.drawn", int64_t(sectorsIn(dir, "map01") - before));
    {
        ScriptedSystem sys;
        sys.key(400, 'z', keymod::kCtrl);
        sys.key(600, 'z', keymod::kCtrl); // nothing more to undo: says so, changes nothing
        sys.key(800, 's', keymod::kCtrl);
        sys.quitAt = 1200;
        GameTarget target = targetFor(dir, saves);
        target.settings["strata_start"] = "editor";
        engine->create(sys, target)->run();
    }
    // A new run of the editor has nothing to undo: the room stays.
    rec.add("editor.after_new_run", int64_t(sectorsIn(dir, "map01") - before));
    rec.add("verify.after", engine->verifyGameFiles("project", dir) ? "failed" : "ok");
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/strata/data/engine-record.txt", "strata.engine",
              "tests/engines/strata/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("strata.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
