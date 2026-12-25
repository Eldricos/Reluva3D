// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/round_play.h"

#include "common/events.h"

#include <algorithm>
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
constexpr TwoLines kEnterAnswer = {0x5b0, 0x5a2};
constexpr TwoLines kMustBuyVowels = {0x5f2, 0x5d6};
constexpr size_t kWentBankrupt = 0x607;
constexpr size_t kLostTurn = 0x621;
constexpr TwoLines kWonFreeSpin = {0x657, 0x63c};
constexpr size_t kTimeExpired = 0x910;
constexpr size_t kApplause = 0x968;
constexpr size_t kStandBy = 0x982;
constexpr size_t kNotCorrect = 0x998;
constexpr TwoLines kUseFreeSpin = {0x9cb, 0x9b4};
constexpr TwoLines kAlreadyUsed = {0xbb8, 0xba4};
constexpr size_t kOnlyVowels = 0xbc6;
constexpr size_t kNoneThere = 0xbdc;

constexpr int kTicksASecond = 64;
constexpr int kMoveSeconds = 10;
constexpr int kAnswerSeconds = 30;

// Waits, in ticks.
constexpr int kPause = 100;     // after what's said (0x1cc3)
constexpr int kThink = 16;      // the computer's, before it does something
constexpr int kPickLetter = 64; // and before a letter
constexpr int kBeforeAnswer = 128;
constexpr int kBetweenLetters = 50;

} // namespace

RoundPlay::RoundPlay(Screen &screen, const Program &program, Chance &chance, Sounds sounds)
    : _screen(screen), _program(program), _chance(chance), _sounds(std::move(sounds)), _computer(program, chance),
      _steps(_sounds.play) {
}

void RoundPlay::start(const Puzzle &puzzle, int number, Players &players, uint64_t nowMs) {
    _number = number;
    _over = false;
    _startMs = _lastMs = nowMs;
    _now = 0;
    _steps.stop();
    _round.emplace(puzzle.rows, players, number);
    _screen.drawBoard(puzzle.rows, _program.categories[size_t(puzzle.category)], number, _chance.seed);
    _screen.drawAlphabet();
    _screen.drawChecks();
    _screen.introduceWheel(number);
    say(kHitAnyKey);
    ask(Question::kStart);
}

// What drives it.

void RoundPlay::update(uint64_t nowMs) {
    if (!_round)
        return;
    if (_question == Question::kMove)
        _chance.waitedMs += nowMs - _lastMs;
    _lastMs = nowMs;
    const uint64_t now = msToTicks(nowMs - _startMs);
    while (advance(now)) {}
}

// Goes on to the next thing that's due by tick `now`. False if nothing is.
bool RoundPlay::advance(uint64_t now) {
    if (_over)
        return false;
    if (_question == Question::kNone) {
        _steps.update(now);
        if (_steps.playing())
            return false;
        // From when the last was over, however late it's looked at.
        _now = _steps.end();
        (this->*_next)();
        return true;
    }
    const uint64_t due = _asked + uint64_t(_seconds - _left + 1) * kTicksASecond;
    if (!_seconds || now < due)
        return false;
    _now = due;
    _screen.setClock(--_left);
    _sounds.play(TuneId::kTick);
    if (!_left)
        timeUp();
    return true;
}

void RoundPlay::play(Steps steps, Next next) {
    _question = Question::kNone;
    for (const Step &step : steps)
        if (step.ticks)
            _counted = step.ticks;
    _steps.start(std::move(steps), _now);
    _next = next;
}

void RoundPlay::wait(int ticks, Next next) {
    play({{[] {}, ticks}}, next);
}

void RoundPlay::pause(Next next) {
    wait(kPause, next);
}

// After most of what costs the turn. The game's count starts again halfway.
void RoundPlay::pauseTwice(Next next) {
    play({{[] {}, kPause}, {[] {}, kPause}}, next);
}

// Until so many ticks since the game last began to count, which an earlier wait may have done.
void RoundPlay::waitSince(int ticks, Next next) {
    const int counted = std::max(ticks, _counted);
    wait(counted - _counted, next);
    _counted = counted;
}

void RoundPlay::ask(Question question, int seconds) {
    _question = question;
    _asked = _now;
    _seconds = _left = seconds;
    if (seconds)
        _screen.startClock(seconds);
}

void RoundPlay::timeUp() {
    const bool answering = _question == Question::kAnswer;
    _sounds.play(TuneId::kTurnLost);
    say(kTimeExpired);
    pauseTwice(answering ? &RoundPlay::loseAnswer : &RoundPlay::loseTurn);
}

