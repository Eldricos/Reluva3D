// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/formats/questions.h"

namespace reluva::familyfeud {

namespace {

constexpr int kEnd = -1;
constexpr int kShift = 33; // added to every character and number

/** The file's characters as DOS gives them to a program that opened it as text. */
class TextBytes {
public:
    explicit TextBytes(std::span<const uint8_t> file) : _file(file) {}

    /** The next one, or kEnd. */
    int next() {
        while (_at < _file.size() && _file[_at] == '\r')
            ++_at;
        return _at < _file.size() ? _file[_at++] : kEnd;
    }
    /** The next one as a number: under 0 at the end, or for a line's end. */
    int number() { return next() - kShift; }
    /** The rest of the line, cut to the `room` characters the game keeps (0x4352). */
    std::string line(size_t room) {
        std::string text;
        for (int c = next(); c != kEnd && c != '\n'; c = next())
            if (text.size() < room)
                text += char(c - kShift);
        return text;
    }
    size_t left() const { return _file.size() - _at; }

private:
    std::span<const uint8_t> _file;
    size_t _at = 0;
};

// Says what's wrong with it, or nothing (0x30d1).
std::string readQuestion(TextBytes &bytes, Question &question) {
    question.text = bytes.line(kQuestionRoom);
    if (question.text.empty())
        return "is missing";
    question.opener = bytes.number();
    if (question.opener < 0 || question.opener >= kOpeners)
        return "opens in a way the game hasn't";
    const int answers = bytes.number();
    if (answers < 1 || answers > kMaxAnswers)
        return "has " + std::string(answers < 1 ? "no" : "too many") + " answers";
    for (int i = 0; i < answers; ++i) {
        Answer answer;
        answer.points = bytes.number();
        answer.pattern = bytes.line(kAnswerRoom);
        if (answer.points < 0 || answer.pattern.empty())
            return "is cut short";
        question.answers.push_back(std::move(answer));
    }
    return {};
}

} // namespace

Error readQuestions(std::span<const uint8_t> file, QuestionFile &out) {
    out = {};
    TextBytes bytes(file);
    int number = 0;
    for (QuestionSet &set : out.sets)
        for (Question &question : set) {
            ++number;
            if (const std::string wrong = readQuestion(bytes, question); !wrong.empty())
                return Error::fail("question " + std::to_string(number) + " of 10 " + wrong);
        }
    out.unread = bytes.left();
    return Error::success();
}

std::string questionFileName(bool fastMoney, int number) {
    return (fastMoney ? "fq" : "qs") + std::to_string(number) + ".ff";
}

} // namespace reluva::familyfeud
