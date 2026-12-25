// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI as a whole, without any game's files: the basic engine test, run by
// ctest and CI. It makes a small game of its own, has the engine find it and
// check its files; plays another; saves, loads and starts in a saved game in
// others; and goes through the pages of its data viewer on the last.
// What happens is compared with its record
// (tests/engines/agi/data/engine-record.txt).
//
//   reluva-tests agi.engine [--update]

#include "common/headless_system.h"
#include "engines/agi/game/save_folder.h"
#include "engines/agi/game/state.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include "tests/engines/agi/install.h"
#include "tests/engines/agi/script.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <set>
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
    Onlooker system(rec, {'p', key::kUp, key::kRight, key::kTab, key::kDown, '.', key::kTab, 'p', key::kTab, key::kEnd,
                          key::kTab, key::kTab, key::kEscape});
    GameTarget target;
    target.engineId = "agi";
    target.description = "A game made up";
    target.path = dir;
    if (const Error err = viewer->create(system, target)->run())
        test::fail("the viewer: " + err.message);
}

/**
 * A game that asks for a name and greets it, on a green picture; then the
 * player walks as the arrows say, and leaves by the menu.
 */
test::AgiGame playedGame() {
    using agi::ResourceType;
    using test::action;
    using test::all;
    using test::when;
    test::AgiGame game;
    const test::Bytes start = all({
        action("set", {50}),
        action("hold.key"),
        action("set.menu", {1}),
        action("set.menu.item", {2, 9}),
        action("submit.menu"),
        action("set.key", {27, 0, 8}),
        action("set", {agi::flag::kMenus}),
        action("assignn", {agi::variable::kMostScore, 5}),
        action("configure.screen", {1, 23, 0}),
        action("status.line.on"),
        action("assignn", {90, 1}),
        action("load.pic", {90}),
        action("draw.pic", {90}),
        action("load.view", {0}),
        action("animate.obj", {0}),
        action("position", {0, 50, 100}),
        action("set.view", {0, 0}),
        action("draw", {0}),
        action("show.pic"),
        action("load.sound", {0}),
        action("sound", {0, 60}),
        action("set.cursor.char", {4}),
        action("get.string", {6, 3, 5, 3, 8}),
        action("print", {5}),
        action("addn", {agi::variable::kScore, 2}),
    });
    const test::Bytes code = all({
        when(test::isUnset(50), start),
        when(test::worked(8), action("menu.input")),
        when(test::worked(9), action("quit", {1})),
        {agi::kReturnAction},
    });
    game.add(ResourceType::kLogic, 0, 0, test::makeLogic(code, {" Game ", "Quit", "Your name: ", "_", "Hello, %s6!"}));
    game.add(ResourceType::kPicture, 1, 0, {0xf0, 2, 0xf8, 50, 70, 0xff});
    game.add(ResourceType::kView, 0, 0, test::makeTwoWayView());
    game.add(ResourceType::kSound, 0, 0, test::makeSound());
    return game;
}

/** A player who holds keys down for a time, notes what the screen shows at each change, and leaves in the end. */
class Player : public HeadlessSystem {
public:
    /** A key, and from when to when it's held, in milliseconds. */
    struct Held {
        uint32_t key;
        uint64_t from;
        uint64_t to;
    };

