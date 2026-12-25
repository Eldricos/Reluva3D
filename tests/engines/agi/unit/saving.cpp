// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: saving and loading while a made-up game is played.

#include "engines/agi/game/interpreter.h"

#include "common/stream.h"
#include "tests/engines/agi/install.h"
#include "tests/engines/agi/script.h"
#include "tests/support/test.h"

#include <chrono>
#include <map>

using namespace reluva;
using namespace reluva::agi;
using namespace reluva::test;

namespace {

constexpr uint8_t kSave = 8; // controllers
constexpr uint8_t kLoad = 9;
constexpr uint8_t kChange = 10;

/** A player who presses keys at certain ticks, and looks at the game at others. */
class Player : public Host {
public:
    using Moves = std::map<int, std::function<void(Interpreter &)>>;

    explicit Player(Moves moves) : _moves(std::move(moves)) {}

    /** @param slot A saved game to start in; 0 for none. */
    Error play(const std::filesystem::path &dir, const std::filesystem::path &saves, int slot = 0) {
        Interpreter game(*this, 1, SoundDevice::kTandy);
        game.setSaves(saves);
        if (slot)
            game.goOnWith(slot);
        _game = &game;
        const Error opened = game.open(dir);
        return opened ? opened : game.run();
    }

    bool nextTick(const Surface &screen) override {
        shown = screen.pixels;
        if (const auto move = _moves.find(++_tick); move != _moves.end())
            move->second(*_game);
        return _tick < _moves.rbegin()->first;
    }
    void playSound(const std::shared_ptr<const Sound> &) override {}
    void stopSound() override {}
    void setQuieter(uint8_t) override {}

