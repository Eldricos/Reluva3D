// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The tables in Test Drive's program, found in ones made here
// (tests/engines/testdrive/install.h).

#include "engines/testdrive/formats/program.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>

using namespace reluva;
using testdrive::Program;

namespace {

void testTexts(const testdrive::ProgramTexts &texts) {
    const auto is = [](const testdrive::CentredLine &line, int y, const char *text) {
        return line.y == y && line.text == text;
    };
    CHECK(is(texts.leave, 99, "Leave?") && is(texts.sameCar, 90, "The same") && is(texts.newCar, 100, "Another"));
    CHECK(is(texts.joystickKeys, 190, "Keys") && is(texts.qualified[1], 160, "Well done"));
    CHECK(is(texts.bestScores, 0, "BEST") && texts.enterName == "Who?" && texts.yourScore == "You: %ld");
    CHECK(texts.creditHeadings.size() == 4 && is(texts.creditHeadings[0], 0, "Heading"));
    CHECK(texts.credits.size() == 1 && is(texts.credits[0], 10, "Somebody"));
    CHECK(texts.remarks[0][0][0] == "fastest 1" && texts.remarks[4][2][0] == "slowest 3");
    CHECK(texts.remarks[3][1][0] == "slow 2" && texts.remarks[3][1][1].empty() && texts.remarks[2][2][1] == "and more");
    CHECK(texts.average == "At %d," && texts.minutes == "%2d minutes %02d" && texts.oneMinute == "%2d minute %02d");
    CHECK(texts.seconds == "%2d seconds" && texts.worth == "makes" && texts.points == "%ld points");
    CHECK(texts.warnings[1] == "mind out" && texts.pressKey == "A key");
    CHECK(texts.toGasStation == "GAS" && texts.toDealership == "CARS");
}

void testNumbers() {
    using testdrive::withNumbers;
    CHECK(withNumbers("%d and %ld.", {3, 40000}) == "3 and 40000.");
    CHECK(withNumbers("%2d minutes %02d", {1, 5}) == " 1 minutes 05" && withNumbers("%2d%02d", {100, 200}) == "100200");
    CHECK(withNumbers("no number", {1}) == "no number" && withNumbers("5%", {1}) == "5%");
    CHECK(withNumbers("%d%d", {1}) == "1" && withNumbers("%5d", {-12}) == "  -12");
}

void testTables() {
    // Wherever its data is, packed or not.
    for (const uint16_t segment : {uint16_t(0x38), uint16_t(0x40), uint16_t(0x1234)})
        for (const bool packed : {false, true}) {
            DosProgram image = test::makeProgramImage(segment);
            image.relocations.clear();
            Program program;
            CHECK(!readProgram(packed ? test::writePackedDosProgram(image, 0) : test::writeDosProgram(image), program));
            CHECK(program.roads[0].size() == 60 && program.roads[4].size() == 64);
            CHECK(program.roads[0][39] == 98 && program.roads[2][40] == 2 && program.roads[4][63] == 27);
            CHECK(program.roadKinds[0].special == -1 && program.roadKinds[0].curve == -20);
            CHECK(program.roadKinds[0].slope == -8 && program.roadKinds[109].slope == 8);
            CHECK(program.roadKinds[109].object == 109);
            CHECK(program.letters[' '][0] == 0 && program.letters['A'][7] == 33 && program.letters['|'][0] == 92);
            CHECK(program.letters[31][0] == 0 && program.letters[125][0] == 0);
            CHECK(program.palette[7] == 0x16 && program.palette[15] == 0x17);
            CHECK(program.noteDivisors.size() == 82 && program.noteDivisors[0] == 0);
            CHECK(program.noteDivisors[1] == 61000 && program.noteDivisors[81] == 600);
            CHECK(program.randoms[1] == 7 && program.randoms[255] == uint8_t(255 * 7));
            CHECK(program.cliffMarks[5].kind == 5 && program.cliffMarks[15].up == 30);
            // The first cracks go out from a middle, and across is in twos.
            CHECK(program.cracks[0].size() == 2 && program.cracks[0][1].from == Point(160, 60));
            CHECK(program.cracks[0][0].to == Point(180, 50) && program.cracks[0][1].to == Point(140, 100));
            CHECK(program.cracks[2].empty() && program.cracks[6].size() == 1);
            CHECK(program.cracks[6][0].from == Point(40, 30) && program.cracks[6][0].to == Point(80, 50));
            testTexts(program.texts);
        }
}

// Each table spoilt in turn: the program is told from one that's whole.
void testMissing() {
    const DosProgram whole = test::makeProgramImage();
    const auto start = [&](std::initializer_list<uint8_t> bytes) {
        const auto found = std::search(whole.image.begin(), whole.image.end(), bytes.begin(), bytes.end());
        CHECK(found != whole.image.end());
        return size_t(found - whole.image.begin());
    };
    const auto spoilt = [&](size_t at, uint8_t byte) {
        DosProgram copy = whole;
        copy.image[at] = byte;
        Program program;
        return readProgram(test::writeDosProgram(copy), program).message;
    };
    const std::string noRoads = "the roads aren't in the program";
    const size_t kinds = start({0xff, uint8_t(-20), 0xf8, 0});
    const size_t road = kinds + Program::kRoadKinds * 4;
    CHECK(spoilt(road, 98).empty());
    CHECK(spoilt(road + 5, 110) == noRoads);  // a kind there isn't
    CHECK(spoilt(road + 5, 0xff) == noRoads); // an end too soon
    CHECK(spoilt(road + 60, 0) == noRoads);   // no end
    CHECK(spoilt(kinds + 1, 21) == noRoads);  // a curve too sharp
    CHECK(spoilt(kinds + 2, 9) == noRoads);   // a slope no road has
    const std::string noOthers = "the letters, colours, notes or random numbers aren't in the program";
    CHECK(spoilt(start({5, 7, 0x16, 0, 0x10}), 0x20) == noOthers);
    CHECK(spoilt(start({uint8_t(61000 & 0xff), uint8_t(61000 >> 8)}) + 1, 0) == noOthers);
    CHECK(spoilt(start({0x81, 0xe6, 0xff}), 0x82) == noOthers);
    CHECK(spoilt(start({0x8b, 0x36, 0, 0}) + 2, 1) == noOthers); // another word than is counted down
    const std::string nothingAlong = "what's drawn along the road isn't in the program";
    CHECK(spoilt(start({0x83, 0xe3, 0x1e}), 0x84) == nothingAlong);
    CHECK(spoilt(start({0x83, 0xe3, 0x1e}) + 6, 0xff) == nothingAlong); // a table past the data's end
    CHECK(spoilt(start({0x32, 0xf6, 0xd1}), 0x33) == nothingAlong);
    CHECK(spoilt(start({2, 1, 0, 1, 1, 1, 1}) + 6, 255) == nothingAlong); // more cracks than there's room for
    const std::string nothingSaid = "what's said on the screens isn't in the program";
    CHECK(spoilt(start({'C', 'A', 'R', 'S', 0}), 0x80) == nothingSaid); // no letter
    CHECK(spoilt(start({0x89, 0x46, 0xfe}), 0x8a) == nothingSaid);
    CHECK(spoilt(start({0xd1, 0xe3, 0xff, 0xb7}) + 5, 0xff) == nothingSaid); // a table past the data's end
    CHECK(spoilt(start({'H', 'e', 'a', 'd'}), 0x80) == nothingSaid);         // too few in the middle of a row
    Program program;
    CHECK(readProgram({}, program).message == "not a DOS program");
}

void testDamaged() {
    Program program;
    test::eachDamaged(test::writePackedDosProgram(test::makeProgramImage(), 0), 300, [&](const test::TdBytes &copy) {
        if (readProgram(copy, program))
            return;
        for (const auto &road : program.roads)
            CHECK(!road.empty() && std::ranges::max(road) < Program::kRoadKinds);
    });
}

void testColours() {
    const auto is = [](uint8_t bits, int r, int g, int b) {
        const Color c = testdrive::egaColor(bits);
        return c.r == r && c.g == g && c.b == b;
    };
    CHECK(is(0, 0, 0, 0) && is(1, 0, 0, 0xaa) && is(4, 0xaa, 0, 0) && is(6, 0xaa, 0x55, 0));
    CHECK(is(7, 0xaa, 0xaa, 0xaa) && is(0x10, 0x55, 0x55, 0x55) && is(0x16, 0xff, 0xff, 0x55));
    CHECK(is(0x17, 0xff, 0xff, 0xff));
}

} // namespace

static const test::Suite kSuite("testdrive.unit.program",
                                {{"tables", [](const std::filesystem::path &) { testTables(); }},
                                 {"numbers in texts", [](const std::filesystem::path &) { testNumbers(); }},
                                 {"tables missing", [](const std::filesystem::path &) { testMissing(); }},
                                 {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                 {"colours", [](const std::filesystem::path &) { testColours(); }}});