void RoundPlay::handleKey(uint32_t key, uint64_t nowMs) {
    update(nowMs);
    if (_over || _question == Question::kNone)
        return;
    _now = msToTicks(nowMs - _startMs);
    _counted = int(_now - _asked);
    const char letter = key >= 'a' && key <= 'z' ? char(key - 'a' + 'A') : '\0';
    switch (_question) {
    case Question::kNone:
        break;
    case Question::kStart:
        _sounds.stop();
        wait(kPickLetter, &RoundPlay::beginTurns);
        break;
    case Question::kMove:
        // Any key does, one that chooses nothing too (0x01b1).
        _chance.seedFromWait();
        if (key == key::kF1 && _round->canSpin())
            spin();
        else if (key == key::kF1 + 2 && _round->canBuyVowel())
            buyVowel();
        else if (key == key::kF1 + 4)
            solve();
        break;
    case Question::kConsonant:
        if (isVowel(letter)) {
            _screen.clearClock();
            say(kMustBuyVowels.first, kMustBuyVowels.second);
            _sounds.play(TuneId::kTurnLost);
            pauseTwice(&RoundPlay::loseTurn);
        } else if (letter) {
            _letter = letter;
            callLetter();
        }
        break;
    case Question::kVowel:
        if (isVowel(letter)) {
            _letter = letter;
            callLetter();
        }
        break;
    case Question::kAnswer:
        typeAnswer(key);
        break;
    case Question::kFreeSpin:
        if (letter == 'Y' || letter == 'N') {
            _yes = letter == 'Y';
            answerFreeSpin();
        }
        break;
    }
    update(nowMs);
}

// Taking a turn (0x0153, 0x020c).

void RoundPlay::beginTurns() {
    _screen.drawScores(_round->players());
    takeTurn();
}

void RoundPlay::takeTurn() {
    _screen.drawTurn(_round->players(), _round->current());
    if (!_round->canSpin() && !_round->canBuyVowel())
        return solve();
    const TwoLines &moves = !_round->canSpin() ? kVowelOrSolve : _round->canBuyVowel() ? kAllMoves : kSpinOrSolve;
    say(moves.first, moves.second);
    if (computers()) {
        _screen.clearClock();
        wait(kThink, &RoundPlay::chooseMove);
    } else {
        ask(Question::kMove, kMoveSeconds);
    }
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
    wait(computers() ? kThink : 0, &RoundPlay::spinWheel);
}

void RoundPlay::spinWheel() {
    _screen.mark(Choice::kSpin);
    play(_screen.spin(_number, _chance.between(0, kSpinStarts - 1)), &RoundPlay::land);
}

