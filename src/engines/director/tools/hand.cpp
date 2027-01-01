// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/tools/hand.h"

#include "common/random.h"
#include "common/text.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reluva::director {

namespace {

using namespace battlegammon;

// The channels of the boards' sprites (docs/engines/director/games/battlegammon/systems/movies.md).
constexpr int kSetup = 2;
constexpr int kUndo = 27;
constexpr int kCube = 33;
constexpr int kDie = 34;
constexpr int kPiecesFrom[kPlayers] = {40, 60};

// On the setup page.
constexpr Point kView = {561, 53};
constexpr Point kHomeZone = {563, 136};
constexpr Point kDone = {60, 19};

constexpr uint32_t kEnter = 13;
constexpr uint32_t kEscape = 27;

constexpr uint64_t kPause = 100;      // from one thing to the next
constexpr uint64_t kStill = 500;      // the screen, before it is this player's turn to do something
constexpr uint64_t kAgain = 3000;     // before it tries something else
constexpr uint64_t kLongest = 30'000; // for the computer, with nothing changing
constexpr uint64_t kIntoFilm = 600;   // to where there is something to see in one
constexpr int kMostTries = 12;

} // namespace

std::optional<Event> Hand::next(uint64_t now, uint64_t changedAt) {
    look(now);
    if (_isDone)
        return std::nullopt;
    if (_doing.empty()) {
        if (now < changedAt + kStill || now < _didAt + kStill)
            return std::nullopt;
        decide(now);
        if (_doing.empty())
            return std::nullopt;
    }
    if (now < _didAt + _doing.front().after)
        return std::nullopt;
    const Event event = _doing.front().event;
    _doing.pop_front();
    _didAt = now;
    return event;
}

/** Counts what has happened since, and finds when the next game has begun. */
void Hand::look(uint64_t now) {
    const Game &game = _rules.game();
    const Shown &shown = game.shown();
    if (!_isWon)
        _doublings = game.doublings();
    if (shown.isWon && !_isWon) {
        _isWon = true;
        _end = game.message();
    } else if (_isWon && !shown.isWon) {
        _isDone = true;
    }
    const size_t positions = game.history().size();
    if (positions > _positions) {
        ++_moves;
        _hits += int(shown.hits.size());
    }
    _positions = positions;
    const std::string film = filmOf();
    if (film != _film && !film.empty()) {
        _sight = film;
        _sightAt = now + kIntoFilm;
    }
    _film = film;
}

/** The first piece's film that is on the stage: its cast and number. Empty for none. */
std::string Hand::filmOf() const {
    for (const int from : kPiecesFrom)
        for (int i = 0; i < kPieces; ++i) {
            const LiveSprite *sprite = _player.score().sprite(from + i);
            const MemberRef what = sprite ? sprite->sprite.what : MemberRef();
            if (what.cast > 1)
                return text::format("%d-%d", int(what.cast), int(what.member));
        }
    return {};
}

std::string Hand::takeSight(uint64_t now) {
    return now < _sightAt ? std::string() : std::exchange(_sight, {});
}

std::string Hand::story() const {
    return text::format("%d throws and moves, %d hits, %d undone, %d refused, %d doublings, %d changes of view: %s",
                        _moves, _hits, _undone, _refused, _doublings, _viewsChanged, _end.c_str());
}

bool Hand::chance(uint32_t oneIn) {
    return random::below(_luck, oneIn) == 0;
}

