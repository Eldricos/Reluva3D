// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The readers of Wheel of Fortune's files, on files made up here.

#include "common/bytes.h"
#include "engines/wof/game_data.h"
#include "tests/engines/wof/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <span>

using namespace reluva;
using namespace reluva::wof;
using test::Bytes;

namespace {

void testProgram() {
    const Bytes file = test::wofProgram();
    Program program;
    CHECK(!readProgram(file, program));
    CHECK(program.categories[0] == "  CATEGORY 0 " && program.categories[9] == "  CATEGORY 9 ");
    CHECK(program.computerNames[13] == "PN" && program.titleBoard[3] == "  TITLE ROW 4");
    CHECK(program.rowKeys == test::kWofKeys);
    CHECK(program.wheels[0][0] == kBankrupt && program.wheels[1][2] == kFreeSpin);
    CHECK(program.wheels[0][3] == 250 && program.wheels[2][23] == 100 + 71 * 50);
    CHECK(program.hostess[18].width == 4 && program.hostess[18].height == 2);
    CHECK(program.hostess[19].width == 8 && program.hostess[19].offset == 38);
    CHECK(program.vowels == "AEIOU" && program.consonants.size() == 21);

    const Tune &tick = program.tune(TuneId::kTick);
    CHECK(tick.notes.size() == 1 && tick.notes[0].divisor == 2000 && tick.notes[0].length == kTickCounts);
    CHECK(!tick.repeat);
    const Tune &title = program.tune(TuneId::kTitle);
    CHECK(title.notes.size() == 3 && title.notes[1].divisor == 0 && title.repeat);

    CHECK(program.text(0x36) == program.categories[0] && program.text(0x37) == " CATEGORY 0 ");
    CHECK(program.text(1 << 20).empty());
    const auto texts = program.texts();
    CHECK(texts.size() == 36 && texts[0].first == 0x36 && texts[29].second == program.consonants);
}

// Another release has its tables elsewhere, so each of them that isn't one is reason to refuse it.
void testOtherProgram() {
    struct Change {
        size_t offset;
        uint16_t value;
    };
    for (const Change change : {Change{0x158, 0}, Change{0x170, 0xffff}, Change{0x18c, 0x37}, Change{0x456, 0},
                                Change{0x45a + 6, 9}, Change{0x4ce, 0}, Change{0x4ce + 6, 99}, Change{0x586, 0x4141},
                                Change{0x58c, 0x2020}, Change{0xd80, 0}, Change{0x1180 - 2, 1}}) {
        Bytes file = test::wofProgram();
        if (change.offset == 0x1180 - 2)
            std::fill(file.begin() + test::kWofData + 0xf92, file.end(), uint8_t(1)); // a tune without an end
        writeLE16(&file[test::kWofData + change.offset], change.value);
        Program program;
        program.vowels = "kept";
        const Error e = readProgram(file, program);
        CHECK(e && e.message.find("1987") != std::string::npos && program.vowels == "kept");
    }
    // One too small to have them, one cut short, and one that isn't a program.
    Bytes file = test::wofProgram();
    Program program;
    file.resize(512);
    CHECK(readProgram(file, program));
    writeLE16(&file[2], 0);
    writeLE16(&file[4], 1);
    CHECK(readProgram(file, program));
    CHECK(readProgram({}, program));
}

void testPictures() {
    std::vector<Surface> pictures;
    // 4 + 5 * 75 bytes are odd, so each has one more.
    const Bytes wedges = test::wofPictures(6, 20, 75);
    CHECK(wedges.size() == size_t(6) * 380);
    CHECK(!readPictures(wedges, 6, 20, 75, pictures) && pictures.size() == 6);
    CHECK(pictures[5].w == 20 && pictures[5].h == 75);
    CHECK(pictures[2].row(0)[0] == 2 && pictures[5].row(74)[19] == 1);
    // What follows is passed over; too few, or another size, isn't.
    CHECK(!readPictures(wedges, 2, 20, 75, pictures) && pictures.size() == 2);
    CHECK(readPictures(wedges, 7, 20, 75, pictures) && pictures.size() == 2);
    CHECK(readPictures(wedges, 6, 20, 74, pictures) && readPictures(wedges, 6, 24, 75, pictures));
}

void testHostess() {
    Program program;
    CHECK(!readProgram(test::wofProgram(), program));
    Bytes file = test::wofHostess();
    std::vector<HostessPicture> hostess;
    CHECK(!readHostess(file, program.hostess, hostess) && hostess.size() == 20);
    CHECK(hostess[3].picture.w == 4 && hostess[3].picture.h == 2 && hostess[19].picture.w == 8);
    CHECK((Bytes(hostess[3].picture.row(1), hostess[3].picture.row(1) + 4) == Bytes{3, 3, 0, 0}));
    CHECK((Bytes(hostess[3].mask.row(1), hostess[3].mask.row(1) + 4) == Bytes{0, 0, 3, 3}));

    // What's behind shows where the mask says, and what's off the screen is left out.
    Surface screen;
    screen.create(6, 3, PixelFormat::kCLUT8);
    std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(1));
    drawHostess(screen, 1, 2, hostess[2]);
    CHECK((Bytes(screen.row(2), screen.row(2) + 6) == Bytes{1, 2, 2, 1, 1, 1}));
    drawHostess(screen, -1, -1, hostess[3]);
    CHECK((Bytes(screen.row(0), screen.row(0) + 6) == Bytes{3, 1, 1, 1, 1, 1}));
    drawHostess(screen, 5, 0, hostess[0]);
    CHECK(screen.row(0)[5] == 0 && screen.row(1)[5] == 0 && screen.row(1)[4] == 1);
    for (const int away : {-100, 100})
        drawHostess(screen, away, away, hostess[1]);

