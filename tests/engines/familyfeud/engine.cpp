// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Family Feud as a whole, without the game's files: a folder made up here.
// What happens goes in a record (tests/support/record.h), compared with
// tests/engines/familyfeud/data/engine-record.txt.
//
//   reluva-tests familyfeud.engine [--update]
//
// It's found, and played by two families from its credits to the start of
// another game, till they leave: every screen, and what's kept. Then its
// data viewer, as reluva-viewer runs it: every page, moved about in by keys.

#include "common/headless_system.h"
#include "engines/familyfeud/formats/questions.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <utility>

using namespace reluva;

namespace {

// The headless System, keeping a checksum of each new screen, and the
// titles in turn.
class WatchedSystem : public HeadlessSystem {
public:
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

    test::Hash screens;
    int shown = 0;
    std::string titles;

private:
    std::vector<uint8_t> _last;
};

// One with a key pressed every frame.
class PressingSystem : public WatchedSystem {
public:
    explicit PressingSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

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

private:
    std::vector<uint32_t> _keys;
    int _next = 0; // the last frame a key was pressed in
};

// One with a key typed every so often, and then the window closed.
class TypingSystem : public WatchedSystem {
public:
    explicit TypingSystem(std::string keys) : _keys(std::move(keys)) {}

    bool pollEvent(Event &ev) override {
        constexpr uint64_t kEveryMs = 250;
        ev = {};
        if (_text) {
            ev.type = EventType::kTextInput;
            ev.text[0] = std::exchange(_text, 0);
            return true;
        }
        if (_at == _keys.size() * 2) {
            ev.type = EventType::kQuit;
            return true;
        }
        if (getMillis() < _at / 2 * kEveryMs)
            return false;
        const bool down = _at % 2 == 0;
        const char key = _keys[_at++ / 2];
        // A dot is no key, only time.
        if (key == '.')
            return pollEvent(ev);
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = uint32_t(uint8_t(key));
        if (down && _typing && key >= ' ')
            _text = key;
        return true;
    }
    void setTextInput(bool on) override { _typing = on; }

private:
    const std::string _keys;
    size_t _at = 0; // twice the key's number, and one more once it's down
    bool _typing = false;
    char _text = 0; // of the key that's down, still to come
};

/** Four rounds for two families, by turns well and badly played, and a key for another game. */
std::string gameKeys() {
    const std::string later(24, '.'); // six seconds
    std::string keys = later + later + later + "2.....ada\r.........bob\r........";
    for (int round = 0; round < 4; ++round) {
        keys += " " + later + (round % 2 == 0 ? "a........first\r" : "l........qq\r....................first\r");
        keys += later + later + (round < 2 ? "1" : "2") + later;
        // Two strikes, one of them the clock's, and the rest of the board.
        keys += "third\r" + later + "none\r" + later + std::string(32 * 4, '.') + later + "second\r" + later + later;
    }
    return keys + " " + later;
}

void playTest(const GameTarget &target, const MetaEngine &engine, test::Record &rec) {
    TypingSystem system(gameKeys());
    const Error err = engine.create(system, target)->run();
    rec.add("run.result", err ? "error: " + err.message : std::string("ok"));
    rec.add("run.seconds", static_cast<int64_t>(system.getMillis() / 1000));
    rec.add("run.screens", std::to_string(system.shown) + " " + system.screens.hex());
    rec.add("run.titles", system.titles);
    std::vector<uint8_t> asked;
    // The second game's questions are only drawn once all four rounds are over.
    CHECK(readFile(target.savePath / "flags.ff", asked) && std::ranges::count(asked, uint8_t('1')) == 2);
    CHECK(!std::filesystem::exists(target.path / "flags.ff"));
}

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
    // Which questions are asked is by the time of day, so all are alike.
    for (int i = 1; i <= familyfeud::kRoundFiles; ++i)
        writeFile(dir / familyfeud::questionFileName(false, i),
                  test::makeQuestions(std::vector<test::MadeUpQuestion>(10, test::tenQuestions(1)[1])));
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (found.empty())
        return test::fail("the made-up folder isn't recognised");

    GameTarget target;
    target.gameId = found[0].gameId;
    target.path = dir;
    target.savePath = tmp / "saves";
    target.description = found[0].description;
    playTest(target, *engine, rec);
    viewerTest(target, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/familyfeud/data/engine-record.txt", "familyfeud.engine",
              "tests/engines/familyfeud/engine.cpp");
}

} // namespace

static const test::Suite kSuite("familyfeud.engine", {{"play through", engineTest}});
