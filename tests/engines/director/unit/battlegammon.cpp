// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: Battlegammon's own library, as its scripts ask it.

#include "engines/director/battlegammon/rules.h"
#include "engines/director/battlegammon/saved_games.h"

#include "common/stream.h"
#include "tests/engines/director/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <numeric>
#include <chrono>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::director::battlegammon;
using director::Value;
using director::test::Bytes;
using director::test::put32;

namespace {

/** The library, over the made-up CD. */
struct Library {
    Rules rules;

    explicit Library(const std::filesystem::path &dir, uint32_t seed = 1)
        : rules(dir / "game", dir / "saves", [seed] { return seed; }) {
        director::test::writeCd(dir / "game");
    }
    Value ask(const std::string &name, std::vector<Value> arguments = {}) {
        Value result;
        CHECK(rules.call(name, arguments, result));
        return result;
    }
    std::string text(const std::string &name, std::vector<Value> arguments = {}) {
        return ask(name, std::move(arguments)).text();
    }
    /** Moves a player's piece by the player's points, as the scripts do: they tell where all the pieces are. */
    void move(int who, int from, int to) {
        const int moved = rules.game().board().piecesBefore(who, from);
        for (int player = 0; player < kPlayers; ++player) {
            for (int i = 0; i < kPieces; ++i) {
                int x = 0;
                int y = 0;
                CHECK(std::sscanf(text("bggetstounposition", {player, i}).c_str(), "   Stone N%*d x= %d y= %d", &x,
                                  &y) == 2);
                const Point there = rules.placeOf(who, to, 0);
                if (player == who && i == moved)
                    std::tie(x, y) = std::pair(there.x, there.y);
                ask("bgsetstounposition", {player, i, std::to_string(x) + " " + std::to_string(y)});
            }
        }
        ask("bgnextstep");
    }
    /** Where each of a player's pieces is, as its line and its place there; those borne off with an `h`. */
    std::string pieces(int who) {
        std::string out;
        for (int i = 0; i < director::battlegammon::kPieces; ++i) {
            const std::string piece = text("bggetstounposition", {who, i});
            int number = -1;
            int x = 0;
            int y = 0;
            int locked = 0;
            int home = 0;
            CHECK(std::sscanf(piece.c_str(), "   Stone N%d x= %d y= %d Lock= %d Home= %d", &number, &x, &y, &locked,
                              &home) == 5 &&
                  number * 100 == x);
            CHECK((locked != 0) == (home || rules.game().turnIsOver() || rules.game().turn() != who));
            out += (i ? " " : "") + std::to_string(number) + "," + std::to_string(y) + (home ? "h" : "");
        }
        return out;
    }
};

const char *const kBlackOpens = "1,1 1,2 12,1 12,2 12,3 12,4 12,5 17,1 17,2 17,3 19,1 19,2 19,3 19,4 19,5";
const char *const kWhiteOpens = "6,1 6,2 6,3 6,4 6,5 8,1 8,2 8,3 13,1 13,2 13,3 13,4 13,5 24,1 24,2";

void testPlaces(const std::filesystem::path &tmp) {
    test::writeFile(tmp / "a.cfg", director::test::makePlaces());
    Places places;
    CHECK(!readPlaces(tmp / "a.cfg", places));
    CHECK(places.points[0][14].x == 100 && places.points[0][14].y == 15 && places.points[23][1].x == 2400 &&
          places.points[23][1].y == 2);
    CHECK(places.home[0][0].x == 2500 && places.home[1][0].x == 2600 && places.bar[0][0].x == 2700 &&
          places.bar[1][0].x == 2800);
    CHECK(readPlaces(tmp / "b.cfg", places).message == "can't be read");
    const Bytes whole = director::test::makePlaces();
    for (size_t size = 0; size + 200 < whole.size(); size += 7) {
        test::writeFile(tmp / "a.cfg", {whole.begin(), whole.begin() + ptrdiff_t(size)});
        CHECK(readPlaces(tmp / "a.cfg", places).message == "hasn't a place for every piece");
    }
}

void testStart(const std::filesystem::path &tmp) {
    Library library(tmp);
    library.ask("bgstart", {"Desert", 0, "One", 2, "Computer"});
    CHECK(library.pieces(kBlack) == kBlackOpens && library.pieces(kWhite) == kWhiteOpens);
    CHECK(library.ask("bggetlabel").text() == "2dDesert" && library.ask("bggetviewpoint").number() == 1);
    CHECK(library.ask("bggetnameplayer", {1}).text() == "Computer" &&
          library.ask("bggetlevelplayer", {1}).number() == 2 && library.ask("bggetscopeplayer", {0}).text() == "000");
    CHECK(library.text("bggetmessage") == "Waiting for One to complete move");
    CHECK(library.text("bggetrolldice") == "RollDice = 1 1 4 4 0 0 0 0 0" &&
          library.text("bggetdouble") == "Double   = 0 0 0 0 -1" && library.text("bggetwins") == "Wins     = 0 0 0");
    CHECK(library.text("bggetlastmovestoun") == "0 0 " && library.text("bggetlastbeatstoun", {0}) == "0 0 ");
    library.ask("bgchangeview", {1, 0});
    CHECK(library.ask("bggetlabel").text() == "3drDesert" && library.ask("bggetviewtype").number() == 1);
    // The places of a view that aren't there leave the pieces where they were.
    std::filesystem::remove(tmp / "game" / "2dDesert.cfg");
    library.ask("bgchangeview", {0, 1});
    CHECK(library.pieces(kBlack) == kBlackOpens);
    CHECK(library.text("bggetstounposition", {0, 15}).empty() && library.text("bggetstounposition", {0, -1}).empty());
    std::vector<Value> none;
    Value result;
    CHECK(!library.rules.call("bgsing", none, result) && !library.rules.call("go", none, result));
}

void testTurns(const std::filesystem::path &tmp) {
    Library library(tmp);
    library.ask("bgstart", {"Gothic", 0, "One", 0, "Two"});
    CHECK(library.ask("bggetundo").number() == 0);
    library.move(kBlack, 1, 3);
    CHECK(library.text("bggetmessage") == "Illegal move" && library.pieces(kBlack) == kBlackOpens);
    library.move(kBlack, 1, 2);
    CHECK(library.text("bggetrolldice") == "RollDice = 0 1 4 4 0 0 0 0 0" && library.ask("bggetundo").number() == 1);
    library.ask("bgchangecourse", {0}); // not while there's something to move
    CHECK(library.rules.game().turn() == kBlack);
    library.ask("bgprevstep");
    CHECK(library.text("bggetrolldice") == "RollDice = 1 1 4 4 0 0 0 0 0" && library.pieces(kBlack) == kBlackOpens &&
          library.ask("bggetundo").number() == 0);
    library.ask("bgprevstep");
    CHECK(library.rules.game().history().size() == 1);

    library.move(kBlack, 12, 17); // both dice at once
    CHECK(library.text("bggetmessage") == "Two to move - click to roll dice" &&
          library.text("bggetdouble") == "Double   = 1 0 0 1 -1");
    library.ask("bgchangecourse", {1}); // only a computer
    CHECK(library.rules.game().turnIsOver());
    // White offers and black takes it; the next double is black's to offer.
    library.ask("bgmaybedouble", {1, 0});
    CHECK(library.text("bggetdouble") == "Double   = 0 0 1 2 1");
    library.ask("bgmaybedouble", {0, 1});
    CHECK(library.text("bggetdouble") == "Double   = 0 1 0 2 1");
    library.ask("bgchangecourse", {0});
    CHECK(library.rules.game().turn() == kWhite && library.rules.game().shown().isNewThrow);
    library.ask("bgnextstep");
    CHECK(!library.rules.game().shown().isNewThrow);
}

/** Two computers play to the end. */
void testComputersGame(const std::filesystem::path &tmp) {
    Library library(tmp, 5);
    library.ask("bgstart", {"Gothic", 1, "One", 3, "Two"});
    int moves = 0;
    int hits = 0;
    for (int i = 0; i < 2000 && !library.rules.game().shown().isWon; ++i) {
        const Shown &shown = library.rules.game().shown();
        library.ask(shown.goesOn ? "bgnextstep" : "bgchangecourse", {0});
        for (int who = 0; who < kPlayers; ++who) {
            const Counts own = library.rules.game().board().seenBy(who).own;
            CHECK(std::accumulate(own.begin(), own.end(), 0) == kPieces);
        }
        moves += library.text("bggetlastmovestoun").substr(2, 2) == "1 ";
        hits += library.text("bggetlastbeatstoun", {0}).substr(2, 2) == "1 ";
    }
    const Game &game = library.rules.game();
    CHECK(game.shown().isWon && moves > 30 && hits > 0);
    CHECK(game.players()[size_t(game.turn())].score > 0 && game.message().find("wins") != std::string::npos);
    CHECK(library.text("bggetwins").substr(0, 13) == "Wins     = 1 ");
    const int winner = game.turn();
    library.ask("bgchangecourse", {0});
    CHECK(!game.shown().isWon && game.turn() == winner && library.pieces(kBlack) == kBlackOpens);
}

/** Where a number of a saved game's one position is. */
constexpr size_t kAt = 136;

/** A saved game of these pieces, by the points as player 2 goes over them, after player 2's turn. */
Bytes makeSave(const std::vector<std::pair<int, int>> &second, const std::vector<std::pair<int, int>> &first) {
    Bytes out;
    for (const uint32_t v : {123308U, 1U, 1U, 0U, 0U, 26U})
        put32(out, v);
    const auto name = [&out](const std::string &text) {
        out.insert(out.end(), text.begin(), text.end());
        out.resize(out.size() + 50 - text.size());
    };
    name("Ann");
    put32(out, 3);
    put32(out, 7);
    name("Computer");
    put32(out, 1);
    const size_t position = out.size();
    out.resize(position + 456);
    out[position] = 2;
    for (const auto &[point, count] : second)
        out[position + 8 + size_t(point) * 4] = uint8_t(count);
    for (const auto &[point, count] : first)
        out[position + 112 + size_t(point) * 4] = uint8_t(count);
    out[position + 216] = 1;
    const std::string message = "It is saved";
    std::copy(message.begin(), message.end(), out.begin() + ptrdiff_t(position) + 256);
    return out;
}

void testLoad(const std::filesystem::path &tmp) {
    Library library(tmp);
    const auto load = [&](const Bytes &save) {
        test::writeFile(tmp / "saves" / "a.bbg", save);
        const bool loaded = library.ask("bgloadgame", {"A.bbg"}).number() != 0;
        CHECK(loaded == library.rules.takeNotice().empty());
        return loaded;
    };
    // Each has a piece on the bar and two borne off.
    const Bytes save = makeSave({{0, 1}, {20, 12}, {25, 2}}, {{25, 1}, {3, 12}, {0, 2}});
    CHECK(load(save));
    CHECK(library.pieces(kBlack) == "22,1 22,2 22,3 22,4 22,5 22,6 22,7 22,8 22,9 22,10 22,11 22,12 25,2h 25,1h 27,1");
    CHECK(library.pieces(kWhite) == "5,1 5,2 5,3 5,4 5,5 5,6 5,7 5,8 5,9 5,10 5,11 5,12 26,2h 26,1h 28,1");
    CHECK(library.ask("bggetlabel").text() == "3drCanyon" && library.ask("bggetnameplayer", {0}).text() == "Ann" &&
          library.ask("bggetscopeplayer", {0}).text() == "026" && library.ask("bggetlevelplayer", {1}).number() == 3 &&
          library.ask("bggetscopeplayer", {1}).text() == "007");
    CHECK(library.ask("bggetmessage").text() == "It is saved");

    for (size_t size = 0; size < save.size(); size += 9)
        CHECK(!load({save.begin(), save.begin() + ptrdiff_t(size)}));
    CHECK(!load(makeSave({{1, 14}}, {{1, 15}})) && !load(makeSave({{1, 15}}, {{1, 16}})));
    for (const auto &[at, value] : std::vector<std::pair<size_t, int>>{{0, 1},
                                                                       {4, 4},
                                                                       {4, 0},
                                                                       {132, 0},
                                                                       {132, 2},
                                                                       {kAt, 0},
                                                                       {kAt, 3},
                                                                       {kAt + 4, 3},
                                                                       {kAt + 8, 200},
                                                                       {kAt + 220, 21},
                                                                       {kAt + 224, 8},
                                                                       {kAt + 240, 8}}) {
        Bytes damaged = save;
        damaged[at] = uint8_t(value);
        CHECK(!load(damaged));
    }
    CHECK(library.ask("bggetnameplayer", {0}).text() == "Ann"); // none of them came in
    CHECK(library.ask("bgloadgame", {"../a.bbg"}).number() == 0 && library.ask("bgloadgame").number() == 0);
}

void testSave(const std::filesystem::path &tmp) {
    Library library(tmp);
    library.ask("bgstart", {"Canyon", 0, "One", 2, "Two"});
    library.ask("bgchangeview", {1, 0});
    library.move(kBlack, 1, 2);
    library.move(kBlack, 12, 16);
    for (int i = 0; i < 20; ++i)
        library.ask(library.rules.game().shown().goesOn ? "bgnextstep" : "bgchangecourse", {1});
    library.ask("bgsavegame", {"first.bbg"});
    library.ask("bgsavegame", {"second"});
    CHECK(library.rules.takeNotice().empty());
    std::vector<uint8_t> first;
    std::vector<uint8_t> second;
    CHECK(readFile(tmp / "saves" / "first.bbg", first) && readFile(tmp / "saves" / "second.bbg", second));
    CHECK(first == second && first.size() == kAt + 456 * library.rules.game().history().size());

    // Opened, it is the same game, back to its first throw.
    Library other(tmp);
    CHECK(other.ask("bgloadgame", {"first.bbg"}).number() == 1);
    CHECK(other.text("bggetlabel") == "3drCanyon" && other.pieces(kWhite) == library.pieces(kWhite) &&
          other.text("bggetmessage") == library.text("bggetmessage"));
    other.ask("bgsavegame", {"FIRST.BBG"});
    CHECK(readFile(tmp / "saves" / "first.bbg", second) && first == second);

    // The launcher's list: those that can be opened, the newest first.
    test::writeFile(tmp / "saves" / "damaged.bbg", {1, 2, 3});
    test::writeFile(tmp / "saves" / "first.txt", first);
    std::filesystem::last_write_time(tmp / "saves" / "first.bbg",
                                     std::filesystem::file_time_type::clock::now() + std::chrono::hours(1));
    const std::vector<SavedGameInfo> listed = director::battlegammon::savedGames(tmp / "saves");
    CHECK(listed.size() == 2 && listed[0].id == "first.bbg" && listed[0].label == "first" && listed[0].modified > 0 &&
          listed[1].id == "second.bbg");
    CHECK(director::battlegammon::savedGames(tmp / "nowhere").empty());

    for (const char *name : {"", "../a", "a/b", "c:\\a", "a\\b"}) {
        library.ask("bgsavegame", {name});
        CHECK(library.rules.takeNotice().find("can't be saved as") != std::string::npos);
    }
    std::filesystem::remove_all(tmp / "saves");
    test::writeFile(tmp / "saves", {});
    library.ask("bgsavegame", {"a"});
    CHECK(library.rules.takeNotice().find("wasn't saved") != std::string::npos);
}

void testVictory(const std::filesystem::path &tmp) {
    Library library(tmp);
    // White has one to bear off with a 1; black's all are home, or not, or one is on the bar.
    const auto win = [&](const std::vector<std::pair<int, int>> &black, int doublings) {
        Bytes save = makeSave({{24, 1}, {25, 14}}, black);
        save[20] = 0; // both are people, without a score
        save[74] = 0;
        save[78] = 0;
        save[kAt + 216] = 0;
        save[kAt + 220] = uint8_t(doublings);
        save[kAt + 224] = 1;
        save[kAt + 240] = 1;
        test::writeFile(tmp / "saves" / "a.bbg", save);
        CHECK(library.ask("bgloadgame", {"a.bbg"}).number() == 1);
        library.move(kWhite, 24, kBorneOff);
        CHECK(library.text("bggetwins") == "Wins     = 1 1 0");
        return library.text("bggetmessage");
    };
    // Black's points are counted from the other end here: 1 to 6 are its home, 25 its bar and 0 those borne off.
    CHECK(win({{1, 14}, {0, 1}}, 0) == "Computer wins! Score 1 point.");
    CHECK(win({{1, 15}}, 0) == "Computer wins with a gammon! Score 2 points.");
    CHECK(win({{1, 14}, {7, 1}}, 1) == "Computer wins with a backgammon! Score 8 points.");
    CHECK(win({{1, 14}, {25, 1}}, 2) == "Computer wins with a triple! Score 32 points.");
    // They are paid once, whatever is shown, saved and opened after; and taken back.
    const auto scores = [&library] {
        return library.text("bggetscopeplayer", {0}) + " " + library.text("bggetscopeplayer", {1});
    };
    CHECK(scores() == "000 032");
    library.ask("bgchangeview", {0, 0});
    library.ask("bgsavegame", {"won"});
    CHECK(scores() == "000 032" && library.ask("bgloadgame", {"won.bbg"}).number() == 1);
    CHECK(scores() == "000 032" && library.text("bggetwins") == "Wins     = 1 1 0" &&
          library.ask("bggetundo").number() == 1);
    library.ask("bgprevstep");
    CHECK(scores() == "000 000" && library.text("bggetwins") == "Wins     = 0 1 0");
    library.move(kWhite, 24, kBorneOff);
    CHECK(scores() == "000 032");
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.battlegammon", {
                                                                          {"places", testPlaces},
                                                                          {"start", testStart},
                                                                          {"turns", testTurns},
                                                                          {"computers-game", testComputersGame},
                                                                          {"load", testLoad},
                                                                          {"save", testSave},
                                                                          {"victory", testVictory},
                                                                      });
