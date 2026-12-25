// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI as a whole, without any game's files: the basic engine test, run by
// ctest and CI. It makes a small game of its own, has the engine find it and
// check its files, and goes through the pages of its data viewer on another.
// What happens is compared with its record
// (tests/engines/agi/data/engine-record.txt).
//
//   reluva-tests agi.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/agi/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

/** Someone at a viewer who presses a key every so often, and notes each time what the screen shows. */
class Onlooker : public HeadlessSystem {
public:
    Onlooker(test::Record &record, std::vector<uint32_t> keys) : _record(record), _keys(std::move(keys)) {}

    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = test::Hash().bytes(screen.pixels).hex();
    }
    bool pollEvent(Event &event) override {
        constexpr uint64_t kEvery = 250;
        if (_next >= _keys.size() || getMillis() < (_next + 1) * kEvery)
            return false;
        _record.add("viewer." + std::to_string(_next), title() + " " + _screen);
        event.type = EventType::kKeyDown;
        event.key = _keys[_next++];
        return true;
    }

private:
    test::Record &_record;
    std::vector<uint32_t> _keys;
    size_t _next = 0;
    std::string _screen;
};

/** A game with something for every page of the viewer. */
test::AgiGame viewedGame() {
    using agi::ResourceType;
    test::AgiGame game;
    // print("Hello"), then return.
    game.add(ResourceType::kLogic, 0, 0, test::makeLogic({101, 1, 0}, {"Hello"}));
    // A brown square of ground with a fence round it that can't be walked over.
    game.add(ResourceType::kPicture, 1, 0, {0xf0, 6,    0xf4, 40,   60, 160, 120, 60,  40, 0xf8, 50,  70,
                                            0xf1, 0xf2, 0,    0xf4, 38, 58,  162, 122, 58, 38,   0xff});
    game.add(ResourceType::kPicture, 2, 0, {0xf0, 1, 0xf8, 0, 0, 0xff});
    game.add(ResourceType::kView, 0, 0, test::makeTwoWayView());
    game.add(ResourceType::kSound, 0, 0, test::makeSound());
    return game;
}

void viewerTest(const std::filesystem::path &tmp, test::Record &rec) {
    const std::filesystem::path dir = tmp / "viewed";
    viewedGame().write(dir);
    const MetaViewer *viewer = findViewer("agi");
    if (!viewer)
        return test::fail("agi has no viewer");
    // Every page, with its own keys.
    Onlooker system(rec, {'p', key::kUp, key::kRight, key::kTab, key::kDown, '.', key::kTab, key::kTab, key::kEnd,
                          key::kTab, key::kTab, key::kEscape});
    GameTarget target;
    target.engineId = "agi";
    target.description = "A game made up";
    target.path = dir;
    if (const Error err = viewer->create(system, target)->run())
        test::fail("the viewer: " + err.message);
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    test::madeUpGame("MG").write(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("agi");
    if (!engine)
        return test::fail("agi isn't registered");
    const auto found = engine->detect(dir);
    rec.add("detect.games", int64_t(found.size()));
    if (!found.empty())
        rec.add("detect.description", found[0].description);
    rec.add("verify.whole", engine->verifyGameFiles("mumg", dir) ? "damaged" : "whole");
    std::filesystem::resize_file(dir / "vol.2", 100);
    // A line of the record is one value.
    std::string message = engine->verifyGameFiles("mumg", dir).message;
    std::ranges::replace(message, '\n', ' ');
    rec.add("verify.short", message);
    viewerTest(tmp, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/agi/data/engine-record.txt", "agi.engine",
              "tests/engines/agi/engine.cpp");
}

} // namespace

static const reluva::test::Suite
    kSuite("agi.engine", {
                             {"find, check and view", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                         });
