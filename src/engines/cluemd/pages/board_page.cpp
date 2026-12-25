// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the board: BOARD's screen with every place on it,
// and one place's ways, and where people stand and come in, if it's a room.
//   Left/Right: previous/next place   Up/Down: previous/next room
//   Click: the place there   O: the places' outlines

#include "common/events.h"
#include "engines/cluemd/pages/pages.h"

#include <algorithm>
#include <string>

namespace reluva::cluemd {

namespace {

constexpr int kSquare = 16; // a position's size on the page
constexpr int kTop = (kPictureH - kScreenH * 2) / 2;

constexpr Color kFloor = {110, 110, 110};
constexpr Color kSnoop = {85, 255, 255};
constexpr Color kOther = {255, 85, 255};
constexpr Color kSelected = {255, 255, 255};
constexpr Color kWay = {255, 85, 85};
constexpr Color kStanding = {85, 85, 255};
constexpr Color kInside = {85, 255, 85};

class BoardPage : public Page {
public:
    BoardPage(Surface &screen, const ViewerData &data) : _screen(screen), _data(data) {}
    const char *name() const override { return "Board"; }

    void draw() override {
        const Board::Place &place = _data.board.places[size_t(_current)];
        std::string ways;
        for (const uint8_t way : place.ways)
            ways += " " + std::to_string(way);
        beginPage(_screen,
                  "Place " + std::to_string(_current) + ": " + placeName(_data.text, _current) + " at " +
                      std::to_string(place.position % Board::kColumns) + "," +
                      std::to_string(place.position / Board::kColumns) + ", ways to" + (ways.empty() ? " none" : ways),
                  "Left/Right: place   Up/Down: room   Click: choose   O: outlines   Tab: next page");
        drawPicture(_screen, _data.ega.screens[kBoardScreen], palette(Display::kEga), 0, kTop, 2);
        if (_outlines)
            for (int i = 0; i < Board::kPlaces; ++i)
                mark(_data.board.places[size_t(i)].position,
                     i < Board::kFirstSnoop ? kFloor : (i < Board::kFirstRoom ? kSnoop : kOther), 1);
        if (_current >= Board::kFirstRoom)
            drawRoom(size_t(_current - Board::kFirstRoom));
        for (const uint8_t way : place.ways)
            mark(_data.board.places[way].position, kWay, 2);
        mark(place.position, kSelected, 2);
    }

    void handleKey(uint32_t key) override {
        if (key == key::kLeft || key == key::kRight)
            _current = (_current + (key == key::kRight ? 1 : Board::kPlaces - 1)) % Board::kPlaces;
        else if (key == key::kUp || key == key::kDown)
            _current = std::clamp(_current + (key == key::kDown ? 1 : -1), Board::kFirstRoom, Board::kPlaces - 1);
        else if (key == 'o')
            _outlines = !_outlines;
    }

    // As the game finds a place: a square by its position, else the rooms'
    // rectangles (0498:00e9).
    void handleClick(int x, int y) override {
        const int column = x / kSquare;
        const int row = (y - kTop) / kSquare;
        if (y < kTop)
            return;
        for (int i = 0; i < Board::kFirstRoom; ++i)
            if (_data.board.places[size_t(i)].position == row * Board::kColumns + column) {
                _current = i;
                return;
            }
        for (size_t i = 0; i < _data.board.areas.size(); ++i) {
            const Board::Area &area = _data.board.areas[i];
            if (column >= area.first % Board::kColumns && column <= area.last % Board::kColumns &&
                row >= area.first / Board::kColumns && row <= area.last / Board::kColumns) {
                _current = Board::kFirstRoom + int(i);
                return;
            }
        }
    }

private:
    void mark(int position, Color colour, int thick) {
        drawFrame(_screen, position % Board::kColumns * kSquare, kTop + position / Board::kColumns * kSquare, kSquare,
                  kSquare, colour, thick);
    }

    void drawRoom(size_t room) {
        const Board &board = _data.board;
        const Board::Area &area = board.areas[room];
        const int left = area.first % Board::kColumns;
        const int top = area.first / Board::kColumns;
        drawFrame(_screen, left * kSquare, kTop + top * kSquare, (area.last % Board::kColumns - left + 1) * kSquare,
                  (area.last / Board::kColumns - top + 1) * kSquare, kSelected);
        if (room >= board.standing.size())
            return;
        for (const uint16_t position : board.standing[room])
            mark(position, kStanding, 1);
        // Where someone appears, coming from each of the places with a way in.
        for (const Board::Door &door : board.doors)
            if (std::ranges::count(board.places[size_t(_current)].ways, door.place))
                mark(door.inside, kInside, 1);
    }

    Surface &_screen;
    const ViewerData &_data;
    int _current = 0;
    bool _outlines = true;
};

} // namespace

std::unique_ptr<Page> makeBoardPage(Surface &screen, const ViewerData &data) {
    return std::make_unique<BoardPage>(screen, data);
}

} // namespace reluva::cluemd