    std::vector<uint8_t> shown;

private:
    Moves _moves;
    Interpreter *_game = nullptr;
    int _tick = 0;
};

Player::Moves::mapped_type press(uint16_t key) {
    return [key](Interpreter &game) { game.input().addKey(key); };
}

Player::Moves::mapped_type go(uint8_t direction) {
    return [direction](Interpreter &game) { game.input().addDirection(direction); };
}

/**
 * A game of `player`'s: a room with a figure on a green picture, and a thing
 * added to it; and keys to save, to load, and to change what's there.
 */
void makeGame(const std::filesystem::path &dir, const std::string &player) {
    const Bytes start =
        all({action("set", {50}), action("set.game.id", {1}), action("set.string", {6, 2}), action("set.simple", {6}),
             action("script.size", {20}), action("set.key", {'s', 0, kSave}), action("set.key", {'l', 0, kLoad}),
             action("set.key", {'c', 0, kChange}), action("new.room", {2})});
    const Bytes keys = all({
        when(worked(kSave), action("save.game")),
        when(worked(kLoad), all({action("restore.game"), action("increment", {102})})),
        when(isSet(flag::kRestored), action("increment", {101})),
        action("call.v", {variable::kRoom}),
    });
    const Bytes enter =
        all({action("assignn", {90, 1}), action("load.pic", {90}), action("draw.pic", {90}), action("load.view", {1}),
             action("add.to.pic", {1, 0, 0, 20, 60, 5, 4}), action("discard.pic", {90}), action("animate.obj", {0}),
             action("position", {0, 50, 100}), action("set.view", {0, 1}), action("draw", {0}),
             action("block", {10, 90, 70, 110}), action("show.pic"), action("assignn", {100, 7})});
    const Bytes change = all({action("assignn", {100, 9}), action("erase", {0}), action("load.sound", {1}),
                              action("clear.lines", {5, 10, 4}), action("unblock")});
    const Bytes room = all({when(isSet(flag::kNewRoom), enter), when(worked(kChange), change)});

    AgiGame files;
    files.add(ResourceType::kLogic, 0, 0,
              makeLogic(all({when(isUnset(50), start), keys, {kReturnAction}}), {"TEST", player}));
    files.add(ResourceType::kLogic, 2, 0, makeLogic(all({room, {kReturnAction}}), {}));
    files.add(ResourceType::kPicture, 1, 0, {0xf0, 2, 0xf8, 50, 70, 0xff});
    files.add(ResourceType::kView, 1, 0, makeTwoWayView());
    files.add(ResourceType::kSound, 1, 0, makeSound());
    files.write(dir);
}

std::string saved(const std::filesystem::path &dir, size_t slot) {
    SaveFolder folder;
    folder.setPath(dir);
    return folder.slots("TEST")[slot - 1].description;
}

void setTime(const std::filesystem::path &file, int hours) {
    std::filesystem::last_write_time(file, std::filesystem::file_time_type::clock::now() + std::chrono::hours(hours));
}

void testBack(const std::filesystem::path &tmp) {
    makeGame(tmp, "Ann");
    std::vector<uint8_t> before;
    int asked = 0;
    Player player({{4, press('l')}, // nothing is saved yet
                   {8,
                    [&](Interpreter &game) {
                        CHECK(game.state().variables[102] == 1 && game.state().variables[101] == 0);
                        before = player.shown;
                        game.input().addKey('s');
                    }},
                   {12, press('c')},
                   {16,
                    [&](Interpreter &game) {
                        CHECK(player.shown != before && game.state().variables[100] == 9);
                        CHECK(!game.stage().figure(0).has(kDrawn) && game.stage().block().isEmpty());
                        game.input().addKey('l');
                    }},
                   {20, [&](Interpreter &game) {
                        const State &state = game.state();
                        CHECK(player.shown == before && state.variables[100] == 7);
                        CHECK(game.stage().figure(0).has(kDrawn) && game.stage().block().right == 70);
                        // The scripts started again from the top, once, and knew why.
                        CHECK(state.variables[101] == 1 && state.variables[102] == 1);
                        CHECK(!state.flags[flag::kRestored] && !state.flags[flag::kNewRoom]);
                        ++asked;
                    }}});
    CHECK(!player.play(tmp, tmp / "saves") && asked == 1);
    CHECK(saved(tmp / "saves", 1) == "Ann" && saved(tmp / "saves", 2).empty());
    SaveFolder folder;
    folder.setPath(tmp / "saves");
    SavedGame game;
    CHECK(!folder.read("TEST", 1, game));
    CHECK(game.picture == 1 && game.mostEvents == 20 && game.keys.size() == 3 && !game.block.isEmpty());
    using Kind = SavedEvent::Kind;
    std::vector<Kind> kinds;
    for (const SavedEvent &event : game.events)
        kinds.push_back(event.kind);
    CHECK((kinds == std::vector<Kind>{Kind::kLoadLogic, Kind::kLoadPicture, Kind::kDrawPicture, Kind::kLoadView,
                                      Kind::kAddToPicture, Kind::kDiscardPicture}));
}

void testList(const std::filesystem::path &tmp) {
    const std::filesystem::path saves = tmp / "saves";
    // The first time there's a list to choose from: for saving, of every slot.
    makeGame(tmp / "ann", "Ann");
    uint32_t cycles = 0;
    Player ann({{4, press('s')},
                {8, [&](Interpreter &game) { cycles = game.cycles(); }},
                {30,
                 [&](Interpreter &game) {
                     // Time stands still.
                     CHECK(game.cycles() == cycles && game.state().variables[variable::kSeconds] == 0);
                     game.input().addDirection(5);
                     game.input().addDirection(5);
                     game.input().addDirection(1);
                     game.input().addKey('x');
                     game.input().addKey(pckey::kEnter);
                 }},
                {35, press('s')}, // now it's known by its name
                {40, go(0)}});
    CHECK(!ann.play(tmp / "ann", saves));
    CHECK(saved(saves, 1).empty() && saved(saves, 2) == "Ann" && saved(saves, 3).empty());

    makeGame(tmp / "ben", "Ben");
    Player ben({{4, press('s')}, {6, go(1)}, {7, go(1)}, {8, press(pckey::kEnter)}, {12, go(0)}});
    setTime(saves / "TESTSG.2", -1);
    CHECK(!ben.play(tmp / "ben", saves)); // up from the second is the first, and then the last
    CHECK(saved(saves, 12) == "Ben" && saved(saves, 1).empty());

    // For loading, of those there are, with the last one saved chosen; whose name the player then has.
    makeGame(tmp / "cat", "Cat");
    setTime(saves / "TESTSG.12", -2);
    Player cat({{4, press('l')}, {6, press(pckey::kEnter)}, {10, press('c')}, {14, press('s')}, {18, go(0)}});
    CHECK(!cat.play(tmp / "cat", saves));
    SaveFolder folder;
    folder.setPath(saves);
    SavedGame game;
    CHECK(!folder.read("TEST", 2, game) && game.description == "Ann" && game.variables[100] == 9);
    CHECK(saved(saves, 1).empty() && saved(saves, 12) == "Ben");

    // Esc is none of them.
    Player none({{4, press('l')}, {6, press(pckey::kEscape)}, {10, [&](Interpreter &game) {
                                                                   CHECK(game.state().variables[101] == 0);
                                                               }}});
    CHECK(!none.play(tmp / "cat", saves));
}

void testFull(const std::filesystem::path &tmp) {
    const std::filesystem::path saves = tmp / "saves";
    makeGame(tmp / "ann", "Ann");
    Player ann({{4, press('s')}, {6, press(pckey::kEnter)}, {10, go(0)}});
    CHECK(!ann.play(tmp / "ann", saves));
    for (int slot = 2; slot <= kSaveSlots; ++slot) {
        const auto file = saves / ("TESTSG." + std::to_string(slot));
        std::filesystem::copy_file(saves / "TESTSG.1", file);
        setTime(file, -slot);
    }
    // Another player's, put away for the second time: there's no room for a name that's new.
    makeGame(tmp / "ben", "Ben");
    Player ben({{4, press('l')},
                {6, press(pckey::kEscape)},
                {10, press('s')},
                {12, press(pckey::kEscape)},
                {14, [&](Interpreter &) { CHECK(saved(saves, 1) == "Ann"); }},
                {16, press('s')},
                {18, go(5)},
                {20, press(pckey::kEnter)},
                {24, go(0)}});
    CHECK(!ben.play(tmp / "ben", saves));
    CHECK(saved(saves, 1) == "Ann" && saved(saves, 2) == "Ben" && saved(saves, 3) == "Ann");
}

// Started in a saved game, it's as if that had been chosen from the list at the start.
void testStartIn(const std::filesystem::path &tmp) {
    const std::filesystem::path saves = tmp / "saves";
    makeGame(tmp / "ann", "Ann");
    std::vector<uint8_t> before;
    Player ann({{4, go(3)},
                {8, go(3)}, // which stops
                {10, press('s')},
                {12, go(5)},
                {13, press(pckey::kEnter)},
                {17, [&](Interpreter &game) {
                     CHECK(game.stage().figure(0).x > 50);
                     before = ann.shown;
                 }}});
    CHECK(!ann.play(tmp / "ann", saves) && saved(saves, 2) == "Ann");

    makeGame(tmp / "ben", "Ben");
    Player ben({{3,
                 [&](Interpreter &game) {
                     const State &state = game.state();
                     CHECK(ben.shown == before && state.variables[variable::kRoom] == 2);
                     CHECK(game.stage().figure(0).x > 50 && state.variables[101] == 1);
                     // The keys are there, and the player is known by the saved game's name.
                     game.input().addKey('s');
                 }},
                {8, [&](Interpreter &game) { CHECK(game.cycles() > 4); }}});
    CHECK(!ben.play(tmp / "ben", saves, 2));
    CHECK(saved(saves, 1).empty() && saved(saves, 2) == "Ann");

    // One that isn't there isn't taken for a new game.
    Player nobody({{8, go(0)}});
    CHECK(nobody.play(tmp / "ben", saves, 3).message.find("TESTSG.3 can't be read") != std::string::npos);
}

void testFaults(const std::filesystem::path &tmp) {
    // A damaged one is told of, and the game goes on.
    const std::filesystem::path saves = tmp / "saves";
    makeGame(tmp / "ann", "Ann");
    Player ann({{4, press('s')}, {6, press(pckey::kEnter)}, {10, go(0)}});
    CHECK(!ann.play(tmp / "ann", saves));
    std::filesystem::resize_file(saves / "TESTSG.1", 1600);
    Player again({{4, press('l')},
                  {6, press(pckey::kEnter)},
                  {10, press(pckey::kEnter)},
                  {14, [&](Interpreter &game) {
                       CHECK(game.state().variables[101] == 0 && game.state().variables[102] == 1);
                   }}});
    CHECK(!again.play(tmp / "ann", saves));

    // One of a game with other figures, and one with no name.
    SaveFolder folder;
    folder.setPath(saves);
    SavedGame game;
    game.description = "Ann";
    game.gameId = "TEST";
    CHECK(!folder.write(1, game));
    Player other({{4, press('l')}, {6, press(pckey::kEnter)}, {10, go(0)}});
    CHECK(other.play(tmp / "ann", saves).message.find("another number of figures") != std::string::npos);
    makeGame(tmp / "nobody", "");
    Player nobody({{4, press('s')}, {10, go(0)}});
    CHECK(nobody.play(tmp / "nobody", saves).message.find("without a name") != std::string::npos);
}

// The interpreter's own words are taken from its file only when it's the one that is known.
void testWords(const std::filesystem::path &tmp) {
    const OwnTexts none = readOwnTexts(tmp);
    CHECK(!none.quit.empty() && !none.chooseSave.empty() && !none.replaceSave.empty());
    CHECK(writeFile(tmp / "AGIDATA.OVL", Bytes(8192, 'x')));
    CHECK(readOwnTexts(tmp).quit == none.quit);
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.saving", {
                                                               {"there and back", testBack},
                                                               {"the list", testList},
                                                               {"a full list", testFull},
                                                               {"started in", testStartIn},
                                                               {"faults", testFaults},
                                                               {"the interpreter's words", testWords},
                                                           });
