// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive as a whole, without the game's files: an install made up
// here. What happens goes in a record (tests/support/record.h), compared
// with tests/engines/testdrive/data/engine-record.txt.
//
//   reluva-tests testdrive.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <vector>

using namespace reluva;

namespace {

// Presses a key each time one is looked for, having drawn since the last,
// and so long after it; a checksum of the screens drawn.
class PressingSystem : public HeadlessSystem {
public:
    explicit PressingSystem(std::vector<uint32_t> keys, uint64_t millisBetween = 0)
        : _keys(std::move(keys)), _millisBetween(millisBetween) {}

    bool pollEvent(Event &ev) override {
        if (frames() <= int(_next) || _next > _keys.size() || getMillis() < _pressedAt + _millisBetween)
            return false;
        _pressedAt = getMillis();
        // The last leaves, if Esc before it didn't.
        ev = Event{_next < _keys.size() ? EventType::kKeyDown : EventType::kReturnToLauncher};
        if (_next < _keys.size())
            ev.key = _keys[_next];
        ++_next;
        return true;
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        for (const uint8_t byte : screen.pixels)
            _hash = (_hash ^ byte) * 0x100000001b3ull; // FNV-1a
    }

    std::string screens() const {
        char text[48];
        std::snprintf(text, sizeof text, "%d %016llx", frames(), static_cast<unsigned long long>(_hash));
        return text;
    }
    bool leftByKey() const { return _next == _keys.size(); }

private:
    std::vector<uint32_t> _keys;
    uint64_t _millisBetween;
    uint64_t _pressedAt = 0;
    size_t _next = 0;
    uint64_t _hash = 0xcbf29ce484222325ull;
};

void viewerTest(const GameTarget &target, test::Record &rec) {
    const MetaViewer *viewer = findViewer("testdrive");
    if (!viewer)
        return rec.fail("viewer", "none");
    // Pictures; cars from inside and their page; roads past their end; tunes; the letters, the scores; round.
    PressingSystem system({key::kLeft,
                           key::kDown,
                           key::kUp,
                           key::kEnd,
                           key::kTab,
                           key::kUp,
                           'g',
                           'p',
                           'p',
                           key::kRight,
                           'p',
                           key::kTab,
                           key::kUp,
                           key::kUp,
                           key::kUp,
                           key::kDown,
                           key::kRight,
                           key::kTab,
                           key::kRight,
                           key::kTab,
                           key::kRight,
                           key::kTab,
                           key::kPageDown,
                           key::kPageUp,
                           key::kEscape});
    const Error err = viewer->create(system, target)->run();
    rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
    rec.add("viewer.left", system.leftByKey() ? "by Esc" : "by nothing");
    rec.add("viewer.screens", system.screens());

    std::filesystem::remove(target.path / "BETA.SS");
    HeadlessSystem damaged;
    rec.add("viewer.damaged", viewer->create(damaged, target)->run().message);
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("testdrive");
    if (!engine)
        return test::fail("testdrive isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeTestDrive(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.gameId = "testdrive";
    target.path = dir;
    target.savePath = tmp / "saves";
    // Out of the intro, off in the first car, into gear, and by Esc back to the intro and out of the game.
    PressingSystem system({key::kSpace, key::kReturn, 'a', key::kEscape, key::kEscape, 'y'}, 10000);
    const Error err = engine->create(system, target)->run();
    rec.add("run", err ? "error: " + err.message : std::string("ok"));
    rec.add("run.title", system.title());
    rec.add("run.left", system.leftByKey() ? "by a key" : "by nothing");
    rec.add("run.screens", system.screens());
    viewerTest(target, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/testdrive/data/engine-record.txt", "testdrive.engine",
              "tests/engines/testdrive/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("testdrive.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
