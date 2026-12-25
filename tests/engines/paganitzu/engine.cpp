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
// Each part is played: the story and the title gone through, moved in,
// saved from the menu, gone on with in the next room, quit, and won by a
// code, with a name for the high scores; and in Part 2 Al's dream and the
// middle scene, and in Part 3 the other world and the curse besides. Most of
// it is played again in CGA's colours. Every part's files are gone through in
// the data viewer. Add steps as the engine learns more of its games, then
// --update and review the record.

#include "common/headless_system.h"
#include "common/stream.h"
#include "engines/paganitzu/formats/saves.h"
#include "engines/paganitzu/render/artwork.h"
#include "engines/paganitzu/ui/game.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/paganitzu/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>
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
        char text = 0; // typed with it
    };

    PlayingSystem(uint64_t startMs, const std::vector<Press> &presses) {
        uint64_t time = startMs;
        for (const Press &press : presses) {
            add(time, EventType::kKeyDown, press.key);
            if (press.text) {
                add(time, EventType::kTextInput, 0);
                _events.back().second.text[0] = press.text;
            }
            add(time += press.heldMs, EventType::kKeyUp, press.key);
            time += press.thenMs;
        }
        add(time, EventType::kQuit, 0);
    }

    /** Has these keys held together besides. */
    void hold(std::initializer_list<uint32_t> keys, uint64_t fromMs, uint64_t forMs) {
        for (const uint32_t key : keys) {
            add(fromMs, EventType::kKeyDown, key);
            add(fromMs + forMs, EventType::kKeyUp, key);
        }
        std::ranges::stable_sort(_events, {}, &std::pair<uint64_t, Event>::first);
    }

    test::Hash screens;

    /** Whether the game ended before the player was asked to leave it. */
    bool endedByItself() const { return !_events.empty(); }

    void setPalette(const Color *colors, int start, int count) override {
        HeadlessSystem::setPalette(colors, start, count);
        for (int i = 0; i < count; ++i)
            screens.bytes(std::vector<uint8_t>{colors[i].r, colors[i].g, colors[i].b});
    }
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
    const bool isCga = target.settings.contains("graphics");
    if (const Error err = art.load(*paganitzu::findPart(target.gameId), target.path,
                                   isCga ? paganitzu::Display::kCga : paganitzu::Display::kEga))
        return err.message;
    if (const Error err = paganitzu::Game(system, target, art, kSeed).run())
        return err.message;
    return std::to_string(system.getMillis()) + " ms, " + system.screens.hex();
}

using Press = PlayingSystem::Press;
constexpr uint64_t kStart = 500;
constexpr uint64_t kStep = 150;
constexpr uint64_t kTap = 30;
constexpr uint64_t kPage = 1500; // for a page to open
constexpr uint64_t kRoom = 2500; // for a room to appear, with its hint
constexpr Press kEnter{key::kReturn, kTap, 500};
constexpr Press kEscape{key::kEscape, kTap, 500};
constexpr Press kUp{key::kUp, kTap};
constexpr Press kDown{key::kDown, kTap};
constexpr Press kOpen{key::kReturn, kTap, kPage};
constexpr Press kMenu{key::kF1, kTap, kPage};
constexpr Press kBack{key::kEscape, kTap, kPage};

/** The game played by `system`, kept as `step`. */
void addPlayed(test::Record &rec, const GameTarget &target, const std::string &step, PlayingSystem &system) {
    const std::string result = played(system, target);
    rec.add(target.gameId + "." + step, result + (system.endedByItself() ? ", ended by itself" : ""));
}

/** Goes on with a saved game, and types a code in its menu, whose keys are held together; then the rest. */
PlayingSystem withCode(std::string_view code, const std::vector<Press> &rest) {
    std::vector<Press> presses{{key::kF1, kTap, 2 * kPage}};
    for (const char digit : code)
        presses.push_back({uint32_t(digit), kTap});
    presses.back().thenMs = rest.begin()->thenMs;
    presses.insert(presses.end(), rest.begin() + 1, rest.end());
    PlayingSystem system(kRoom, presses);
    system.hold({key::kLCtrl, 'a', 'l'}, kRoom + kPage, 200);
    return system;
}

