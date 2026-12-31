// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The scripts, and their listing as text.
//
//   reluva-tests gamepp.unit.script

#include "engines/gamepp/formats/script.h"
#include "engines/gamepp/formats/script_listing.h"

#include "tests/engines/gamepp/made_up_data.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::gamepp;

namespace {

// Names of our own for what madeUpLines() uses.
ScriptWords someWords() {
    ScriptWords words;
    for (const auto &[id, name] : {std::pair<uint32_t, const char *>{0x208, "Int"},
                                   {0x200, "Bool"},
                                   {0x9c, "If"},
                                   {0x9f, "EndIf"},
                                   {0x85, "Set"}})
        words.libraries[id].name = name;
    words.libraries[0x200].commands[0x10002].name = "Flip";
    words.libraries[0x39].commands[0xf].name = "Call Self";
    words.libraries[0x208].operators[5].name = "Assign\\=";
    words.libraries[0x208].operators[10];
    words.enumerations[6] = {"Sides", {{1, "Empire"}}};
    return words;
}

void testRead(const std::filesystem::path &) {
    Script script;
    CHECK(!readScript(test::makeScript(test::madeUpLines()), script));
    CHECK(script.names.size() == 4 && script.names[1].name == "List" && script.names[1].library == 0x25);
    CHECK(script.variables.size() == 2 && !script.variables[0] && script.variables[1]->value == 5);
    CHECK(script.arrays.size() == 1 && script.arrays[0]->size == 4 && script.flags[0].options[1].first == "Rebels");
    CHECK(script.messages.size() == 1 && script.messages[0]->arguments[0].name == "Speed");
    const Script::Code &code = *script.messages[0]->section.code;
    CHECK(code.lines == 6);
    const ScriptLine line = lineOf(code, 3);
    CHECK(line.library == 0x39 && line.off && line.indent == 1 && line.words.size() == 5);
}

void testListing(const std::filesystem::path &) {
    Script script;
    CHECK(!readScript(test::makeScript(test::madeUpLines()), script));
    const std::vector<std::string> named = {"flag Side: Empire, Rebels",
                                            "variable Int Count",
                                            "array Int List[4]",
                                            "",
                                            "message Go(Int Speed)",
                                            "    // Halo",
                                            "    If Count = 7",
                                            "        Set List[2] = 1.5",
                                            "-       Call Self Go, Speed",
                                            "    EndIf",
                                            "    Bool: Flip Side.Rebels, Sides.Empire, true, Speed"};
    CHECK(listScript(script, someWords()) == named);
    // Without names, by their numbers.
    const std::vector<std::string> plain = listScript(script, {});
    CHECK(plain[6] == "    9c Count 208.5 7" && plain[8] == "-       f Go, Speed");
    CHECK(plain[10] == "    200: 10002 Side.Rebels, enumeration 6.1, true, Speed");
    const ScriptReading reading = readingOf(script, someWords());
    CHECK(reading.lines == 6 && reading.withUnknownWords == 0);
}

void testSpoiltLine(const std::filesystem::path &) {
    // A line whose length is spoilt ends where the next begins.
    std::vector<test::MadeUpLine> lines = test::madeUpLines();
    test::Bytes data = test::makeScript(lines);
    Script script;
    CHECK(!readScript(data, script));
    Script::Code &code = *script.messages[0]->section.code;
    const size_t size = lineOf(code, 2).words.size();
    code.words[code.words[2]] = 0x1f800419;
    CHECK(lineOf(code, 2).words.size() == size && !lineOf(code, 2).off && lineOf(code, 2).indent == 0);
}

void testDamaged(const std::filesystem::path &) {
    const ScriptWords words = someWords();
    test::eachDamaged(test::makeScript(test::madeUpLines()), 5000, [&](const std::vector<uint8_t> &data) {
        Script script;
        if (readScript(data, script))
            return;
        listScript(script, words);
        listScript(script, {});
    });
}

} // namespace

static const reluva::test::Suite
    kSuite("gamepp.unit.script",
           {{"read", testRead}, {"listing", testListing}, {"a spoilt line", testSpoiltLine}, {"damaged", testDamaged}});
