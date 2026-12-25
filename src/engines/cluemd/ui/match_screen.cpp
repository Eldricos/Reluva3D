// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/match_screen.h"

#include "engines/cluemd/ui/card_play.h"
#include "engines/cluemd/ui/notes_screen.h"
#include "engines/cluemd/ui/room_view.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::cluemd {

namespace {

constexpr int kStepFrames = 13; // 0152:1dd0's 250 is 12 and a half
constexpr const char *kAlertStart = "[0][|";
constexpr const char *kAccusationStart = "[2][|";
constexpr const char *kAlertEnd = ".][Ok]";
constexpr Command kPlayCommands[] = {Command::kAccuse, Command::kShowNotes, Command::kShowCards, Command::kAutoReply};

// Whether a room's sound is one of several, drawn as someone comes in
// (0ad1:000b, ds:320a); on DOS none is heard.
constexpr bool kDrawsSound[kRooms] = {false, true, true, true, false, false, true, true, true, true, true, false};

} // namespace

MatchScreen::MatchScreen(Desk &desk, Match &match, Chance &chance, Levels levels)
    : _desk(desk), _match(match), _chance(chance), _computers(desk.data().program.board, match, chance, levels),
      _text(desk.data().program.text), _view(desk, match) {
    _desk.setPlay([this](Command command) { return play(command); });
    _desk.setState([this](SavedGame &game) {
        for (size_t i = 0; i < game.players.size(); ++i)
            game.players[i] = {_match.seats[i].kind, _match.seats[i].name};
        game.match = _match;
        game.part = _part;
        game.known = _computers.knowledge();
    });
}

MatchScreen::~MatchScreen() {
    _desk.setPlay(nullptr);
    _desk.setState(nullptr);
    _desk.keepLast(_match);
}

Outcome MatchScreen::run() {
    updateComments();
    _computers.begin();
    _match.begin(_chance);
    _view.draw();
    sayOf(_match.current, Message::kStartsGame);
    return playOn();
}

Outcome MatchScreen::resume(const SavedGame &game) {
    updateComments();
    _computers.resume(game.known);
    _part = game.part;
    _view.showDice = _part != TurnPart::kDone;
    _view.draw();
    return playOn();
}

Outcome MatchScreen::playOn() {
    for (;;) {
        const Outcome outcome = turn();
        if (outcome == Outcome::kSolved) {
            solved();
            return Outcome::kGoOn;
        }
        if (outcome != Outcome::kGoOn || _match.over())
            return outcome;
        _match.next();
        _part = TurnPart::kAll;
        _view.draw();
        if (!computersTurn())
            sayOf(_match.current, Message::kYourTurn);
    }
}

Outcome MatchScreen::turn() {
    for (const Command command : kPlayCommands)
        _desk.menus().setEnabled(command, !computersTurn());
    if (_match.seat().out) // only in a game that was saved so
        _desk.menus().setEnabled(Command::kAccuse, false);
    _desk.menus().setTicked(Command::kAutoReply, _match.seat().autoReply);
    if (computersTurn()) {
        const Outcome outcome = move();
        return outcome == Outcome::kGoOn && computerAccuses() ? Outcome::kSolved : outcome;
    }
    const auto putOut = [this] {
        _match.seat().out = true;
        _match.walk.end();
        _desk.menus().setEnabled(Command::kAccuse, false);
    };
    Outcome outcome = _part == TurnPart::kDone ? Outcome::kGoOn : move();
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
    Outcome outcome = Outcome::kGoOn;
    if (_part == TurnPart::kAll) {
        _part = TurnPart::kMoving;
        walk.begin(_match.seat().place, _chance.dice());
        outcome = _view.roll();
        if (outcome == Outcome::kGoOn)
            outcome = _view.flash(fast() ? 2 : 7);
    } else if (computersTurn()) { // who plans anew
        while (walk.pending())
            walk.takeBack();
    } else if (_part == TurnPart::kSuggesting) {
        outcome = offerSuggestion(!walk.walked());
        if (outcome == Outcome::kGoOn)
            outcome = walkOn();
    }
    while (outcome == Outcome::kGoOn && walk.steps()) {
        if (std::exchange(_match.seat().called, false)) {
            outcome = offerSuggestion(true);
            continue;
        }
        if (computersTurn()) {
            outcome = planWay();
            if (outcome == Outcome::kGoOn)
                outcome = walkOn();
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

// The original's bell holds it up: the token flashes only once it's over.
Outcome MatchScreen::refuse() {
    if (_desk.menus().ticked(Command::kSounds))
        _desk.stage().ring();
    return _view.flash(4);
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
            if (computersTurn()) {
                computerSnoops();
                return Outcome::kGoOn;
            }
            _desk.menus().setEnabled(Command::kAccuse, false);
            const Outcome outcome = snoop(_desk, _match, _chance);
            _desk.menus().setEnabled(Command::kAccuse, true);
            return outcome;
        }
        if (!Board::isRoom(place) || place == Board::kCloakRoom)
            continue;
        if (!computersTurn())
            _part = TurnPart::kSuggesting;
        if (!fast()) {
            showEntrance(_desk, _match.current, place, from);
            if (kDrawsSound[place - Board::kFirstRoom])
                _chance.skip();
        }
        _view.showDice = true;
        if (const Outcome outcome = offerSuggestion(false); outcome != Outcome::kGoOn)
            return outcome;
    }
    if (computersTurn()) { // whose dice are shown again until the next turn
        _view.showDice = true;
        _view.draw();
    }
    return Outcome::kGoOn;
}

Outcome MatchScreen::offerSuggestion(bool called) {
    if (computersTurn())
        return computerSuggests(called);
    Outcome outcome = Outcome::kGoOn;
    _part = TurnPart::kSuggesting;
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
            if (called && outcome == Outcome::kGoOn)
                sayComment();
            _match.walk.end();
            break;
        }
        if (place >= 0)
            outcome = refuse();
    }
    _part = TurnPart::kMoving;
    _view.showSuggest = false;
    return outcome;
}