    file.pop_back();
    CHECK(readHostess(file, program.hostess, hostess) && hostess.size() == 20);
}

void testPuzzles() {
    Bytes file = test::wofPuzzles();
    Puzzles puzzles;
    CHECK(!puzzles.parse(file) && puzzles.count() == 8 && puzzles.games() == 2);
    Puzzle puzzle;
    CHECK(puzzles.read(5, test::kWofKeys, puzzle) && puzzle.category == 5);
    CHECK(puzzle.rows[0] == "  PUZZLE     " && puzzle.rows[1] == "   NUMBER F  " && puzzle.rows[2] == " IT'S MADE-UP");
    CHECK(!puzzles.read(-1, test::kWofKeys, puzzle) && !puzzles.read(8, test::kWofKeys, puzzle));
    CHECK(puzzles.firstDamaged(test::kWofKeys) == -1);

    // The marks, in the file as the game keeps them.
    CHECK(!puzzles.used(0) && puzzles.used(1) && !puzzles.used(-1) && !puzzles.used(2));
    puzzles.setUsed(0, true);
    puzzles.setUsed(1, false);
    puzzles.setUsed(2, true);
    CHECK(puzzles.used(0) && !puzzles.used(1) && puzzles.bytes()[2] == 1);
    const Bytes marks = puzzles.marks();
    puzzles.setUsed(0, false);
    file[2] = 0;
    CHECK(puzzles.bytes() == file);
    // By themselves, taken again; not if they're cut short, or of another number of puzzles.
    CHECK(marks.size() == 34 && !puzzles.takeMarks(marks) && puzzles.used(0) && !puzzles.used(1));
    CHECK(puzzles.takeMarks({}) && puzzles.takeMarks(std::span(marks).first(33)) && puzzles.used(0));
    Bytes others = marks;
    others[0] = 12;
    others[2] = 0;
    CHECK(!puzzles.takeMarks(others) && puzzles.used(0) && puzzles.count() == 8);
    puzzles.setUsed(0, false);

    // A letter that can't be on the board, and a category there isn't.
    constexpr size_t kPuzzle = 52;
    Bytes damaged = file;
    damaged[200 + 3 * kPuzzle + 20] ^= 0x80;
    CHECK(!puzzles.parse(damaged) && puzzles.firstDamaged(test::kWofKeys) == 3);
    damaged = file;
    damaged[200 + 2 * kPuzzle] = 'K' ^ test::kWofKeys[0];
    CHECK(!puzzles.parse(damaged) && puzzles.firstDamaged(test::kWofKeys) == 2);

    // Not as many as it says, too few for a game, and more games than there are marks for.
    damaged.pop_back();
    CHECK(puzzles.parse(damaged) && puzzles.count() == 8);
    CHECK(puzzles.parse({}) && puzzles.parse(Bytes(200, 0)));
    Bytes many(200 + 257 * 4 * kPuzzle, 0);
    writeLE16(many.data(), 257 * 4);
    CHECK(puzzles.parse(many));
}

