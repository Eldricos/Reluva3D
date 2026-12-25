// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/fast_money_screens.h"

#include <utility>

namespace reluva::familyfeud {

FastMoneyScreens::FastMoneyScreens(Stage &stage, Game &game)
    : _stage(stage), _screen(stage.screen), _game(game), _fastMoney(game.fastMoney()) {
}

// (0x231f)
void FastMoneyScreens::play() {
    for (const int player : {0, 1}) {
        introduce(player);
        while (_fastMoney.stage() == FastMoney::Stage::kAnswer && !_stage.left())
            answer();
        if (_stage.left())
            return;
        _stage.wait(15);
        _stage.clearClock();
        while (_fastMoney.stage() == FastMoney::Stage::kReveal && _fastMoney.player() == player)
            reveal();
        _stage.wait(player == 0 ? 20 : 25);
    }
}

void FastMoneyScreens::introduce(int player) {
    const int family = _game.leader();
    const std::string &member = _stage.program().memberNames()[size_t(_fastMoney.member(player))];
    _screen.clear();
    _stage.writeCentred(member + _stage.message(player == 0 ? Message::kPlaysFirst : Message::kPlaysNow), Ink::kGreen,
                        100);
    _stage.wait(54);
    _screen.clear();
    // As it was before the first member's answers, so that the second doesn't see them.
    _screen.putBoardBack();
    if (player == 1)
        _screen.pot(_fastMoney.points());
    _stage.writeCentred(member, Ink::kYellow, 146);
    // The original puts the name in the middle by the first family's length
    // when the second member plays, whichever family it is (0x264f).
    const size_t length = _game.family(player == 0 ? family : 0).name.size();
    _screen.write(_game.family(family).name, Ink::kYellow, 160 - int(length) * 9 / 2, 156);
    _screen.fastMoneyMember(family, _fastMoney.member(player), player);
}

// Till it's one that the first member hasn't given.
void FastMoneyScreens::answer() {
    const bool second = _fastMoney.player() == 1;
    if (second)
        _stage.clearQuestion();
    int seconds = kFastMoneySeconds;
    bool taken = false;
    while (!taken) {
        _stage.ask(_fastMoney.asked());
        TypedLine line(kFastMoneyLength);
        if (!_stage.type(line, kAnswerLine, &seconds))
            line.drop();
        if (_stage.left())
            return;
        _screen.clearLine(1, 171, kAnswerLine);
        taken = _fastMoney.answer(std::move(line));
        if (!taken)
            _stage.sayUsed();
    }
    if (!second)
        _stage.clearQuestion();
}

// (0x29c1)
void FastMoneyScreens::reveal() {
    constexpr size_t kSecondColumn = 6;
    const size_t place = _fastMoney.question();
    const bool second = _fastMoney.player() == 1;
    _stage.clearQuestion();
    _stage.ask(_fastMoney.asked());
    const FastMoney::Shown shown = _fastMoney.reveal();
    _stage.play(TuneId::kReveal);
    if (second) {
        // A single digit goes where it didn't at first: the original means
        // to tell it from two, but looks at the wrong thing (0x2c86).
        _screen.openFastMoneyPlace(place, _first[place].text, _first[place].points, true);
        _stage.wait(2);
        _stage.play(TuneId::kReveal);
        _screen.openFastMoneyPlace(place + kSecondColumn, shown.text, shown.points, false);
    } else {
        _screen.openFastMoneyPlace(place, shown.text, shown.points, false);
        _first.push_back(shown);
    }
    _screen.pot(_fastMoney.points());
    _stage.wait(54);
}

} // namespace reluva::familyfeud
