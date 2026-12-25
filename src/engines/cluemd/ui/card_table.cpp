// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/card_table.h"

#include <utility>

namespace reluva::cluemd {

namespace {

// Where each layout has its cards and its [ Exit ] (ds:0469).
struct Places {
    int perRow;
    Point first;
    Point step;
    Point exit;
};
constexpr Places kPlaces[] = {
    {6, {16, 24}, {48, 96}, {128, 88}},
    {5, {16, 16}, {64, 96}, {128, 88}},
    {3, {32, 16}, {96, 0}, {112, 104}},
};
constexpr int kExitWidth = 64;
constexpr uint8_t kExitColour = 2;

// Where each prompt is, in cells (ds:0429).
constexpr Point kPromptCells[] = {{9, 12}, {10, 10}, {7, 11}, {8, 11}, {7, 12}, {7, 11}, {9, 11}};
constexpr uint8_t kPromptColour = 3;

} // namespace

CardTable::CardTable(Desk &desk, Layout layout, std::vector<uint8_t> cards, Prompt prompt)
    : _desk(desk), _layout(layout), _cards(std::move(cards)), _prompt(prompt) {
}

Point CardTable::position(int place) const {
    const Places &places = kPlaces[size_t(_layout)];
    return {places.first.x + place % places.perRow * places.step.x,
            places.first.y + place / places.perRow * places.step.y};
}

void CardTable::draw(bool exit) {
    _desk.clear();
    for (int i = 0; i < int(_cards.size()); ++i)
        put(i, _cards[size_t(i)]);
    Canvas &canvas = _desk.stage().canvas();
    const GameText &text = _desk.data().program.text;
    if (exit) {
        const Point at = kPlaces[size_t(_layout)].exit;
        canvas.write(at.x / kLetterSize, at.y / kLetterSize, kExitColour, message(text, Message::kExit));
    }
    if (_prompt != Prompt::kNone) {
        const Point cell = kPromptCells[size_t(_prompt)];
        canvas.write(cell.x, cell.y, kPromptColour, text.prompts[size_t(_prompt)]);
    }
}

void CardTable::put(int place, uint8_t card) {
    const Point at = position(place);
    _desk.stage().canvas().picture(_desk.data().pictures.cards[card], at.x, at.y);
}

int CardTable::cardAt(Point pixel) const {
    for (int i = 0; i < int(_cards.size()); ++i) {
        const Point at = position(i);
        if (Rect(at.x, at.y, at.x + kCardW, at.y + kCardH).contains(pixel))
            return i;
    }
    return -1;
}

bool CardTable::exitAt(Point pixel) const {
    const Point at = kPlaces[size_t(_layout)].exit;
    return Rect(at.x, at.y, at.x + kExitWidth, at.y + kLetterSize).contains(pixel);
}

Outcome CardTable::choose(int &chosen) {
    for (;;) {
        if (const Outcome outcome = _desk.wait(); outcome != Outcome::kGoOn)
            return outcome;
        chosen = cardAt(_desk.stage().pointer());
        if (chosen >= 0)
            return Outcome::kGoOn;
    }
}

} // namespace reluva::cluemd
