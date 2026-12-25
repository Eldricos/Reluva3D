// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu as a whole, without any game's files: the basic engine test,
// run by ctest and CI. It makes a small install of each part of its own,
// takes the engine through what playing does, and writes what happens into
// a record (counts, checksums: tests/support/record.h), compared with
// tests/engines/paganitzu/data/engine-record.txt.
//
//   reluva-tests paganitzu.engine [--update]
//
// Part 1 is played: moved in, saved and quit from its menu, and gone on with
// in its next room. Starting the others only says why they can't be played
// yet. Every part's files are gone through in the data viewer. Add steps as
// the engine learns to run its games, then --update and review the record.

#include "common/headless_system.h"
#include "engines/paganitzu/render/artwork.h"
#include "engines/paganitzu/ui/game.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/paganitzu/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <cstdint>
#include <deque>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

// The headless System with someone at its keys, one pressed for each screen shown, whose checksum it keeps.
class ViewingSystem : public HeadlessSystem {
public:
    explicit ViewingSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

    test::Hash screens;

    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        screens.bytes(screen.pixels);
        _waiting = true;
    }
    bool pollEvent(Event &ev) override {
        if (!_waiting)
            return false;
        if (_next == _keys.size())
            throw std::runtime_error("the viewer never ended");
        _waiting = false;
        ev = {};
        ev.type = EventType::kKeyDown;
        ev.key = _keys[_next++];
        return true;
    }

private:
    std::vector<uint32_t> _keys;
    size_t _next = 0;
    bool _waiting = false;
};

// The headless System with someone playing: each key is held for a time, and let go for a time.
class PlayingSystem : public HeadlessSystem {
public:
    struct Press {
        uint32_t key;
        uint64_t heldMs;
        uint64_t thenMs = 300;
    };

    PlayingSystem(uint64_t startMs, std::initializer_list<Press> presses) {
        uint64_t time = startMs;
        for (const Press &press : presses) {
            add(time, EventType::kKeyDown, press.key);
            add(time += press.heldMs, EventType::kKeyUp, press.key);
            time += press.thenMs;
        }
        add(time, EventType::kQuit, 0);
    }

    test::Hash screens;

    /** Whether the game ended before the player was asked to leave it. */
    bool endedByItself() const { return !_events.empty(); }

    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        if (screen.pixels == _shown)
            return;
        _shown = screen.pixels;
        screens.bytes(_shown);
    }
    bool pollEvent(Event &event) override {
        if (_events.empty() || _events.front().first > getMillis())
            return false;
        event = _events.front().second;
        _events.pop_front();
        return true;
    }

private:
    void add(uint64_t time, EventType type, uint32_t key) {
        Event event;
        event.type = type;
        event.key = key;
        _events.emplace_back(time, event);
    }

    std::deque<std::pair<uint64_t, Event>> _events;
    std::vector<uint8_t> _shown;
};

// Plays with a seed of the test's own, as the engine's is new each time.
std::string played(PlayingSystem &system, const GameTarget &target) {
    constexpr uint32_t kSeed = 1;
    paganitzu::Artwork art;
    if (const Error err = art.load(*paganitzu::findPart(target.gameId), target.path))
        return err.message;
    if (const Error err = paganitzu::Game(system, target, art, kSeed).run())
        return err.message;
    return std::to_string(system.getMillis()) + " ms, " + system.screens.hex();
}

void playPart1(test::Record &rec, const MetaEngine &engine, GameTarget target) {
    using Press = PlayingSystem::Press;
    constexpr uint64_t kStart = 2500; // the room has appeared, with its hint
    constexpr uint64_t kStep = 150;
    constexpr uint64_t kTap = 30;
    constexpr uint64_t kPage = 1500; // for a page to open
    const Press enter{key::kReturn, kTap, 500};

    // A key, a boulder into water, a gem out of a wall; a pause; saved in the second place; the menu's help.
    PlayingSystem first(kStart, {enter,
                                 {key::kRight, 3000},
                                 {'p', kTap, 600},
                                 enter,
                                 {key::kLeft, 400},
                                 {key::kF1, kTap, kPage},
                                 {key::kReturn, kTap, kPage},
                                 {key::kDown, kTap},
                                 {key::kReturn, kTap, kPage},
                                 {key::kF1, kTap, kPage},
                                 {key::kDown, kTap},
                                 {key::kDown, kTap},
                                 {key::kReturn, kTap, kPage}, // the help
                                 {key::kEscape, kTap, kPage},
                                 {key::kF1, kTap, kPage},
                                 {key::kEscape, kTap, kPage}});
    rec.add(target.gameId + ".played", played(first, target));

    // From there back to the way out; the next room saved in the third place, and then a life given up.
    target.resumeSave = "2";
    PlayingSystem second(500, {{key::kLeft, 2800},
                               {key::kDown, kStep, 5000},
                               {key::kF1, kTap, kPage},
                               {key::kReturn, kTap, kPage},
                               {key::kDown, kTap},
                               {key::kDown, kTap},
                               {key::kReturn, kTap, kPage},
                               {key::kF1 + 5, kTap, 2000}});
    rec.add(target.gameId + ".resumed", played(second, target));
    for (const SavedGameInfo &save : engine.savedGames(target))
        rec.add(target.gameId + ".saved." + save.id, save.label);

    // As the launcher starts it.
    PlayingSystem launched(kStart, {enter});
    const Error err = engine.create(launched, target)->run();
    rec.add(target.gameId + ".run", err ? err.message : launched.endedByItself() ? "ended by itself" : "ended");
    rec.add(target.gameId + ".title", launched.title());
    target.resumeSave = "4";
    const Error missing = engine.create(launched, target)->run();
    rec.add(target.gameId + ".no save", missing.message);
}

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("paganitzu");
    if (!engine)
        return test::fail("paganitzu isn't registered");
    for (const std::string id : {"paganitzu1", "paganitzu2", "paganitzu3"}) {
        const std::filesystem::path dir = tmp / id;
        test::makePaganitzu(dir, id);
        const std::vector<DetectedGame> found = engine->detect(dir);
        rec.add(id + ".games", static_cast<int64_t>(found.size()));
        if (found.size() != 1)
            return test::fail(id + " isn't recognised alone");
        rec.add(id + ".description", found[0].description);
        rec.add(id + ".verify", engine->verifyGameFiles(id, dir) ? "damaged" : "whole");

        GameTarget target;
        target.engineId = found[0].engineId;
        target.gameId = found[0].gameId;
        target.path = dir;
        target.savePath = tmp / "saves";
        target.description = found[0].description;
        std::filesystem::create_directories(target.savePath);
        if (id == "paganitzu1") {
            playPart1(rec, *engine, target);
        } else {
            HeadlessSystem system;
            const Error err = engine->create(system, target)->run();
            rec.add(id + ".run", err ? err.message : "ended");
        }

        // The room in CGA, with its cells' numbers; the first pictures and the last; the message; two sounds.
        ViewingSystem viewing({'c', 'n', key::kTab, key::kRight, key::kEnd, key::kTab, 'c', key::kTab, key::kRight,
                               key::kSpace, key::kTab, key::kEscape});
        const Error viewed = findViewer("paganitzu")->create(viewing, target)->run();
        rec.add(id + ".viewer",
                viewed ? viewed.message : std::to_string(viewing.frames()) + " " + viewing.screens.hex());
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/paganitzu/data/engine-record.txt", "paganitzu.engine",
              "tests/engines/paganitzu/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("paganitzu.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
