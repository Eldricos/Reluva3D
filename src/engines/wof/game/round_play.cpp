// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/round_play.h"

#include "engines/wof/game/keys.h"

#include <cstddef>
#include <string>
#include <utility>

namespace reluva::wof {

namespace {

// What's said, by its place in the program.
struct TwoLines {
    size_t first;
    size_t second;
};
constexpr size_t kHitAnyKey = 0x672;
constexpr TwoLines kAllMoves = {0x194, 0x1ae};
constexpr TwoLines kVowelOrSolve = {0x1ca, 0x1e4};
constexpr TwoLines kSpinOrSolve = {0x200, 0x21a};
constexpr size_t kEnterVowel = 0x572;
constexpr size_t kEnterLetter = 0x5c2;
constexpr TwoLines kMustBuyVowels = {0x5f2, 0x5d6};
constexpr size_t kWentBankrupt = 0x607;
constexpr size_t kLostTurn = 0x621;
constexpr TwoLines kWonFreeSpin = {0x657, 0x63c};
constexpr size_t kTimeExpired = 0x910;
constexpr size_t kApplause = 0x968;
constexpr size_t kStandBy = 0x982;
constexpr TwoLines kUseFreeSpin = {0x9cb, 0x9b4};
constexpr TwoLines kAlreadyUsed = {0xbb8, 0xba4};
constexpr size_t kOnlyVowels = 0xbc6;
constexpr size_t kNoneThere = 0xbdc;

constexpr int kSeconds = 10; // to choose a move, or a letter

// Waits, in ticks.
constexpr int kThink = 16;      // the computer's, before it does something
constexpr int kPickLetter = 64; // and before a letter
constexpr int kBeforeAnswer = 128;

} // namespace

RoundPlay::RoundPlay(Stage &stage)
    : _players(stage.players), _flow(stage.flow), _screen(stage.screen), _program(stage.data.program),
      _chance(stage.chance), _computer(_program, _chance), _solving(stage) {
}

Flow::Next RoundPlay::to(void (RoundPlay::*step)()) {
    return [this, step] { (this->*step)(); };
}

// 0x0b77
void RoundPlay::start(const Puzzle &puzzle, int number, Flow::Next done) {
    _number = number;
    _done = std::move(done);
    _round.emplace(puzzle.rows, _players, number);
    _screen.drawBoard(puzzle.rows, _program.categories[size_t(puzzle.category)], number, _chance.seed);
    _screen.drawAlphabet();
    _screen.drawChecks();
    _screen.introduceWheel(number);
    _flow.say(kHitAnyKey);
    _flow.ask(Question::kStart, [this](uint32_t) {
        _flow.silence();
        _flow.wait(kPickLetter, to(&RoundPlay::beginTurns));
    });
}

// Taking a turn (0x0153, 0x020c).

void RoundPlay::late() {
    _flow.sound(TuneId::kTurnLost);
    _flow.say(kTimeExpired);
    _flow.pauseTwice(to(&RoundPlay::loseTurn));
}

void RoundPlay::beginTurns() {
    _screen.drawScores(_round->players());
    takeTurn();
}

void RoundPlay::takeTurn() {
    _screen.drawTurn(_round->players(), _round->current());
    if (!_round->canSpin() && !_round->canBuyVowel())
        return solve();
    const TwoLines &moves = !_round->canSpin() ? kVowelOrSolve : _round->canBuyVowel() ? kAllMoves : kSpinOrSolve;
    _flow.say(moves.first, moves.second);
    if (computers()) {
        _screen.clearClock();
        _flow.wait(kThink, to(&RoundPlay::chooseMove));
    } else {
        _flow.ask(
            Question::kMove, kSeconds, [this](uint32_t key) { takeMove(key); }, to(&RoundPlay::late),
            &_chance.waitedMs);
    }
}

void RoundPlay::takeMove(uint32_t key) {
    // Any key does, one that chooses nothing too (0x01b1).
    _chance.seedFromWait();
    if (key == kF1 && _round->canSpin())
        spin();
    else if (key == kF3 && _round->canBuyVowel())
        buyVowel();
    else if (key == kF5)
        solve();
}

void RoundPlay::chooseMove() {
    switch (_computer.choose(*_round)) {
    case ComputerPlayer::Move::kSpin:
        return spin();
    case ComputerPlayer::Move::kVowel:
        return buyVowel();
    case ComputerPlayer::Move::kSolve:
        return solve();
    }
}

// Spinning (0x02eb).

void RoundPlay::spin() {
    _screen.clearClock();
    _flow.wait(computers() ? kThink : 0, to(&RoundPlay::spinWheel));
}

void RoundPlay::spinWheel() {
    _screen.mark(Choice::kSpin);
    _flow.play(_screen.spin(_number, _chance.between(0, kSpinStarts - 1)), to(&RoundPlay::land));
}

void RoundPlay::land() {
    const int wedge = _program.wheels[size_t(_number)][size_t(wedgeAt(_screen.wheel()))];
    switch (wedge) {
    case kBankrupt:
        _round->goBankrupt();
        _flow.say(kWentBankrupt);
        _flow.sound(TuneId::kTurnLost);
        return _flow.pauseTwice(to(&RoundPlay::loseBankrupt));
    case kLoseATurn:
        _flow.say(kLostTurn);
        _flow.sound(TuneId::kTurnLost);
        return _flow.pause(to(&RoundPlay::loseTurn));
    case kFreeSpin:
        _flow.say(kWonFreeSpin.first, kWonFreeSpin.second);
        _round->winFreeSpin();
        _screen.drawFreeSpins(_round->players(), _round->current());
        _flow.sound(TuneId::kDing);
        return _flow.pause(to(&RoundPlay::takeTurn));
    default:
        _sum = wedge;
        return askConsonant();
    }
}

void RoundPlay::loseBankrupt() {
    _screen.drawScore(_round->players(), _round->current());
    loseTurn();
}

// Letters (0x0878, 0x0363, 0x1500).

void RoundPlay::askConsonant() {
    _flow.say(kEnterLetter);
    if (!computers())
        return _flow.ask(
            Question::kConsonant, kSeconds, [this](uint32_t key) { takeConsonant(key); }, to(&RoundPlay::late));
    _letter = _computer.consonant(*_round);
    _flow.wait(_computer.careless() ? 0 : kPickLetter, to(&RoundPlay::callLetter));
}

void RoundPlay::takeConsonant(uint32_t key) {
    const char letter = letterOf(key);
    if (isVowel(letter)) {
        _screen.clearClock();
        _flow.say(kMustBuyVowels.first, kMustBuyVowels.second);
        _flow.sound(TuneId::kTurnLost);
        _flow.pauseTwice(to(&RoundPlay::loseTurn));
    } else if (letter) {
        _letter = letter;
        callLetter();
    }
}

void RoundPlay::buyVowel() {
    _flow.silence();
    _screen.clearClock();
    _flow.wait(computers() ? kThink : 0, to(&RoundPlay::takeVowel));
}

void RoundPlay::takeVowel() {
    _screen.mark(Choice::kVowel);
    _flow.wait(32, to(&RoundPlay::askVowel));
}

void RoundPlay::askVowel() {
    _round->payForVowel();
    _screen.drawScore(_round->players(), _round->current());
    _flow.say(kEnterVowel);
    if (!computers())
        return _flow.ask(
            Question::kVowel, kSeconds,
            [this](uint32_t key) {
                if (isVowel(letterOf(key))) {
                    _letter = letterOf(key);
                    callLetter();
                }
            },
            to(&RoundPlay::late));
    _letter = _computer.vowel(*_round);
    _flow.wait(kPickLetter, to(&RoundPlay::callLetter));
}

void RoundPlay::callLetter() {
    _screen.clearClock();
    _screen.answerQuestion(_letter, isVowel(_letter));
    if (!_round->isUncalled(_letter))
        return _flow.wait(32, to(&RoundPlay::sayAlreadyCalled));
    _found = _round->call(_letter);
    _screen.eraseFromAlphabet(_letter);
    _flow.play(_screen.reveal(_round->rows(), std::string(1, _letter), Reveal::kCalled), to(&RoundPlay::letterShown));
}

void RoundPlay::sayAlreadyCalled() {
    _flow.say(kAlreadyUsed.first, kAlreadyUsed.second);
    _flow.sound(TuneId::kTurnLost);
    _flow.pauseTwice(to(&RoundPlay::loseTurn));
}

void RoundPlay::letterShown() {
    if (!_found) {
        _screen.say(_program.text(kNoneThere, {std::string(1, _letter)}));
        _flow.sound(TuneId::kTurnLost);
        return _flow.pauseTwice(to(&RoundPlay::loseTurn));
    }
    if (isVowel(_letter))
        return takeTurn();
    _round->earn(_sum, _found);
    _screen.drawScore(_round->players(), _round->current());
    if (_round->canSpin() || !_round->vowelsLeft())
        return takeTurn();
    _flow.say(kOnlyVowels);
    constexpr int kDings = 5;
    _flow.play(Steps(kDings, {[] {}, 16, TuneId::kDing}), to(&RoundPlay::takeTurn));
    _flow.setCounted(kDings * 16);
}

// Solving (0x0589).

void RoundPlay::solve() {
    _flow.silence();
    _screen.clearClock();
    if (computers())
        _flow.wait(kBeforeAnswer, to(&RoundPlay::showAnswer));
    else
        showAnswer();
}

void RoundPlay::showAnswer() {
    _screen.mark(Choice::kSolve);
    _solving.begin(*_round, computers(), false, [this](Solving::Outcome outcome) { judge(outcome); });
}

void RoundPlay::judge(Solving::Outcome outcome) {
    switch (outcome) {
    case Solving::Outcome::kRight:
        return win();
    case Solving::Outcome::kWrong:
        return _flow.pauseTwice(to(&RoundPlay::loseWrong));
    case Solving::Outcome::kLate:
        return loseTurn();
    }
}

// One that was wrong has a pause more than one that was late.
void RoundPlay::loseWrong() {
    _screen.drawScores(_round->players());
    _flow.pause(to(&RoundPlay::loseTurn));
}

// 0x31e0
void RoundPlay::win() {
    _flow.sound(TuneId::kSolved);
    _flow.say(kApplause);
    _round->solve();
    _flow.lookAtKeys(to(&RoundPlay::showScores));
}

void RoundPlay::showScores() {
    _screen.drawScores(_round->players());
    _screen.markTotal(_round->current());
    if (_round->hidden())
        _flow.play(_screen.reveal(_round->rows(), _round->uncalled(), Reveal::kRest), to(&RoundPlay::showWin));
    else
        _flow.play({{[] {}, 320}}, to(&RoundPlay::showWin), Typed::kKept);
}

void RoundPlay::showWin() {
    _flow.silence();
    _flow.say(kStandBy);
    // The computer's typing ends with a wait of its own (0x0865).
    _flow.waitSince(computers() ? 300 : 0, _done);
}

// Losing the turn (0x00cc, 0x33b8).

void RoundPlay::loseTurn() {
    if (!_round->player().freeSpins)
        return passTurn();
    _flow.say(kUseFreeSpin.first, kUseFreeSpin.second);
    if (!computers())
        return _flow.ask(Question::kFreeSpin, [this](uint32_t key) {
            _yes = letterOf(key) == 'Y';
            if (_yes || letterOf(key) == 'N')
                answerFreeSpin();
        });
    _yes = _computer.usesFreeSpin();
    _flow.pause(to(&RoundPlay::answerFreeSpin));
}

void RoundPlay::answerFreeSpin() {
    _screen.mark(_yes ? Choice::kYes : Choice::kNo);
    _flow.pause(_yes ? to(&RoundPlay::useFreeSpin) : to(&RoundPlay::passTurn));
}

void RoundPlay::useFreeSpin() {
    _round->useFreeSpin();
    _screen.drawFreeSpins(_round->players(), _round->current());
    takeTurn();
}

void RoundPlay::passTurn() {
    _round->passTurn();
    takeTurn();
}

} // namespace reluva::wof
