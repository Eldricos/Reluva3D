// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/ending.h"

#include "engines/familyfeud/ui/fast_money_screens.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::familyfeud {

// (0x1360)
Error Ending::play() {
    sayWhoGoesOn();
    if (const Error err = _game.drawFastMoney())
        return err;
    _files.saveAsked(_records);
    _stage.waitForAnyKey();
    _screen.keepBoard();
    if (_stage.left())
        return Error::success();

    _game.startFastMoney();
    const bool computerWon = _game.family(_game.leader()).computer;
    if (computerWon) {
        excuse();
    } else {
        FastMoneyScreens(_stage, _game).play();
        if (!_stage.left())
            showTotal();
    }
    if (_stage.left())
        return Error::success();

    const bool changes = !computerWon || _game.family(0).champion;
    const std::optional<size_t> winner = _game.finish();
    if (changes) {
        _files.saveChampions(_records);
        _stage.restartClock();
    }
    showChampions(winner);
    _screen.write(_stage.message(Message::kPlayAgain), Ink::kYellow, 1, 197);
    _another = _stage.choose("YN", 295, 197, 3, TuneId::kTheme) == 'Y';
    return Error::success();
}

void Ending::sayWhoGoesOn() {
    const int leader = _game.leader();
    const Family &other = _game.family(1 - leader);
    _screen.clear();
    _screen.fastMoneyBoard();
    _stage.writeCentred(other.name + _stage.message(Message::kDidNotWin), Ink::kRed, 100, 167);
    _stage.writeCentred(_stage.message(Message::kPointsWon) + std::to_string(other.score), Ink::kRed, 110, 167);
    _stage.writeCentred(_game.family(leader).name + _stage.message(Message::kGetReady), Ink::kYellow, 160, 171);
    _screen.write(_stage.message(Message::kForFastMoney), Ink::kYellow, 79, 170);
}

// (0x27ef)
void Ending::excuse() {
    struct Excuse {
        Ink ink;
        std::vector<Message> lines;
        size_t family; // which of them has the family's name before it
    };
    static const std::array<Excuse, 3> kExcuses = {{
        {Ink::kGreen, {Message::kLottery, Message::kLotteryWon, Message::kLotteryFamily, Message::kLotteryEnd}, 2},
        {Ink::kYellow, {Message::kBirth, Message::kBirthFamily, Message::kBirthEnd}, 1},
        {Ink::kRed, {Message::kTax, Message::kTaxFamily, Message::kTaxEnd}, 1},
    }};
    const Excuse &excuse = kExcuses[size_t(_game.excuse())];
    _screen.clear();
    for (size_t i = 0; i < excuse.lines.size(); ++i) {
        std::string line = _stage.message(excuse.lines[i]);
        if (i == excuse.family)
            line = _stage.message(Message::kExcusesFamily) + _game.family(_game.leader()).name + line;
        _screen.write(line, excuse.ink, 20, 70 + int(i) * 15);
    }
    _stage.waitForAnyKey();
    _stage.play(TuneId::kTheme);
}

// (0x573c)
void Ending::showTotal() {
    const bool bigPrize = _game.fastMoney().won();
    _stage.clearQuestion();
    _screen.banner(bigPrize);
    _stage.restartClock();
    _stage.play(TuneId::kTheme);
    if (bigPrize) {
        _screen.write(_stage.message(Message::kBigMoney), Ink::kYellow, 37, 151);
        _screen.write(_stage.message(Message::kGrandTotal), Ink::kYellow, 80, 166);
    } else {
        _screen.write(_stage.message(Message::kTotal), Ink::kYellow, 105, 156);
    }
    _stage.writeCentred("$" + std::to_string(_game.wonToday()), Ink::kGreen, bigPrize ? 181 : 171);
    _stage.waitForAnyKey(TuneId::kTheme);
}

// (0x539c)
void Ending::showChampions(std::optional<size_t> winner) {
    _screen.clear();
    _stage.play(TuneId::kTheme);
    if (_records.champions.empty())
        return;
    _screen.draw(PictureId::kChampions);
    for (size_t i = 0; i < _records.champions.size(); ++i) {
        const int y = 80 + int(i) * 10;
        const std::string winnings = std::to_string(_records.champions[i].winnings);
        if (i == winner)
            _screen.fill(55, y - 8, 223 + int(winnings.size()) * 9, y, Ink::kRed);
        _screen.write(_records.champions[i].name, Ink::kGreen, 60, y);
        _screen.write(winnings, Ink::kGreen, 220, y);
    }
}

} // namespace reluva::familyfeud
