// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/sparkal/data/engine-record.txt.
//
//   reluva-tests sparkal.engine [--update]
//
// It imports a CD of its own, recognises what's imported, takes the data
// viewer through its cities, models, pictures and fonts, and starts the
// game, whose program (a stand-in) can't load: add steps as the engine
// learns more (see tests/engines/idtech3/engine.cpp), then --update and
// review the record.

#include "common/headless_system.h"
#include "common/stream.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <fstream>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << file.filename().string();
}

// Each event given once the frame before it has been shown, its label
// (if any) recording that frame's hash.
class ScriptedSystem : public HeadlessSystem {
public:
    ScriptedSystem(test::Record &rec, std::vector<std::pair<std::string, Event>> script)
        : _rec(rec), _script(std::move(script)) {}

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        _screen = s;
    }

    bool pollEvent(Event &ev) override {
        if (frames() == _lastFrame || _next >= _script.size())
            return false;
        _lastFrame = frames();
        const auto &[label, scripted] = _script[_next++];
        if (!label.empty())
            _rec.add(label, test::Hash().bytes(_screen.pixels).hex());
        ev = scripted;
        return true;
    }

private:
    test::Record &_rec;
    std::vector<std::pair<std::string, Event>> _script;
    size_t _next = 0;
    int _lastFrame = 0; // the first event waits for the first frame
    Surface _screen;
};

Event keyDown(uint32_t k) {
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = k;
    return ev;
}

Event mouseAt(int x, int y) {
    Event ev;
    ev.type = EventType::kMouseMove;
    ev.mouseX = x;
    ev.mouseY = y;
    return ev;
}

// The viewer on the imported game: its first city, which doesn't read;
// the next, with its hill (row 3, column 5) under the mouse, in each
// layer; then the models: the pyramid, in wires, turned, and the
// textured square, then without its texture; then the pictures: one that doesn't read, a texture file's
// first two, and a Windows bitmap; then a font, with its characters'
// rectangles and without; then SCURK's tiles, the first picked, then the
// second; then a scenario on its city, and a car; Esc leaves.
void viewerTest(test::Record &rec, const std::filesystem::path &dir) {
    const MetaViewer *viewer = findViewer("sparkal");
    if (!viewer)
        return test::fail("sparkal has no viewer");
    ScriptedSystem sys(rec, {{"", mouseAt(376 + 5 * 5 + 2, 40 + 3 * 5 + 2)},
                             {"viewer.damaged", keyDown(key::kDown)},
                             {"viewer.city", keyDown('l')},
                             {"viewer.buildings", keyDown('l')},
                             {"viewer.zones", keyDown(key::kTab)},
                             {"viewer.model", keyDown('w')},
                             {"viewer.wires", keyDown('w')},
                             {"", keyDown(key::kRight)},
                             {"viewer.turned", keyDown(key::kDown)},
                             {"viewer.square", keyDown('t')},
                             {"viewer.untextured", keyDown(key::kTab)},
                             {"viewer.damaged-picture", keyDown(key::kDown)},
                             {"viewer.textures", keyDown(key::kRight)},
                             {"viewer.next-texture", keyDown(key::kDown)},
                             {"viewer.bitmap", keyDown(key::kTab)},
                             {"viewer.font", keyDown('r')},
                             {"viewer.font-plain", keyDown(key::kTab)},
                             {"viewer.tiles", keyDown(key::kRight)},
                             {"viewer.next-tile", keyDown(key::kTab)},
                             {"viewer.scenario", keyDown(key::kDown)},
                             {"viewer.car", keyDown(key::kEscape)}});
    GameTarget target;
    target.engineId = "sparkal";
    target.gameId = "streets";
    target.path = dir;
    const Error e = viewer->create(sys, target)->run();
    rec.add("viewer.result", e ? "error: " + e.message : std::string("ok"));
}