/** What waits after the last of a code's digits. */
constexpr Press thenWait(uint64_t milliseconds) {
    return {0, 0, milliseconds};
}

/** The answer to whether to play another game. */
constexpr Press kNoMore{'n', kTap, kPage, 'n'};

/** Types a name for the high scores and leaves the title; the table then. */
void win(test::Record &rec, const GameTarget &target, std::string_view code, std::vector<Press> ending,
         const std::string &file) {
    const std::vector<Press> name{{'a', kTap, 100, 'a'},
                                  {'1', kTap, 100, '1'},
                                  {'a', kTap, 100, 'A'},
                                  {'b', kTap, 100, 'b'},
                                  {key::kBackspace, kTap, 100},
                                  kOpen,
                                  kEscape,
                                  kEscape};
    ending.insert(ending.end(), name.begin(), name.end());
    PlayingSystem won = withCode(code, ending);
    addPlayed(rec, target, "won", won);
    std::vector<uint8_t> scores;
    readFile(target.savePath / file, scores);
    paganitzu::HighScores table;
    if (const Error err = paganitzu::readHighScores(scores, table))
        test::fail("the scores: " + err.message);
    for (const paganitzu::HighScore &score : table)
        rec.add(target.gameId + ".score." + std::to_string(score.score), score.name);
}

void addSaves(test::Record &rec, const MetaEngine &engine, const GameTarget &target) {
    for (const SavedGameInfo &save : engine.savedGames(target))
        rec.add(target.gameId + (target.settings.contains("graphics") ? ".cga" : "") + ".saved." + save.id, save.label);
}

