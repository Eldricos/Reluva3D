// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune as a whole, without the game's files: a folder made up
// here is found and checked, and starting it says it can't be played yet.
// Its data viewer then goes through each of its pages, a key or two in each.
// What happens goes in a record (tests/support/record.h), compared with
// tests/engines/wof/data/engine-record.txt.
//
//   reluva-tests wof.engine [--update]

#include "common/events.h"
#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/wof/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

// Presses the next key every half second, and keeps each screen that differs from the last.
class PressingSystem : public HeadlessSystem {
public:
    explicit PressingSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

    void setScreenShape(int width, int height) override {
        shape = std::to_string(width) + ":" + std::to_string(height);
    }

    void setPalette(const Color *colors, int first, int count) override {
        for (int i = 0; i < count; ++i)
            screens.i32(first + i).bytes(&colors[i], sizeof colors[i]);
    }

    void updateScreen(const Surface &surface) override {
        if (surface.pixels == _last)
            return;
        _last = surface.pixels;
        ++shown;
        screens.bytes(_last);
    }

    void setWindowTitle(const std::string &title) override {
        if (titles.empty() || titles.back() != title)
            titles.push_back(title);
    }

    bool pollEvent(Event &event) override {
        constexpr uint64_t kBetween = 500;
        if (getMillis() < (_next + 1) * kBetween)
            return false;
        event = {};
        // Esc is the last key: this only ends a run it didn't.
        event.type = _next < _keys.size() ? EventType::kKeyDown : EventType::kReturnToLauncher;
        overran = overran || _next >= _keys.size();
        event.key = _next < _keys.size() ? _keys[_next] : 0;
        ++_next;
        return true;
    }

    std::string shape;
    test::Hash screens;
    int shown = 0;
    std::vector<std::string> titles;
    bool overran = false;

private:
    std::vector<uint32_t> _keys;
    size_t _next = 0;
    std::vector<uint8_t> _last;
};

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("wof");
    if (!engine)
        return test::fail("wof isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeWof(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    rec.add("verify.whole", static_cast<int64_t>(!engine->verifyGameFiles("wof", dir)));

    GameTarget target;
    target.gameId = "wof";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    rec.add("run.refused", static_cast<int64_t>(static_cast<bool>(e)));
    CHECK(!e.message.empty() && !std::filesystem::exists(target.savePath));

    const MetaViewer *viewer = findViewer("wof");
    if (!viewer)
        return test::fail("wof has no viewer");
    constexpr uint32_t kSpin = key::kF1;
    constexpr uint32_t kPeople = key::kF1 + 8;
    // The round's keys: those while the wheel turns do nothing. Then only the computer plays.
    PressingSystem viewing(
        {key::kSpace, 'x',         'x',         kSpin,      'x',         'x',          key::kPageDown,
         key::kUp,    kPeople,     kPeople,     kPeople,    key::kSpace, 'x',          'x',
         'x',         'x',         key::kTab,   key::kDown, key::kRight, key::kSpace,  key::kTab,
         'b',         'm',         key::kRight, key::kTab,  key::kDown,  key::kReturn, key::kEnd,
         key::kDown,  key::kDown,  key::kSpace, key::kTab,  key::kRight, key::kHome,   key::kTab,
         key::kTab,   key::kEscape});
    const Error viewed = viewer->create(viewing, target)->run();
    rec.add("viewer.result", viewed ? "error: " + viewed.message : std::string("ok"));
    rec.add("viewer.left", viewing.overran ? "not by Esc" : "by Esc");
    rec.add("viewer.size",
            std::to_string(viewing.width()) + "x" + std::to_string(viewing.height()) + " at " + viewing.shape);
    rec.add("viewer.screens", std::to_string(viewing.shown) + " " + viewing.screens.hex());
    std::string titles;
    for (const std::string &title : viewing.titles)
        titles += (titles.empty() ? "" : " / ") + title;
    rec.add("viewer.titles", titles);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/wof/data/engine-record.txt", "wof.engine",
              "tests/engines/wof/engine.cpp");
}

} // namespace

static const test::Suite kSuite("wof.engine", {{"play through", engineTest}});