// Played: the program on a thread of its own, here a stand-in that isn't
// one, which the engine says rather than hanging.
void playTest(test::Record &rec, const std::filesystem::path &dir, const std::filesystem::path &save) {
    HeadlessSystem sys;
    GameTarget target;
    target.engineId = "sparkal";
    target.gameId = "streets";
    target.path = dir;
    target.savePath = save;
    target.description = "Streets of SimCity";
    const Error e = findEngine("sparkal")->create(sys, target)->run();
    rec.add("play.result", e ? "error: " + e.message : std::string("ok"));
    rec.add("play.shown", static_cast<int64_t>(sys.frames() > 0));
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path cd = tmp / "cd";
    for (const char *name : {"SETUP.EXE", "exe/Streets.exe", "exe/SMACKW32.DLL", "GEO/SIM3D2.MAX", "GEO/SIM3D3.MAX",
                             "SMK/intro.smk", "Cities/Broken.sc2", "SOUND/RADIO/jazz.wav", "BMP/BUTTON.BMP"})
        touch(cd / name);
    if (!writeFile(cd / "Cities" / "Tutorial.sc2", sparkal::testdata::file(sparkal::testdata::city("Tutorial"))))
        return test::fail("can't write the city");
    if (!writeFile(cd / "GEO" / "SIM3D1.MAX", sparkal::testdata::modelFile("sim3d1", sparkal::testdata::models())))
        return test::fail("can't write the models");
    using sparkal::testdata::picture;
    if (!writeFile(cd / "BMP" / "SIM3D.BMP", sparkal::testdata::textureFile(
                                                 {picture(16, 4), picture(4, 16), picture(8, 8), picture(8, 8, 32)})) ||
        !writeFile(cd / "BMP" / "WHEEL.BMP", sparkal::testdata::windowsBitmap(12, 7)))
        return test::fail("can't write the pictures");
    const std::string def = sparkal::testdata::fontDef("sans.bmp");
    std::filesystem::create_directories(cd / "FONTS");
    if (!writeFile(cd / "FONTS" / "SANS.DEF", std::vector<uint8_t>(def.begin(), def.end())) ||
        !writeFile(cd / "FONTS" / "SANS.BMP", sparkal::testdata::windowsBitmap(12, 7)))
        return test::fail("can't write the font");
    using sparkal::testdata::TestTile;
    const TestTile block{7, 4, 3, {{1, 2, 3, 4}, {0, 200, 200}, {0, 0, 100, 100}}};
    const TestTile dot{507, 2, 2, {{}, {0, 150}}, true};
    if (!writeFile(cd / "exe" / "TILES.DB", sparkal::testdata::tileSet({block, dot})) ||
        !writeFile(cd / "exe" / "WINSCURK.EXE", sparkal::testdata::scurkProgram()))
        return test::fail("can't write SCURK's tiles");
    std::filesystem::create_directories(cd / "scenarios" / "Race");
    std::filesystem::create_directories(cd / "Games" / "Stock Cars");
    if (!writeFile(cd / "scenarios" / "Race" / "Race01.scn", sparkal::testdata::scenarioFile()) ||
        !writeFile(cd / "Games" / "Stock Cars" / "Test 1.car", sparkal::testdata::carFile()))
        return test::fail("can't write the scenario and the car");
    test::Record rec;
    const MetaEngine *engine = findEngine("sparkal");
    if (!engine)
        return test::fail("sparkal isn't registered");
    rec.add("detect.cd", static_cast<int64_t>(engine->detect(cd).size()));
    const std::vector<ImportPlan> plans = engine->planImport(cd);
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (plans.empty())
        return test::fail("the CD isn't offered for importing");
    rec.add("import.files", static_cast<int64_t>(plans[0].files.size()));
    rec.add("import.bytes", static_cast<int64_t>(plans[0].totalBytes()));
    rec.add("import.game", plans[0].game.description);
    const std::filesystem::path dir = tmp / "game";
    if (Error e = runImport(plans[0], dir, [](uint64_t, uint64_t) { return true; }))
        return test::fail("import: " + e.message);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    viewerTest(rec, dir);
    playTest(rec, dir, tmp / "save");
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/sparkal/data/engine-record.txt", "sparkal.engine",
              "tests/engines/sparkal/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
