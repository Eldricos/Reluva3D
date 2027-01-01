// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Torque Game Builder as a whole, without any game's files: the basic engine
// test, run by ctest and CI. It makes a small game of its own, takes the
// engine through what playing does, and writes what happens into a record
// (counts, checksums: tests/support/record.h), compared with
// tests/engines/tgb/data/engine-record.txt.
//
//   reluva-tests tgb.engine [--update]
//
// A made-up game is played (game_writer.h's), and the data viewer is taken
// through every page. Add steps as the engine learns to run its games.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/tgb/game_writer.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <stdexcept>

using namespace reluva;

namespace {

// The headless System with someone who plays, and a checksum of the screen before each thing they do.
class PlayingSystem : public HeadlessSystem {
public:
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        shown = test::Hash().bytes(s.pixels).hex();
        // The made-up pointer's yellow, which nothing else has.
        showsPointer = false;
        for (int y = 0; y < s.h; y++)
            for (int x = 0; x < s.w; x++)
                if (const uint8_t *const pixel = s.row(y) + ptrdiff_t(x) * 4;
                    pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 0)
                    showsPointer = true;
    }
    bool pollEvent(Event &ev) override {
        constexpr uint64_t kLongest = 60000;
        if (getMillis() > kLongest)
            throw std::runtime_error("the game never ended");
        if (_next >= events.size() || getMillis() < events[_next].first)
            return false;
        ev = events[_next++].second;
        screens.push_back(shown);
        hasLeft = ev.type == EventType::kQuit;
        return true;
    }
    void setTextInput(bool on) override { takesText = on; }
    bool readGamepad(int index, GamepadState &out) override {
        if (index != 0 || !hasPad)
            return false;
        // To the button at the left, and a press of it.
        constexpr uint64_t kAcross = 532;
        constexpr uint64_t kUp = 320;
        out = {};
        out.axes[0] = getMillis() < kAcross ? -1.0F : 0.0F;
        out.axes[1] = getMillis() < kUp ? -0.8F : 0.0F;
        out.buttons = getMillis() > kAcross + 100 && getMillis() < kAcross + 150 ? 1 : 0;
        return true;
    }

    std::vector<std::pair<uint64_t, Event>> events; // each at its time
    std::vector<std::string> screens;               // before each event
    std::string shown;
    bool takesText = false;
    bool hasLeft = false;
    bool hasPad = false;
    bool showsPointer = false; // drawn on the screen

private:
    size_t _next = 0;
};

Event mouse(EventType type, int x, int y) {
    Event event;
    event.type = type;
    event.mouseX = x;
    event.mouseY = y;
    event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
    event.clicks = 1;
    return event;
}

