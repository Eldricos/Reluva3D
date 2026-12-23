// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/ishell/data/engine-record.txt.
//
//   reluva-tests ishell.engine [--update]
//
// The title made here has The Crystal Key's documents by name, as going on
// from a saved game goes through them, and little in each: a timer for the
// logos, a menu a click plays from, and a game of one scene that "s" saves.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/ishell/archive.h"
#include "tests/engines/ishell/scene_writer.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <fstream>
#include <stdexcept>

using namespace reluva;

namespace {

// The headless System with a player: events at given times. It keeps a checksum of each new screen shown.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    test::Hash screens;
    int changes = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        if (s.pixels == _last)
            return;
        _last = s.pixels;
        screens.bytes(s.pixels);
        changes++;
    }
    bool pollEvent(Event &ev) override {
        if (_next >= inputs.size() || inputs[_next].at > getMillis())
            return false;
        ev = inputs[_next++].event;
        return true;
    }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        constexpr uint64_t kPastEveryTest = 20000;
        if (getMillis() > kPastEveryTest)
            throw std::runtime_error("the title never ended");
    }

private:
    std::vector<uint8_t> _last;
    size_t _next = 0;
};

Event mouse(EventType type, int x, int y) {
    Event ev;
    ev.type = type;
    ev.mouseX = x;
    ev.mouseY = y;
    if (type != EventType::kMouseMove)
        ev.button = MouseButton::kLeft;
    return ev;
}

Event key(uint32_t k) {
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = k;
    return ev;
}

Event typed(char c) {
    Event ev;
    ev.type = EventType::kTextInput;
    ev.text[0] = c;
    return ev;
}

std::string page(const char *colour, const std::string &more, const std::string &events) {
    return std::string("module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Kind is DrawOpaque; ") + colour +
           " is 65535; " + more + "\nEvents is [" + events + "];\nend;\n";
}

std::string goTo(const char *document) {
    return std::string("cBrowseCommand with URL is \"") + document + "\"; URLOption is GetDiskURL; end";
}

std::string on(const char *event, const std::string &commands) {
    return std::string(event) + " with Commands is [" + commands + "]; end";
}

