// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective as a whole, without the game's files: an install
// made up here is found and started, and shown in the data viewer. What happens goes in a record
// (tests/support/record.h), compared with
// tests/engines/cluemd/data/engine-record.txt.
//
//   reluva-tests cluemd.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/cluemd/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// Gives the viewer one event at each look, and keeps every different screen it shows.
class PressingSystem : public HeadlessSystem {
public:
    std::vector<Event> events;
    test::Hash screens;
    int changes = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        if (s.pixels == _last)
            return;
        _last = s.pixels;
        screens.bytes(s.pixels);
        ++changes;
    }
    bool pollEvent(Event &ev) override {
        _look = !_look;
        if (!_look)
            return false;
        if (_next == events.size())
            throw std::runtime_error("the viewer never ended");
        ev = events[_next++];
        return true;
    }

private:
    std::vector<uint8_t> _last;
    size_t _next = 0;
    bool _look = false;
};

Event key(uint32_t k) {
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = k;
    return ev;
}

Event click(int x, int y) {
    Event ev;
    ev.type = EventType::kMouseDown;
    ev.button = MouseButton::kLeft;
    ev.mouseX = x;
    ev.mouseY = y;
    return ev;
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("cluemd");
    if (!engine)
        return test::fail("cluemd isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeCluemd(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.gameId = "cluemd";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    rec.add("run.says", engine->create(system, target)->run().message);

    // Every page of the viewer, with something chosen on each.
    if (const MetaViewer *viewer = findViewer("cluemd")) {
        PressingSystem sys;
        sys.events = {key(key::kRight), key('c'),         key(key::kTab),  key(key::kDown), click(5, 5),
                      key(key::kTab),   key(key::kDown),  key(key::kTab),  key(key::kTab),  key(key::kPageDown),
                      key(key::kTab),   key(key::kRight), key(key::kDown), click(90, 30),   click(90, 190),
                      key('o'),         key(key::kEscape)};
        const Error err = viewer->create(sys, target)->run();
        rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
        rec.add("viewer.screens", std::to_string(sys.changes) + " " + sys.screens.hex());
        rec.add("viewer.title", sys.title());
    } else {
        rec.fail("viewer", "none");
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/cluemd/data/engine-record.txt", "cluemd.engine",
              "tests/engines/cluemd/engine.cpp");
}

} // namespace

static const test::Suite kSuite("cluemd.engine", {{"play through", engineTest}});
