// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Fonts, texts and the .pro files.
//
//   reluva-tests gamepp.unit.text

#include "engines/gamepp/formats/text.h"

#include "tests/engines/gamepp/made_up_data.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::gamepp;

namespace {

test::Bytes bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

void testFont(const std::filesystem::path &) {
    GameFont font;
    CHECK(!readFont(test::makeFont(), font));
    const GameFont::Character &b = font.characters['B' - GameFont::kFirst];
    CHECK(font.height == 8 && b.picture == 0 && b.width == 5 && b.x == 8);
    CHECK(font.characters[0].picture == -1 && font.characters[0].width == 0);
    test::Bytes data = test::makeFont();
    data.pop_back();
    CHECK(readFont(data, font));
}

void testText(const std::filesystem::path &) {
    GameText text;
    CHECK(!readText(test::makeText(), text));
    CHECK(text.entries.size() == 2);
    CHECK(text.entries[0].name == "GREETING" && text.entries[0].text == "Hello" && text.entries[0].id == 10);
    CHECK(text.entries[1].name == "PLACE" && text.entries[1].text == "Caf\xe9\ntwo" && text.entries[1].id == 20);
    test::Bytes data = test::makeText();
    data[8 + 16] = 14; // the first text's start, too late for its length
    CHECK(readText(data, text));
}

void testProperties(const std::filesystem::path &) {
    Properties properties;
    CHECK(!readProperties(bytesOf("id 4 1\r\n301 1 1\r\nenumID 1 1\r\n6\r\nevents 5 2\r\n1\r\n-2\r\nnone 5 0\r\n"),
                          properties));
    CHECK(properties.values.size() == 4 && properties.values["id"][0] == "301 1 1");
    CHECK(properties.number("enumID", 0) == 6 && properties.values["events"].size() == 2);
    CHECK(properties.number("id", -1) == -1 && properties.number("none", 8) == 8 && properties.number("?", 9) == 9);
    // Fewer lines than it says.
    CHECK(readProperties(bytesOf("events 5 3\r\n1\r\n2\r\n"), properties));

    std::map<int32_t, std::string> options;
    CHECK(!readEnumeration(bytesOf("Empire\r\n1\r\nThe Rebels\r\n-2\r\n"), options));
    CHECK(options.size() == 2 && options[1] == "Empire" && options[-2] == "The Rebels");
    CHECK(readEnumeration(bytesOf("Empire\r\none\r\n"), options));
}

void testDamaged(const std::filesystem::path &) {
    test::eachDamaged(test::makeFont(), 1000, [](const std::vector<uint8_t> &data) {
        GameFont font;
        static_cast<void>(readFont(data, font));
    });
    test::eachDamaged(test::makeText(), 2000, [](const std::vector<uint8_t> &data) {
        GameText text;
        static_cast<void>(readText(data, text));
    });
    test::eachDamaged(bytesOf("id 4 1\r\n301 1 1\r\nevents 5 2\r\n1\r\n2\r\n"), 2000,
                      [](const std::vector<uint8_t> &data) {
                          Properties properties;
                          static_cast<void>(readProperties(data, properties));
                      });
}

} // namespace

static const reluva::test::Suite
    kSuite("gamepp.unit.text",
           {{"font", testFont}, {"text", testText}, {"properties", testProperties}, {"damaged", testDamaged}});