void Hand::decide(uint64_t now) {
    const Game &game = _rules.game();
    const Shown &shown = game.shown();
    const std::string state =
        text::format("%zu %d %d %d %d", game.history().size(), int(game.turn()), int(game.turnIsOver()),
                     game.doublings(), int(shown.isAsked) + 2 * int(shown.isWon) + 4 * int(shown.asker));
    if (state != _state) {
        _state = state;
        _stateAt = now;
        _tries = 0;
    }
    const bool isComputers = game.players()[size_t(game.turn())].level != 0;
    if (_tries > kMostTries || now > _stateAt + kLongest) {
        _fault = "nothing goes on: " + game.message();
        _isDone = true;
        return;
    }
    // The scripts take their time, so the same is done again only later.
    if (_tries > 0 && now < _didAt + kAgain)
        return;
    if (shown.isWon) {
        press(kEnter);
    } else if (shown.isAsked) {
        press(chance(4) ? kEscape : kEnter);
    } else if (game.turnIsOver()) {
        // A box may say that the last player couldn't move.
        press(kEnter);
        if (shown.mayDouble && chance(10)) {
            click(spriteAt(kCube));
            press(kEnter);
        } else {
            click(spriteAt(kDie));
        }
    } else if (!isComputers) {
        checkStage();
        if (game.canUndo() && chance(20)) {
            ++_undone;
            click(spriteAt(kUndo));
        } else if (_changesViews && chance(15)) {
            changeView();
        } else {
            movePiece();
        }
    }
    if (!_doing.empty())
        ++_tries;
}

void Hand::movePiece() {
    const Game &game = _rules.game();
    const int who = game.turn();
    if (game.message() == "Illegal move")
        ++_refused;
    Turn turn;
    turn.board = game.board();
    turn.dice.setLeft(game.diceLeft());
    const std::vector<Play> plays = turn.plays(who);
    if (plays.empty())
        return;
    const Step step = random::pick(_luck, plays).first;
    const Counts own = game.board().seenBy(who).own;
    const int piece = game.board().piecesBefore(who, step.from) + own[size_t(step.from)] - 1;
    const Point from = spriteAt(kPiecesFrom[who] + piece);
    const Point to = _rules.placeOf(who, step.to, own[size_t(step.to)]);
    mouse(EventType::kMouseMove, from, kPause);
    mouse(EventType::kMouseDown, from, kPause);
    mouse(EventType::kMouseMove, {(from.x + to.x) / 2, (from.y + to.y) / 2}, kPause);
    mouse(EventType::kMouseMove, to, kPause);
    mouse(EventType::kMouseUp, to, kPause);
}

void Hand::changeView() {
    ++_viewsChanged;
    click(spriteAt(kSetup));
    const size_t first = _doing.size();
    click(chance(2) ? kView : kHomeZone);
    _doing[first].after = kStill; // the page has to be there
    click(kDone);
}

void Hand::checkStage() {
    for (int who = 0; who < kPlayers; ++who) {
        for (int i = 0; i < kPieces; ++i) {
            std::vector<Value> arguments = {who, i};
            Value piece;
            _rules.call("bggetstounposition", arguments, piece);
            int x = 0;
            int y = 0;
            std::sscanf(piece.text().c_str(), "   Stone N%*d x= %d y= %d", &x, &y);
            const LiveSprite *sprite = _player.score().sprite(kPiecesFrom[who] + i);
            const bool isRight = sprite && sprite->visible && sprite->sprite.x == x && sprite->sprite.y == y;
            if (!isRight && _fault.empty())
                _fault = text::format("piece %d of player %d isn't at %d,%d on the stage, after %zu positions", i,
                                      who + 1, x, y, _rules.game().history().size());
        }
    }
}

Point Hand::spriteAt(int channel) const {
    const LiveSprite *sprite = _player.score().sprite(channel);
    return sprite ? Point(sprite->sprite.x, sprite->sprite.y) : Point();
}

void Hand::click(Point at) {
    mouse(EventType::kMouseMove, at, kPause);
    mouse(EventType::kMouseDown, at, kPause);
    mouse(EventType::kMouseUp, at, kPause);
}

void Hand::press(uint32_t key) {
    Event event;
    event.type = EventType::kKeyDown;
    event.key = key;
    _doing.push_back({kPause, event});
}

void Hand::mouse(EventType type, Point at, uint64_t after) {
    Event event;
    event.type = type;
    event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
    event.clicks = 1;
    event.mouseX = at.x;
    event.mouseY = at.y;
    _doing.push_back({after, event});
}

} // namespace reluva::director
