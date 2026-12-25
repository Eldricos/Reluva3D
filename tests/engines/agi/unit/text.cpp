// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: laying out messages.

#include "engines/agi/graphics/text.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

class SomeValues : public TextValues {
public:
    uint8_t variable(int number) const override { return uint8_t(number * 10); }
    std::string string(int number) const override { return number == 1 ? "a lamb" : "%s2"; }
    std::string message(int number) const override { return number == 3 ? "(%v2)" : ""; }
    std::string commonMessage(int number) const override { return "common " + std::to_string(number); }
    std::string word(int number) const override { return number == 1 ? "take" : ""; }
    std::string itemName(int number) const override { return number == 40 ? "pail" : ""; }
};

TextBlock laidOut(std::string_view message, int width = 30) {
    return layOutText(message, width, SomeValues());
}

void testLines() {
    const TextBlock one = laidOut("Little lamb");
    CHECK(one.text == "Little lamb" && one.lines == 1 && one.columns == 11);
    const TextBlock two = laidOut("a\nlonger line");
    CHECK(two.text == "a\nlonger line" && two.lines == 2 && two.columns == 11);
    const TextBlock blank = laidOut("  \n\n\n");
    CHECK(blank.lines == 4 && blank.columns == 2);
    CHECK(laidOut("").lines == 1 && laidOut("").columns == 0);
}

void testBreaks() {
    // A line is shorter than the width: as wide as it, it's broken.
    CHECK(laidOut("abc def", 8).text == "abc def");
    CHECK(laidOut("abc def", 7).text == "abc\ndef");
    const TextBlock block = laidOut("one two three four", 9);
    CHECK(block.text == "one two\nthree\nfour" && block.lines == 3 && block.columns == 7);
    // Only the last of several spaces goes.
    CHECK(laidOut("abc  defgh", 8).text == "abc \ndefgh");
    // A word too long is cut, which leaves an empty line when it just fits.
    const TextBlock cut = laidOut("abcdefgh", 4);
    CHECK(cut.text == "abcd\nefgh\n" && cut.lines == 3 && cut.columns == 4);
    // The space of the line before isn't a place to break.
    CHECK(laidOut("a b\ncdefgh", 5).text == "a b\ncdefg\nh");
}

void testValues() {
    CHECK(laidOut("%v4 and %v4|4, %v4|1").text == "40 and 0040, 40");
    CHECK(laidOut("[%s1]").text == "[a lamb]");
    CHECK(laidOut("%m3 %m9.").text == "(20) .");
    CHECK(laidOut("%g12!").text == "common 12!");
    CHECK(laidOut("%w1 the %o4").text == "take the pail");
    // Any other goes with its letter, and `\` keeps what's after it.
    CHECK(laidOut("50%qx 50\\%x").text == "50x 50%x");
    CHECK(laidOut("ends in %").text == "ends in " && laidOut("\\").text.empty());
    // Values are broken like the rest.
    CHECK(laidOut("see %s1", 9).text == "see a\nlamb");
}

void testNoEnd() {
    // A string that has itself in it comes to an end.
    CHECK(laidOut("%s2").text.empty());
    CHECK(laidOut(std::string(5000, 'x'), 1).lines < 100);
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.text",
                                        {
                                            {"lines", [](const std::filesystem::path &) { testLines(); }},
                                            {"breaks", [](const std::filesystem::path &) { testBreaks(); }},
                                            {"values", [](const std::filesystem::path &) { testValues(); }},
                                            {"no end", [](const std::filesystem::path &) { testNoEnd(); }},
                                        });
