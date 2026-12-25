// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The files play writes: champs.lst and flags.ff
// (docs/engines/familyfeud/formats/champs-lst.md, flags-ff.md). What the
// champions' cases expect is what the original's own code makes of them.

#include "engines/familyfeud/formats/player_files.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

std::vector<uint8_t> bytesOf(const std::string &text) {
    return {text.begin(), text.end()};
}

// The champions as "name=winnings, ".
std::string read(const std::string &file) {
    std::string all;
    for (const Champion &champion : readChampions(bytesOf(file)))
        all += champion.name + "=" + std::to_string(champion.winnings) + ", ";
    return all;
}

void testChampions(const std::filesystem::path & /*tmp*/) {
    CHECK(read("").empty());
    CHECK(read("SMITH\r\n100 JONES\r\n90 ") == "SMITH=100, JONES=90, ");
    CHECK(read("SMITH\n100\nJONES\n90") == "SMITH=100, ");
    // Only the one space that parts a name from the number before is dropped.
    CHECK(read("SMITH\r\n100  JONES\r\n90 ") == "SMITH=100,  JONES=90, ");
    CHECK(read("SMITH\r\n100 \r\n90 ") == "SMITH=100, ");
    CHECK(read("SMITH\r\n-5 JONES\r\n99999999999 LEE\r\n12B\r\n3 ") == "SMITH=-5, JONES=1215752191, LEE=12, B=3, ");
    CHECK(read("SMITH\r\n") == "SMITH=0, " && read("SMITH").empty());
    // More letters than the game lets a player type.
    CHECK(read("ABCDEFGHIJKLMNOP\r\n5 ") == "ABCDEFGHIJKLMNOP=5, ");
    CHECK(read("ABCDEFGHIJKLMNOPQRSTUVW\r\n5 X\r\n1 ") == "ABCDEFGHIJKLMNOP=5, X=1, ");
    CHECK(read(" ABCDEFGHIJKLMNOPQ\r\n7 ") == "ABCDEFGHIJKLMNO=7, ");
    test::eachDamaged(bytesOf("SMITH\r\n100 JONES\r\n90 "), 500,
                      [](const std::vector<uint8_t> &file) { CHECK(readChampions(file).size() <= kMaxChampions); });
}

void testChampionsWritten(const std::filesystem::path & /*tmp*/) {
    std::vector<Champion> champions;
    for (int i = 0; i < 12; ++i)
        champions.push_back({"NAME " + std::to_string(i), 5000 - i});
    const std::vector<uint8_t> file = writeChampions(champions);
    const std::vector<Champion> again = readChampions(file);
    CHECK(again.size() == kMaxChampions && again[9].name == "NAME 9" && again[9].winnings == 4991);
    CHECK(writeChampions(again) == file);
    CHECK(writeChampions(std::vector<Champion>{{"SMITH", 100}, {"JONES", 90}}) == bytesOf("SMITH\r\n100 JONES\r\n90 "));
    CHECK(writeChampions({}).empty());
}

void testFlags(const std::filesystem::path & /*tmp*/) {
    QuestionFlags flags;
    flags.rounds[0][1] = 1;
    flags.rounds[45][0] = 1;
    flags.fastMoney[29][1] = 1;
    const std::vector<uint8_t> file = writeQuestionFlags(flags);
    CHECK(file.size() == 46 * 4 * 2);
    CHECK(std::string(file.begin(), file.begin() + 16) == "0 1 0 0 0 0 0 0 ");
    const QuestionFlags again = readQuestionFlags(file);
    CHECK(again.rounds == flags.rounds && again.fastMoney == flags.fastMoney);
    // Cut short, or no numbers: none asked.
    const QuestionFlags none;
    CHECK(readQuestionFlags(std::span(file).first(file.size() - 2)).rounds == none.rounds);
    CHECK(readQuestionFlags(bytesOf("used")).rounds == none.rounds && readQuestionFlags({}).rounds == none.rounds);
    test::eachDamaged(file, 500, [](const std::vector<uint8_t> &damaged) { (void)readQuestionFlags(damaged); });
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.player_files", {{"champions", testChampions},
                                                                 {"champions written", testChampionsWritten},
                                                                 {"flags", testFlags}});
