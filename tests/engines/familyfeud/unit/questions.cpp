// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Question files, .ff (docs/engines/familyfeud/formats/ff.md).

#include "engines/familyfeud/formats/questions.h"
#include "tests/engines/familyfeud/files.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <span>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

void testReading(const std::filesystem::path & /*tmp*/) {
    std::vector<uint8_t> bytes = test::makeQuestions(test::tenQuestions(7));
    QuestionFile file;
    CHECK(!readQuestions(bytes, file) && file.unread == 0);
    for (int i = 0; i < 10; ++i) {
        const Question &q = file.sets[size_t(i / 5)][size_t(i % 5)];
        CHECK(q.opener == i % 6 && q.text == "THING 7 " + std::to_string(i) && q.answers.size() == 3);
        CHECK(q.answers.size() == 3 && q.answers[0].points == 40 + i && q.answers[0].pattern == "FIRST~ONe" &&
              q.answers[1].pattern == "+SECOND" && q.answers[2].points == i);
    }
    // Lines ended with LF alone are the same to the game, and what's after the last set nothing.
    std::erase(bytes, uint8_t('\r'));
    bytes.insert(bytes.end(), {'x', 'y'});
    QuestionFile again;
    CHECK(!readQuestions(bytes, again) && again.unread == 2);
    CHECK(again.sets[1][4].text == file.sets[1][4].text && again.sets[1][4].answers.size() == 3);
}

void testLimits(const std::filesystem::path & /*tmp*/) {
    std::vector<test::MadeUpQuestion> questions = test::tenQuestions(1);
    questions[2].text = std::string(200, 'Q');
    questions[2].answers.assign(kMaxAnswers, {1, std::string(200, 'A')});
    QuestionFile file;
    CHECK(!readQuestions(test::makeQuestions(questions), file));
    CHECK(file.sets[0][2].text == std::string(79, 'Q') && file.sets[0][2].answers.size() == 15);
    CHECK(file.sets[0][2].answers[14].pattern == std::string(59, 'A') && file.sets[0][3].text == "THING 1 3");

    const auto refused = [](const std::vector<test::MadeUpQuestion> &wrong, const std::string &why) {
        QuestionFile out;
        const Error err = readQuestions(test::makeQuestions(wrong), out);
        CHECK(err && err.message == why);
    };
    questions[2].answers.push_back({1, "ONE MORE"});
    refused(questions, "question 3 of 10 has too many answers");
    questions[2].answers.clear();
    refused(questions, "question 3 of 10 has no answers");
    questions[1].opener = kOpeners;
    refused(questions, "question 2 of 10 opens in a way the game hasn't");
    questions.resize(1);
    refused(questions, "question 2 of 10 is missing");
}

void testDamaged(const std::filesystem::path & /*tmp*/) {
    const std::vector<uint8_t> whole = test::makeQuestions(test::tenQuestions(3));
    QuestionFile file;
    // Whole without its last line's end, as the end of the file ends a line too.
    CHECK(!readQuestions(std::span(whole).first(whole.size() - 2), file));
    const size_t lastAnswer = whole.size() - std::string("THIRD\r\n").size();
    for (size_t size = 0; size <= lastAnswer; ++size)
        CHECK(readQuestions(std::span(whole).first(size), file));
    test::eachDamaged(whole, 500, [&](const std::vector<uint8_t> &damaged) { (void)readQuestions(damaged, file); });
}

void testNames(const std::filesystem::path & /*tmp*/) {
    CHECK(questionFileName(false, 46) == "qs46.ff" && questionFileName(true, 1) == "fq1.ff");
}

} // namespace

static const test::Suite
    kSuite("familyfeud.unit.questions",
           {{"reading", testReading}, {"limits", testLimits}, {"damaged", testDamaged}, {"names", testNames}});
