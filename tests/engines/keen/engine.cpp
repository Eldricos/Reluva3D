// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commander Keen as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/keen/data/engine-record.txt.
//
//   reluva-tests keen.engine [--update]
//
// So far a game is found, imported and its files checked, running one says
// that it can't be played, and the data viewer goes through made-up games'
// data. Add steps as the engine learns to run its games (see
// tests/engines/idtech3/engine.cpp), then --update and review the record.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/keen/fake_data.h"
#include "tests/engines/keen/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

Event key(uint32_t code) {
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = code;
    return ev;
}

// Presses a key at each new picture, and sums up what's shown.
class ViewingSystem : public HeadlessSystem {
public:
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        screens.bytes(screen.pixels.data(), screen.pixels.size());
        _shown = true;
    }
    bool pollEvent(Event &event) override {
        if (!_shown)
            return false;
        _shown = false;
        event = _next < keys.size() ? key(keys[_next++]) : key(key::kEscape);
        return true;
    }
    // A device that takes what's played, a hundredth of a second for each of the viewer's steps.
    Error startAudio(AudioCallback callback) override {
        _callback = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _callback = nullptr; }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!_callback)
            return;
        std::vector<int16_t> frames(size_t(audioRate()) * ms / 1000 * 2);
        _callback(frames.data(), int(frames.size() / 2));
        for (const int16_t sample : frames)
            heard = std::max(heard, std::abs(int(sample)));
    }

    std::vector<uint32_t> keys;
    test::Hash screens;
    int heard = 0; // the loudest

private:
    AudioCallback _callback;
    size_t _next = 0;
    bool _shown = false;
};

// Every page of the data viewer, with each of its keys.
void viewerTest(const std::filesystem::path &tmp, test::Record &rec) {
    const MetaViewer *viewer = findViewer("keen");
    if (!viewer)
        return rec.fail("viewer", "none");
    for (int episode = 1; episode <= 5; ++episode) {
        const std::string id = "keen" + std::to_string(episode);
        const std::filesystem::path dir = tmp / ("data" + id);
        if (episode < 4)
            keen::test::makeVorticons(dir, episode);
        else
            keen::test::makeGalaxy(dir, episode);
        ViewingSystem system;
        const size_t pages = episode < 4 ? 6 : 9;
        for (size_t page = 0; page < pages; ++page) {
            for (const uint32_t code : {key::kRight, uint32_t('n'), uint32_t('-'), uint32_t('d'), uint32_t('s'),
                                        uint32_t('+'), key::kPageDown, key::kEnd, key::kLeft, key::kSpace})
                system.keys.push_back(code);
            system.keys.push_back(key::kTab);
        }
        GameTarget target;
        target.gameId = id;
        target.path = dir;
        const Error err = viewer->create(system, target)->run();
        rec.add(id + ".viewer", err ? "error: " + err.message : std::string("ok"));
        rec.add(id + ".viewer.screens", std::to_string(system.frames()) + " " + system.screens.hex());
        rec.add(id + ".viewer.heard", system.heard > 1000 ? "yes" : "no");
    }
    GameTarget target;
    target.gameId = "keen1";
    target.path = tmp / "nothing";
    ViewingSystem system;
    rec.add("viewer.missing", viewer->create(system, target)->run().message);
}

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("keen");
    if (!engine)
        return test::fail("keen isn't registered");
    keen::test::makeCd(tmp / "cd");
    for (const ImportPlan &plan : engine->planImport(tmp / "cd")) {
        const std::string &id = plan.game.gameId;
        rec.add(id + ".import.files", static_cast<int64_t>(plan.files.size()));
        GameTarget target;
        target.gameId = id;
        target.path = tmp / id;
        CHECK(!runImport(plan, target.path, [](uint64_t, uint64_t) { return true; }));
        for (const DetectedGame &game : engine->detect(target.path))
            rec.add(id + ".detect", game.description);
        rec.add(id + ".verify", engine->verifyGameFiles(id, target.path) ? "fails" : "passes");
        HeadlessSystem system;
        rec.add(id + ".run", engine->create(system, target)->run().message);
    }
    viewerTest(tmp, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/keen/data/engine-record.txt", "keen.engine",
              "tests/engines/keen/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("keen.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
