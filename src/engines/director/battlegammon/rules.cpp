// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/rules.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <optional>
#include <utility>

namespace reluva::director::battlegammon {

namespace {

constexpr size_t kBar = 0;
constexpr size_t kBorneOff = 25;

// Backgammon's opening position, as each player goes over the points.
constexpr std::array<int, 26> opening() {
    std::array<int, 26> pieces = {};
    pieces[1] = 2;
    pieces[12] = 5;
    pieces[17] = 3;
    pieces[19] = 5;
    return pieces;
}

// A saved game (docs/engines/director/games/battlegammon/formats/bbg.md).
constexpr uint32_t kSaveMark = 123308;
constexpr size_t kSaveHeader = 136;
constexpr size_t kPositionSize = 456;
constexpr size_t kNameSize = 50;
const char *const kBoards[] = {"Canyon", "Desert", "Gothic"};

} // namespace

bool Rules::call(const std::string &name, std::vector<Value> &arguments, Value &result) {
    const auto number = [&](size_t at) { return at < arguments.size() ? arguments[at].number() : 0; };
    const Player &asked = _players[size_t(std::clamp(number(0), 0, 1))];
    if (name == "bgstart") {
        start(arguments);
    } else if (name == "bgloadgame") {
        const Error err = load(arguments.empty() ? std::string() : arguments[0].text());
        if (err)
            _notice = err.message;
        result = !err;
    } else if (name == "bgsavegame") {
        _notice = "Saving a game isn't there yet: no file was written.";
    } else if (name == "bgchangeview") {
        _is3D = number(0) != 0;
        _homeOnTheRight = number(1) != 0;
        putPieces();
    } else if (name == "bgchangecourse" || name == "bgmaybedouble" || name == "bgprevstep") {
        sayNotYet(name);
    } else if (name == "bggetstounposition") {
        result = pieceText(number(0), number(1));
    } else if (name == "bggetviewtype") {
        result = _is3D;
    } else if (name == "bggetviewpoint") {
        result = _homeOnTheRight;
    } else if (name == "bggetlabel") {
        result = label();
    } else if (name == "bggetlevelplayer") {
        result = asked.level;
    } else if (name == "bggetnameplayer") {
        result = asked.name;
    } else if (name == "bggetscopeplayer") {
        char text[16];
        std::snprintf(text, sizeof text, "%03d", asked.score);
        result = std::string(text);
    } else if (name == "bggetmessage") {
        result = _players[size_t(_turn)].name + " to move - click to roll dice";
    } else if (name == "bggetrolldice") {
        // Two dice, not thrown yet: each one's value, then the value it is dimmed with once used.
        result = "RollDice = 1 1 1 1 0 0 0 0 0 0";
    } else if (name == "bggetdouble") {
        // The stake isn't doubled, nobody is asked, and either may (2).
        result = "Double   = 0 0 0 0 2";
    } else if (name == "bggetwins") {
        result = "Wins     = 0 0 0";
    } else if (name == "bggetlastmovestoun" || name == "bggetlastbeatstoun") {
        result = " 0 0 0 0 0 0 0 0 ";
    } else if (name == "bggetautonext" || name == "bggetundo") {
        result = 0;
    } else if (name != "bgstop" && name != "bgnextstep" && name != "bgsetstounposition") {
        // With no moves, there is nothing for these three to do.
        return false;
    }
    return true;
}

std::string Rules::takeNotice() {
    return std::exchange(_notice, {});
}

void Rules::sayNotYet(const std::string &what) {
    log::warning("battlegammon: %s isn't done yet", what.c_str());
    if (!_told)
        _notice = "The boards open, but Battlegammon itself can't be played yet.";
    _told = true;
}

void Rules::start(const std::vector<Value> &arguments) {
    const auto at = [&](size_t i) { return i < arguments.size() ? arguments[i] : Value(); };
    _board = at(0).text();
    _players = {};
    for (size_t who = 0; who < 2; ++who) {
        _players[who].level = at(1 + 2 * who).number();
        _players[who].name = at(2 + 2 * who).text();
        _players[who].pieces = opening();
    }
    _turn = 0;
    putPieces();
}

std::string Rules::label() const {
    return std::string(_is3D ? "3d" : "2d") + (_homeOnTheRight ? "" : "r") + _board;
}

void Rules::putPieces() {
    const std::string name = label() + ".cfg";
    const std::optional<std::filesystem::path> file = fs::findFile(_game, name);
    Places places;
    if (Error err = file ? readPlaces(*file, places) : Error::fail("isn't there")) {
        log::warning("battlegammon: %s %s", name.c_str(), err.message.c_str());
        return;
    }
    for (size_t who = 0; who < 2; ++who) {
        size_t next = 0;
        for (size_t point = 0; point < _players[who].pieces.size(); ++point) {
            // The lines are numbered as black goes over them; white goes the other way.
            const Pile &pile = point == kBar        ? places.bar[who]
                               : point == kBorneOff ? places.home[who]
                               : who == 0           ? places.points[point - 1]
                                                    : places.points[24 - point];
            for (int i = 0; i < _players[who].pieces[point]; ++i)
                _pieces[who][next++] = {pile[size_t(i)], point == kBorneOff};
        }
    }
}

std::string Rules::pieceText(int who, int number) const {
    const Piece &piece = _pieces[size_t(std::clamp(who, 0, 1))][size_t(std::clamp(number, 0, kPieces - 1))];
    char text[80];
    // Locked: nobody can move one until the dice are thrown.
    std::snprintf(text, sizeof text, "   Stone N%-2d x= %3d y= %3d Lock= %d Home= %d", number, piece.at.x, piece.at.y,
                  1, int(piece.isHome));
    return text;
}

Error Rules::load(const std::string &name) {
    std::optional<std::filesystem::path> file = fs::findFile(_saves, name);
    if (!file)
        file = fs::findFile(_game, name);
    std::vector<uint8_t> bytes;
    if (!file || !readFile(*file, bytes))
        return Error::fail("Can't read " + name + ".");
    const Error damaged = Error::fail(name + " isn't a saved game of Battlegammon, or is damaged.");
    const auto at = [&](size_t place) { return int32_t(readLE32(bytes.data() + place)); };
    if (bytes.size() < kSaveHeader + kPositionSize || uint32_t(at(0)) != kSaveMark || at(4) < 1 || at(4) > 3)
        return damaged;
    const uint32_t positions = uint32_t(at(132));
    if (positions < 1 || positions > (bytes.size() - kSaveHeader) / kPositionSize)
        return damaged;
    const size_t last = kSaveHeader + size_t(positions - 1) * kPositionSize;
    std::array<Player, 2> players;
    for (size_t who = 0; who < 2; ++who) {
        const size_t theirs = 16 + who * (8 + kNameSize);
        Player &player = players[who];
        player.level = std::clamp(at(theirs), 0, 3);
        player.score = std::clamp(at(theirs + 4), 0, 999);
        const char *text = reinterpret_cast<const char *>(bytes.data() + theirs + 8);
        player.name.assign(text, std::find(text, text + kNameSize, '\0'));
        // Player 2's pieces come first. Both lists are as player 2 goes over the points, so player 1's is backwards.
        for (size_t point = 0; point < player.pieces.size(); ++point)
            player.pieces[point] = at(last + (who == 0 ? 112 + (25 - point) * 4 : 8 + point * 4));
        if (std::any_of(player.pieces.begin(), player.pieces.end(), [](int n) { return n < 0 || n > kPieces; }) ||
            std::accumulate(player.pieces.begin(), player.pieces.end(), 0) != kPieces)
            return damaged;
    }
    _players = players;
    _board = kBoards[at(4) - 1];
    _is3D = at(8) != 0;
    _homeOnTheRight = at(12) != 0;
    _turn = at(last) == 2;
    putPieces();
    return Error::success();
}

} // namespace reluva::director::battlegammon
