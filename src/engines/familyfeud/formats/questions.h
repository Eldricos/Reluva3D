// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Family Feud's questions (docs/engines/familyfeud/formats/ff.md).

namespace reluva::familyfeud {

constexpr int kRoundFiles = 46;     // qs1.ff to qs46.ff
constexpr int kFastMoneyFiles = 30; // fq1.ff to fq30.ff
constexpr int kSetsPerFile = 2;
constexpr int kQuestionsPerSet = 5;
constexpr int kMaxAnswers = 15;   // the game's room for a question's
constexpr int kOpeners = 6;       // ways a question can open (Program::openers)
constexpr int kQuestionRoom = 79; // characters of a question the game keeps, its opener's among them
constexpr int kAnswerRoom = 59;   // and of an answer

/** One answer on the board. */
struct Answer {
    std::string pattern; // what a player may type for it, as the matcher takes it: not just a word
    int points = 0;
};

/** A question as its file has it. */
struct Question {
    int opener = 0;   // which of Program::openers comes before the text
    std::string text; // the rest of it
    std::vector<Answer> answers;
};

/** The questions asked in one game's rounds, or in one Fast Money. */
using QuestionSet = std::array<Question, kQuestionsPerSet>;

/** A question file. */
struct QuestionFile {
    std::array<QuestionSet, kSetsPerFile> sets;
    size_t unread = 0; // bytes after the last set, which the game never looks at
};

/** Reads a .ff file of questions; fails, saying where, if a set in it isn't whole. */
Error readQuestions(std::span<const uint8_t> file, QuestionFile &out);

/** A question file's name: qs1.ff for the rounds, fq1.ff for Fast Money. `number` is from 1. */
std::string questionFileName(bool fastMoney, int number);

} // namespace reluva::familyfeud
