// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/match_screen.h"

#include "engines/cluemd/ui/card_play.h"
#include "engines/cluemd/ui/notes_screen.h"
#include "engines/cluemd/ui/room_view.h"

#include <string>
#include <utility>

namespace reluva::cluemd {

namespace {

constexpr int kStepFrames = 13; // 0152:1dd0's 250 is 12 and a half
constexpr const char *kAlertStart = "[0][|";

// Whether a room's sound is one of several, drawn as someone comes in
// (0ad1:000b, ds:320a); on DOS none is heard.
constexpr bool kDrawsSound[kRooms] = {false, true, true, true, false, false, true, true, true, true, true, false};

} // namespace

MatchScreen::MatchScreen(Desk &desk, Match &match, Chance &chance)
    : _desk(desk), _match(match), _chance(chance), _text(desk.data().program.text), _view(desk, match) {
    for (const Command command : {Command::kAccuse, Command::kShowNotes, Command::kShowCards, Command::kAutoReply})
        _desk.menus().setEnabled(command, true);
    _desk.setPlay([this](Command command) { return play(command); });
}

MatchScreen::~MatchScreen() {
    _desk.setPlay(nullptr);
}

Outcome MatchScreen::run() {
    _view.draw();
    sayOf(_match.current, Message::kStartsGame);
    for (;;) {
        const Outcome outcome = turn();
        if (outcome == Outcome::kSolved) {
            solved();
            return Outcome::kGoOn;
        }
        if (outcome != Outcome::kGoOn || _match.over())
            return outcome;
        _match.next();
        _view.draw();
        sayOf(_match.current, Message::kYourTurn);
    }
}

Outcome MatchScreen::turn() {
    _desk.menus().setTicked(Command::kAutoReply, _match.seat().autoReply);
    const auto putOut = [this] {
        _match.seat().out = true;
        _match.walk.end();
        _desk.menus().setEnabled(Command::kAccuse, false);
    };
    Outcome outcome = move();
    if (outcome == Outcome::kWrong) {
        putOut();
        outcome = Outcome::kGoOn;
    }
    if (outcome == Outcome::kGoOn)
        outcome = waitForDone();
    if (outcome == Outcome::kWrong) {
        putOut();
        outcome = waitForDone();
    }
    _desk.menus().setEnabled(Command::kAccuse, true);
    return outcome;
}

Outcome MatchScreen::move() {
    Walk &walk = _match.walk;
    walk.begin(_match.seat().place, _chance.dice());
    Outcome outcome = _view.roll();
    if (outcome == Outcome::kGoOn)
        outcome = _view.flash(fast() ? 2 : 7);
    while (outcome == Outcome::kGoOn && walk.steps()) {
        if (std::exchange(_match.seat().called, false)) {
            outcome = offerSuggestion();
            continue;
        }
        if (!walk.pending() && (_match.stuck() || stopsBehind())) {
            walk.end();
            break;
        }
        outcome = chooseWay();
        if (outcome == Outcome::kGoOn)
            outcome = walkOn();
    }
    return outcome;
}

Outcome MatchScreen::chooseWay() {
    _view.showDice = true;
    for (;;) {
        _view.draw();
        if (const Outcome outcome = _desk.wait(); outcome != Outcome::kGoOn)
            return outcome;
        const int place = _view.placeAt(_desk.stage().pointer());
        if (place < 0)
            continue;
        if (place == Board::kDonePanel && _match.canStop())
            return Outcome::kGoOn;
        const Match::Choice choice = _match.choice(place);
        if (choice == Match::Choice::kStep)
            _match.walk.add(uint8_t(place));
        else if (choice == Match::Choice::kBack)
            _match.walk.takeBack();
        else if (choice == Match::Choice::kNotThere)
            if (const Outcome outcome = refuse(); outcome != Outcome::kGoOn)
                return outcome;
    }
}

Outcome MatchScreen::walkOn() {
    Walk &walk = _match.walk;
    while (walk.pending()) {
        const uint8_t from = _match.seat().place;
        const uint8_t place = walk.step();
        _match.seat().place = place;
        _view.showDice = false;
        _view.draw();
        if (const Outcome outcome = _desk.hold(frames(kStepFrames)); outcome != Outcome::kGoOn)
            return outcome;
        if (Board::isSnoop(place)) {
            if (!_match.alone())
                return Outcome::kGoOn;
            _desk.menus().setEnabled(Command::kAccuse, false);
            const Outcome outcome = snoop(_desk, _match, _chance);
            _desk.menus().setEnabled(Command::kAccuse, true);
            return outcome;
        }
        if (!Board::isRoom(place) || place == Board::kCloakRoom)
            continue;
        if (!fast()) {
            showEntrance(_desk, _match.current, place, from);
            if (kDrawsSound[place - Board::kFirstRoom])
                _chance.skip();
        }
        _view.showDice = true;
        if (const Outcome outcome = offerSuggestion(); outcome != Outcome::kGoOn)
            return outcome;
    }
    return Outcome::kGoOn;
}

Outcome MatchScreen::offerSuggestion() {
    Outcome outcome = Outcome::kGoOn;
    _view.showSuggest = true;
    _view.draw();
    while (outcome == Outcome::kGoOn) {
        outcome = _desk.wait();
        if (outcome != Outcome::kGoOn)
            break;
        const int place = _view.placeAt(_desk.stage().pointer());
        if (place == Board::kDonePanel)
            break;
        if (place == Board::kSuggestPanel) {
            outcome = suggest();
            _match.walk.end();
            break;
        }
        if (place >= 0)
            outcome = refuse();
    }
    _view.showSuggest = false;
    return outcome;
}

// 0649:0961.
Outcome MatchScreen::suggest() {
    Said said;
    said.who = uint8_t(_match.current);
    said.theory.room = uint8_t(_match.seat().place - Board::kFirstRoom + kFirstRoomCard);
    _desk.menus().setEnabled(Command::kAccuse, false);
    Outcome outcome = chooseSuggestion(_desk, said.theory);
    _view.draw();
    const std::vector<Answer> answers = _match.answers(said.theory);
    if (outcome == Outcome::kGoOn && !answers.empty())
        outcome = showAnswers(_desk, _match, answers);
    if (outcome == Outcome::kGoOn) {
        _match.call(said.theory);
        for (const Answer &answer : answers)
            said.answered[size_t(answer.who)] = true;
        _match.history.push_back(said);
        _view.draw();
        if (answers.empty())
            ask(_desk.stage(), kAlertStart + message(_text, Message::kNobody) + message(_text, Message::kPassedCard));
    }
    _desk.menus().setEnabled(Command::kAccuse, true);
    return outcome;
}

// 0641:000c.
Outcome MatchScreen::accuse() {
    if (ask(_desk.stage(), message(_text, Message::kAccuse)) != 1)
        return Outcome::kGoOn;
    Said said;
    said.who = uint8_t(_match.current);
    said.accusation = true;
    if (const Outcome outcome = chooseAccusation(_desk, said.theory); outcome != Outcome::kGoOn)
        return outcome;
    _match.history.push_back(said);
    if (said.theory == _match.solution())
        return Outcome::kSolved;
    _view.draw();
    ask(_desk.stage(), message(_text, Message::kWrong));
    return Outcome::kWrong;
}

Outcome MatchScreen::waitForDone() {
    _view.showDice = false;
    _view.showSuggest = false;
    _view.showDone = true;
    _view.draw();
    Outcome outcome = _desk.wait();
    while (outcome == Outcome::kGoOn && _view.placeAt(_desk.stage().pointer()) != Board::kDonePanel)
        outcome = _desk.wait();
    _view.showDone = false;
    return outcome;
}

bool MatchScreen::stopsBehind() {
    const int who = _match.inTheWay();
    return who >= 0 && ask(_desk.stage(), kAlertStart + nameOf(_text, _match, _match.current) +
                                              message(_text, Message::kStopBehind) + _text.suspects[size_t(who)] +
                                              message(_text, Message::kStopBehindEnd)) == 1;
}

void MatchScreen::solved() {
    showMurder(_desk, _match.solution());
    _view.showDice = false;
    _view.showSuggest = false;
    _view.draw();
    ask(_desk.stage(), message(_text, Message::kCongratulations) + nameOf(_text, _match, _match.current) +
                           message(_text, Message::kSolved));
}

Outcome MatchScreen::play(Command command) {
    MenuBar &menus = _desk.menus();
    if (command == Command::kAutoReply) {
        _match.seat().autoReply = !_match.seat().autoReply;
        menus.setTicked(command, _match.seat().autoReply);
        return Outcome::kGoOn;
    }
    Canvas &canvas = _desk.stage().canvas();
    const Surface behind = canvas.surface();
    menus.setEnabled(command, false);
    Outcome outcome = Outcome::kGoOn;
    if (command == Command::kAccuse)
        outcome = accuse();
    else if (command == Command::kShowNotes)
        outcome = showNotes(_desk, _match.seat());
    else if (command == Command::kShowCards)
        outcome = showOwnCards(_desk, _match.seat());
    menus.setEnabled(command, true);
    canvas.picture(behind, 0, 0);
    return outcome;
}

void MatchScreen::sayOf(int who, Message rest) {
    ask(_desk.stage(), kAlertStart + nameOf(_text, _match, who) + message(_text, rest));
}

} // namespace reluva::cluemd
