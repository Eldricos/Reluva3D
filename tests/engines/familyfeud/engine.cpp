// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Family Feud as a whole, without the game's files: a folder made up here.
// What happens goes in a record (tests/support/record.h), compared with
// tests/engines/familyfeud/data/engine-record.txt.
//
//   reluva-tests familyfeud.engine [--update]
//
// The game can't be played yet, so for now it's found and says so. Then its
// data viewer, as reluva-viewer runs it: every page, moved about in by keys.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

// The headless System, a key pressed every frame. It keeps a checksum of
// each new screen, and the titles in turn.
class PressingSystem : public HeadlessSystem {
public:
    explicit PressingSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        if (s.pixels != _last) {
            _last = s.pixels;
            screens.bytes(s.pixels);
            ++shown;
        }
    }
    void setWindowTitle(const std::string &title) override {
        if (title != this->title())
            titles += (titles.empty() ? "" : " / ") + title;
        HeadlessSystem::setWindowTitle(title);
    }
    bool pollEvent(Event &ev) override {
        if (_next == frames())
            return false;
        _next = frames();
        ev = {};
        ev.type = size_t(_next) <= _keys.size() ? EventType::kKeyDown : EventType::kQuit;
        if (ev.type == EventType::kKeyDown)
            ev.key = _keys[size_t(_next) - 1];
        return true;
    }

    test::Hash screens;
    int shown = 0;
    std::string titles;

private:
    std::vector<uint32_t> _keys;
    std::vector<uint8_t> _last;
    int _next = 0; // the last frame a key was pressed in
};

void viewerTest(const GameTarget &target, test::Record &rec) {
    const MetaViewer *viewer = findViewer("familyfeud");
    if (!viewer)
        return test::fail("familyfeud has no viewer");
    PressingSystem system({key::kRight, key::kPageDown, key::kPageUp, key::kPageUp, key::kLeft, // pictures
                           key::kTab,   key::kDown,     key::kUp,     key::kUp,     key::kLeft,
                           key::kRight,                                         // questions
                           key::kTab,   key::kRight,                            // fonts
                           key::kTab,   key::kDown,     key::kUp,     key::kUp, // tunes
                           key::kTab,   key::kDown,     key::kUp,     key::kUp, // words
                           key::kTab,   key::kEscape});
    const Error err = viewer->create(system, target)->run();
    rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
    rec.add("viewer.frames", static_cast<int64_t>(system.frames()));
    rec.add("viewer.screens", std::to_string(system.shown) + " " + system.screens.hex());
    rec.add("viewer.titles", system.titles);
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("familyfeud");
    if (!engine)
        return test::fail("familyfeud isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeFamilyFeud(dir);
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (found.empty())
        return test::fail("the made-up folder isn't recognised");

    GameTarget target;
    target.gameId = found[0].gameId;
    target.path = dir;
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    CHECK(e && e.message.find("can't be played yet") != std::string::npos);
    rec.add("run.frames", static_cast<int64_t>(system.frames()));
    viewerTest(target, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/familyfeud/data/engine-record.txt", "familyfeud.engine",
              "tests/engines/familyfeud/engine.cpp");
}

} // namespace

static const test::Suite kSuite("familyfeud.engine", {{"play through", engineTest}});
