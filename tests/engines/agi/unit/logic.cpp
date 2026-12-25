// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading a script's code and messages.

#include "engines/agi/formats/logic.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

void testMessages() {
    const test::Bytes bytes = test::makeLogic({1, 2, 3}, {"One", "", "Longer than the key, by some."});
    Logic logic;
    CHECK(!parseLogic(bytes, logic));
    CHECK(logic.code == test::Bytes({1, 2, 3}));
    CHECK(logic.messages == std::vector<std::string>({"One", "", "Longer than the key, by some."}));
}

void testNoMessages() {
    Logic logic;
    CHECK(!parseLogic(test::makeLogic({7}, {}), logic));
    CHECK(logic.code == test::Bytes({7}) && logic.messages.empty());
}

void testDamaged() {
    const test::Bytes whole = test::makeLogic({1, 2, 3}, {"One", "Two"});
    Logic logic;
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(parseLogic(std::span(whole).first(size), logic));
    // Its second message's offset, past the text's end.
    test::Bytes outside = whole;
    outside[2 + 3 + 1 + 4] = 0xff;
    CHECK(parseLogic(outside, logic));
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.logic",
                                        {
                                            {"messages", [](const std::filesystem::path &) { testMessages(); }},
                                            {"no messages", [](const std::filesystem::path &) { testNoMessages(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
