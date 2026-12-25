// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's folder opened as a whole.

#include "engines/familyfeud/game_data.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

void testOpening(const std::filesystem::path &tmp) {
    test::makeFamilyFeud(tmp);
    GameData data;
    CHECK(!data.open(tmp));
    CHECK(data.smallFont().count() == 95 && data.largeFont().pixel('!', 7, 0));
    const Surface title = data.picture(PictureId::kTitle);
    CHECK(title.w == 224 && title.h == 144);
    CHECK(data.person(9, 1).w == 8 && data.person(9, 1).h == 8);
    const FaceOffMember &dad = data.program().faceOffMembers()[0];
    CHECK(data.faceOff(dad, dad.standing[1][0]).w == 4);

    // The fixed ones, ten people, and for each who faces off and each family the parts and the moves.
    const std::vector<NamedPicture> all = data.allPictures();
    CHECK(all.size() == size_t(PictureId::kCount) + size_t(10) * test::kMadeUpFrames + 2 * (3 * 3 + 4) + 2 * 4 * 2);
    CHECK(std::all_of(all.begin(), all.end(), [](const NamedPicture &p) { return p.picture.w > 0; }));

    QuestionFile questions;
    CHECK(!data.questions(false, 46, questions) && questions.sets[0][1].text == "THING 46 1");
    CHECK(!data.questions(true, 30, questions) && questions.sets[1][0].text == "THING 130 5");
    CHECK(data.questions(true, 31, questions).message == "fq31.ff is missing");
}

// f2.cut goes on where f1.cut ends, wherever that is.
void testPeople(const std::filesystem::path &tmp) {
    test::makeFamilyFeud(tmp);
    std::vector<uint8_t> people(10 * test::kMadeUpFrames * test::kMadeUpPerson);
    for (size_t i = 0; i < people.size(); ++i)
        people[i] = uint8_t(i / test::kMadeUpPerson % 4 * 0x55);
    const auto split = people.begin() + (2 * test::kMadeUpFrames + 1) * ptrdiff_t(test::kMadeUpPerson);
    CHECK(writeFile(tmp / "f1.cut", {people.begin(), split}) && writeFile(tmp / "f2.cut", {split, people.end()}));
    GameData data;
    CHECK(!data.open(tmp));
    for (int frame = 0; frame < 10 * test::kMadeUpFrames; ++frame)
        CHECK(data.person(frame / test::kMadeUpFrames, frame % test::kMadeUpFrames).pixels[0] == frame % 4);
    const std::vector<NamedPicture> all = data.allPictures();
    const auto second = std::find_if(all.begin(), all.end(), [](const NamedPicture &p) { return p.file == "f2.cut"; });
    CHECK(second != all.end() && second->spec.offset == 0 && second->name == "Family 1's Brother, Frame 2");
}

void testDamaged(const std::filesystem::path &tmp) {
    const struct {
        const char *file;
        size_t keep;
        const char *message;
    } kWrong[] = {
        {"menu.exe", 100, "menu.exe: it's too short to be the release Reluva knows"},
        {"mono.esi", 200, "mono.esi: it's cut short"},
        {"logo.cut", 8063, "logo.cut is cut short"},
        {"ban.cut", 3359, "ban.cut is cut short"},
        {"sisf.cut", 39, "sisf.cut is cut short"},
    };
    GameData data;
    for (const auto &[file, keep, message] : kWrong) {
        test::makeFamilyFeud(tmp);
        std::filesystem::resize_file(tmp / file, keep);
        CHECK(data.open(tmp).message == message);
        std::filesystem::remove(tmp / file);
        CHECK(data.open(tmp).message == std::string(file) + " is missing");
    }
    test::makeFamilyFeud(tmp);
    std::filesystem::resize_file(tmp / "f1.cut", 100);
    std::filesystem::resize_file(tmp / "f2.cut", 100);
    CHECK(data.open(tmp).message == "f1.cut or f2.cut is cut short");
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.game_data",
                                {{"opening", testOpening}, {"people", testPeople}, {"damaged", testDamaged}});
