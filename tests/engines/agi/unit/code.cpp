// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading a script's code into instructions.

#include "engines/agi/formats/code.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

/** Each instruction of a piece of code as text, or the error. */
std::vector<std::string> described(const test::Bytes &code, const Logic &logic = {}) {
    std::vector<Instruction> instructions;
    if (const Error err = parseCode(code, instructions))
        return {"error: " + err.message};
    std::vector<std::string> out;
    for (const Instruction &instruction : instructions)
        out.push_back(describe(instruction, logic));
    return out;
}

using Lines = std::vector<std::string>;

void testActions() {
    Logic logic;
    logic.messages = {"Two\nlines"};
    const test::Bytes code = {
        3,   10, 200,            // a variable and a number
        81,  4,  20,  30, 1, 60, // an object, numbers, a flag
        101, 1,                  // a message there is
        101, 9,                  // and one there isn't
        0,
    };
    CHECK(described(code, logic) == Lines({"assignn(v10, 200)", "move.obj(o4, 20, 30, 1, f60)",
                                           "print(\"Two\\nlines\")", "print(m9)", "return()"}));
}

void testIf() {
    const test::Bytes code = {
        0xff, 1, 5, 6, 0xfd, 7, 8, 0xff, 1, 0, // both, the second negated
        0,    0,
    };
    CHECK(described(code) == Lines({"if equaln(v5, 6) and not isset(f8) else goto 000b", "return()", "return()"}));
}

void testOr() {
    const test::Bytes code = {
        0xff, 0xfc, 7, 1, 0xfd, 7, 2, 0xfc, 13, 0xff, 0, 0, // either flag's test, and a key
    };
    CHECK(described(code) == Lines({"if (isset(f1) or not isset(f2)) and have.key() else goto 000c"}));
}

void testSaid() {
    const test::Bytes code = {0xff, 14, 2, 23, 0, 0x0f, 0x27, 0xff, 0, 0};
    CHECK(described(code) == Lines({"if said(23, 9999) else goto 000a"}));
}

void testGoto() {
    const test::Bytes code = {0, 0xfe, 0xfc, 0xff, 0xfe, 0, 0}; // back to the start, and on to the end
    CHECK(described(code) == Lines({"return()", "goto 0000", "goto 0007"}));
}

void testDamaged() {
    const test::Bytes whole = {0xff, 1, 5, 6, 0xfc, 7, 8, 7, 9, 0xfc, 0xff, 2, 0, 3, 1, 2};
    // Its skip goes into the middle of the action after it.
    CHECK(described(whole) == Lines({"error: the jump at 0000 goes to where no instruction starts"}));
    // It's cut short everywhere but after the `if`, where only its skip is past the end.
    for (size_t size = 1; size < whole.size(); ++size)
        CHECK(described({whole.begin(), whole.begin() + ptrdiff_t(size)}).front().starts_with("error: "));
    CHECK(described({0xf0}) == Lines({"error: action 240 isn't known at 0001"}));
    CHECK(described({0xff, 0x20, 0xff, 0, 0}) == Lines({"error: test 32 isn't known at 0002"}));
    CHECK(described({0xfe, 0, 0x80}).front().starts_with("error: the jump"));
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.code",
                                        {
                                            {"actions", [](const std::filesystem::path &) { testActions(); }},
                                            {"if", [](const std::filesystem::path &) { testIf(); }},
                                            {"or", [](const std::filesystem::path &) { testOr(); }},
                                            {"said", [](const std::filesystem::path &) { testSaid(); }},
                                            {"goto", [](const std::filesystem::path &) { testGoto(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
