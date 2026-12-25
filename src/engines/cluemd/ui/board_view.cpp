// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/board_view.h"

#include <algorithm>
#include <array>

namespace reluva::cluemd {

namespace {

// The panels' top left corners, and what's in them from there (0152:213a; in
// CGACLUE.EXE, 0156:1c64).
constexpr Point kDiceAt = {256, 24};
constexpr Point kSuggestAt = {256, 152};
constexpr Point kDoneFrom = {8, 4};
struct DicePlaces {
    Point rolling;
    Point numbers[2];
};
constexpr DicePlaces kEgaDice = {{8, 5}, {{16, 7}, {32, 16}}};
constexpr DicePlaces kCgaDice = {{16, 5}, {{20, 6}, {36, 16}}};

// How long the dice, and a token, take to change (05fb:000f, 04b9:000f).
constexpr int kRollFrames = 6;
constexpr int kFlashFrames = 10;

} // namespace

void BoardView::piece(int number, int x, int y) {
    _desk.stage().canvas().overlay(_desk.data().program.pieces[size_t(number)], x, y);
}

void BoardView::token(int number, int position) {
    piece(number, position % Board::kColumns * kLetterSize, position / Board::kColumns * kLetterSize);
}

void BoardView::drawDice() {
    piece(kDicePanel, kDiceAt.x, kDiceAt.y);
    drawRolling(4);
    drawNumbers();
}

void BoardView::drawRolling(int which) {
    const Point from = (_desk.data().display == Display::kEga ? kEgaDice : kCgaDice).rolling;
    piece(kRollingDice + which, kDiceAt.x + from.x, kDiceAt.y + from.y);
}

void BoardView::drawNumbers() {
    const Dice dice = _match.walk.dice();
    const auto &from = (_desk.data().display == Display::kEga ? kEgaDice : kCgaDice).numbers;
    piece(kDiceNumber + dice.first, kDiceAt.x + from[0].x, kDiceAt.y + from[0].y);
    piece(kDiceNumber + dice.second, kDiceAt.x + from[1].x, kDiceAt.y + from[1].y);
}

void BoardView::draw() {
    Canvas &canvas = _desk.stage().canvas();
    canvas.picture(_desk.data().pictures.screens[kBoardScreen], 0, 0);
    canvas.clear(Cells(0, 0, kColumns, 1));
    _desk.menus().draw(canvas);
    if (showDice)
        drawDice();
    if (showSuggest)
        piece(kSuggestPanel, kSuggestAt.x, kSuggestAt.y);
    if (showDone) {
        piece(kDicePanel, kDiceAt.x, kDiceAt.y);
        piece(kTurnDone, kDiceAt.x + kDoneFrom.x, kDiceAt.y + kDoneFrom.y);
    }

    // The tokens (0498:005e), each room's in the order of the suspects, then
    // the way (04b9:01d4), which takes the next standing place in a room.
    const Board &board = _desk.data().program.board;
    std::array<size_t, kRooms + 1> standing = {};
    const auto position = [&](int place) {
        if (!Board::isRoom(place))
            return board.places[size_t(place)].position;
        const size_t room = size_t(place - Board::kFirstRoom);
        return board.standing[room][std::min(standing[room]++, size_t(kSuspects) - 1)];
    };
    for (int suspect = 0; suspect < kSuspects; ++suspect)
        token((suspect == _match.current ? kCurrentToken : kToken) + suspect,
              position(_match.seats[size_t(suspect)].place));
    const std::vector<uint8_t> &way = _match.walk.places();
    for (size_t i = _match.walk.walked() + 1; i < way.size(); ++i)
        token(Board::isRoom(way[i]) ? kRoomToCome : kStepToCome, position(way[i]));
    for (size_t i = 0; i < _match.walk.walked(); ++i)
        if (!Board::isRoom(way[i]))
            token(kStepTaken, position(way[i]));
}

int BoardView::placeAt(Point pixel) const {
    const int place =
        _desk.data().program.board.placeAt(pixel.y / kLetterSize * Board::kColumns + pixel.x / kLetterSize);
    return place == Board::kStairsArea ? Board::kStairs : place;
}

Outcome BoardView::roll() {
    showDice = true;
    draw();
    piece(kDicePanel, kDiceAt.x, kDiceAt.y);
    for (int i = 0; i < 5; ++i) {
        if (const Outcome outcome = _desk.hold(frames(kRollFrames)); outcome != Outcome::kGoOn)
            return outcome;
        drawRolling(i);
    }
    draw();
    return Outcome::kGoOn;
}

Outcome BoardView::flash(int times) {
    const Board &board = _desk.data().program.board;
    const int place = _match.seat().place;
    int position = board.places[size_t(place)].position;
    if (Board::isRoom(place))
        position = board.standing[size_t(place - Board::kFirstRoom)]
                                 [size_t(std::count_if(_match.seats.begin(), _match.seats.begin() + _match.current,
                                                       [place](const Seat &seat) { return seat.place == place; }))];
    for (int i = 0; i < times * 2; ++i) {
        token(i % 2 ? kCurrentToken + _match.current : kEmptyToken, position);
        if (const Outcome outcome = _desk.hold(frames(kFlashFrames)); outcome != Outcome::kGoOn)
            return outcome;
    }
    return Outcome::kGoOn;
}

} // namespace reluva::cluemd
