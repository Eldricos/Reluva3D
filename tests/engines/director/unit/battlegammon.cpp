// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: Battlegammon's own library, as its scripts ask it.

#include "engines/director/battlegammon/rules.h"

#include "tests/engines/director/install.h"
#include "tests/support/test.h"

#include <utility>

using namespace reluva;
using director::Value;
using director::battlegammon::Places;
using director::battlegammon::readPlaces;
using director::battlegammon::Rules;
using director::test::Bytes;
using director::test::put32;

namespace {

constexpr int kBlack = 0;
constexpr int kWhite = 1;

/** The library, over the made-up CD. */
struct Library {
    Rules rules;

    explicit Library(const std::filesystem::path &dir) : rules(dir / "game", dir / "saves") {
        director::test::writeCd(dir / "game");
    }
    Value ask(const std::string &name, std::vector<Value> arguments = {}) {
        Value result;
        CHECK(rules.call(name, arguments, result));
        return result;
    }
    /** Where each of a player's pieces is, as `x,y` of the made-up places; those borne off with an `h`. */
    std::string pieces(int who) {
        std::string out;
        for (int i = 0; i < director::battlegammon::kPieces; ++i) {
            const std::string text = ask("bggetstounposition", {who, i}).text();
            int number = -1;
            int x = 0;
            int y = 0;
            int locked = 0;
            int home = 0;
            CHECK(std::sscanf(text.c_str(), "   Stone N%d x= %d y= %d Lock= %d Home= %d", &number, &x, &y, &locked,
                              &home) == 5 &&
                  number == i && locked == 1);
            out += (i ? " " : "") + std::to_string(x) + "," + std::to_string(y) + (home ? "h" : "");
        }
        return out;
    }
};

const char *const kBlackOpens = "1,1 1,2 12,1 12,2 12,3 12,4 12,5 17,1 17,2 17,3 19,1 19,2 19,3 19,4 19,5";
const char *const kWhiteOpens = "24,1 24,2 13,1 13,2 13,3 13,4 13,5 8,1 8,2 8,3 6,1 6,2 6,3 6,4 6,5";

void testPlaces(const std::filesystem::path &tmp) {
    test::writeFile(tmp / "a.cfg", director::test::makePlaces());
    Places places;
    CHECK(!readPlaces(tmp / "a.cfg", places));
    CHECK(places.points[0][14].x == 1 && places.points[0][14].y == 15 && places.points[23][1].x == 24 &&
          places.points[23][1].y == 2);
    CHECK(places.home[0][0].x == 25 && places.home[1][0].x == 26 && places.bar[0][0].x == 27 &&
          places.bar[1][0].x == 28);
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
    CHECK(library.ask("bggetmessage").text() == "One to move - click to roll dice");
    library.ask("bgchangeview", {1, 0});
    CHECK(library.ask("bggetlabel").text() == "3drDesert" && library.ask("bggetviewtype").number() == 1);
    // The places of a view that aren't there leave the pieces where they were.
    std::filesystem::remove(tmp / "game" / "2dDesert.cfg");
    library.ask("bgchangeview", {0, 1});
    CHECK(library.pieces(kBlack) == kBlackOpens);
    // What isn't done is said once; saving, each time.
    CHECK(library.rules.takeNotice().empty());
    library.ask("bgchangecourse", {0});
    CHECK(!library.rules.takeNotice().empty() && library.rules.takeNotice().empty());
    library.ask("bgchangecourse", {0});
    CHECK(library.rules.takeNotice().empty());
    library.ask("bgsavegame", {"a.bbg"});
    CHECK(library.rules.takeNotice().find("no file was written") != std::string::npos);
    std::vector<Value> none;
    Value result;
    CHECK(!library.rules.call("bgsing", none, result) && !library.rules.call("go", none, result));
}

/** A saved game of these pieces, by the points as player 2 goes over them. */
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
    CHECK(library.pieces(kBlack) == "27,1 22,1 22,2 22,3 22,4 22,5 22,6 22,7 22,8 22,9 22,10 22,11 22,12 25,1h 25,2h");
    CHECK(library.pieces(kWhite) == "28,1 5,1 5,2 5,3 5,4 5,5 5,6 5,7 5,8 5,9 5,10 5,11 5,12 26,1h 26,2h");
    CHECK(library.ask("bggetlabel").text() == "3drCanyon" && library.ask("bggetnameplayer", {0}).text() == "Ann" &&
          library.ask("bggetscopeplayer", {0}).text() == "026" && library.ask("bggetlevelplayer", {1}).number() == 3 &&
          library.ask("bggetscopeplayer", {1}).text() == "007");
    CHECK(library.ask("bggetmessage").text() == "Computer to move - click to roll dice");

    for (size_t size = 0; size < save.size(); size += 9)
        CHECK(!load({save.begin(), save.begin() + ptrdiff_t(size)}));
    CHECK(!load(makeSave({{1, 14}}, {{1, 15}})) && !load(makeSave({{1, 15}}, {{1, 16}})));
    for (const auto &[at, value] : std::vector<std::pair<size_t, int>>{{0, 1}, {4, 4}, {4, 0}, {132, 0}, {132, 2}}) {
        Bytes damaged = save;
        damaged[at] = uint8_t(value);
        CHECK(!load(damaged));
    }
    CHECK(library.ask("bggetnameplayer", {0}).text() == "Ann"); // none of them came in
    CHECK(library.ask("bgloadgame", {"../a.bbg"}).number() == 0 && library.ask("bgloadgame").number() == 0);
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.battlegammon", {
                                                                          {"places", testPlaces},
                                                                          {"start", testStart},
                                                                          {"load", testLoad},
                                                                      });