// 0649:0961.
Outcome MatchScreen::suggest() {
    Theory theory;
    theory.room = uint8_t(_match.seat().place - Board::kFirstRoom + kFirstRoomCard);
    _desk.menus().setEnabled(Command::kAccuse, false);
    Outcome outcome = chooseSuggestion(_desk, theory);
    _view.draw();
    if (outcome == Outcome::kGoOn)
        outcome = answer(theory);
    _desk.menus().setEnabled(Command::kAccuse, true);
    return outcome;
}

// 0649:01a7.
Outcome MatchScreen::answer(const Theory &theory) {
    std::vector<Answer> answers = _match.answers(theory);
    Outcome outcome = chooseReplies(_desk, _match, answers);
    if (outcome == Outcome::kGoOn && !answers.empty() && !computersTurn())
        outcome = showAnswers(_desk, _match, answers);
    if (outcome != Outcome::kGoOn)
        return outcome;

    _match.call(theory);
    Said said;
    said.who = uint8_t(_match.current);
    said.theory = theory;
    std::string names;
    for (const Answer &answer : answers) {
        said.answered[size_t(answer.who)] = true;
        names += nameOf(_text, _match, answer.who) + "|";
    }
    _match.history.push_back(said);
    updateComments();
    _computers.learn(theory, answers);
    _view.draw();
    if (names.empty())
        names = message(_text, Message::kNobody);
    if (answers.empty() || computersTurn()) // a person has seen who did
        ask(_desk.stage(), kAlertStart + names + message(_text, Message::kPassedCard));
    return Outcome::kGoOn;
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
    _part = TurnPart::kDone;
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
    if (!computersTurn()) {
        _view.showDice = false;
        _view.showSuggest = false;
        _view.draw();
        ask(_desk.stage(), message(_text, Message::kCongratulations) + nameOf(_text, _match, _match.current) +
                               message(_text, Message::kSolved));
    }
    if (ask(_desk.stage(), message(_text, Message::kPrintGame)) == 1)
        _desk.printGame();
}

// Chooses their way (06f5:2672), which the dice count down.
Outcome MatchScreen::planWay() {
    if (computerAccuses())
        return Outcome::kSolved;
    const uint8_t destination = _computers.destination();
    if (_match.stuck()) {
        _match.walk.end();
        return Outcome::kGoOn;
    }
    while (const std::optional<uint8_t> place = _computers.step(destination)) {
        _match.walk.add(*place);
        _view.drawNumbers();
        if (const Outcome outcome = _desk.hold(frames(1)); outcome != Outcome::kGoOn)
            return outcome;
        if (Board::isSnoop(*place) || Board::isRoom(*place))
            break;
    }
    return Outcome::kGoOn;
}

// 06f5:211c.
Outcome MatchScreen::computerSuggests(bool called) {
    _view.draw();
    const std::optional<Theory> theory = _computers.suggestion();
    if (theory) {
        sayTheory(Message::kSuggests, *theory);
        if (const Outcome outcome = answer(*theory); outcome != Outcome::kGoOn)
            return outcome;
        updateComments();
        _computers.think();
        if (called)
            sayComment();
        _match.walk.end();
    }
    if (called)
        _view.showDice = false;
    return Outcome::kGoOn;
}

// 06f5:11cc.
void MatchScreen::computerSnoops() {
    const Computers::Secret secret = _computers.snoop();
    if (!isComputer(_match.seats[size_t(secret.whose)].kind))
        ask(_desk.stage(), kAlertStart + _text.suspects[size_t(_match.current)] + message(_text, Message::kSnoops) +
                               nameOf(_text, _match, secret.whose) + kAlertEnd);
    updateComments();
    _computers.see(secret);
    sayComment(_match.current);
}

// 06f5:249c. What they know is never wrong, so neither are they.
bool MatchScreen::computerAccuses() {
    const std::optional<Theory> theory = _computers.accusation();
    if (!theory)
        return false;
    Said said;
    said.who = uint8_t(_match.current);
    said.theory = *theory;
    said.accusation = true;
    _match.history.push_back(said);
    sayTheory(Message::kAccuses, *theory);
    return true;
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

void MatchScreen::sayTheory(Message does, const Theory &theory) {
    ask(_desk.stage(),
        (does == Message::kAccuses ? kAccusationStart : kAlertStart) + nameOf(_text, _match, _match.current) +
            message(_text, does) + _text.suspects[size_t(theory.suspect - kFirstSuspectCard)] +
            message(_text, Message::kInThe) + _text.rooms[size_t(theory.room - kFirstRoomCard)] +
            message(_text, Message::kWithThe) + _text.weapons[size_t(theory.weapon - kFirstWeaponCard)] + kAlertEnd);
}

void MatchScreen::sayComment(int who) {
    updateComments();
    if (const std::optional<Computers::Comment> comment = _computers.takeComment(who))
        ask(_desk.stage(), kAlertStart + nameOf(_text, _match, comment->who) + message(_text, Message::kSaid) +
                               _text.remarks[size_t(comment->remark)] + '"' + kAlertEnd);
}

} // namespace reluva::cluemd
