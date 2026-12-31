// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/rules.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <optional>
#include <system_error>
#include <utility>

namespace reluva::director::battlegammon {

namespace {

const char *const kBoards[] = {"Canyon", "Desert", "Gothic"};
const char *const kExtension = ".bbg";

/** The number of a call's argument; 0 if it isn't there. */
int numberAt(const std::vector<Value> &arguments, size_t at) {
    return at < arguments.size() ? arguments[at].number() : 0;
}

std::string textAt(const std::vector<Value> &arguments, size_t at) {
    return at < arguments.size() ? arguments[at].text() : std::string();
}

/** The player a call names, by its first argument. */
int playerAt(const std::vector<Value> &arguments) {
    return numberAt(arguments, 0) == kWhite ? kWhite : kBlack;
}

/** Numbers as the scripts take them apart: with a space before each. */
std::string joined(const std::vector<int> &numbers) {
    std::string out;
    for (const int number : numbers)
        out += " " + std::to_string(number);
    return out;
}

} // namespace

bool Rules::call(const std::string &name, std::vector<Value> &arguments, Value &result) {
    return act(name, arguments, result) || tell(name, arguments, result);
}

std::string Rules::takeNotice() {
    return std::exchange(_notice, {});
}

bool Rules::act(const std::string &name, const std::vector<Value> &arguments, Value &result) {
    if (name == "bgstart") {
        start(arguments);
    } else if (name == "bgnextstep") {
        _game.next();
    } else if (name == "bgprevstep") {
        // Only what the undo button offers: the scripts call it for that alone.
        if (_game.canUndo())
            _game.undo();
    } else if (name == "bgchangecourse") {
        _game.changeTurn(numberAt(arguments, 0) != 0);
    } else if (name == "bgmaybedouble") {
        _game.doubleStake(numberAt(arguments, 0) != 0, numberAt(arguments, 1) != 0);
    } else if (name == "bgchangeview") {
        _table.is3D = numberAt(arguments, 0) != 0;
        _table.homeOnTheRight = numberAt(arguments, 1) != 0;
        readPlacesOfView();
        _game.refresh();
    } else if (name == "bgsetstounposition") {
        place(playerAt(arguments), numberAt(arguments, 1), textAt(arguments, 2));
    } else if (name == "bgloadgame") {
        const Error err = load(textAt(arguments, 0));
        if (err)
            _notice = err.message;
        result = !err;
    } else if (name == "bgsavegame") {
        if (const Error err = save(textAt(arguments, 0)))
            _notice = err.message;
    } else {
        // The library has nothing to do for bgStop either.
        return name == "bgstop";
    }
    return true;
}

bool Rules::tell(const std::string &name, const std::vector<Value> &arguments, Value &result) const {
    const Shown &shown = _game.shown();
    const GamePlayer &player = _game.players()[size_t(playerAt(arguments))];
    if (name == "bggetstounposition") {
        result = pieceText(playerAt(arguments), numberAt(arguments, 1));
    } else if (name == "bggetviewtype") {
        result = _table.is3D;
    } else if (name == "bggetviewpoint") {
        result = _table.homeOnTheRight;
    } else if (name == "bggetlabel") {
        result = label();
    } else if (name == "bggetlevelplayer") {
        result = player.level;
    } else if (name == "bggetnameplayer") {
        result = player.name;
    } else if (name == "bggetscopeplayer") {
        result = text::format("%03d", player.score);
    } else if (name == "bggetmessage") {
        result = _game.message();
    } else if (name == "bggetautonext") {
        result = shown.goesOn;
    } else if (name == "bggetundo") {
        result = _game.canUndo();
    } else if (name == "bggetrolldice") {
        std::vector<int> numbers;
        for (size_t i = 0; i < _game.diceLeft().size(); ++i)
            numbers.insert(numbers.end(), {_game.diceLeft()[i], _game.diceThrown()[i]});
        numbers.push_back(shown.isNewThrow);
        result = "RollDice =" + joined(numbers);
    } else if (name == "bggetdouble") {
        const int last = shown.lastDoubler ? *shown.lastDoubler : -1;
        result = "Double   =" + joined({shown.mayDouble, _game.doublings(), shown.isAsked, shown.asker, last});
    } else if (name == "bggetwins") {
        result = "Wins     =" + joined({shown.isWon, shown.turn, shown.cannotMove});
    } else if (name == "bggetlastmovestoun") {
        result = moveText();
    } else if (name == "bggetlastbeatstoun") {
        result = hitText(numberAt(arguments, 0));
    } else {
        return false;
    }
    return true;
}

void Rules::start(const std::vector<Value> &arguments) {
    const std::string board = textAt(arguments, 0);
    for (size_t i = 0; i < std::size(kBoards); ++i)
        if (text::equalsIgnoreCase(board, kBoards[i]))
            _table.board = int(i) + 1;
    std::array<GamePlayer, kPlayers> players;
    for (size_t who = 0; who < players.size(); ++who) {
        players[who].level = std::clamp(numberAt(arguments, 1 + 2 * who), 0, 3);
        players[who].name = textAt(arguments, 2 + 2 * who);
    }
    readPlacesOfView();
    _game.start(players);
}

Error Rules::load(const std::string &name) {
    std::optional<std::filesystem::path> file = fs::findFile(_saves, name);
    if (!file)
        file = fs::findFile(_folder, name);
    std::vector<uint8_t> bytes;
    if (!file || !readFile(*file, bytes))
        return Error::fail("Can't read " + name + ".");
    Save save;
    if (const Error err = readSave(bytes, save))
        return Error::fail(name + " " + err.message + ".");
    _table = save.table;
    readPlacesOfView();
    _game.resume(save.players, std::move(save.history));
    return Error::success();
}

Error Rules::save(const std::string &name) const {
    if (name.empty() || name.find_first_of("/\\:") != std::string::npos)
        return Error::fail("A game can't be saved as \"" + name + "\".");
    const bool isWhole = name.size() >= 4 && text::equalsIgnoreCase(name.substr(name.size() - 4), kExtension);
    const std::string whole = isWhole ? name : name + kExtension;
    // One of the name in other letters is the same file to the player.
    const std::filesystem::path file = fs::findFile(_saves, whole).value_or(_saves / whole);
    std::error_code ignored; // writing says it if there's no folder
    std::filesystem::create_directories(_saves, ignored);
    if (!writeFile(file, writeSave({_table, _game.players(), _game.history()})))
        return Error::fail("Can't write " + whole + ". The game wasn't saved.");
    return Error::success();
}

std::string Rules::label() const {
    const std::string board = _table.board > 0 ? kBoards[_table.board - 1] : "";
    return std::string(_table.is3D ? "3d" : "2d") + (_table.homeOnTheRight ? "" : "r") + board;
}

void Rules::readPlacesOfView() {
    const std::string name = label() + ".cfg";
    const std::optional<std::filesystem::path> file = fs::findFile(_folder, name);
    Places places;
    if (const Error err = file ? readPlaces(*file, places) : Error::fail("isn't there"))
        log::warning("battlegammon: %s %s", name.c_str(), err.message.c_str());
    else
        _places = places;
}

Point Rules::placeOf(int who, int point, int place) const {
    // The lines are numbered as black goes over them; white goes the other way.
    const Pile &pile = point == kBar        ? _places.bar[size_t(who)]
                       : point == kBorneOff ? _places.home[size_t(who)]
                       : who == kBlack      ? _places.points[size_t(point) - 1]
                                            : _places.points[24 - size_t(point)];
    return pile[size_t(std::clamp(place, 0, kPieces - 1))];
}

// (0x10006dd7)
int Rules::pointAt(int who, Point at) const {
    // A piece is 30 by 30, or 20 wide in 3-D, and is near from half of that before a place to all of it after.
    const int width = _table.is3D ? 20 : 30;
    constexpr int kHeight = 30;
    const auto isNear = [&](const Pile &pile) {
        return std::any_of(pile.begin(), pile.end(), [&](Point place) {
            return at.x >= place.x - width / 2 && at.x <= place.x + width && at.y >= place.y - kHeight / 2 &&
                   at.y <= place.y + kHeight;
        });
    };
    for (size_t line = 0; line < _places.points.size(); ++line)
        if (isNear(_places.points[line]))
            return who == kBlack ? int(line) + 1 : 24 - int(line);
    // Anywhere else is where the pieces borne off go.
    return isNear(_places.bar[size_t(who)]) ? kBar : kBorneOff;
}

void Rules::place(int who, int number, const std::string &at) {
    // The scripts tell of all pieces, from black's first.
    if (who == kBlack && number == 0)
        _game.placed().clear();
    Point point;
    if (std::sscanf(at.c_str(), "%d%d", &point.x, &point.y) == 2)
        _game.placed().add(who, pointAt(who, point));
}

// (0x100069c8)
std::string Rules::pieceText(int who, int number) const {
    const Counts own = _game.board().seenBy(who).own;
    for (int point = 0; point < kPoints; ++point) {
        const int place = number - _game.board().piecesBefore(who, point);
        const int count = own[size_t(point)];
        if (place < 0 || place >= count)
            continue;
        const bool isHome = point == kBorneOff;
        const int line = isHome ? 25 + who : point == kBar ? 27 + who : who == kBlack ? point : kBorneOff - point;
        const Point at = placeOf(who, point, isHome ? count - 1 - place : place);
        const bool isLocked = isHome || _game.turnIsOver() || _game.turn() != who;
        return text::format("   Stone N%-2d x= %3d y= %3d Lock= %d Home= %d", line, at.x, at.y, int(isLocked),
                            int(isHome));
    }
    return {};
}

std::string Rules::moveText() const {
    const Shown &shown = _game.shown();
    if (!shown.isMoving)
        return std::to_string(shown.turn) + " 0 ";
    const auto &[from, to] = shown.moved;
    const Point start = placeOf(shown.turn, from.point, from.place);
    const Point end = placeOf(shown.turn, to.point, to.place);
    return std::to_string(shown.turn) + joined({1, from.number, start.x, start.y, end.x, end.y}) + " ";
}

std::string Rules::hitText(int number) const {
    const Shown &shown = _game.shown();
    if (number < 0 || size_t(number) >= shown.hits.size())
        return std::to_string(shown.turn) + " 0 ";
    const Shown::Hit &hit = shown.hits[size_t(number)];
    const ShownPiece &mover = shown.moved[1];
    const Point end = placeOf(shown.turn, mover.point, mover.place);
    const Point bar = placeOf(otherThan(shown.turn), kBar, hit.barPlace);
    return std::to_string(shown.turn) +
           joined({1, mover.number, end.x, end.y, hit.number, bar.x, bar.y, hit.isOnTheWay}) + " ";
}

} // namespace reluva::director::battlegammon
