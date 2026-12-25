// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Carmen Sandiego keeps in its program: the texts, the font, the mouse
// pointer, and the title's colours and animation.

#include "engines/carmen/formats/animation.h"
#include "engines/carmen/formats/font.h"
#include "engines/carmen/formats/program.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <span>

using namespace reluva;

namespace {

void testFont() {
    const std::vector<uint8_t> bytes = test::makeCarmenFont();
    carmen::Font font;
    CHECK(!carmen::readFont(bytes, font));
    CHECK(font.ascent == 7 && font.descent == 2 && font.lineGap == 1 && font.spacing == 1);
    CHECK(font.characters.size() == 3 && !font.find('@') && !font.find('D') && !font.find(0));
    const auto *a = font.find('A');
    CHECK(a && a->width == 3 && a->height == 2);
    CHECK(a && a->pixel(0, 0) && !a->pixel(1, 0) && a->pixel(2, 0) && !a->pixel(0, 1) && a->pixel(1, 1));
    // Two bytes a row: the ninth pixel is the second's first.
    const auto *b = font.find('B');
    CHECK(b && b->width == 9 && b->height == 1 && b->pixel(0, 0) && !b->pixel(7, 0) && b->pixel(8, 0));
    const auto *space = font.find('C');
    CHECK(space && space->width == 2 && space->height == 0);

    for (size_t size = 0; size < bytes.size(); ++size)
        CHECK(carmen::readFont(std::span(bytes).first(size), font));
    std::vector<uint8_t> bad = bytes;
    bad[1] = 'A' - 1; // ends before it starts
    CHECK(carmen::readFont(bad, font));
    bad = bytes;
    bad[20] = 2; // 'A' isn't two bytes wide
    CHECK(carmen::readFont(bad, font));
    // One that couldn't be read leaves the last as it was.
    CHECK(font.characters.size() == 3);
}

void testAnimation() {
    const std::vector<uint8_t> bytes = test::makeAnimation();
    carmen::Animation animation;
    CHECK(!carmen::readAnimation(bytes, animation));
    CHECK(animation.area == Rect(8, 58, 312, 117) && animation.seeThrough && !animation.background);
    CHECK(animation.steps.size() == 4 && animation.steps[0].op == carmen::Animation::Op::kFrames);
    CHECK(animation.steps[0].args[2] == 3 && animation.steps[3].args[1] == 9);
    CHECK((carmen::Animation::Step{carmen::Animation::Op::kX, {0, 0xfe, 0xff}}.word(1) == -2));

    for (size_t size = 0; size < bytes.size(); ++size)
        CHECK(carmen::readAnimation(std::span(bytes).first(size), animation));
    std::vector<uint8_t> bad = bytes;
    bad[10] = 14; // no such step
    CHECK(carmen::readAnimation(bad, animation) && animation.steps.size() == 4);
}

void testProgram(const std::filesystem::path &tmp) {
    const carmen::Release release = test::makeCarmen(tmp);
    carmen::Program program;
    CHECK(program.text(carmen::Text::kAbout).empty());
    CHECK(!program.open(tmp / carmen::kProgram, release.program));
    CHECK(program.font().find('B') && program.text(carmen::Text::kAbout) == "Made up\rVersion test");

    const carmen::Pointer &pointer = program.pointer();
    CHECK(pointer.hotX == 1 && pointer.hotY == 2 && pointer.inside[2] == 0x4000 && pointer.around[1] == 0x1fff);
    CHECK(program.titleGlow()[25].r == carmen::vgaColor(25, 0, 0).r && program.titleGlow()[25].g == 0);
    CHECK(program.scene(carmen::Scene::kTitle).at(0).steps.size() == 4);

    using carmen::TextGroup;
    CHECK(program.text(TextGroup::kFloors, 2) == "AB" && program.text(TextGroup::kSuspects, 15) == "Hugo Mann");
    CHECK(program.text(TextGroup::kFloors, 4).empty() && program.text(TextGroup::kFloors, -1).empty());
    CHECK(program.beep() == test::makeBeep(10) && program.promotions()[6] == 80);
    CHECK(program.pages()[0] == 10 && program.pages()[23] == 240);
    CHECK(program.scene(carmen::Scene::kLab).at(0).steps.size() == 5);
    CHECK(program.scene(carmen::Scene::kLounge).at(2).steps.size() == 4);
    CHECK(program.menu(carmen::Menu::kSearch).size() == 4 && program.menu(carmen::Menu::kSearch)[3] == "AAAA");
    CHECK(program.menu(carmen::Menu::kDossiers, 3)[1] == "BAAAA");
    CHECK(program.suspects().size() == 16);
    CHECK((program.suspects()[5].traits == std::array<uint8_t, 5>{2, 3, 1, 2, 2}));
    CHECK(program.hours(6).middle == 46 && program.hours(6).spread == 2);

    CHECK(program.open(tmp / "NONE.EXE", release.program));
    CHECK(program.open(tmp / "CAR4.DAT", release.program));
    // Another release's places.
    carmen::ProgramLayout wrong = release.program;
    wrong.font = 0x4000;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.pointerSegment = 0xffff;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.titleGlow = wrong.texts[carmen::Text::kAbout]; // letters are brighter than any colour
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.scenes[carmen::Scene::kTitle] = {0xffff};
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.suspects = wrong.texts[carmen::Text::kAbout]; // letters, higher than any kind of a trait
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong.suspects = 0xffff;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.hours = wrong.hoursSpread; // none left for some
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong.hours = 0xffff;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.menus[carmen::Menu::kData] = {0x100};
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.beep = 0x200;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.promotions = wrong.texts[carmen::Text::kAbout]; // letters, not in order
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.pages = wrong.texts[carmen::Text::kAbout];
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong.pages = 0xffff;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    wrong = release.program;
    wrong.textGroups[TextGroup::kFloors].at = 0x100;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    for (const uint16_t place : {0x100, 0xffff}) { // nothing written, past the end
        wrong = release.program;
        wrong.texts[carmen::Text::kAbout] = place;
        CHECK(program.open(tmp / carmen::kProgram, wrong));
    }
}

} // namespace

static const test::Suite kSuite("carmen.unit.program",
                                {{"font", [](const std::filesystem::path &) { testFont(); }},
                                 {"animation", [](const std::filesystem::path &) { testAnimation(); }},
                                 {"program", testProgram}});