// Someone writes a name into the made-up game, clicks a lamp in its room, and
// presses its button, at which it saves the name and ends.
void play(const MetaEngine &engine, const GameTarget &target, test::Record &rec) {
    PlayingSystem sys;
    Event typed;
    typed.type = EventType::kTextInput;
    typed.text[0] = 'A';
    Event left;
    left.type = EventType::kFocusLost;
    sys.events = {{500, mouse(EventType::kMouseMove, 150, 110)}, {520, mouse(EventType::kMouseDown, 150, 110)},
                  {540, mouse(EventType::kMouseUp, 150, 110)},   {600, typed},
                  {620, mouse(EventType::kMouseMove, 465, 300)}, {630, mouse(EventType::kMouseDown, 465, 300)},
                  {640, mouse(EventType::kMouseUp, 465, 300)},   {650, left},
                  {700, mouse(EventType::kMouseMove, 150, 210)}, {720, mouse(EventType::kMouseDown, 150, 210)},
                  {740, mouse(EventType::kMouseUp, 150, 210)}};
    const Error err = engine.create(sys, target)->run();
    CHECK(!sys.showsPointer);
    rec.add("play", err ? "error: " + err.message : std::string("ok"));
    for (size_t n = 0; n < sys.screens.size(); n++)
        rec.add("play.screen." + std::to_string(n), sys.screens[n]);
    rec.add("play.size", std::to_string(sys.width()) + " x " + std::to_string(sys.height()));
    std::vector<uint8_t> saved;
    CHECK(readFile(target.savePath / "ghost_hunter/name.txt", saved));
    rec.add("play.saved", std::string(saved.begin(), saved.end()).substr(0, saved.size() - 2));
    CHECK(!sys.takesText && sys.cursorVisible() && sys.cursor().empty());

    // Closing the window ends it too, and its scripts are told.
    std::filesystem::remove(target.savePath / "ghost_hunter/ended.txt");
    PlayingSystem closed;
    Event quit;
    quit.type = EventType::kQuit;
    closed.events = {{100, quit}};
    CHECK(!engine.create(closed, target)->run() && closed.hasLeft);
    CHECK(std::filesystem::exists(target.savePath / "ghost_hunter/ended.txt"));

    // By a controller alone.
    PlayingSystem steered;
    steered.hasPad = true;
    CHECK(!engine.create(steered, target)->run() && !steered.hasLeft && steered.showsPointer);
    rec.add("play.steered", steered.shown);

    // It has no investigators to go on with.
    GameTarget resumed = target;
    resumed.resumeSave = "0";
    PlayingSystem none;
    rec.add("play.resumed", engine.create(none, resumed)->run().message);
}

// The headless System with someone at the keys: one every so often, and a checksum of the screen before each.
class ViewingSystem : public HeadlessSystem {
public:
    std::vector<std::pair<std::string, uint32_t>> keys; // what the screen shows by then, and the key pressed
    std::vector<std::pair<std::string, std::string>> screens;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        _shown = test::Hash().bytes(s.pixels).hex();
    }
    bool pollEvent(Event &ev) override {
        constexpr uint64_t kBetween = 100;
        if (getMillis() < kBetween * (_next + 1))
            return false;
        if (_next >= keys.size())
            throw std::runtime_error("the viewer never ended");
        screens.emplace_back(keys[_next].first, _shown);
        ev = {};
        ev.type = EventType::kKeyDown;
        ev.key = keys[_next++].second;
        return true;
    }

private:
    std::string _shown;
    size_t _next = 0;
};

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("tgb");
    if (!engine)
        return test::fail("tgb isn't registered");
    std::filesystem::create_directories(tmp / "empty");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(tmp / "empty").size()));

    const std::filesystem::path dir = tmp / "game";
    tgb::test::makeGame(dir);
    const std::vector<DetectedGame> found = engine->detect(dir);
    rec.add("detect", found.empty() ? "(none)" : found[0].gameId + ": " + found[0].description);
    const GameTarget target{"majestymanor", "tgb", "majestymanor", "Majesty Manor", dir, tmp / "saves", {}, {}};
    play(*engine, target, rec);

    if (const MetaViewer *viewer = findViewer("tgb")) {
        ViewingSystem sys;
        sys.keys = {{"room", 'o'},
                    {"room.outlines", key::kTab},
                    {"picture", key::kRight},
                    {"picture.next", key::kTab},
                    {"font", key::kTab},
                    {"sound", key::kSpace},
                    {"sound.played", key::kTab},
                    {"effect", key::kEnd},
                    {"script", key::kDown},
                    {"script.scrolled", key::kEscape}};
        const Error err = viewer->create(sys, target)->run();
        for (const auto &[name, hash] : sys.screens)
            rec.add("viewer." + name, hash);
        rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
        ViewingSystem none;
        GameTarget empty = target;
        empty.path = tmp / "empty";
        rec.add("viewer.empty", viewer->create(none, empty)->run() ? "nothing to show" : "ok");
    } else {
        rec.fail("viewer", "none");
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/tgb/data/engine-record.txt", "tgb.engine",
              "tests/engines/tgb/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("tgb.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
