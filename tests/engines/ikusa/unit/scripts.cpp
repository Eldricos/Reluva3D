// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa's unit tests: Galaxy Angel's scripts, and the lists made from them
// and the tables, on a small game made here.

#include "engines/ikusa/galaxyangel/formats/script.h"
#include "engines/ikusa/galaxyangel/game_data.h"
#include "tests/engines/ikusa/data_writer.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;
namespace fs = std::filesystem;

namespace {

using Kind = Statement::Kind;

struct Expected {
    Kind kind;
    std::string name;
    std::string script;
    std::vector<std::string> values;
};

void testStatements() {
    // The text's second character ends in a backslash's byte, and its
    // second line looks like a command.
    const std::vector<Statement> read = readScript("IDS0101:{\r\n"
                                                   "\\Speaker(001)\r\n"
                                                   "@1(\r\n"
                                                   "A\x83\x5c\r\n"
                                                   "\\Wait(1)\r\n"
                                                   "@@)\r\n"
                                                   "@(ss\r\n"
                                                   "\\SelStart(0)\r\n"
                                                   "Yes\r\n"
                                                   "No\r\n"
                                                   "@)ss\r\n"
                                                   "[\r\n"
                                                   "flg0000 == 1\r\n"
                                                   "w001 >= -10\r\n"
                                                   "]{\r\n"
                                                   "w002 = w001 -1\r\n"
                                                   "w041 = -1\r\n"
                                                   "w003 += 5\r\n"
                                                   ">L1010001\r\n"
                                                   "}\r\n"
                                                   "<9999->IDS2000\r\n"
                                                   ":L1010001\r\n"
                                                   "\\\x81\xa5\r\n"
                                                   "\\BGM(1, 020,3)\r\n"
                                                   "/\r\n"
                                                   "what is this\r\n"
                                                   "}/\r\n");
    const std::vector<Expected> expected = {{Kind::kBlock, "IDS0101", "", {}},
                                            {Kind::kCommand, "speaker", "", {"001"}},
                                            {Kind::kText, "1", "", {"A\xe3\x82\xbd", "\\Wait(1)"}},
                                            {Kind::kChoice, "", "", {"Yes", "No"}},
                                            {Kind::kTest, "flg0000", "", {"==", "1"}},
                                            {Kind::kTest, "w001", "", {">=", "-10"}},
                                            {Kind::kThen, "", "", {}},
                                            {Kind::kSet, "w002", "", {"=", "w001", "-", "1"}},
                                            {Kind::kSet, "w041", "", {"=", "-1"}},
                                            {Kind::kSet, "w003", "", {"+=", "5"}},
                                            {Kind::kGoTo, "L1010001", "", {}},
                                            {Kind::kEnd, "", "", {}},
                                            {Kind::kRun, "IDS2000", "9999", {}},
                                            {Kind::kLabel, "L1010001", "", {}},
                                            {Kind::kCommand, "\xe2\x96\xbc", "", {}},
                                            {Kind::kCommand, "bgm", "", {"1", "020", "3"}},
                                            {Kind::kReturn, "", "", {}},
                                            {Kind::kUnknown, "what is this", "", {}},
                                            {Kind::kBlockEnd, "", "", {}}};
    CHECK(read.size() == expected.size());
    for (size_t i = 0; i < std::min(read.size(), expected.size()); ++i)
        if (read[i].kind != expected[i].kind || read[i].name != expected[i].name ||
            read[i].script != expected[i].script || read[i].values != expected[i].values)
            test::fail("line " + std::to_string(read[i].line) + " is read wrong: " + read[i].name);
    CHECK(!read.empty() && read.back().line == 27);
    CHECK(readScript("").empty());
    // Text whose end is missing is kept.
    CHECK(readScript("@1(\r\nlost").size() == 1);
}

std::vector<uint8_t> packedText(const char *text) {
    return test::packed(test::toBytes(text));
}

void testLists(const fs::path &tmp) {
    const fs::path dat = tmp / "Dat";
    fs::create_directories(dat);
    for (const char *name :
         {"gadat010", "gadat011", "gadat012", "gadat020", "gadat030", "gadat031", "gadat032", "gadat041", "gadat042"})
        test::writePak(dat / (std::string(name) + ".pak"), {});
    test::writePak(dat / "gadat011.pak", {{"ga0001.wav", {1}}, {"ga0002.wav", {2}}});
    test::writePak(
        dat / "gadat000.pak",
        {{"ga_base.tbl", test::packed(test::makeTable({{"BASE", {{"MOVIE", "movie.tbl"}}}}))},
         {"movie.tbl", test::packed(test::makeTable(
                           {{"MOVIE", {{"PATH", "dat\\"}, {"1", "gadat101.pak"}, {"2", "gadat102.pak"}}}}))}});
    const test::TableText ids = {{"ID_0001", {{"CODE", "IDS0001"}, {"FILENAME", "0110.scn"}}},
                                 {"ID_0102", {{"CODE", "IDS0102"}, {"FILENAME", "0110.scn"}}},
                                 {"ID_0103", {{"CODE", "IDS0103"}, {"FILENAME", "0120.SCN"}}},
                                 {"ID_0105", {{"CODE", "IDS0105"}, {"FILENAME", "0120.scn"}}}};
    const test::TableText rooms = {{"1_0_0001", {{"ID", "105"}, {"TIME", "10:00,11:00"}}},
                                   {"1_0_0002", {{"ID", "0103"}, {"TIME", "12:00,13:00"}}},
                                   {"1_0_0003", {{"ID", "1"}, {"TIME", "00:00,23:59"}}}};
    const char *first = "IDS0001:{\r\n"
                        "\\Movie(1)\r\n"
                        "\\Voice(GA0001,3)\r\n"
                        "@1(\r\nHello\r\n@@)\r\n"
                        "w101 = 0102\r\n"
                        "w004 = 0273\r\n"
                        "\\exit(2)\r\n"
                        "}/\r\n"
                        "IDS0102:{\r\n"
                        ">0120->L0120001\r\n"
                        "}/\r\n";
    const char *second = "ID0103:{\r\n"
                         "}/\r\n"
                         "IDS0104:{\r\n"
                         ":L0120001\r\n"
                         "}/\r\n"
                         "IDS0105:{\r\n"
                         "}/\r\n"
                         "IDS0106:{\r\n"
                         "}/\r\n";
    test::writePak(dat / "gadat001.pak", {{"0110.scn", packedText(first)},
                                          {"0120.scn", packedText(second)},
                                          {"id.tbl", test::packed(test::makeTable(ids))},
                                          {"tbi_02.tbl", test::packed(test::makeTable(rooms))}});
    test::writePak(dat / "gadat002.pak",
                   {{"mp01_1_1.tbl", test::makeTable({{"STAGE", {{"30", "win"}, {"36", "lose"}, {"93", "BGM.wav"}}},
                                                      {"AW_UNIT", {{"100", "MU1"}, {"101", "UN1"}, {"120", "MU2"}}},
                                                      {"EF_UNIT", {{"100", "MU3"}}}})}});
    std::ofstream(dat / "gadat101.pak") << "a movie";

    GameData data;
    const Error e = data.open(tmp);
    if (e)
        return test::fail(e.message);
    CHECK(data.scripts().size() == 2 && data.scripts()[0].name == "0110.scn");
    if (data.scenes().size() != 6 || data.movies().size() != 2 || data.battles().size() != 1)
        return test::fail("the lists are wrong");
    const std::vector<GameData::Scene> &scenes = data.scenes();
    CHECK(scenes[0].block == "IDS0001" && scenes[0].reached && scenes[0].places.empty());
    CHECK(scenes[0].texts == 1 && scenes[0].voices == 1);
    CHECK(scenes[0].movies == std::vector<int>{1} && scenes[0].battles == std::vector<int>{0x111});
    CHECK(scenes[1].reached); // gone on from after the battle
    CHECK(scenes[1].next == std::vector<std::string>{"IDS0104"});
    // Its number's block isn't in the script, so leads to the script's start.
    CHECK(scenes[2].block == "ID0103" && scenes[2].reached && scenes[2].places.size() == 1);
    CHECK(scenes[3].reached);
    CHECK(scenes[4].reached && scenes[4].places == std::vector<std::string>{"1_0_0001 of tbi_02.tbl, 10:00,11:00"});

    CHECK(!scenes[5].reached);

    CHECK(data.movies()[0].there && data.movies()[0].scenes == std::vector<std::string>{"IDS0001"});
    CHECK(!data.movies()[1].there && data.movies()[1].scenes.empty());
    const GameData::Battle &battle = data.battles()[0];
    CHECK(battle.number == 0x111 && battle.scenes == std::vector<std::string>{"IDS0001"});
    CHECK(battle.friends == 2 && battle.enemies == 1 && battle.others == 0);
    CHECK(battle.toWin == std::vector<std::string>{"win"} && battle.toLose == std::vector<std::string>{"lose"});

    // A voice's name is given without its ending; the second is in nothing.
    const GameData::Archive *voices = data.archive("gadat011");
    CHECK(voices && voices->names.size() == 2);
    std::vector<uint8_t> bytes;
    CHECK(!data.read("gadat011.pak+GA0001.wav", bytes) && bytes == std::vector<uint8_t>{1});
    if (voices)
        for (size_t i = 0; i < voices->names.size(); ++i) {
            CHECK(!data.read("gadat011+" + voices->label(i), bytes) && bytes.size() == 1);
            CHECK(voices->names[i].empty() == (bytes == std::vector<uint8_t>{2}));
        }
    CHECK(data.read("gadat011+none.wav", bytes));
    CHECK(data.read("gadat099+ga0001.wav", bytes));

    // The voices can be left on the CD.
    fs::remove(dat / "gadat011.pak");
    CHECK(!data.open(tmp) && !data.archive("gadat011"));
    fs::remove(dat / "gadat001.pak");
    CHECK(data.open(tmp));
}

const test::Suite kSuite("ikusa.unit.scripts", {
                                                   {"statements", [](const fs::path &) { testStatements(); }},
                                                   {"lists", testLists},
                                               });

} // namespace
