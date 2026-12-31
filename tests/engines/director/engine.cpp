// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/director/data/engine-record.txt.
//
//   reluva-tests director.engine [--update]
//
// The CD is made up in install.h: a movie of three frames with a member of
// each kind, and its casts. The game is played with its scripts: a button is
// clicked in its frame "Start", which goes to the last one. Then the data
// viewer shows its files.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/director/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <iterator>
#include <stdexcept>
#include <utility>

using namespace reluva;

namespace {

// The headless System, which keeps a checksum of each new screen shown.
class WatchingSystem : public HeadlessSystem {
public:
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
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        constexpr uint64_t kPastEveryTest = 20000;
        if (getMillis() > kPastEveryTest)
            throw std::runtime_error("it never ended");
    }

private:
    std::vector<uint8_t> _last;
};

// With a player who watches for half a second, clicks the button, and would quit after five.
class PlayingSystem : public WatchingSystem {
public:
    bool pollEvent(Event &ev) override {
        static constexpr std::pair<uint64_t, EventType> kActs[] = {
            {500, EventType::kMouseDown}, {600, EventType::kMouseUp}, {5000, EventType::kQuit}};
        if (_next >= std::size(kActs) || kActs[_next].first > getMillis())
            return false;
        ev = {};
        ev.type = kActs[_next++].second;
        ev.button = MouseButton::kLeft;
        ev.mouseX = 20;
        ev.mouseY = 20;
        return true;
    }

private:
    size_t _next = 0;
};

// With a viewer's keys, each at its time.
class ViewingSystem : public WatchingSystem {
public:
    explicit ViewingSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

    bool pollEvent(Event &ev) override {
        constexpr uint64_t kBetweenKeys = 100;
        if (_next >= _keys.size() || (_next + 1) * kBetweenKeys > getMillis())
            return false;
        ev = {};
        ev.type = EventType::kKeyDown;
        ev.key = _keys[_next++];
        return true;
    }

private:
    std::vector<uint32_t> _keys;
    size_t _next = 0;
};

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("director");
    const MetaViewer *viewer = findViewer("director");
    if (!engine || !viewer)
        return test::fail("director isn't registered");
    rec.add("detect.none", int64_t(engine->detect(dir).size()));
    const GameTarget target{"battlegammon", "director", "battlegammon", "Battlegammon", dir, tmp / "saves", {}, {}};
    {
        ViewingSystem sys({});
        rec.add("play.none", engine->create(sys, target)->run().message);
        rec.add("viewer.none", viewer->create(sys, target)->run() ? "refused" : "shown");
    }
    const auto view = [&](const std::string &step, const std::vector<uint32_t> &keys) {
        ViewingSystem sys(keys);
        const Error err = viewer->create(sys, target)->run();
        rec.add(step + ".result", err ? "error: " + err.message : std::string("ok"));
        rec.add(step + ".screens", std::to_string(sys.changes) + " " + sys.screens.hex());
    };

    director::test::writeCd(dir);
    const std::vector<DetectedGame> found = engine->detect(dir);
    rec.add("detect", found.empty() ? "(none)" : found[0].gameId + ": " + found[0].description);
    {
        PlayingSystem sys;
        const Error err = engine->create(sys, target)->run();
        rec.add("play.result", err ? "error: " + err.message : std::string("ok"));
        rec.add("play.screens", std::to_string(sys.changes) + " " + sys.screens.hex());
        rec.add("play.milliseconds", int64_t(sys.getMillis()));
        rec.add("play.size", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
        rec.add("play.title", sys.title());
    }

    // Each member of the movie; then past the other movies and a cast without a loop, to one with a loop.
    const uint32_t right = key::kRight;
    const uint32_t nextFile = key::kReturn;
    view("viewer.members", {right, right, right, right, key::kSpace, nextFile, nextFile, nextFile, nextFile, right,
                            key::kSpace, key::kEscape});
    // Each frame, then as lists; a movie with nothing in its frame.
    view("viewer.score",
         {key::kTab, right, right, key::kSpace, key::kLeft, key::kDown, key::kEnd, nextFile, key::kEscape});
    view("viewer.scripts", {key::kLeft, key::kTab, key::kTab, key::kDown, key::kTab, key::kEscape});
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/director/data/engine-record.txt", "director.engine",
              "tests/engines/director/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("director.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