void testChampions() {
    const std::vector<Champion> list = {{"TENLETTERS", 3, 1234567}, {"ANN", 1, 200}};
    const Bytes file = writeChampions(list);
    CHECK(file.size() == 162 && file[0] == 2 && file[2 + 16 + 3] == 0 && file[2 + 2 * 16] == ' ');
    std::vector<Champion> read;
    CHECK(!readChampions(file, read) && read.size() == 2);
    CHECK(read[0].name == "TENLETTERS" && read[0].visits == 3 && read[0].winnings == 1234567);
    CHECK(read[1].name == "ANN" && read[1].visits == 1 && read[1].winnings == 200);
    CHECK(!readChampions(writeChampions({}), read) && read.empty());
    // Ten at most, and names of ten letters.
    CHECK(!readChampions(writeChampions(std::vector<Champion>(12, {"MORE THAN TEN", 1, 1})), read));
    CHECK(read.size() == 10 && read[9].name == "MORE THAN ");

    Bytes damaged = file;
    damaged[0] = 11;
    CHECK(readChampions(damaged, read) && read.size() == 10);
    CHECK(readChampions({}, read) && readChampions(Bytes(file.begin(), file.begin() + 33), read));
}

void testGameData(const std::filesystem::path &tmp) {
    test::makeWof(tmp / "game");
    GameData data;
    CHECK(!data.open(tmp / "game"));
    // A round's wheel is in the file in order, its wedges from the last to the first.
    CHECK(data.wheels[2].size() == size_t(kWheelPictures) && data.wheels[1][3].row(0)[0] == 3);
    CHECK(data.wedges[0].size() == size_t(kWedges) && data.wedges[1][0].row(0)[0] == 3 &&
          data.wedges[1][23].row(0)[0] == 0);
    CHECK(data.championsHeading.w == 320 && data.hostess.size() == 20 && data.puzzles.games() == 2);
    CHECK(data.champions.empty());
    CHECK(wedgeAt(0) == 0 && wedgeAt(1) == 0 && wedgeAt(46) == 23 && wedgeAt(47) == 23);
    test::writeBytes(tmp / "game" / "clist.dat", writeChampions(std::vector<Champion>{{"ANN", 1, 200}}));
    CHECK(!data.open(tmp / "game") && data.champions.size() == 1);
    std::filesystem::remove(tmp / "game" / "clist.dat");
    CHECK(!data.open(tmp / "game") && data.champions.empty());

    // The file at fault is named, damaged or missing.
    for (const char *name :
         {"MENU.EXE", "WHEELS.DAT", "VALUES.DAT", "GIRL.DAT", "CHAMPS.DAT", "ANSWERS.DAT", "CLIST.DAT"}) {
        test::makeWof(tmp / name);
        test::writeBytes(tmp / name / name, {'x'});
        const Error damaged = data.open(tmp / name);
        CHECK(damaged && damaged.message.starts_with(name));
        std::filesystem::remove(tmp / name / name);
        const Error missing = data.open(tmp / name);
        CHECK(std::string(name) == "CLIST.DAT" ? !missing : missing && missing.message.starts_with(name));
    }
}

void testDamaged() {
    test::eachDamaged(test::wofPictures(3, 20, 75), 2000, [](const Bytes &copy) {
        std::vector<Surface> pictures;
        (void)readPictures(copy, 3, 20, 75, pictures);
    });
    test::eachDamaged(test::wofPuzzles(), 2000, [](const Bytes &copy) {
        Puzzles puzzles;
        if (!puzzles.parse(copy))
            (void)puzzles.firstDamaged(test::kWofKeys);
    });
    test::eachDamaged(writeChampions({}), 2000, [](const Bytes &copy) {
        std::vector<Champion> champions;
        (void)readChampions(copy, champions);
    });
    // Its tables alone, as the rest of the program is never looked at.
    const Bytes whole = test::wofProgram();
    test::eachDamaged(Bytes(whole.begin() + test::kWofData, whole.end()), 500, [&](const Bytes &copy) {
        Bytes file = whole;
        std::copy(copy.begin(), copy.end(), file.begin() + test::kWofData);
        Program program;
        std::vector<HostessPicture> hostess;
        if (!readProgram(file, program)) {
            (void)program.texts();
            (void)readHostess(test::wofHostess(), program.hostess, hostess);
        }
    });
}

} // namespace

static const test::Suite kSuite("wof.unit.formats",
                                {{"program", [](const std::filesystem::path &) { testProgram(); }},
                                 {"another program", [](const std::filesystem::path &) { testOtherProgram(); }},
                                 {"pictures", [](const std::filesystem::path &) { testPictures(); }},
                                 {"hostess", [](const std::filesystem::path &) { testHostess(); }},
                                 {"puzzles", [](const std::filesystem::path &) { testPuzzles(); }},
                                 {"champions", [](const std::filesystem::path &) { testChampions(); }},
                                 {"game data", testGameData},
                                 {"damaged files", [](const std::filesystem::path &) { testDamaged(); }}});
