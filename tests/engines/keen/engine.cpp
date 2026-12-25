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
// Each game is found, imported and its files checked; the data viewer goes
// through made-up games' data; and made-up episodes 1 to 3 are played: the
// title, the map, a level, a saved game gone back to, the high scores; and so
// are made-up episodes 4 and 5, with their control panels and their demos. Add
// steps as the engine learns more (see tests/engines/idtech3/engine.cpp), then
// --update and review the record.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/keen/fake_data.h"
#include "tests/engines/keen/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <map>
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

// Presses keys at their times, and sums up what's shown at others.
class PlayingSystem : public HeadlessSystem {
public:
    struct Press {
        uint64_t from;
        uint64_t to;
        uint32_t key;
    };
    explicit PlayingSystem(const std::vector<Press> &presses, uint64_t end) : _end(end) {
        for (const Press &press : presses) {
            _events.emplace(press.from, key(press.key));
            Event up = key(press.key);
            up.type = EventType::kKeyUp;
            _events.emplace(press.to, up);
        }
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = screen;
    }
    bool pollEvent(Event &event) override {
        const uint64_t now = getMillis();
        if (!_events.empty() && _events.begin()->first <= now) {
            event = _events.begin()->second;
            _events.erase(_events.begin());
            return true;
        }
        event = {};
        event.type = EventType::kQuit;
        return now >= _end && !std::exchange(_left, true);
    }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        while (!looks.empty() && getMillis() >= looks.begin()->first) {
            test::Hash hash;
            hash.bytes(_screen.pixels.data(), _screen.pixels.size());
            seen.emplace_back(looks.begin()->second, hash.hex());
            looks.erase(looks.begin());
        }
    }

    std::map<uint64_t, std::string> looks; // names for what's shown at a time
    std::vector<std::pair<std::string, std::string>> seen;

private:
    std::multimap<uint64_t, Event> _events;
    Surface _screen;
    uint64_t _end;
    bool _left = false;
};

// Plays a part of a made-up game, and records what's seen of it and its saved games.
void playPart(const MetaEngine &engine, const GameTarget &target, const std::string &part, PlayingSystem &system,
              test::Record &rec) {
    const std::string name = target.gameId + "." + part;
    const Error err = engine.create(system, target)->run();
    rec.add(name + ".ended", err ? "error: " + err.message : std::string("ok"));
    for (const auto &[what, hash] : system.seen)
        rec.add(name + "." + what, hash);
    for (const SavedGameInfo &save : engine.savedGames(target))
        rec.add(name + ".save." + save.id, save.label);
}

GameTarget playedTarget(const std::filesystem::path &tmp, int episode) {
    GameTarget target;
    target.gameId = "keen" + std::to_string(episode);
    target.description = "Keen";
    target.path = tmp / ("played" + target.gameId);
    target.savePath = tmp / ("saves" + target.gameId);
    std::filesystem::create_directories(target.savePath);
    return target;
}

void playVorticons(const std::filesystem::path &tmp, int episode, const MetaEngine &engine, test::Record &rec) {
    GameTarget target = playedTarget(tmp, episode);
    keen::test::makePlayable(target.path, episode);

    // Past the credits, a new game, a save, then through the first level.
    PlayingSystem first({{2500, 2600, key::kSpace},
                         {5000, 5100, key::kReturn},
                         {11000, 11100, key::kF1 + 4},
                         {12000, 12100, uint32_t('3')},
                         {13000, 13100, key::kReturn},
                         {14000, 24000, key::kRight},
                         {14450, 14550, key::kLCtrl}},
                        32000);
    first.looks = {{4900, "title"},  {4950, "menu"},   {10900, "map"}, {11900, "asked"},
                   {12900, "saved"}, {18000, "level"}, {31000, "done"}};
    playPart(engine, target, "play", first, rec);

    // From the save, which waits for a key: the status, then out to the title, by way of the high scores.
    target.resumeSave = "3";
    PlayingSystem again(
        {{6000, 6100, key::kSpace}, {7000, 7100, key::kSpace}, {8000, 8100, key::kEscape}, {9000, 9100, uint32_t('t')}},
        20000);
    again.looks = {{5900, "map"}, {6900, "status"}, {8900, "asked"}, {13000, "over"}, {19000, "scores"}};
    playPart(engine, target, "resume", again, rec);

    target.resumeSave = "4";
    PlayingSystem missing({}, 1000);
    playPart(engine, target, "missing", missing, rec);
}

void playGalaxy(const std::filesystem::path &tmp, const MetaEngine &engine, int episode, test::Record &rec) {
    GameTarget target = playedTarget(tmp, episode);
    keen::test::makePlayableGalaxy(target.path, episode);
    const auto tap = [](uint64_t at, uint32_t code) { return PlayingSystem::Press{at, at + 100, code}; };

    // Past the opening, a new game, a save from the control panel, the help, and through the first level.
    PlayingSystem first({tap(500, key::kSpace),
                         tap(1100, key::kSpace),
                         tap(2700, key::kReturn),
                         tap(3300, key::kReturn),
                         tap(9000, key::kEscape),
                         tap(10000, 's'),
                         tap(10300, key::kReturn),
                         tap(10900, key::kReturn),
                         tap(11200, 'h'),
                         tap(11400, 'i'),
                         tap(11600, key::kReturn),
                         tap(12200, key::kEscape),
                         tap(12800, 'r'),
                         tap(13100, key::kReturn),
                         tap(14000, key::kF1),
                         tap(16000, key::kEscape),
                         {17000, 17500, key::kRight},
                         tap(17700, key::kLCtrl),
                         {23000, 31000, key::kRight},
                         tap(23200, key::kLCtrl)},
                        36000);
    first.looks = {{450, "opening"}, {1000, "title"},  {2600, "menu"},  {8900, "map"},
                   {9900, "panel"},  {12100, "saved"}, {15900, "help"}, {22900, "level"},
                   {23600, "jump"},  {27000, "right"}, {35900, "done"}};
    playPart(engine, target, "play", first, rec);

    // From the save: the status, then into the second level, to what's deadly in it.
    target.resumeSave = "1";
    PlayingSystem again({tap(2000, key::kSpace),
                         tap(3000, key::kReturn),
                         tap(5000, key::kSpace),
                         {6000, 7200, key::kRight},
                         tap(7400, key::kLCtrl),
                         {13000, 16000, key::kRight},
                         tap(21000, key::kDown),
                         tap(21500, key::kReturn)},
                        26000);
    again.looks = {{1900, "paused"}, {2900, "map"},   {4900, "status"},
                   {12900, "level"}, {20000, "died"}, {25000, "map again"}};
    playPart(engine, target, "resume", again, rec);

    target.resumeSave = "4";
    PlayingSystem missing({}, 1000);
    playPart(engine, target, "missing", missing, rec);

    // Left alone, the title goes round its demos and the high scores.
    target.resumeSave.clear();
    PlayingSystem alone({}, 80000);
    for (uint64_t at = 8000; at < 80000; at += 8000)
        alone.looks[at] = std::to_string(at / 1000);
    playPart(engine, target, "alone", alone, rec);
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
    for (const int episode : {1, 2, 3})
        playVorticons(tmp, episode, *engine, rec);
    for (const int episode : {4, 5})
        playGalaxy(tmp, *engine, episode, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/keen/data/engine-record.txt", "keen.engine",
              "tests/engines/keen/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("keen.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
