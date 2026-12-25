// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading a saved game.

#include "engines/agi/formats/save.h"

#include "common/bytes.h"
#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::agi;

namespace {

void addPart(test::Bytes &out, const test::Bytes &part) {
    test::addLE16(out, part.size());
    out.insert(out.end(), part.begin(), part.end());
}

/** The interpreter's memory as a save has it, addressed as it is there: from 2. */
struct Memory {
    test::Bytes bytes = test::Bytes(1505);

    void byte(size_t address, uint8_t value) { bytes[address - 2] = value; }
    void word(size_t address, uint16_t value) { writeLE16(&bytes[address - 2], value); }
    void text(size_t address, std::string_view value) {
        std::ranges::copy(value, bytes.begin() + ptrdiff_t(address - 2));
    }
};

/** A saved game with something in each of its parts. */
test::Bytes madeUpSave(uint16_t eventsUsed = 6) {
    Memory memory;
    memory.text(0x2, "TEST");
    memory.byte(0x9, 12);         // variable 0
    memory.byte(0x9 + 255, 34);   // and the last
    memory.byte(0x109 + 1, 0x40); // flag 9
    memory.word(0x129, 0x5678);
    memory.word(0x12b, 0x1);
    memory.word(0x12d, 36);
    memory.word(0x139, 1);
    memory.word(0x13b, 12);
    memory.word(0x143, eventsUsed);
    memory.word(0x145, 0x3b00);
    memory.word(0x147, 2);
    memory.word(0x145 + 38 * 4, 27);
    memory.word(0x147 + 38 * 4, 9);
    memory.text(0x20d + 23 * 40, "the last string");

    test::Bytes figures(43 * 2);
    uint8_t *second = &figures[43];
    second[0] = 3;
    second[2] = 1;
    writeLE16(second + 3, 100);
    writeLE16(second + 5, 150);
    second[7] = 8;
    second[0xa] = 1;
    second[0xe] = 5;
    second[0x1e] = 2;
    second[0x1f] = 4;
    second[0x21] = 7;
    second[0x22] = 2;
    second[0x24] = 13;
    writeLE16(second + 0x25, kDrawn | kFixedLoop);

    test::Bytes out(31);
    std::ranges::copy(std::string_view("My game"), out.begin());
    addPart(out, memory.bytes);
    addPart(out, figures);
    addPart(out, {3, 0, 7, 'c', 'u', 'p', 0});
    addPart(out, {1, 8, 5, 0, 40, 2, 3, 128, 37, 0x4f, 2, 12, 99, 99});
    addPart(out, {0, 0, 0, 0, 12, 0, 0x34, 0x12, 0xff, 0xff, 0, 0});
    return out;
}

void testState() {
    const test::Bytes bytes = madeUpSave();
    SavedGame game;
    CHECK(!parseSave(bytes, game));
    CHECK(game.size == bytes.size());
    CHECK(game.description == "My game" && game.gameId == "TEST");
    CHECK(game.variables[0] == 12 && game.variables[1] == 0 && game.variables[255] == 34);
    CHECK(game.gameFlags[9] && std::ranges::count(game.gameFlags, true) == 1);
    CHECK(game.ticks == 0x15678);
    CHECK(game.horizon == 36 && game.playerControl && game.picture == 12);
    CHECK(game.strings[23] == "the last string" && game.strings[0].empty());
    CHECK(game.keys.size() == 2);
    CHECK(game.keys.size() == 2 && game.keys[0].key == 0x3b00 && game.keys[0].controller == 2);
    CHECK(game.keys.size() == 2 && game.keys[1].key == 27 && game.keys[1].controller == 9);
}

void testParts() {
    SavedGame game;
    CHECK(!parseSave(madeUpSave(), game));
    CHECK(game.figures.size() == 2 && game.items.size() == 1 && game.events.size() == 3 && game.starts.size() == 2);
    if (game.figures.size() != 2 || game.items.size() != 1 || game.events.size() != 3 || game.starts.size() != 2)
        return;
    const SavedFigure &figure = game.figures[1];
    CHECK(figure.number == 1 && figure.x == 100 && figure.y == 150);
    CHECK(figure.view == 8 && figure.loop == 1 && figure.cel == 5);
    CHECK(figure.stepTime == 3 && figure.stepSize == 2 && figure.cycleTime == 4);
    CHECK(figure.direction == 7 && figure.motion == Motion::kFollowPlayer && figure.priority == 13);
    CHECK(figure.flags == (kDrawn | kFixedLoop));
    CHECK(game.items[0].name == "cup" && game.items[0].room == 7);
    CHECK(game.events[0].kind == SavedEvent::Kind::kLoadView && game.events[0].number == 8);
    CHECK(game.events[1].kind == SavedEvent::Kind::kAddToPicture);
    CHECK((game.events[1].added == std::array<uint8_t, 6>{40, 2, 3, 128, 37, 0x4f}));
    CHECK(game.events[2].kind == SavedEvent::Kind::kLoadPicture && game.events[2].number == 12);
    CHECK(game.starts[1].logic == 12 && game.starts[1].offset == 0x1234);
}

void testDamaged() {
    const test::Bytes whole = madeUpSave();
    SavedGame game;
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(parseSave(std::span(whole).first(size), game));
    // More events than there's room for; add.to.pic's cut off; one of no kind there is.
    CHECK(parseSave(madeUpSave(8), game));
    CHECK(parseSave(madeUpSave(3), game));
    CHECK(parseSave(madeUpSave(7), game));
    // Another interpreter's memory, a byte longer.
    test::Bytes other = whole;
    ++other[31];
    other.insert(other.begin() + 33, 0);
    CHECK(parseSave(other, game));
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.save",
                                        {
                                            {"state", [](const std::filesystem::path &) { testState(); }},
                                            {"parts", [](const std::filesystem::path &) { testParts(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
