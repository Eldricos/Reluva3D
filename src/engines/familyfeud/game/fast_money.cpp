// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game/fast_money.h"

#include "engines/familyfeud/formats/program.h"

#include <utility>

namespace reluva::familyfeud {

FastMoney::FastMoney(const QuestionSet &questions, const Matcher &matcher, Random &random)
    : _questions(questions), _matcher(matcher) {
    int first = random.byClock(kPeoplePerFamily);
    const int second = random.next(kPeoplePerFamily);
    if (first == second)
        first = (first + 1) % kPeoplePerFamily;
    _members = {first, second};
}

std::optional<size_t> FastMoney::find(TypedLine &line) const {
    return _matcher.find(_questions[_question].answers, line);
}

// (0x273f)
bool FastMoney::answer(TypedLine line) {
    if (_player == 1) {
        const Given &before = _given[0][_question];
        const std::optional<size_t> found = find(line);
        const bool same = (found && found == before.answer) || line.text() == before.line.text();
        if (same && !line.text().empty())
            return false;
    }
    _given[size_t(_player)][_question].line = std::move(line);
    goOn();
    return true;
}

// The original matches an answer again to show it, and by then it may be respelt (0x29c1).
FastMoney::Shown FastMoney::reveal() {
    Given &given = _given[size_t(_player)][_question];
    given.answer = find(given.line);
    const int points = given.answer ? _questions[_question].answers[*given.answer].points : 0;
    _points += points;
    goOn();
    return {given.line.text(), points};
}

void FastMoney::goOn() {
    if (++_question < _questions.size())
        return;
    _question = 0;
    if (_stage == Stage::kAnswer)
        _stage = Stage::kReveal;
    else if (++_player < int(_given.size()))
        _stage = Stage::kAnswer;
    else
        _stage = Stage::kOver;
}

} // namespace reluva::familyfeud
