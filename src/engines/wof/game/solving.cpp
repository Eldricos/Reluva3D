// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/solving.h"

#include "engines/wof/game/keys.h"

#include <cstddef>
#include <utility>

namespace reluva::wof {

namespace {

constexpr size_t kEnterAnswer = 0x5b0;
constexpr size_t kPressReturn = 0x5a2;
constexpr size_t kTimeExpired = 0x910;
constexpr size_t kNotCorrect = 0x998;

constexpr int kSeconds = 30;

// Waits, in ticks.
constexpr int kBeforeAnswer = 128;
constexpr int kBeforeRight = 32;
constexpr int kBeforeTyping = 64; // the computer's
constexpr int kBetweenLetters = 50;

} // namespace

// 0x0589
void Solving::begin(const Letters &letters, bool computer, bool evenIfWhole, Done done) {
    _computer = computer;
    _done = std::move(done);
    _answer.emplace(letters);
    if (evenIfWhole || !_answer->gaps().empty())
        _screen.drawAnswer(letters.rows(), [&](int column, int row) { return letters.isShown(column, row); });
    if (_answer->gaps().empty())
        _flow.waitSince(kBeforeRight, [this] { finish(Outcome::kRight); }, Typed::kKept);
    else
        _flow.waitSince(kBeforeAnswer, [this] { ask(); }, Typed::kKept);
}

void Solving::ask() {
    _flow.say(kEnterAnswer, kPressReturn);
    _flow.lookAtKeys([this] { beginAnswer(); });
}

void Solving::beginAnswer() {
    if (!_computer) {
        _stage.answer = &*_answer;
        _screen.drawCursor(_answer->next().column, _answer->next().row);
        return _flow.ask(
            Question::kAnswer, kSeconds, [this](uint32_t key) { type(key); },
            [this] {
                _flow.sound(TuneId::kTurnLost);
                _flow.say(kTimeExpired);
                _flow.pauseTwice([this] {
                    _screen.drawScores(_players);
                    finish(Outcome::kLate);
                });
            });
    }
    // 0x0777
    _flow.silence();
    Steps steps = {{[] {}, kBeforeTyping}};
    for (size_t i = 0; i < _answer->gaps().size(); ++i) {
        steps.push_back({[] {}, kBetweenLetters});
        steps.push_back({[this, gap = _answer->gaps()[i], letter = _answer->letters()[i]] {
            _screen.drawTyped(gap.column, gap.row, letter);
        }});
    }
    _flow.play(std::move(steps), [this] { finish(Outcome::kRight); }, Typed::kKept);
}

void Solving::type(uint32_t key) {
    const char letter = letterOf(key);
    if (letter && !_answer->full()) {
        const Answer::Gap gap = _answer->next();
        _answer->type(letter);
        _screen.drawTyped(gap.column, gap.row, letter);
        if (!_answer->full())
            _screen.drawCursor(_answer->next().column, _answer->next().row);
    } else if (takesBack(key) && !_answer->empty()) {
        if (!_answer->full())
            _screen.eraseCursor(_answer->next().column, _answer->next().row);
        _answer->takeBack();
        _screen.drawGap(_answer->next().column, _answer->next().row);
        _screen.drawCursor(_answer->next().column, _answer->next().row);
    } else if (isReturn(key)) {
        if (!_answer->right()) {
            _flow.say(kNotCorrect);
            _flow.sound(TuneId::kTurnLost);
            return finish(Outcome::kWrong);
        }
        // Within the first second there's a wait before it's told (0x0754).
        if (_flow.secondsLeft() == kSeconds)
            return _flow.waitSince(kBeforeRight, [this] { finish(Outcome::kRight); }, Typed::kKept);
        finish(Outcome::kRight);
    }
}

void Solving::finish(Outcome outcome) {
    _stage.answer = nullptr;
    // Another answer may be asked for at once.
    const Done done = std::exchange(_done, {});
    done(outcome);
}

} // namespace reluva::wof