    Player(test::Record &record, std::string name, const std::vector<Held> &keys)
        : _record(record), _name(std::move(name)) {
        for (const Held &held : keys) {
            _moves.push_back({held.from, held.key, true});
            _moves.push_back({held.to, held.key, false});
        }
        std::ranges::stable_sort(_moves, {}, &Move::at);
    }

    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = test::Hash().bytes(screen.pixels).hex();
    }
    // What's heard, taken as the time goes by.
    Error startAudio(AudioCallback callback) override {
        _audio = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _audio = {}; }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!_audio)
            return;
        std::vector<int16_t> heard(size_t(ms) * size_t(audioRate()) / 1000 * 2);
        _audio(heard.data(), int(heard.size() / 2));
        _loudest = std::max(_loudest, *std::ranges::max_element(heard));
        _heard.bytes(heard.data(), heard.size() * sizeof heard[0]);
    }
    std::string heard() { return "loudest " + std::to_string(_loudest) + ", " + _heard.hex(); }

    bool pollEvent(Event &event) override {
        constexpr uint64_t kLongest = 20000;
        if (getMillis() > kLongest && !_left) {
            _left = true;
            event.type = EventType::kQuit;
            return true;
        }
        if (_typed != 0) {
            event.type = EventType::kTextInput;
            event.text[0] = _typed;
            event.text[1] = 0;
            _typed = 0;
            return true;
        }
        if (_next == _moves.size() || getMillis() < _moves[_next].at)
            return false;
        const Move &move = _moves[_next];
        _record.add(_name + "." + std::to_string(_next++), _screen);
        event.type = move.down ? EventType::kKeyDown : EventType::kKeyUp;
        event.key = move.key;
        if (move.down && move.key >= ' ' && move.key < 0x7f)
            _typed = char(move.key);
        return true;
    }

private:
    struct Move {
        uint64_t at;
        uint32_t key;
        bool down;
    };

    test::Record &_record;
    std::string _name;
    std::vector<Move> _moves;
    size_t _next = 0;
    bool _left = false;
    char _typed = 0; // by the last key
    AudioCallback _audio;
    int16_t _loudest = 0;
    test::Hash _heard;
    std::string _screen;
};

void playTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    const std::filesystem::path dir = tmp / "played";
    playedGame().write(dir);
    Player system(rec, "play",
                  {{'m', 500, 560},
                   {'o', 600, 660},
                   {key::kReturn, 800, 860},
                   {key::kReturn, 1200, 1260}, // the greeting is up
                   {key::kRight, 1500, 2100},
                   {key::kDown, 1900, 2500},
                   {key::kEscape, 2800, 2860},
                   {key::kReturn, 3200, 3260}}); // the menu is
    GameTarget target;
    target.engineId = "agi";
    target.description = "A game made up";
    target.path = dir;
    const Error err = engine.create(system, target)->run();
    rec.add("play.end",
            (err ? err.message : "quit") + " after " + std::to_string(system.getMillis()) + " ms, " + system.title());
    rec.add("play.heard", system.heard());
}

constexpr uint32_t kF5 = key::kF1 + 4;
constexpr uint32_t kF7 = key::kF1 + 6;

/** A game that is saved with F5, loaded with F7, and left with Esc; it counts in a variable how often it was loaded. */
test::AgiGame savedGame() {
    using agi::ResourceType;
    using test::action;
    using test::all;
    using test::when;
    const test::Bytes code = all({
        when(test::isUnset(50), all({action("set", {50}), action("set.game.id", {1}), action("set.string", {6, 2}),
                                     action("set.simple", {6}), action("set.key", {0, 0x3f, 8}),
                                     action("set.key", {0, 0x41, 9}), action("set.key", {27, 0, 10})})),
        when(test::isSet(agi::flag::kRestored), action("increment", {100})),
        when(test::worked(8), action("save.game")),
        when(test::worked(9), action("restore.game")),
        when(test::worked(10), action("quit", {1})),
        {agi::kReturnAction},
    });
    test::AgiGame game;
    game.add(ResourceType::kLogic, 0, 0, test::makeLogic(code, {"MG", "Ann"}));
    return game;
}