void RoundPlay::land() {
    const int wedge = _program.wheels[size_t(_number)][size_t(wedgeAt(_screen.wheel()))];
    switch (wedge) {
    case kBankrupt:
        _round->goBankrupt();
        say(kWentBankrupt);
        _sounds.play(TuneId::kTurnLost);
        return pauseTwice(&RoundPlay::loseBankrupt);
    case kLoseATurn:
        say(kLostTurn);
        _sounds.play(TuneId::kTurnLost);
        return pause(&RoundPlay::loseTurn);
    case kFreeSpin:
        say(kWonFreeSpin.first, kWonFreeSpin.second);
        _round->winFreeSpin();
        _screen.drawFreeSpins(_round->players(), _round->current());
        _sounds.play(TuneId::kDing);
        return pause(&RoundPlay::takeTurn);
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
    say(kEnterLetter);
    if (!computers())
        return ask(Question::kConsonant, kMoveSeconds);
    _letter = _computer.consonant(*_round);
    wait(_computer.careless() ? 0 : kPickLetter, &RoundPlay::callLetter);
}

void RoundPlay::buyVowel() {
    _sounds.stop();
    _screen.clearClock();
    wait(computers() ? kThink : 0, &RoundPlay::takeVowel);
}

void RoundPlay::takeVowel() {
    _screen.mark(Choice::kVowel);
    wait(32, &RoundPlay::askVowel);
}

void RoundPlay::askVowel() {
    _round->payForVowel();
    _screen.drawScore(_round->players(), _round->current());
    say(kEnterVowel);
    if (!computers())
        return ask(Question::kVowel, kMoveSeconds);
    _letter = _computer.vowel(*_round);
    wait(kPickLetter, &RoundPlay::callLetter);
}

void RoundPlay::callLetter() {
    _screen.clearClock();
    _screen.answerQuestion(_letter, isVowel(_letter));
    if (!_round->isUncalled(_letter))
        return wait(32, &RoundPlay::sayAlreadyCalled);
    _found = _round->call(_letter);
    _screen.eraseFromAlphabet(_letter);
    play(_screen.reveal(_round->rows(), std::string(1, _letter), Reveal::kCalled), &RoundPlay::letterShown);
}

void RoundPlay::sayAlreadyCalled() {
    say(kAlreadyUsed.first, kAlreadyUsed.second);
    _sounds.play(TuneId::kTurnLost);
    pauseTwice(&RoundPlay::loseTurn);
}

void RoundPlay::letterShown() {
    if (!_found) {
        std::string text = _program.text(kNoneThere);
        if (const size_t at = text.find("%c"); at != std::string::npos)
            text.replace(at, 2, 1, _letter);
        _screen.say(text);
        _sounds.play(TuneId::kTurnLost);
        return pauseTwice(&RoundPlay::loseTurn);
    }
    if (isVowel(_letter))
        return takeTurn();
    _round->earn(_sum, _found);
    _screen.drawScore(_round->players(), _round->current());
    if (_round->canSpin() || !_round->vowelsLeft())
        return takeTurn();
    say(kOnlyVowels);
    constexpr int kDings = 5;
    play(Steps(kDings, {[] {}, 16, TuneId::kDing}), &RoundPlay::takeTurn);
    _counted = kDings * 16;
}

// Solving (0x0589, 0x0777).

void RoundPlay::solve() {
    _sounds.stop();
    _screen.clearClock();
    if (computers())
        wait(kBeforeAnswer, &RoundPlay::showAnswer);
    else
        showAnswer();
}

void RoundPlay::showAnswer() {
    _screen.mark(Choice::kSolve);
    _answer.emplace(*_round);
    if (_answer->gaps().empty())
        return waitSince(32, &RoundPlay::win);
    _screen.drawAnswer(_round->rows(), [this](int column, int row) { return _round->isShown(column, row); });
    waitSince(kBeforeAnswer, &RoundPlay::askAnswer);
}

void RoundPlay::askAnswer() {
    say(kEnterAnswer.first, kEnterAnswer.second);
    if (!computers()) {
        _screen.drawCursor(_answer->next().column, _answer->next().row);
        return ask(Question::kAnswer, kAnswerSeconds);
    }
    _sounds.stop();
    Steps steps = {{[] {}, 64}};
    for (size_t i = 0; i < _answer->gaps().size(); ++i) {
        steps.push_back({[] {}, kBetweenLetters});
        steps.push_back({[this, gap = _answer->gaps()[i], letter = _answer->letters()[i]] {
            _screen.drawTyped(gap.column, gap.row, letter);
        }});
    }
    play(std::move(steps), &RoundPlay::win);
}

void RoundPlay::typeAnswer(uint32_t key) {
    if (key >= 'a' && key <= 'z' && !_answer->full()) {
        const Answer::Gap gap = _answer->next();
        const char letter = char(key - 'a' + 'A');
        _answer->type(letter);
        _screen.drawTyped(gap.column, gap.row, letter);
        if (!_answer->full())
            _screen.drawCursor(_answer->next().column, _answer->next().row);
    } else if ((key == key::kBackspace || key == key::kLeft || key == key::kDelete) && !_answer->empty()) {
        if (!_answer->full())
            _screen.eraseCursor(_answer->next().column, _answer->next().row);
        _answer->takeBack();
        _screen.drawGap(_answer->next().column, _answer->next().row);
        _screen.drawCursor(_answer->next().column, _answer->next().row);
    } else if (key == key::kReturn || key == key::kKpEnter) {
        judge();
    }
}

void RoundPlay::judge() {
    if (_answer->right()) {
        // Within the first second there's a wait before it's told (0x0754).
        if (_left == _seconds)
            return waitSince(32, &RoundPlay::win);
        return win();
    }
    say(kNotCorrect);
    _sounds.play(TuneId::kTurnLost);
    pauseTwice(&RoundPlay::loseAnswer);
}

// The scores come back over the answer; one that was wrong has a pause more than one that was late.
void RoundPlay::loseAnswer() {
    _screen.drawScores(_round->players());
    if (_left)
        pause(&RoundPlay::loseTurn);
    else
        loseTurn();
}

void RoundPlay::win() {
    _sounds.play(TuneId::kSolved);
    say(kApplause);
    _round->solve();
    _screen.drawScores(_round->players());
    _screen.markTotal(_round->current());
    if (_round->hidden())
        play(_screen.reveal(_round->rows(), _round->uncalled(), Reveal::kRest), &RoundPlay::showWin);
    else
        wait(320, &RoundPlay::showWin);
}

void RoundPlay::showWin() {
    _sounds.stop();
    say(kStandBy);
    // The computer's typing ends with a wait of its own (0x0865).
    if (computers())
        waitSince(300, &RoundPlay::finish);
    else
        finish();
}

void RoundPlay::finish() {
    _over = true;
}

// Losing the turn (0x00cc, 0x33b8).

void RoundPlay::loseTurn() {
    if (!_round->player().freeSpins)
        return passTurn();
    say(kUseFreeSpin.first, kUseFreeSpin.second);
    if (!computers())
        return ask(Question::kFreeSpin);
    _yes = _computer.usesFreeSpin();
    pause(&RoundPlay::answerFreeSpin);
}

void RoundPlay::answerFreeSpin() {
    _screen.mark(_yes ? Choice::kYes : Choice::kNo);
    pause(_yes ? &RoundPlay::useFreeSpin : &RoundPlay::passTurn);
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
