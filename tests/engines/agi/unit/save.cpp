// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading a saved game, and writing one.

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
    memory.word(0x131, 10); // the block
    memory.word(0x133, 20);
    memory.word(0x135, 30);
    memory.word(0x137, 40);
    memory.word(0x13d, 1);
    memory.word(0x13f, 15);
    memory.word(0x141, 7);
    memory.word(0x139, 1);
    memory.word(0x13b, 12);
    memory.word(0x143, eventsUsed);
    memory.word(0x145, 0x3b00);
    memory.word(0x147, 2);
    memory.word(0x145 + 38 * 4, 27);
    memory.word(0x147 + 38 * 4, 9);
    memory.text(0x20d + 23 * 40, "the last string");
    memory.word(0x5cf, 0xff);
    memory.word(0x5d1, 0x8f);
    memory.word(0x5d3, 1);
    memory.word(0x5d5, 23);
    memory.word(0x5d7, '_');
    memory.word(0x5d9, 1);
    memory.word(0x5db, 21);
    memory.word(0x5dd, 1);
    memory.word(0x5df, 22);

    test::Bytes figures(43 * 2);
    uint8_t *second = &figures[43];
    second[0] = 3;
    second[1] = 2;
    second[2] = 1;
    writeLE16(second + 3, 100);
    writeLE16(second + 5, 150);
    second[7] = 8;
    second[0xa] = 1;
    second[0xe] = 5;
    writeLE16(second + 0x16, 98);
    writeLE16(second + 0x18, 149);
    writeLE16(second + 0x1a, 12);
    writeLE16(second + 0x1c, 30);
    second[0x1e] = 2;
    second[0x1f] = 4;
    second[0x20] = 1;
    second[0x21] = 7;
    second[0x22] = 2;
    second[0x23] = 3;
    second[0x24] = 13;
    writeLE16(second + 0x25, kDrawn | kFixedLoop);
    second[0x27] = 14;
    second[0x2a] = 5;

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
    CHECK((game.block.left == 10 && game.block.top == 20 && game.block.right == 30 && game.block.bottom == 40));
    CHECK(game.mostEvents == 7);
    CHECK(game.text.onWhite && game.text.foreground == 0 && game.text.typing && game.text.typingRow == 23);
    CHECK(game.text.cursor == '_' && game.text.statusShown && game.text.statusRow == 21 && game.text.pictureRow == 1);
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
    CHECK(figure.stepTime == 3 && figure.stepSize == 2 && figure.celTime == 4);
    CHECK(figure.direction == 7 && figure.motion == Motion::kFollowPlayer && figure.priority == 13);
    CHECK(figure.flags == (kDrawn | kFixedLoop));
    CHECK(figure.lastX == 98 && figure.lastY == 149 && figure.width == 12 && figure.height == 30);
    CHECK(figure.stepsLeft == 2 && figure.celsLeft == 1 && figure.cycling == Cycling::kBackward);
    CHECK((figure.told == std::array<uint8_t, 4>{14, 0, 0, 5}));
    CHECK(game.items[0].name == "cup" && game.items[0].room == 7);
    CHECK(game.events[0].kind == SavedEvent::Kind::kLoadView && game.events[0].number == 8);
    CHECK(game.events[1].kind == SavedEvent::Kind::kAddToPicture);
    CHECK((game.events[1].added == std::array<uint8_t, 6>{40, 2, 3, 128, 37, 0x4f}));
    CHECK(game.events[2].kind == SavedEvent::Kind::kLoadPicture && game.events[2].number == 12);
    CHECK(game.starts[1].logic == 12 && game.starts[1].offset == 0x1234);
}

void testWriting() {
    const test::Bytes bytes = madeUpSave();
    SavedGame game;
    CHECK(!parseSave(bytes, game));
    game.starts.pop_back(); // what follows its end in the file
    game.mostEvents = 7;
    const test::Bytes written = writeSave(game);
    // What was in the made-up one after the end of the last two parts isn't written.
    const size_t events = bytes.size() - 14 - 2;
    // The keys are written together, without the empty places between them.
    constexpr size_t kKeys = 33 + 0x145 - 2;
    constexpr size_t kAfterKeys = kKeys + 39 * 4;
    CHECK(written.size() > events);
    for (size_t i = 0; i < std::min(events, written.size()); ++i)
        CHECK(written[i] == bytes[i] || (i >= kKeys && i < kAfterKeys));
    SavedGame again;
    CHECK(!parseSave(written, again) && again.size == written.size());
    CHECK(again.events.size() == 3 && again.starts.size() == 1 && writeSave(again) == written);
    CHECK(readSaveHeader(written).description == "My game" && readSaveHeader(written).gameId == "TEST");
    CHECK(readSaveHeader(std::span(written).first(39)).gameId.empty());
    // A name and strings longer than there's room for are cut.
    game.description = std::string(40, 'd');
    game.strings[0] = std::string(50, 's');
    CHECK(!parseSave(writeSave(game), again));
    CHECK(again.description == std::string(30, 'd') && again.strings[0] == std::string(39, 's'));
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
    // A figure that goes in a ninth direction, moves in a fifth way, or changes its cels in one.
    constexpr size_t kSecondFigure = 33 + 1505 + 2 + 43;
    for (const auto &[field, value] : {std::pair(0x21, 9), {0x22, 4}, {0x23, 4}}) {
        test::Bytes changed = whole;
        CHECK(!parseSave(changed, game));
        changed[kSecondFigure + size_t(field)] = uint8_t(value);
        CHECK(parseSave(changed, game));
    }
    // Room for more events than are in the file; and more events than a file can have.
    test::Bytes roomier = whole;
    ++roomier[33 + 0x141 - 2];
    CHECK(parseSave(roomier, game));
    game = {};
    game.events.resize(0x8000);
    CHECK(writeSave(game).empty());
    game.events.pop_back();
    CHECK(!writeSave(game).empty());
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
                                            {"writing", [](const std::filesystem::path &) { testWriting(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
