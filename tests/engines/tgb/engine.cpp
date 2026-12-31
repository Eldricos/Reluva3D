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
// The game can't be played yet, so it's the data viewer that is taken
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
    {
        HeadlessSystem sys;
        rec.add("play", engine->create(sys, target)->run().message);
    }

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
