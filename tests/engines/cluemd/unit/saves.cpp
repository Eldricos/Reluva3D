// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's saved games: the original's layout, what's
// refused, the folder they're in, and turns gone on with
// (docs/engines/cluemd/formats/saves.md).

#include "common/stream.h"
#include "engines/cluemd/game/save_files.h"
#include "engines/cluemd/game/saved_game.h"
#include "engines/cluemd/ui/desk.h"
#include "engines/cluemd/ui/match_screen.h"
#include "engines/cluemd/ui/setup_screen.h"
#include "tests/engines/cluemd/install.h"
#include "tests/engines/cluemd/pressing.h"
#include "tests/engines/cluemd/rig.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;
using test::click;
using test::pause;
using test::reads;
using test::shows;
using test::tap;
using test::typed;

namespace {

using Known = Deductions::Known;

const Board &board() {
    static const Board kBoard = [] {
        Board board;
        for (size_t i = 0; i < board.places.size(); ++i)
            board.places[i] = {uint16_t(i), test::cluemdWays(i)};
        return board;
    }();
    return kBoard;
}

// Two people, one of them named, and a computer, the first on their way.
SavedGame someGame() {
    SavedGame game;
    game.players[0].kind = PlayerKind::kHuman;
    game.players[1] = {PlayerKind::kHuman, "Bo"};
    game.players[2].kind = PlayerKind::kComputer2;
    Chance chance(Chance::Kind::kOriginal, 7);
    Match &match = game.match.emplace(board(), game.players, chance);
    Computers computers(board(), match, chance, Levels::kOne);
    computers.begin();
    game.known = computers.knowledge();
    match.current = 0;
    match.seats[0].place = 121;
    match.walk = Walk({120, 121, 122}, 1, {0, 4});
    match.seats[1].autoReply = false;
    match.seats[5].place = 175;
    match.seats[5].called = true;
    Said said;
    said.who = 1;
    said.theory = {1, 18, 25};
    said.answered[0] = said.answered[2] = true;
    match.history.push_back(said);
    said = {};
    said.who = 0;
    said.theory = {12, 13, 30};
    said.accusation = true;
    match.history.push_back(said);
    return game;
}

constexpr size_t kPlayerAt = 28;
constexpr size_t kPlayerSize = 354;
constexpr size_t kHistoryAt = 3568;

// Where the original has everything.
void testLayout() {
    const SavedGame game = someGame();
    const std::vector<uint8_t> bytes = writeSavedGame(game);
    CHECK(bytes.size() == kSavedGameSize);
    const auto at = [&](size_t from, const std::vector<uint8_t> &expected) {
        return std::equal(expected.begin(), expected.end(), bytes.begin() + ptrdiff_t(from));
    };
    CHECK(at(0, {0x00, 0xa4, 0, 0, 11, 16, 23, 0, 4, 5, 0, 2, 0, 1, 0, 120, 121, 122, 0}));
    CHECK(at(kPlayerAt, {0x00, 0x21, 121, 0, 9, 0, 21, 26, 6, 25, 9, 13, 10, 17, 14, ' ', ' ', ' ', ' ', ' ', 'C'}));
    CHECK(at(kPlayerAt + kPlayerSize, {0x00, 0x20, 187, 0}));
    CHECK(at(kPlayerAt + kPlayerSize + 345, {'B', 'o', 0}));
    // A computer's: a row for each holder, what they have and haven't.
    CHECK(at(kPlayerAt + 2 * kPlayerSize, {0x00, 0x65, 187, 0, 9, 0, 20, 7, 27, 12, 30, 24, 22, 4, 28, 0, 0, 0, 1}));
    CHECK(at(kPlayerAt + 2 * kPlayerSize + 15 + 60, {1, 1, 1, 2, 1, 1, 2, 1}));
    CHECK(at(kPlayerAt + 3 * kPlayerSize, {0x00, 0x03, 187, 0, 0, 0}));
    CHECK(at(kPlayerAt + 5 * kPlayerSize, {0x80, 0x03, 175, 0}));
    CHECK(at(kHistoryAt, {2, 1, 1, 18, 25, 1, 3, 0, 0, 12, 13 | 0x80, 30, 0, 0, 0}));

    SavedGame ticks;
    ticks.comments = false;
    ticks.fast = true;
    ticks.players[1] = {PlayerKind::kComputer1, "Ann Lee"};
    const std::vector<uint8_t> choosing = writeSavedGame(ticks);
    CHECK(choosing[1] == 0x40 && choosing[kPlayerAt + 1] == 0x03 && choosing[kPlayerAt + kPlayerSize + 1] == 0x43);
}

void testRoundTrip() {
    SavedGame game = someGame();
    SavedGame back;
    CHECK(!readSavedGame(writeSavedGame(game), board(), back));
    CHECK(back.comments && !back.fast && back.players[1].name == "Bo" && back.match);
    if (!back.match)
        return;
    CHECK(writeSavedGame(back) == writeSavedGame(game));
    const Match &match = *back.match;
    CHECK(match.solution() == game.match->solution() && match.walk.pending() && match.walk.steps() == 5);
    CHECK(match.seats[0].cards == game.match->seats[0].cards && !match.seats[1].autoReply && match.seats[5].called);
    CHECK(match.history.size() == 2 && match.history[0].answered == game.match->history[0].answered &&
          match.history[1].accusation && match.history[1].theory.suspect == 13);
    CHECK(back.known[2].of(2, 20) == Known::kHas && back.known[2].of(0, 20) == Known::kHasNot &&
          back.known[2].of(0, 1) == Known::kNothing);

    // Only the end of a long history has room.
    game.match->history.resize(kSavedHistory + 20, game.match->history[0]);
    game.match->history.back().who = 2;
    CHECK(!readSavedGame(writeSavedGame(game), board(), back) && back.match);
    CHECK(back.match->history.size() == kSavedHistory && back.match->history.back().who == 2);

    // What's left of a turn, by what's on the screen; an offer only to a person in a room.
    for (const TurnPart part : {TurnPart::kMoving, TurnPart::kSuggesting, TurnPart::kDone})
        for (const uint8_t place : {122, 175, 187}) {
            game = someGame();
            game.part = part;
            game.match->seats[0].place = place;
            game.match->walk.begin(place, {});
            CHECK(!readSavedGame(writeSavedGame(game), board(), back));
            CHECK(back.part == (part == TurnPart::kSuggesting && place != 175 ? TurnPart::kMoving : part));
        }
    // Who's out has nothing else to do.
    game = someGame();
    game.match->seats[0].out = true;
    CHECK(!readSavedGame(writeSavedGame(game), board(), back) && back.part == TurnPart::kDone);

    game = {};
    game.players[3] = {PlayerKind::kComputer3, "Al"};
    CHECK(!readSavedGame(writeSavedGame(game), board(), back) && !back.match);
    CHECK(back.players[3].kind == PlayerKind::kComputer3 && back.players[3].name == "Al");
}

void testDamaged() {
    const std::vector<uint8_t> good = writeSavedGame(someGame());
    SavedGame game;
    CHECK(!!readSavedGame({}, board(), game));
    CHECK(!!readSavedGame({good.begin(), good.end() - 1}, board(), game));
    // One byte changed at a time.
    const std::pair<size_t, uint8_t> changes[] = {
        {2, 10},                                  // whose turn: nobody's
        {2, 3},                                   // a suspect's whom nobody plays
        {4, 13},                                  // no room
        {5, 0x90},                                // no suspect
        {6, 22},                                  // somebody's card
        {8, 7},                                   // no die
        {9, 6},                                   // more steps than the dice have
        {11, 13},                                 // more than there's room for
        {13, 3},                                  // walked further than chosen
        {17, 130},                                // no way there
        {17, 120},                                // been there
        {kPlayerAt + 1, 0xa1},                    // no such kind
        {kPlayerAt + 2, 189},                     // nowhere to stand
        {kPlayerAt + 4, 10},                      // too many cards
        {kPlayerAt + 6, 26},                      // the same twice
        {kPlayerAt + 15, 'c'},                    // no mark
        {kPlayerAt + 345, 0x07},                  // no letter
        {kPlayerAt + 2 * kPlayerSize + 15, 3},    // nothing they could know
        {kPlayerAt + 3 * kPlayerSize + 1, 1},     // somebody nobody plays, but in
        {kHistoryAt, uint8_t(kSavedHistory + 1)}, // too much said
        {kHistoryAt + 1, 10},                     // by nobody
        {kHistoryAt + 3, 12},                     // of no suspect
        {kHistoryAt + 5, 11},                     // answered by nobody
    };
    for (const auto &[at, value] : changes) {
        std::vector<uint8_t> bad = good;
        bad[at] = value;
        if (!readSavedGame(bad, board(), game))
            test::fail("byte " + std::to_string(at) + " as " + std::to_string(value) + " is let through");
    }
    // Whatever is let through can be written, and reads as the same.
    for (size_t at = 0; at < good.size(); ++at)
        for (const uint8_t value : {0x00, 0x01, 0x7f, 0xff}) {
            std::vector<uint8_t> changed = good;
            changed[at] = value;
            if (readSavedGame(changed, board(), game))
                continue;
            const std::vector<uint8_t> written = writeSavedGame(game);
            SavedGame again;
            CHECK(!readSavedGame(written, board(), again) && writeSavedGame(again) == written);
        }

    // A computer's dice may be fewer than its steps: the original's fault.
    SavedGame computers = someGame();
    computers.match->current = 2;
    computers.match->walk = Walk({187, 120}, 0, {3, 6});
    std::vector<uint8_t> bytes = writeSavedGame(computers);
    bytes[7] = 0;
    CHECK(!readSavedGame(bytes, board(), game) && game.match && game.match->walk.dice().total() == 10 &&
          !game.match->walk.pending());
}

void testNames(const std::filesystem::path &tmp) {
    for (const char *name : {"CLUEGAME.CLU", "A", "A.B", "12345678", "~GAME-1.$$$", "COM.CLU", "CONS"})
        CHECK(isSaveName(name));
    for (const char *name :
         {"",     ".",   ".CLU", "A.",  "A.B.C", "123456789", "A.LONG", "a",        "A B", "..",
          "../A", "A/B", "A\\B", "C:A", "CON",   "NUL.CLU",   "COM1",   "LPT9.TXT", "A*",  "\xc3\x84"})
        CHECK(!isSaveName(name));

    const std::filesystem::path folder = tmp / "not" / "there";
    SavedGame game = someGame();
    CHECK(saveNames(folder, board()).empty() && !!loadSavedGame(folder, "A.CLU", board(), game));
    CHECK(!!storeSavedGame({}, "A.CLU", game) && !!storeSavedGame(folder, "../A.CLU", game));
    CHECK(!storeSavedGame(folder, "B.CLU", game) && !storeSavedGame(folder, "A.CLU", game));
    CHECK(!storeSavedGame(folder, "A.CLU", someGame()));
    const std::vector<uint8_t> bytes = writeSavedGame(game);
    // Found whatever its case, and written over as it is; anything else isn't one.
    CHECK(writeFile(folder / "low.clu", bytes) && writeFile(folder / "longer name.clu", bytes));
    CHECK(writeFile(folder / "SHORT.CLU", {1, 2, 3}));
    std::filesystem::create_directory(folder / "FOLDER.CLU");
    std::error_code ec;
    std::filesystem::create_symlink(folder / "A.CLU", folder / "LINK.CLU", ec); // where there are any
    CHECK(saveNames(folder, board()) == std::vector<std::string>({"A.CLU", "B.CLU", "LOW.CLU"}));
    CHECK(!storeSavedGame(folder, "LOW.CLU", {}) && !std::filesystem::exists(folder / "LOW.CLU.part-0"));
    CHECK(!loadSavedGame(folder, "LOW.CLU", board(), game) && !game.match);
    CHECK(!!loadSavedGame(folder, "SHORT.CLU", board(), game) && !!loadSavedGame(folder, "LINK.CLU", board(), game));
    CHECK(!!storeSavedGame(folder, "FOLDER.CLU", game));

    test::makeCluemd(tmp);
    const std::vector<SavedGameInfo> list = describeSavedGames(tmp, folder);
    CHECK(list.size() == 3 && list[0].id == "A.CLU" && list[0].label == "A.CLU: suspect 0 to move" &&
          list[2].label == "LOW.CLU: choosing the players" && list[0].modified > 1'700'000'000);
    CHECK(describeSavedGames(tmp / "nowhere", folder).empty());
}

// The File menu's Save Game and Load Game.
const test::Step kSave =
    std::vector<Event>{test::press(84, 3), test::release(84, 3), test::press(84, 28), test::release(84, 28)};
const test::Step kLoad =
    std::vector<Event>{test::press(84, 3), test::release(84, 3), test::press(84, 36), test::release(84, 36)};
const test::Step kOk = click(110, 132);
const test::Step kName = click(110, 124);

// A desk that saves, for one run with the choice of players or a game on it.
struct Table : test::Rig {
    explicit Table(const std::filesystem::path &tmp, SavedGame start = someGame())
        : Rig(tmp), folder(tmp / "saves"), desk(stage, data, folder), game(std::move(start)) {}

    Outcome choose(const std::vector<test::Step> &steps) {
        system.steps.insert(system.steps.end(), steps.begin(), steps.end());
        const Outcome outcome = SetupScreen(desk, game.players).run();
        CHECK(system.done());
        return outcome;
    }
    Outcome goOn(const std::vector<test::Step> &steps) {
        system.steps.insert(system.steps.end(), steps.begin(), steps.end());
        const Outcome outcome = MatchScreen(desk, *game.match, chance, Levels::kOne).resume(game);
        CHECK(system.done());
        return outcome;
    }

    // The game saved last under the name offered.
    SavedGame saved() {
        CHECK(!desk.load(kFirstSaveName));
        return desk.takeLoaded();
    }

    std::filesystem::path folder;
    Desk desk;
    SavedGame game;
    Chance chance{Chance::Kind::kOriginal, 7};
};

void testDialog(const std::filesystem::path &tmp) {
    Table table(tmp);
    // Nothing to load; then saved under the name offered, and two others.
    CHECK(table.choose(
              {kLoad, reads(13, 10, "message 13"), reads(13, 15, "CLUEGAME.CLU"), reads(13, 16, "message 5"), kOk,
               shows("isn't there"), tap(key::kReturn), kSave, reads(13, 10, "message 11"), kOk, kSave, kName,
               tap(key::kBackspace), reads(13, 15, "CLUEGAME.CL_"), typed("b"), tap(key::kReturn),
               reads(13, 15, "CLUEGAME.CLB"), tap(key::kReturn),
               // What can't be in a name isn't typed; what's no name isn't taken.
               kSave, kName, tap(key::kBackspace), typed(" */é."), reads(13, 15, "CLUEGAME.CL."), tap(key::kReturn),
               kOk, shows("up to three after a dot"), tap(key::kReturn), kName, tap(key::kBackspace), typed("a"), kOk,
               // The three in order, the one saved last in the middle; the rows round it scroll.
               kLoad, reads(14, 12, "            "), reads(14, 13, "CLUEGAME.CLA"), reads(14, 14, "CLUEGAME.CLB"),
               click(110, 100), reads(14, 13, "CLUEGAME.CLA"), click(110, 116), click(110, 116), click(110, 116),
               reads(14, 12, "CLUEGAME.CLB"), reads(14, 13, "CLUEGAME.CLU"), reads(14, 14, "            "),
               click(110, 108), reads(13, 15, "CLUEGAME.CLU"),
               // Escape has the name back, then leaves the box with nothing changed; as does Cancel.
               kName, tap(key::kBackspace), tap(key::kEscape), reads(13, 15, "CLUEGAME.CLU"), tap(key::kEscape), kLoad,
               reads(13, 15, "CLUEGAME.CLA"), click(180, 132), reads(16, 12, test::kCluemdStart), test::leave()}) ==
          Outcome::kLeave);
    CHECK(saveNames(table.folder, table.data.program.board).size() == 3);

    // Loaded, the players are those saved, with what was ticked.
    Table loading(tmp, {});
    loading.desk.menus().setTicked(Command::kComments, false);
    CHECK(loading.choose({kLoad, kOk}) == Outcome::kLoaded);
    CHECK(loading.desk.takeLoaded().players[1].name == "Bo" && loading.desk.menus().ticked(Command::kComments));

    // The window closed on the box, and nowhere to save.
    Table closed(tmp);
    CHECK(closed.choose({kSave, kName, test::leave()}) == Outcome::kLeave);
    CHECK(std::filesystem::remove_all(table.folder) && writeFile(table.folder, {}));
    Table nowhere(tmp);
    CHECK(nowhere.choose({kSave, kOk, shows("couldn't be saved"), test::leave()}) == Outcome::kLeave);
}

// A small picture of the board's, by install.h's colours, at a pixel.
test::Step piece(int x, int y, int number) {
    return {[=](const Surface &shown) { CHECK(shown.row(y)[x] == test::cluemdPieceColour(number)); }};
}
const test::Step kNextPlayer = piece(264, 28, kTurnDone);
const test::Step kOffer = piece(256, 152, kSuggestPanel);
const test::Step kDone = click((Board::kDonePanel - Board::kFirstRoom) * 8 + 4, 84);

void testMoving(const std::filesystem::path &tmp) {
    // What was chosen still is, and nothing is thrown again.
    Table table(tmp);
    CHECK(table.goOn({piece(272, 31, kDiceNumber), piece(288, 40, kDiceNumber + 4), kDone, pause(2), kSave, kOk,
                      test::leave()}) == Outcome::kLeave);
    CHECK(table.game.match->seats[0].place == 122 && table.game.match->walk.steps() == 4);
    const SavedGame saved = table.saved();
    CHECK(saved.part == TurnPart::kMoving && saved.match && saved.match->walk.dice().second == 4);

    // A computer player goes on with its turn by itself, from where it is.
    Table computer(tmp);
    computer.game.match->current = 2;
    computer.game.match->walk = Walk({187, 120, 121}, 0, {2, 1});
    CHECK(computer.goOn({pause(20), test::leave()}) == Outcome::kLeave);
    CHECK(computer.game.match->seats[2].place != Board::kCloakRoom);
}

void testSuggesting(const std::filesystem::path &tmp) {
    // Come into the room or called to it; saved in the middle of it, or thought better of.
    for (const bool called : {false, true}) {
        SavedGame game = someGame();
        game.match->seats[0].place = 175;
        game.match->walk = called ? Walk({175}, 0, {0, 4}) : Walk({122, 175}, 1, {0, 4});
        game.part = TurnPart::kSuggesting;
        Table table(tmp, game);
        CHECK(table.goOn({kOffer, click((Board::kSuggestPanel - Board::kFirstRoom) * 8 + 4, 84), shows("prompt 2"),
                          kSave, kOk, kLoad, kOk}) == Outcome::kLoaded);
        const SavedGame loaded = table.desk.takeLoaded();
        CHECK(loaded.part == TurnPart::kSuggesting && loaded.match);
        Table again(tmp, loaded);
        CHECK(again.goOn({kOffer, kDone, piece(288, 40, kDiceNumber + 4), kSave, kOk, test::leave()}) ==
              Outcome::kLeave);
        CHECK(again.saved().part == TurnPart::kMoving);
    }
}

void testDone(const std::filesystem::path &tmp) {
    // Who's out can't accuse again. Then it's the next one's turn.
    for (const bool out : {false, true}) {
        Table table(tmp);
        table.game.match->walk.end();
        table.game.match->seats[0].out = out;
        table.game.part = TurnPart::kDone;
        CHECK(table.goOn({kNextPlayer, click(230, 3), click(230, 20), test::Step([out](const Surface &shown) {
                              CHECK((test::read(shown, 16, 10, 10) == "Is it so ?") != out);
                          }),
                          tap(key::kEscape), kSave, kOk, kDone, shows("suspect 1 (Bo)"), shows("goes on."),
                          tap(key::kReturn), pause(5), test::leave()}) == Outcome::kLeave);
        CHECK(table.saved().part == TurnPart::kDone);
    }
}

} // namespace

static const test::Suite kSuite("cluemd.unit.saves",
                                {
                                    {"layout", [](const std::filesystem::path &) { testLayout(); }},
                                    {"round trip", [](const std::filesystem::path &) { testRoundTrip(); }},
                                    {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                    {"names", testNames},
                                    {"dialog", testDialog},
                                    {"moving", testMoving},
                                    {"suggesting", testSuggesting},
                                    {"done", testDone},
                                });
