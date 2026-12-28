// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the text lists (data/EN/*.txt) and display_message.

#include "engines/phoenixvr/formats/text.h"

#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

std::vector<uint8_t> bytes(const std::string &s) {
    return {s.begin(), s.end()};
}

void testLines() {
    // As the game's are: CR LF, blank lines and trailing spaces kept, no
    // line end after the last.
    const std::vector<std::string> list = parseTextList(bytes("Loading...\r\n \r\nUnlocked\r\n\r\nIt's locked "));
    CHECK(list.size() == 5);
    CHECK(list[0] == "Loading..." && list[1] == " " && list[2] == "Unlocked" && list[3].empty() &&
          list[4] == "It's locked ");
    CHECK(textEntry(list, 3) == "Unlocked");
    CHECK(textEntry(list, 4).empty());
    CHECK(textEntry(list, 0).empty() && textEntry(list, -1).empty() && textEntry(list, 6).empty());

    // A line end after the last line adds no entry; an LF alone ends a
    // line; a CR takes the byte after it, whatever it is.
    CHECK(parseTextList(bytes("a\r\n")).size() == 1);
    const std::vector<std::string> mixed = parseTextList(bytes("a\nb\rxc"));
    CHECK(mixed.size() == 3 && mixed[0] == "a" && mixed[1] == "b" && mixed[2] == "c");
    CHECK(parseTextList({}).empty());
    // A comment, and a line of separators alone, add no entry; an empty line holds its place.
    const std::vector<std::string> skipped = parseTextList(bytes("a\r\n// note\r\n&&//also\r\n&&\r\n\r\nb /\r\n/x"));
    CHECK(skipped.size() == 4 && skipped[0] == "a" && skipped[1].empty() && skipped[2] == "b /" && skipped[3] == "/x");
}

void testMessages() {
    std::vector<Message> messages =
        parseMessages(bytes("Loading...\r\n\r\nIt's a trap! &1\r\nTwice&2\r\nAlways &0\r\n&&3&&5"));
    CHECK(messages.size() == 6);
    CHECK(messages[0].text == "Loading..." && messages[0].timesLeft == 0);
    CHECK(messages[1].text.empty());
    CHECK(messages[2].text == "It's a trap! " && messages[2].timesLeft == 1);
    CHECK(messages[5].text == "3" && messages[5].timesLeft == 5);

    CHECK(showMessage(messages, 0).kind == MessageShown::Kind::kClear);
    CHECK(showMessage(messages, 7).kind == MessageShown::Kind::kNothing);
    const MessageShown first = showMessage(messages, 3);
    CHECK(first.kind == MessageShown::Kind::kShow && first.text && *first.text == "It's a trap! ");
    CHECK(showMessage(messages, 3).kind == MessageShown::Kind::kNothing);
    CHECK(showMessage(messages, 4).kind == MessageShown::Kind::kShow &&
          showMessage(messages, 4).kind == MessageShown::Kind::kShow);
    CHECK(showMessage(messages, 4).kind == MessageShown::Kind::kNothing);
    for (int i = 0; i < 3; ++i)
        CHECK(showMessage(messages, 5).kind == MessageShown::Kind::kShow &&
              showMessage(messages, 1).kind == MessageShown::Kind::kShow);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.text",
                                        {
                                            {"lines", [](const std::filesystem::path &) { testLines(); }},
                                            {"messages", [](const std::filesystem::path &) { testMessages(); }},
                                        });
