// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Typing an answer, and which one it counts as
// (docs/engines/familyfeud/systems/answers.md).

#include "engines/familyfeud/game/matcher.h"
#include "engines/familyfeud/game/typed_line.h"
#include "tests/support/test.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

TypedLine typed(const std::string &keys, size_t most = kAnswerLength) {
    TypedLine line(most);
    for (const char key : keys)
        if (key == '\b')
            line.takeBack();
        else
            line.type(key);
    line.finish();
    return line;
}

/** The place of the answer it counts as, or -1; and how it's left spelt, if that's asked. */
int countsAs(const std::vector<std::string> &patterns, const std::string &keys, std::string *left = nullptr) {
    static const Matcher kMatcher({"QQKW", "XXYY"}, {"VB"});
    std::vector<Answer> answers;
    for (const std::string &pattern : patterns)
        answers.push_back({pattern, 1});
    TypedLine line = typed(keys);
    const auto found = kMatcher.find(answers, line);
    if (left)
        *left = line.text();
    return found ? int(*found) : -1;
}

void testTyping(const std::filesystem::path & /*tmp*/) {
    CHECK(typed("a Red-hot 9").text() == "A RED-HOT 9");
    CHECK(typed("\b\bCAT\b\bOW").text() == "COW");
    CHECK(typed("   TWO    WORDS  ").text() == "TWO WORDS");
    CHECK(typed("").text().empty() && typed("  ").text().empty());
    CHECK(typed(std::string(50, 'A')).text() == std::string(34, 'A'));
    CHECK(typed(std::string(50, 'A'), kFastMoneyLength).text().size() == 17);
    TypedLine line = typed("SLOW");
    line.drop();
    CHECK(line.text().empty() && line.kept().substr(1, 3) == "LOW");
    CHECK(typed("PLANT\b\b").kept().substr(0, 6) == std::string("PLA\0T\0", 6));
}

void testPatterns(const std::filesystem::path & /*tmp*/) {
    // Any word may start it, and anything may follow.
    CHECK(countsAs({"MOON", "CAR"}, "MY CARPET") == 1);
    CHECK(countsAs({"CAR"}, "SCAR") == -1 && countsAs({"CAR"}, "") == -1);
    // The first on the board, if more would fit.
    CHECK(countsAs({"HOT", "HOT DOG"}, "HOT DOG") == 0);
    // Not after a space at its start: the end has to be there too.
    CHECK(countsAs({" CAR"}, "MY CAR") == 0 && countsAs({" CAR"}, "CARPET") == -1);
    // A small letter is any, or none at the end.
    CHECK(countsAs({"BaT"}, "BUT") == 0 && countsAs({"BOATs"}, "BOAT") == 0 && countsAs({"BaT"}, "BA") == -1);
    CHECK(countsAs({"SOFA~COUCH"}, "A COUCH") == 0 && countsAs({"SOFA~COUCH"}, "CHAIR") == -1);
    // What's after a + is enough, and so is all of it.
    CHECK(countsAs({"ICE +CREAM"}, "CREAM") == 0 && countsAs({"ICE +CREAM"}, "ICE CREAM") == 0);
    CHECK(countsAs({"BEACH", "PARK"}, "GO TO PARK") == 1);
}

void testRespelling(const std::filesystem::path & /*tmp*/) {
    std::string left;
    CHECK(countsAs({"KWIK"}, "QQIK", &left) == 0 && left == "KWIK");
    CHECK(countsAs({"BOB"}, "VOV", &left) == 0 && left == "BOB");
    CHECK(countsAs({"LETTER"}, "LETER") == 0 && countsAs({"LETER"}, "LLETTER", &left) == 0 && left == "LETER");
    // Three alike become two, which isn't enough.
    CHECK(countsAs({"MOP"}, "MOOP") == 0 && countsAs({"MOP"}, "MOOOP") == -1);
    CHECK(countsAs({"TRAIN"}, "TARIN", &left) == 0 && left == "TRAIN");
    // The last letter may be one too many.
    CHECK(countsAs({" DOGS", "TREE"}, "TREES") == 1);
    CHECK(countsAs({"TEA-POT", "CUP"}, "TEAPOT") == 0);
    CHECK(countsAs({"TEAPOT", "CUP"}, "T.E.A POT", &left) == 0 && left == "T.E.A POT");
    CHECK(countsAs({"TRAIN", "CUP"}, "NOTHING", &left) == -1 && left == "NOTHING");
    // Tries come before answers: the second fits at an earlier one.
    CHECK(countsAs({"MOPED", "BOPED"}, "VOPED") == 1);
    CHECK(countsAs({"ORAL", "KWORAL"}, "QQROAL") == -1 && countsAs({"KWROAL~X", "ROAL"}, "ROAL") == 1);
}

// Kept because they decide which answers count.
void testOddities(const std::filesystem::path & /*tmp*/) {
    // The last answer alone says whether anything is respelt.
    CHECK(countsAs({" CUP", "TRAIN"}, "TARIN") == 1 && countsAs({"TRAIN", " CUP"}, "TARIN") == -1);
    // Of two marks together one stays.
    CHECK(countsAs({"TEAPOT", "CUP"}, "TEA- POT") == -1);
    // The later tries stop at a +, so that what's before it is enough too.
    CHECK(countsAs({"ICE +CREAM"}, "ICE") == 0);
    // Once the last letter has been swapped with the end, what's past it comes in.
    CHECK(countsAs({"PLANT", "CUP"}, "PLAN") == -1 && countsAs({"PLANT", "CUP"}, "PLANXT\b\b") == 0);
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.answers", {{"typing", testTyping},
                                                            {"patterns", testPatterns},
                                                            {"respelling", testRespelling},
                                                            {"oddities", testOddities}});
