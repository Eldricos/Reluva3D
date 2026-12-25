// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Which questions are asked, and the random numbers that decide it
// (docs/engines/familyfeud/systems/questions.md).

#include "engines/familyfeud/game/question_choice.h"
#include "tests/engines/familyfeud/chance.h"
#include "tests/support/test.h"

#include <set>
#include <string>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

/** Files whose questions say where they are: "qs3.ff 1 4" is the second set's last. Those `missing` can't be read. */
QuestionSource sourceWithout(const std::set<std::string> &missing) {
    return [missing](bool fastMoney, int number, QuestionFile &out) {
        const std::string name = questionFileName(fastMoney, number);
        if (missing.contains(name))
            return Error::fail(name + " is missing");
        for (size_t i = 0; i < 10; ++i)
            out.sets[i / 5][i % 5].text = name + " " + std::to_string(i / 5) + " " + std::to_string(i % 5);
        return Error::success();
    };
}

/** The first question asked when file `drawn` is drawn, and whether the fifth takes its place. */
std::string firstAsked(QuestionFlags &flags, bool fastMoney, int drawn, bool fifth = false,
                       const std::set<std::string> &missing = {}) {
    test::Chance chance;
    chance.next({{drawn, fastMoney ? kFastMoneyFiles : kRoundFiles}});
    if (!fastMoney)
        chance.next({{fifth ? 1 : 2, 3}});
    QuestionSet set;
    const Error err = drawQuestions(sourceWithout(missing), fastMoney, chance.random, flags, set);
    CHECK(!err && chance.spent());
    CHECK(set[4].text.ends_with(" 4") && set[1].text.ends_with(" 1"));
    return set[0].text;
}

void testRandom(const std::filesystem::path & /*tmp*/) {
    Random random([] { return uint16_t(0x9ABC); });
    // 0x9ABC * 0xE5D + 3 is 0x...894F in 16 bits, of which 15 count.
    const int first = ((0x9ABC * 0xE5D + 3) & 0xFFFF);
    CHECK(random.byClock(1000) == (first & 0x7FFF) % 1000);
    CHECK(random.next(7) == (((first * 0xE5D + 3) & 0x7FFF) % 7));
    CHECK(random.byClock(1000) == (first & 0x7FFF) % 1000);
}

void testDrawing(const std::filesystem::path & /*tmp*/) {
    QuestionFlags flags;
    // The one after the file drawn, and round from the last to the first.
    CHECK(firstAsked(flags, false, 6) == "qs8.ff 0 0" && flags.rounds[7][0] == 1 && flags.rounds[7][1] == 0);
    CHECK(firstAsked(flags, false, 6) == "qs8.ff 1 0" && flags.rounds[7][1] == 1);
    CHECK(firstAsked(flags, false, 6) == "qs9.ff 0 0");
    CHECK(firstAsked(flags, false, 45, true) == "qs1.ff 0 4");
    CHECK(firstAsked(flags, true, 29) == "fq1.ff 0 0" && flags.fastMoney[0][0] == 1 && flags.rounds[0][1] == 0);
}

void testUsedUp(const std::filesystem::path & /*tmp*/) {
    QuestionFlags flags;
    for (auto &sets : flags.fastMoney)
        sets = {1, 1};
    flags.fastMoney[4][1] = 0;
    // The one drawn comes last, and still counts.
    CHECK(firstAsked(flags, true, 4) == "fq5.ff 1 0" && flags.fastMoney[4][1] == 1);
    CHECK(firstAsked(flags, true, 4) == "fq5.ff 0 0");
    int asked = 0;
    for (size_t i = 0; i < size_t(kFastMoneyFiles); ++i)
        asked += flags.fastMoney[i][0] + flags.fastMoney[i][1];
    CHECK(asked == 1 && flags.fastMoney[4][0] == 1);
}

void testMissing(const std::filesystem::path & /*tmp*/) {
    QuestionFlags flags;
    flags.rounds[45][0] = 1;
    // The next there is has its place, and the mark stays on the one that's missing.
    CHECK(firstAsked(flags, false, 44, false, {"qs46.ff", "qs1.ff"}) == "qs2.ff 1 0");
    CHECK(flags.rounds[45][1] == 1 && flags.rounds[1][1] == 0);

    std::set<std::string> all;
    for (int i = 1; i <= kFastMoneyFiles; ++i)
        all.insert(questionFileName(true, i));
    test::Chance chance;
    chance.next({{0, kFastMoneyFiles}});
    QuestionSet set;
    CHECK(drawQuestions(sourceWithout(all), true, chance.random, flags, set).message == "fq2.ff is missing");
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.question_choice", {{"random numbers", testRandom},
                                                                    {"drawing", testDrawing},
                                                                    {"used up", testUsedUp},
                                                                    {"missing", testMissing}});
