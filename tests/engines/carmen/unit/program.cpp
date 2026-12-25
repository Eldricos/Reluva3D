// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Carmen Sandiego keeps in its program: the texts and the font.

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

void testProgram(const std::filesystem::path &tmp) {
    const carmen::Release release = test::makeCarmen(tmp);
    carmen::Program program;
    CHECK(program.text(carmen::Text::kAbout).empty());
    CHECK(!program.open(tmp / carmen::kProgram, release.program));
    CHECK(program.font().find('B') && program.text(carmen::Text::kAbout) == "Made up\rVersion test");

    CHECK(program.open(tmp / "NONE.EXE", release.program));
    CHECK(program.open(tmp / "CAR4.DAT", release.program));
    // Another release's places.
    carmen::ProgramLayout wrong = release.program;
    wrong.font = 0x4000;
    CHECK(program.open(tmp / carmen::kProgram, wrong));
    for (const uint16_t place : {0x100, 0xffff}) { // nothing written, past the end
        wrong = release.program;
        wrong.texts[carmen::Text::kAbout] = place;
        CHECK(program.open(tmp / carmen::kProgram, wrong));
    }
}

} // namespace

static const test::Suite kSuite("carmen.unit.program", {{"font", [](const std::filesystem::path &) { testFont(); }},
                                                        {"program", testProgram}});
