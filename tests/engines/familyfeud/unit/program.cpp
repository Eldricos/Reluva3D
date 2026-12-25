// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The tables, tunes and words in menu.exe
// (docs/engines/familyfeud/formats/menu-exe.md), in one made up.

#include "engines/familyfeud/formats/program.h"
#include "tests/engines/familyfeud/files.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

void testTables(const std::filesystem::path & /*tmp*/) {
    Program program;
    CHECK(!program.load(test::MadeUpProgram().file));
    CHECK(program.peopleSize() == 10 * test::kMadeUpFrames * test::kMadeUpPerson);
    const Person &boy = program.people()[4];
    CHECK(boy.frames == test::kMadeUpFrames && boy.picture.y == 18 && boy.picture.x == 32 && boy.picture.rows == 8);
    CHECK(boy.picture.rowBytes == 2 && boy.picture.offset == 4 * test::kMadeUpFrames * test::kMadeUpPerson);
    CHECK(boy.frame(1).offset == boy.picture.offset + test::kMadeUpPerson && boy.frame(1).x == 32);
    CHECK(program.turningFrames(1)[7] == 15 && program.gladFrames(1)[0] == 8 && program.sorryFrames(0)[6] == 8);

    const FaceOffMember &sister = program.faceOffMembers()[3];
    CHECK(std::string(sister.file) == "sisf.cut" && sister.fileSize == 40);
    CHECK(program.faceOffMembers()[0].standing[1].size() == 3 && sister.standing[0].size() == 4);
    CHECK(sister.standing[0][3].x == 20 && sister.standing[0][3].offset == 12 && sister.standing[0][3].y == 52);
    CHECK(sister.standing[1][3].x == 240 && sister.standing[1][3].offset == 32);
    // The second move is of the other family's.
    CHECK(sister.moves[0].size() == 2 && sister.moves[0][0].offset == 16 && sister.moves[0][1].offset == 36);
    CHECK(sister.moves[1][0].offset == 36 && sister.moves[1][0].x == 32);

    CHECK(program.computerNames()[0] == "ONES" && program.computerNames()[4] == "FIVES");
    CHECK(program.memberNames()[0] == "MA" && program.memberNames()[4] == "AUNT");
    for (size_t i = 0; i < size_t(Message::kCount); ++i)
        CHECK(program.message(Message(i)) == test::MadeUpProgram::madeUpMessage(i));
    CHECK(program.openers()[0].empty() && program.openers()[5] == "SHOW ME ");
    CHECK(program.letterSwaps() == std::vector<std::string>({"XY", "VW"}));
    CHECK(program.pairSwaps().size() == 3 && program.pairSwaps()[2] == "ZZSS");
}

void testTunes(const std::filesystem::path & /*tmp*/) {
    Program program;
    CHECK(!program.load(test::MadeUpProgram().file));
    // 43, 21 and 86 of the 43 units to a second, each to the nearest of 64.
    const Tune &title = program.tune(TuneId::kTitle);
    CHECK(title.notes.size() == 3 && !title.loops);
    CHECK(title.notes[0].divisor == 4000 && title.notes[0].ticks == 64);
    CHECK(title.notes[1].divisor == 0 && title.notes[1].ticks == 31 && title.notes[2].ticks == 128);
    const Tune &theme = program.tune(TuneId::kTheme);
    CHECK(theme.loops && theme.notes.size() == 1 && theme.notes[0].ticks == 64);
    CHECK(program.tune(TuneId::kKey).notes.size() == 1);
}

// Another release's program would have other things in the tables' places.
void testOthers(const std::filesystem::path & /*tmp*/) {
    Program program;
    const struct {
        size_t at;
        int value;
        const char *what;
    } kWrong[] = {
        {0x14FA, 0, "people's sizes"},
        {0x14FA + 6, 7, "people's sizes"},
        {0x155E + 6, 1, "people's sizes"},
        {0x14FA + 90, 2, "people's moves"},
        {0x1586 + 4, 50, "people's moves"},
        {0x15C2 + 26, 50, "people's moves"},
        {0x15DE, 20, "face-off's pictures"},
        {0x15DE, 38, "face-off's moves"},
        {0x15E6 + 2, 0, "face-off's moves"},
        {0x15EE + 6, 21, "face-off's moves"},
        {0x1692 + 10, 2, "face-off's moves"},
        {0x479 + 2, 0x4A1, "family members' names"},
        {0x4A2 + 8, 0x4A1, "computer's names"},
        {0x4E0, 0x4E0, "questions' openings"},
        {0x4E2, 0xFFFF, "questions' openings"},
        {0x516, 0x3006, "letters it exchanges"},
        {0x58E + 6, 0x4E1, "letters it exchanges"},
        {0x2536, 0, "its messages"},
        {0x25A7, 0x0741, "its messages"},
        {0x114 + 2, 0, "tunes"},
        {0x878 + 2, 255, "tunes"},
    };
    for (const auto &[at, value, what] : kWrong) {
        test::MadeUpProgram made;
        made.words(at, {value});
        const Error err = program.load(made.file);
        CHECK(err && err.message.find(what) != std::string::npos);
    }
    std::vector<uint8_t> file = test::MadeUpProgram().file;
    file[0] = 'N';
    CHECK(program.load(file).message == "it isn't a DOS program");
    file[0] = 'M';
    file.resize(test::MadeUpProgram::kDataAt + 0x2000);
    CHECK(program.load(file));
    file.resize(300);
    CHECK(program.load(file).message == "it's too short to be the release Reluva knows");
    CHECK(program.load({}));
    // Damage only to what's read, so that most of it counts.
    const std::vector<uint8_t> whole = test::MadeUpProgram().file;
    const std::vector<uint8_t> tables(whole.begin() + test::MadeUpProgram::kDataAt, whole.end());
    test::eachDamaged(tables, 1000, [&](const std::vector<uint8_t> &damaged) {
        file.assign(whole.begin(), whole.begin() + test::MadeUpProgram::kDataAt);
        file.insert(file.end(), damaged.begin(), damaged.end());
        (void)program.load(file);
    });
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.program",
                                {{"tables", testTables}, {"tunes", testTunes}, {"other programs", testOthers}});