/** A save from the original in the game's folder is loaded, and the folder is left as it was. */
void savesTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    const std::filesystem::path dir = tmp / "saved";
    savedGame().write(dir);
    GameTarget target;
    target.engineId = "agi";
    target.description = "A game made up";
    target.path = dir;
    target.savePath = tmp / "first";
    Player first(rec, "save", {{kF5, 300, 360}, {key::kReturn, 600, 660}, {key::kEscape, 900, 960}});
    CHECK(!engine.create(first, target)->run());

    const auto filesIn = [](const std::filesystem::path &folder) {
        std::set<std::string> names;
        for (const auto &file : std::filesystem::directory_iterator(folder))
            names.insert(file.path().filename().string());
        return names;
    };
    CHECK(filesIn(target.savePath) == std::set<std::string>{"MGSG.1"} && !filesIn(dir).contains("MGSG.1"));
    std::filesystem::copy_file(target.savePath / "MGSG.1", dir / "MGSG.1");
    const std::set<std::string> before = filesIn(dir);
    target.savePath = tmp / "second";
    Player second(rec, "load",
                  {{kF7, 300, 360}, {key::kReturn, 600, 660}, {kF5, 900, 960}, {key::kEscape, 1200, 1260}});
    CHECK(!engine.create(second, target)->run());

    agi::SaveFolder folder;
    agi::SavedGame inGame;
    agi::SavedGame inSaves;
    folder.setPath(dir);
    CHECK(filesIn(dir) == before && !folder.read("MG", 1, inGame) && inGame.variables[100] == 0);
    folder.setPath(target.savePath);
    CHECK(!folder.read("MG", 1, inSaves) && inSaves.variables[100] == 1);
}

/** Continue Game: what the launcher is told of the saved games, and starting in one. */
void resumeTest(const MetaEngine &engine, const std::filesystem::path &tmp, test::Record &rec) {
    GameTarget target;
    target.engineId = "agi";
    target.gameId = "mumg";
    target.description = "A game made up";
    target.path = tmp / "resumed";
    target.savePath = tmp / "resumed-saves";
    savedGame().write(target.path);
    CHECK(engine.savedGames(target).empty());

    // The original's in the game's folder count until there are others.
    test::Record unkept;
    Player saver(unkept, "saver", {{kF5, 300, 360}, {key::kReturn, 600, 660}, {key::kEscape, 900, 960}});
    CHECK(!engine.create(saver, target)->run());
    agi::SavedGame game;
    agi::SaveFolder folder;
    folder.setPath(target.savePath);
    CHECK(!folder.read("MG", 1, game));
    std::filesystem::remove_all(target.savePath);
    game.description = "Ben";
    game.variables[agi::variable::kScore] = 5;
    game.variables[agi::variable::kMostScore] = 18;
    folder.setPath(target.path);
    CHECK(!folder.write(2, game) && !folder.write(3, game));
    std::filesystem::resize_file(target.path / "MGSG.3", 300);
    std::vector<SavedGameInfo> saves = engine.savedGames(target);
    CHECK(saves.size() == 1 && saves[0].id == "MGSG.2" && saves[0].label == "Ben, 5 of 18 rhymes");
    CHECK(saves[0].modified > 0 && !std::filesystem::exists(target.savePath));

    target.resumeSave = "MGSG.2";
    Player player(rec, "resume", {{kF5, 300, 360}, {key::kEscape, 600, 660}});
    CHECK(!engine.create(player, target)->run());
    folder.setPath(target.savePath);
    CHECK(!folder.read("MG", 2, game) && game.variables[100] == 1 && game.description == "Ben");
    folder.setPath(target.path);
    CHECK(!folder.read("MG", 2, game) && game.variables[100] == 0);

    std::filesystem::remove(target.path / "MGSG.2");
    saves = engine.savedGames(target);
    CHECK(saves.size() == 1 && saves[0].id == "MGSG.2");

    for (const char *const damagedOrNone : {"MGSG.3", "MGSG.4", "MGSG.13", "../MGSG.2"}) {
        target.resumeSave = damagedOrNone;
        Player nobody(rec, "none", {});
        CHECK(engine.create(nobody, target)->run());
    }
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
    playTest(*engine, tmp, rec);
    savesTest(*engine, tmp, rec);
    resumeTest(*engine, tmp, rec);
    viewerTest(tmp, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/agi/data/engine-record.txt", "agi.engine",
              "tests/engines/agi/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("agi.engine", {
                                                          {"find, check, play, save and view",
                                                           [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                                      });
