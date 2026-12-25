// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/notes_screen.h"

#include <cstdint>
#include <string>

namespace reluva::cluemd {

namespace {

// Where each card's line starts, in cells, by its number less one: the
// rooms on the right, the suspects and the weapons on the left, each of
// them by the alphabet (ds:0321).
constexpr int kLeftColumn = 1;
constexpr int kRightColumn = 20;
constexpr int kRowsOf[] = {12, 8,  10, 3,  6,  5,  14, 4, 7, 13, 11, 9, // rooms
                           3,  4,  5,  11, 12, 6,  9,  7, 8, 10,        // suspects
                           15, 21, 14, 18, 20, 16, 17, 19};             // weapons
constexpr size_t kNameWidth = 15;
constexpr int kBoxWidth = 3;
constexpr uint8_t kNameColour = 3;
constexpr uint8_t kBoxColour = 2;
constexpr int kExitColumn = 24;
constexpr int kExitRow = 17;
constexpr int kExitWidth = 8;

int columnOf(size_t card) {
    return card < size_t(kRooms) ? kRightColumn : kLeftColumn;
}

const std::string &nameOf(const GameText &text, size_t card) {
    if (card < size_t(kRooms))
        return text.rooms[card];
    card -= size_t(kRooms);
    return card < size_t(kSuspects) ? text.suspects[card] : text.weapons[card - size_t(kSuspects)];
}

void drawBox(Canvas &canvas, size_t card, char mark) {
    canvas.write(columnOf(card) + int(kNameWidth), kRowsOf[card], kBoxColour, std::string("[") + mark + ']');
}

char nextMark(char mark) {
    switch (mark) {
    case kNoMark:
        return kUnsureMark;
    case kUnsureMark:
        return kSeenMark;
    case kSeenMark:
        return kGuiltyMark;
    case kOwnMark:
        return kOwnMark;
    default:
        return kNoMark;
    }
}

} // namespace

Outcome showNotes(Desk &desk, Seat &seat) {
    const GameText &text = desk.data().program.text;
    Canvas &canvas = desk.stage().canvas();
    desk.clear();
    for (size_t card = 0; card < seat.notes.size(); ++card) {
        std::string name = nameOf(text, card);
        name.resize(kNameWidth, '.');
        canvas.write(columnOf(card), kRowsOf[card], kNameColour, name);
        drawBox(canvas, card, seat.notes[card]);
    }
    canvas.write(kExitColumn, kExitRow, kBoxColour, message(text, Message::kExit));

    for (;;) {
        if (const Outcome outcome = desk.wait(); outcome != Outcome::kGoOn)
            return outcome;
        const Point cell = {desk.stage().pointer().x / kLetterSize, desk.stage().pointer().y / kLetterSize};
        if (Cells(kExitColumn, kExitRow, kExitColumn + kExitWidth, kExitRow + 1).contains(cell))
            return Outcome::kGoOn;
        for (size_t card = 0; card < seat.notes.size(); ++card) {
            const int box = columnOf(card) + int(kNameWidth);
            if (cell.y != kRowsOf[card] || cell.x < box || cell.x >= box + kBoxWidth)
                continue;
            seat.notes[card] = nextMark(seat.notes[card]);
            drawBox(canvas, card, seat.notes[card]);
        }
    }
}

} // namespace reluva::cluemd