void playPart1(test::Record &rec, const MetaEngine &engine, GameTarget target) {
    // The logos and the whole story; the title left alone; each of its pages, and out by its last item.
    PlayingSystem titled(kStart, {{'x', kTap, 6000}, // too early to turn a page
                                  {'x', kTap, 500},
                                  {key::kF1, kTap, 500},
                                  kEnter,
                                  kEnter,
                                  kEnter,
                                  {key::kReturn, kTap, 32000}, // its last page, and the title's others by themselves
                                  kDown,
                                  kOpen, // the scores
                                  kEscape,
                                  kDown,
                                  kOpen, // about the game
                                  kEnter,
                                  kOpen,
                                  kUp,
                                  kUp,
                                  kOpen, // how to order it
                                  kEnter,
                                  {'x', kTap, 500},
                                  kEnter,
                                  kOpen,
                                  kUp,
                                  kEnter});
    addPlayed(rec, target, "titled", titled);

    // A key, a boulder into water, a gem out of a wall; a pause; saved in the second place; the menu's help; no game to restore.
    PlayingSystem first(kStart, {kEscape,
                                 {key::kEscape, kTap, 3000},
                                 {key::kReturn, kTap, kRoom},
                                 kEnter,
                                 {key::kRight, 3000},
                                 {'p', kTap, 600},
                                 kEnter,
                                 {key::kLeft, 400},
                                 kMenu,
                                 kOpen,
                                 kDown,
                                 kOpen,
                                 kMenu,
                                 kDown,
                                 kDown,
                                 kOpen, // the help
                                 kBack,
                                 kMenu,
                                 kDown,
                                 kOpen,
                                 kEnter, // the first place, which is empty
                                 kBack,
                                 kBack});
    addPlayed(rec, target, "played", first);

    // From there back to the way out; the next room saved in the third place, and then a life given up.
    target.resumeSave = "2";
    PlayingSystem second(
        kStart,
        {{key::kLeft, 2800}, {key::kDown, kStep, 5000}, kMenu, kOpen, kDown, kDown, kOpen, {key::kF1 + 5, kTap, 2000}});
    addPlayed(rec, target, "resumed", second);
    addSaves(rec, engine, target);

    target.resumeSave = "3";
    win(rec, target, "589", {thenWait(200'000), kNoMore}, "P1_HIGH.SCO");

    // As the launcher starts it.
    PlayingSystem launched(kStart, {kEnter});
    const Error err = engine.create(launched, target)->run();
    rec.add(target.gameId + ".run", err ? err.message : launched.endedByItself() ? "ended by itself" : "ended");
    rec.add(target.gameId + ".title", launched.title());
    target.resumeSave = "4";
    const Error missing = engine.create(launched, target)->run();
    rec.add(target.gameId + ".no save", missing.message);
}

void playPart2(test::Record &rec, const MetaEngine &engine, GameTarget target) {
    // The logos and the whole story; the title left alone; each of its pages, and out by its last item.
    PlayingSystem titled(kStart, {{'x', kTap, 6000}, // too early to turn a page
                                  {'x', kTap, kPage},
                                  kOpen,
                                  kOpen,
                                  kOpen,
                                  kOpen,
                                  kOpen,
                                  {key::kReturn, kTap, 32000}, // its last page, and the title's others by themselves
                                  kDown,
                                  kOpen, // the scores
                                  kEscape,
                                  kDown,
                                  kOpen, // about the game
                                  kEnter,
                                  kOpen,
                                  kUp,
                                  kUp,
                                  kOpen, // how to order it
                                  kEnter,
                                  kOpen,
                                  kUp,
                                  kEnter});
    addPlayed(rec, target, "titled", titled);

    // Keys, gems and amulets, a boulder into lava; an amulet put down, and Al well away from it; the hint; saved.
    PlayingSystem first(kStart, {kEscape,
                                 {key::kEscape, kTap, 3000},
                                 {key::kReturn, kTap, kRoom},
                                 {key::kRight, 4000},
                                 {key::kReturn, kTap, 100},
                                 {key::kDown, 1300, 2500},
                                 {key::kDown, 1500},
                                 {key::kRight, 200, 3000},
                                 kOpen,
                                 kOpen,
                                 kOpen,
                                 {key::kReturn, kTap, 7000}, // its last page, and its points
                                 kMenu,
                                 kOpen,
                                 kDown,
                                 kOpen,
                                 kMenu,
                                 kDown,
                                 kDown,
                                 kOpen, // the help
                                 kBack,
                                 kBack});
    addPlayed(rec, target, "played", first);

    // Al killed by his own amulet; both levers in the room started again; and a life given up.
    target.resumeSave = "2";
    PlayingSystem second(kStart, {{key::kReturn, kTap, 4000},
                                  {key::kReturn, kTap, 3000},
                                  {key::kRight, 450},
                                  {key::kDown, kStep},
                                  {key::kRight, 1000, 1000},
                                  {key::kDown, kStep, 1000},
                                  {key::kF1 + 5, kTap, 2000}});
    addPlayed(rec, target, "resumed", second);

    // From the hint to the way out; the next room saved in the third place.
    PlayingSystem third(kStart, {{key::kLeft, 150},
                                 {key::kUp, 2300},
                                 {key::kLeft, 3500},
                                 {key::kDown, kStep, 5000},
                                 kMenu,
                                 kOpen,
                                 kDown,
                                 kDown,
                                 kOpen});
    addPlayed(rec, target, "left", third);
    addSaves(rec, engine, target);

    // Al's dream in room 15, to its end; then the way out of room 10, and all of the middle scene.
    target.resumeSave = "3";
    PlayingSystem dreaming = withCode("715", {thenWait(5000), {key::kUp, kStep, 3000}, {key::kLeft, 1500, 100'000}});
    addPlayed(rec, target, "dreamed", dreaming);
    PlayingSystem leaving = withCode("710", {thenWait(5000), {key::kLeft, kStep, 500}, {key::kRight, 1200, 200'000}});
    addPlayed(rec, target, "middle", leaving);

    win(rec, target, "589", {thenWait(330'000), kNoMore}, "P2_HIGH.SCO");
}

void playPart3(test::Record &rec, const MetaEngine &engine, GameTarget target) {
    // The logos and the whole story; the title left alone; its scores, and out by its last item.
    PlayingSystem titled(kStart, {{'x', kTap, 6000}, // too early to turn a page
                                  {'x', kTap, kPage},
                                  kOpen,
                                  kOpen,
                                  kOpen,
                                  kOpen,
                                  kOpen,
                                  {key::kReturn, kTap, 32000}, // its last page, and the title's others by themselves
                                  kDown,
                                  kOpen, // the scores
                                  kEscape,
                                  kUp,
                                  kUp,
                                  kEnter});
    addPlayed(rec, target, "titled", titled);

    // What's said as it starts; a red ball and a gem; the ball given for some ooze, and a boulder pushed; saved.
    PlayingSystem first(kStart, {kEscape,
                                 {key::kEscape, kTap, 3000},
                                 {key::kReturn, kTap, kRoom},
                                 kOpen,
                                 {key::kLeft, kStep, 1000},
                                 {key::kRight, 2500},
                                 kMenu,
                                 kOpen,
                                 kDown,
                                 kOpen,
                                 kMenu,
                                 kDown,
                                 kDown,
                                 kOpen, // the help
                                 kBack,
                                 kBack});
    addPlayed(rec, target, "played", first);

    // By the way to the other world, a while among its devils, and what's there; the sleeper woken, and Al as a devil; saved.
    target.resumeSave = "2";
    PlayingSystem warped = withCode("813", {thenWait(5000),
                                            {key::kLeft, kStep, 8000},
                                            {key::kRight, 2500, 12'000},
                                            {key::kRight, 250, 1500},
                                            kOpen,
                                            {key::kRight, 250, 1500},
                                            kOpen,
                                            {key::kRight, 250, 1500},
                                            kOpen,
                                            kOpen,
                                            kOpen,
                                            kOpen,
                                            kOpen,
                                            {key::kDown, 1000, 3000},
                                            kMenu,
                                            kOpen,
                                            kDown,
                                            kDown,
                                            kOpen});
    addPlayed(rec, target, "warped", warped);
    addSaves(rec, engine, target);
    target.resumeSave = "3";

    // The key that two of its pages wait for ends any that's only read for a while too. Three wait at its end.
    std::vector<Press> ending(22, {'x', kTap, 30'000});
    ending.push_back(thenWait(300'000));
    ending.insert(ending.end(), 3, {'x', kTap, 3000});
    win(rec, target, "689", ending, "P3_HIGH.SCO");
}

/** The title, the story, a little of a room and what's told, each once more in CGA's four colours. */
void playInCga(test::Record &rec, const MetaEngine &engine, GameTarget target) {
    target.settings["graphics"] = "cga";
    target.savePath /= "cga"; // with high scores of its own
    std::filesystem::create_directories(target.savePath);
    const bool isPart3 = target.gameId == "paganitzu3";
    std::vector<Press> toPlay(12, kOpen);
    toPlay.insert(toPlay.end(), {kEscape, kDown, kOpen, kEscape, kDown, kOpen, kEnter, kOpen, kUp, kUp, kOpen, kEnter});
    PlayingSystem titled(kStart, toPlay);
    addPlayed(rec, target, "cga.titled", titled);

    const std::string_view code = isPart3 ? "813" : target.gameId == "paganitzu2" ? "710" : "702";
    std::vector<Press> presses{{key::kEscape, kTap, 500},
                               {key::kEscape, kTap, 3000},
                               {key::kReturn, kTap, kRoom},
                               kOpen,
                               {key::kRight, 2500},
                               kMenu,
                               kOpen,
                               kOpen}; // saved in the first place
    PlayingSystem played(kStart, presses);
    addPlayed(rec, target, "cga.played", played);
    addSaves(rec, engine, target);
    target.resumeSave = "1";
    PlayingSystem further =
        withCode(code, {thenWait(5000), {key::kLeft, kStep, isPart3 ? 8000U : 500U}, {key::kRight, 1200, 200'000}});
    addPlayed(rec, target, "cga.further", further);

    // Part 3's ending has 48 pages, and Part 1's and 2's go on by themselves.
    std::vector<Press> ending(isPart3 ? 60 : 0, {'x', kTap, 3000});
    ending.insert(ending.begin(), thenWait(isPart3 ? 3000 : 330'000));
    if (!isPart3)
        ending.push_back(kNoMore);
    PlayingSystem won = withCode(isPart3 ? "689" : "589", ending);
    addPlayed(rec, target, "cga.won", won);

    target.resumeSave.clear();
    PlayingSystem launched(kStart, {kEnter});
    const Error err = engine.create(launched, target)->run();
    rec.add(target.gameId + ".cga.run", err ? err.message : "ended");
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
        } else if (id == "paganitzu2") {
            playPart2(rec, *engine, target);
        } else {
            playPart3(rec, *engine, target);
        }
        playInCga(rec, *engine, target);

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