void makeInstall(const std::filesystem::path &dir) {
    const std::string saves = "object oSaves is cASTable\nwith\nURL is \"Content/gmsv.tab\"; URLOption is GetDiskURL;\n"
                              "end;\n";
    const std::string wasRestoring = "cIfCookieCommand with CookieName is \"menuChoice\"; Value is \"restore\"; ";
    ishell::test::writeArchive(
        dir / "Content",
        {{"001_MAIN.K", page("Red", "", on("cOffscreenEvent", goTo("Content/001_LogoVars.k")))},
         {"001_LOGOVARS.K", page("Green", "Duration is 60; TimeScale is 60;",
                                 on("cOnscreenEvent", "cRunCommand with end") + ", " +
                                     on("cFinishedEvent", goTo("Content/001_Choice.k")))},
         {"001_CHOICE.K",
          page("Blue", "",
               on("cOffscreenEvent", wasRestoring + "Commands is [" + goTo("Content/005_Game.k") + "]; end") + ", " +
                   on("cMouseDownEvent", goTo("Content/005_Game.k")))},
         {"001_RESTORE.K",
          page("Red", "Elements is [oSaves];",
               "cTokenEvent with MessageData is \"restoreGame\"; Commands is [cASTableDoRowCommand with Target is "
               "oSaves; SelectionMode is SelectFirstThat; ColumnCookie is \"tID\"; Value is \"x\"; ValueFlag is true; "
               "end, cBackCommand with end]; end") +
              saves},
         {"005_GAME.K",
          page("Red", "Elements is [oSaves, oView];",
               on("cOffscreenEvent", "cIfCookieCommand with CookieName is \"tcurrentQTVR\"; Value is \"plat\"; "
                                     "Commands is [cSetVRCommand with Target is oView; Kind is 2; Value is 20; end]; "
                                     "end") +
                   ", cKeyboardEvent with Value is \"s\"; Commands is ["
                   "cDoCookieCommand with CookieName is \"tID\"; Value is \"1\"; end, "
                   "cDoCookieCommand with CookieName is \"tDesc\"; Value is \"One\"; end, "
                   "cDoCookieCommand with CookieName is \"tcurrentQTVR\"; Value is \"plat\"; end, "
                   "cASTableDoRowCommand with Target is oSaves; SelectionMode is SelectFirst; OperationMode is "
                   "SetRow; end, cASTableDoTableCommand with Target is oSaves; end]; end, "
                   "cKeyboardEvent with Value is \"q\"; Commands is [cQuitCommand with end]; end") +
              "object oView is cVRElement\nwith\nX is 100; Y is 100; Width is 16; Height is 8; "
              "URL is \"Media/102_Plat/platnew.scene\"; CurrentNode is 10; Pan is 45;\nend;\n" +
              saves}});
    const auto write = [&](const std::string &name, const std::string &text) {
        std::filesystem::create_directories((dir / name).parent_path());
        std::ofstream(dir / name, std::ios::binary) << text;
    };
    write("The Crystal Key v11.exe", "MZ");
    write("Content/gmsv.tab", "\t3\t1\rtID\ttDesc\ttcurrentQTVR\rINTEGER\tSTRING\tSTRING\r1\t<Empty>\t0\r");
    for (const char *scene : {"102_Out/world1", "102_Plat/platnew", "102_Jung/jung", "102_City/city", "102_Ship/ship2"})
        ishell::test::writeScene(dir / "Content/Media" / (std::string(scene) + ".scene"));
    for (const char *moves :
         {"out", "outh", "gate", "gateh", "platnew", "plath", "jung", "jungh", "city", "cityh", "ship", "shiph"})
        write(std::string("Content/Media/") + moves + ".txt", "a1to2\tb.mov\r");
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    makeInstall(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("ishell");
    if (!engine)
        return test::fail("ishell isn't registered");
    const std::vector<DetectedGame> found = engine->detect(dir);
    rec.add("detect", found.empty() ? "(none)" : found[0].gameId + ": " + found[0].description);

    GameTarget target{"crystalkey", "ishell", "crystalkey", "The Crystal Key", dir, tmp / "saves", {}, {}};
    const auto run = [&](const std::string &step, const std::vector<PlayingSystem::Input> &inputs) {
        PlayingSystem sys;
        sys.inputs = inputs;
        const Error err = engine->create(sys, target)->run();
        rec.add(step + ".result", err ? "error: " + err.message : std::string("ok"));
        rec.add(step + ".screens", std::to_string(sys.changes) + " " + sys.screens.hex());
        rec.add(step + ".time", int64_t(sys.getMillis()));
        rec.add(step + ".saves", int64_t(engine->savedGames(target).size()));
        if (step == "play")
            rec.add("window", std::to_string(sys.width()) + "x" + std::to_string(sys.height()) + " " + sys.title());
    };
    // Through the logos to the menu, into the game, a turn of the view, a save, and quitting by the title's own key.
    run("play", {{1500, mouse(EventType::kMouseMove, 300, 300)},
                 {1600, mouse(EventType::kMouseDown, 300, 300)},
                 {1700, mouse(EventType::kMouseUp, 300, 300)},
                 {2000, mouse(EventType::kMouseMove, 108, 104)},
                 {2100, mouse(EventType::kMouseDown, 108, 104)},
                 {2200, mouse(EventType::kMouseMove, 140, 104)},
                 {2600, mouse(EventType::kMouseUp, 140, 104)},
                 {3000, key('s')},
                 {3500, typed('q')}});
    // Straight to the game saved, at its other node.
    target.resumeSave = "1";
    run("resume", {{500, Event{EventType::kReturnToLauncher}}});
    target.resumeSave = "2";
    run("resume-missing", {});

    // The viewer: a document scrolled, then the places, the second one turned in with its hot spots hidden.
    if (const MetaViewer *viewer = findViewer("ishell")) {
        PlayingSystem sys;
        sys.inputs = {{100, key(key::kRight)}, {200, key(key::kDown)}, {300, key(key::kTab)}, {400, key(key::kRight)},
                      {500, key('d')},         {600, key('h')},        {700, key(key::kTab)}, {800, key(key::kEscape)}};
        const Error err = viewer->create(sys, target)->run();
        rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
        rec.add("viewer.screens", std::to_string(sys.changes) + " " + sys.screens.hex());
    } else {
        rec.fail("viewer", "none");
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/ishell/data/engine-record.txt", "ishell.engine",
              "tests/engines/ishell/engine.cpp");
}

void verifyTest(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install");
    test::checkVerifyGameFiles("ishell", "crystalkey", tmp / "install", "Content/Media/102_City/city.scene",
                               "Content/Media/102_Jung/jung.scene", "Content/Media/102_Out/world1.scene");
    makeInstall(tmp / "second");
    test::checkVerifyGameFiles("ishell", "crystalkey", tmp / "second", "Content/Media/ship.txt", "Content/MEDIADB.IN1",
                               "Content/gmsv.tab");
}

} // namespace

static const reluva::test::Suite
    kSuite("ishell.engine", {
                                {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                {"verify game files", [](const std::filesystem::path &tmp) { verifyTest(tmp); }},
                            });
