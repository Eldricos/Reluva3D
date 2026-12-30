// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: .mgText files, made up as
// docs/engines/surfacethunder/formats/mgtext.md lays them out.

#include "engines/surfacethunder/formats/text.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

// The lines' text after the table, in the order given.
std::vector<uint8_t> makeText(const std::vector<std::pair<uint32_t, std::string>> &lines) {
    std::vector<uint8_t> data(8 + 8 * lines.size(), 0);
    writeLE32(data.data(), uint32_t(lines.size()));
    writeLE32(data.data() + 4, 8);
    for (size_t i = 0; i < lines.size(); ++i) {
        writeLE32(data.data() + 8 + 8 * i, lines[i].first);
        writeLE32(data.data() + 12 + 8 * i, uint32_t(data.size()));
        data.insert(data.end(), lines[i].second.begin(), lines[i].second.end());
        data.push_back(0);
    }
    std::vector<uint8_t> file(4);
    writeLE32(file.data(), uint32_t(data.size()));
    file.insert(file.end(), data.begin(), data.end());
    return file;
}

void testRead() {
    TextFile text;
    CHECK(!parseText(makeText({{1, "MISSION I OBJECTIVE:\n\nRescue"}, {2, ""}, {7, "OK"}}), text));
    CHECK(text.lines.size() == 3);
    CHECK(text.lines[0].first == 1 && text.lines[0].second == "MISSION I OBJECTIVE:\n\nRescue");
    CHECK(text.lines[1].first == 2 && text.lines[1].second.empty());
    CHECK(text.lines[2].first == 7 && text.lines[2].second == "OK");
    CHECK(!parseText(makeText({}), text) && text.lines.empty());
}

// Cut short, a table past the end, a line with no end: refused.
void testDamaged() {
    TextFile text;
    std::vector<uint8_t> bytes = makeText({{1, "abc"}});
    CHECK(parseText(std::vector<uint8_t>(bytes.begin(), bytes.end() - 1), text));
    std::vector<uint8_t> noEnd = bytes;
    noEnd.back() = 'x';
    CHECK(parseText(noEnd, text));
    std::vector<uint8_t> farTable = bytes;
    writeLE32(farTable.data() + 4, 1000);
    CHECK(parseText(farTable, text));
    std::vector<uint8_t> farLine = bytes;
    writeLE32(farLine.data() + 4 + 12, 1000);
    CHECK(parseText(farLine, text));
    CHECK(parseText({1, 2, 3}, text));
}

} // namespace

static const reluva::test::Suite kSuite("surfacethunder.unit.text",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
