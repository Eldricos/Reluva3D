// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune as a whole, without the game's files: a folder made up
// here is found and checked, and played from its title until it's left. Its
// data viewer then goes through each of its pages, a key or two in each.
// What happens goes in a record (tests/support/record.h), compared with
// tests/engines/wof/data/engine-record.txt.
//
//   reluva-tests wof.engine [--update]

#include "common/events.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "engines/wof/formats/champions.h"
#include "tests/engines/wof/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

// Presses the next key every half second, or none for a 0, and keeps each screen and title that differs from the last.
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

    void setFocusPauseScreen(FocusPauseScreen mode) override {
        const std::string name = mode == FocusPauseScreen::kBlack ? "black" : "dimmed";
        if (pauses.empty() || pauses.back() != name)
            pauses.push_back(name);
    }

    bool pollEvent(Event &event) override {
        constexpr uint64_t kBetween = 500;
        if (getMillis() < (_next + 1) * kBetween)
            return false;
        event = {};
        // The last key leaves: this only ends a run it didn't.
        event.type = _next < _keys.size() ? EventType::kKeyDown : EventType::kReturnToLauncher;
        overran = overran || _next >= _keys.size();
        event.key = _next < _keys.size() ? _keys[_next] : 0;
        ++_next;
        return event.type != EventType::kKeyDown || event.key;
    }

    std::string shape;
    test::Hash screens;
    int shown = 0;
    std::vector<std::string> titles;
    std::vector<std::string> pauses; // what's shown while it's paused, each time that changes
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
    target.description = "Wheel of Fortune";
    target.savePath = tmp / "saves";
    constexpr uint32_t kSpin = key::kF1;
    constexpr uint32_t kSolve = key::kF1 + 4;
    std::vector<uint32_t> keys;
    const auto press = [&](uint32_t key, size_t waits = 0) {
        keys.insert(keys.end(), waits, 0);
        keys.push_back(key);
    };
    // Two people, whose first turns are a wrong answer and a spin, on which it's left: End, and End again.
    press('x');
    press(key::kF1 + 2, 10);
    for (const uint32_t key : {uint32_t('a'), key::kReturn, uint32_t('b'), key::kReturn, uint32_t('x')})
        press(key);
    press(kSolve, 3);
    press('q', 6);
    press(key::kReturn);
    press(kSpin, 10);
    press(key::kEnd);
    press(key::kEnd, 20);
    PressingSystem playing(keys);
    const Error played = engine->create(playing, target)->run();
    rec.add("run.result", played ? "error: " + played.message : std::string("ok"));
    rec.add("run.left", playing.overran ? "not by End" : "by End");
    rec.add("run.size",
            std::to_string(playing.width()) + "x" + std::to_string(playing.height()) + " at " + playing.shape);
    rec.add("run.screens", std::to_string(playing.shown) + " " + playing.screens.hex());
    rec.add("run.titles", playing.titles.empty() ? "" : playing.titles.back());
    CHECK(playing.titles.size() == 1);
    // The puzzle is hidden while it's paused.
    CHECK(playing.pauses == std::vector<std::string>({"dimmed", "black"}));
    // The puzzles played are kept, but the game's own files are as they were.
    const std::filesystem::path used = target.savePath / "USED.DAT";
    std::vector<uint8_t> bytes;
    CHECK(readFile(used, bytes) && bytes.size() == 34 && bytes[2] == 3);
    CHECK(!std::filesystem::exists(target.savePath / "CLIST.DAT") && !std::filesystem::exists(dir / "CLIST.DAT"));
    CHECK(readFile(dir / "ANSWERS.DAT", bytes) && bytes == test::wofPuzzles());

    // Again, with other keys: the champions kept are asked for, and as all the puzzles were played they begin again.
    const std::vector<wof::Champion> champions = {{"SAVED", 1, 5000}};
    test::writeBytes(target.savePath / "CLIST.DAT", wof::writeChampions(champions));
    target.settings = {{"binding.general.leave", "key:L"}, {"binding.typing.finish", "key:Tab"}};
    keys.clear();
    press('x');
    press(key::kF1 + 4, 10);
    for (const uint32_t name : {'a', 'b', 'c'}) {
        press(key::kF1 + 2);
        press(name);
        press(key::kReturn);
        press(key::kTab);
    }
    press('x');
    press('l');
    press('l', 4);
    PressingSystem again(keys);
    CHECK(!engine->create(again, target)->run() && !again.overran);
    CHECK(readFile(used, bytes) && (bytes[2] == 1 || bytes[2] == 2));

    // What was kept isn't lost if it's damaged, and a copy without one of its files says so.
    HeadlessSystem system;
    test::writeBytes(used, {1});
    CHECK(engine->create(system, target)->run().message.find("USED.DAT") != std::string::npos);
    std::filesystem::remove(used);
    std::filesystem::create_directories(tmp / "damaged");
    target.path = tmp / "damaged";
    CHECK(!engine->create(system, target)->run().message.empty());
    target.path = dir;
    target.settings.clear();

    const MetaViewer *viewer = findViewer("wof");
    if (!viewer)
        return test::fail("wof has no viewer");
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
