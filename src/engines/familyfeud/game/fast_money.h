// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/formats/questions.h"
#include "engines/familyfeud/game/matcher.h"
#include "engines/familyfeud/game/random.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace reluva::familyfeud {

constexpr int kFastMoneySeconds = 15;      // for each question
constexpr int32_t kFastMoneyGoal = 200;    // the points that win the prize
constexpr int32_t kFastMoneyPrize = 10000; // dollars

/**
 * The last round: two members of a family answer the same five questions,
 * the second after the first's answers have been shown
 * (docs/engines/familyfeud/systems/fast-money.md).
 */
class FastMoney {
public:
    /** Draws who plays. `matcher` has to outlive it. */
    FastMoney(const QuestionSet &questions, const Matcher &matcher, Random &random);

    /** What it waits for: answer(), or reveal(). */
    enum class Stage { kAnswer, kReveal, kOver };
    ///@{
    Stage stage() const { return _stage; }
    /** 0 for the first of the two, then 1. */
    int player() const { return _player; }
    /** The question asked, or whose answer is shown next, from 0. */
    size_t question() const { return _question; }
    const Question &asked() const { return _questions[_question]; }
    ///@}
    /** Which member of the family one of the two is, from 0. */
    int member(int player) const { return _members[size_t(player)]; }

    /**
     * The answer to question(), finished; dropped if the time ran out.
     * False if the first player gave it already, and it's to be given again.
     */
    bool answer(TypedLine line);

    /** An answer as it's shown, and what it scores. */
    struct Shown {
        std::string text;
        int points = 0;
    };
    /** Shows and scores the answer to question(). */
    Shown reveal();

    /** The two's points together, so far. */
    int32_t points() const { return _points; }
    bool won() const { return _points >= kFastMoneyGoal; }

private:
    void goOn();
    std::optional<size_t> find(TypedLine &line) const;

    struct Given {
        TypedLine line;
        std::optional<size_t> answer; // which one it counted as when it was shown
    };

    QuestionSet _questions;
    const Matcher &_matcher;
    std::array<int, 2> _members{};
    std::array<std::array<Given, kQuestionsPerSet>, 2> _given; // by player
    Stage _stage = Stage::kAnswer;
    int _player = 0;
    size_t _question = 0;
    int32_t _points = 0;
};

} // namespace reluva::familyfeud
