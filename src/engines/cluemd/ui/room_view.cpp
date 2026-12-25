// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/room_view.h"

#include <cstdlib>

namespace reluva::cluemd {

namespace {

// One of the four steps a figure walks by, over and over (0b31:010e).
struct Step {
    int figure; // of the suspect's
    int pixels;
    int frames; // it's shown for
};
constexpr int kStepsPerCell = 16; // the sum of their pixels, or twice it up and down
constexpr Step kRight[] = {{3, 6, 12}, {4, 3, 10}, {5, 5, 12}, {4, 2, 10}};
constexpr Step kLeft[] = {{0, -6, 12}, {1, -2, 10}, {2, -5, 12}, {1, -3, 10}};
constexpr Step kDown[] = {{8, 2, 8}, {9, 2, 12}, {8, 2, 8}, {9, 2, 12}};
constexpr Step kUp[] = {{6, -2, 12}, {7, -2, 8}, {6, -2, 12}, {7, -2, 8}};

constexpr int kEntranceFrames = 50; // it stays, once they're in
constexpr int kMurderFrames = 100;

// Where figures are drawn from their cell of the large board (0152:15b2, 0152:1630).
constexpr Point kWalkerFrom = {-4, -28};
constexpr Point kVictimFrom = {0, -28};
constexpr int kBehindWidth = 40; // what's put back round a figure

// A room, from near, and whoever is in it.
class RoomView {
public:
    RoomView(Desk &desk, int room, int suspect)
        : _stage(desk.stage()), _figures(desk.data().pictures.figures), _suspect(suspect),
          _view(desk.data().program.board.views[size_t(room)]) {
        const Surface &board = desk.data().pictures.screens[kBoardScreen];
        const int left = _view % Board::kColumns * kLetterSize;
        const int top = _view / Board::kColumns * kLetterSize + kLetterSize / 2; // 0bf8:0163
        _room.create(kScreenW, kScreenH, PixelFormat::kCLUT8);
        for (int y = 0; y < kScreenH; ++y)
            for (int x = 0; x < kScreenW; ++x)
                if (top + y / 2 < kScreenH && left + x / 2 < kScreenW)
                    _room.row(y)[x] = board.row(top + y / 2)[left + x / 2];
        _stage.setPointerShown(false);
        _stage.canvas().picture(_room, 0, 0);
    }
    ~RoomView() {
        _stage.waitForRelease(); // of a press that cut it short
        _stage.setPointerShown(true);
    }
    RoomView(const RoomView &) = delete;
    RoomView &operator=(const RoomView &) = delete;

    // Puts the victim's figure at a position, on the floor as it was before anyone came.
    void putVictim(int figure, int position) {
        const Point at = pixel(position, kVictimFrom);
        Surface floor;
        floor.create(kBehindWidth, kFigureSize, PixelFormat::kCLUT8);
        draw::blit(floor, _room, -at.x, -at.y);
        _stage.canvas().picture(floor, at.x, at.y);
        _stage.canvas().overlay(_figures[size_t(figure)], at.x, at.y);
    }

    // Walks from one position to another, along the longer way first: false
    // once the player has seen enough.
    bool walk(int from, int to) {
        const Point a = cell(from);
        const Point b = cell(to);
        const bool acrossFirst = std::abs(b.x - a.x) > std::abs(b.y - a.y);
        const Point corner = acrossFirst ? Point(b.x, a.y) : Point(a.x, b.y);
        _behind = _stage.canvas().surface();
        return line(a, corner) && line(corner, b);
    }

    void stand(int figure, int position) {
        _stage.canvas().picture(_behind, 0, 0);
        const Point at = pixel(position, kWalkerFrom);
        _stage.canvas().overlay(_figures[size_t(_suspect * kFiguresPerSuspect + figure)], at.x, at.y);
    }

    bool hold(int count) { return _stage.hold(frames(count)) == Stage::Held::kOver; }

private:
    Point cell(int position) const {
        return {position % Board::kColumns - _view % Board::kColumns,
                position / Board::kColumns - _view / Board::kColumns};
    }
    Point pixel(int position, Point from) const {
        return {cell(position).x * kLetterSize * 2 + from.x, cell(position).y * kLetterSize * 2 + from.y};
    }

    bool line(Point from, Point to) {
        const bool across = from.y == to.y;
        const int cells = across ? std::abs(to.x - from.x) : std::abs(to.y - from.y);
        const Step *steps = across ? (to.x > from.x ? kRight : kLeft) : (to.y > from.y ? kDown : kUp);
        Point at = {from.x * kLetterSize * 2 + kWalkerFrom.x, from.y * kLetterSize * 2 + kWalkerFrom.y};
        for (int left = cells * kStepsPerCell; left > 0;)
            for (int i = 0; i < 4; ++i) {
                (across ? at.x : at.y) += steps[i].pixels;
                left -= std::abs(steps[i].pixels);
                _stage.canvas().picture(_behind, 0, 0);
                _stage.canvas().overlay(_figures[size_t(_suspect * kFiguresPerSuspect + steps[i].figure)], at.x, at.y);
                if (!hold(steps[i].frames))
                    return false;
            }
        return true;
    }

    Stage &_stage;
    const std::vector<Surface> &_figures;
    int _suspect;
    int _view;
    Surface _room;
    Surface _behind;
};

// Where someone from a place appears in a room next to it.
int doorFrom(const Board &board, int from, int otherwise) {
    for (const Board::Door &door : board.doors)
        if (door.place == from)
            return door.inside;
    return otherwise;
}

} // namespace

void showEntrance(Desk &desk, int suspect, uint8_t room, uint8_t from) {
    const Board &board = desk.data().program.board;
    const int middle = board.places[room].position;
    RoomView view(desk, room - Board::kFirstRoom, suspect);
    if (view.walk(doorFrom(board, from, middle), middle))
        view.hold(kEntranceFrames);
}

// The murderer comes in by the room's first door, to beside the victim.
void showMurder(Desk &desk, const Theory &solution) {
    const Board &board = desk.data().program.board;
    const int room = solution.room - kFirstRoomCard;
    const Board::Place &place = board.places[size_t(Board::kFirstRoom + room)];
    const int beside = place.position - 1;
    RoomView view(desk, room, solution.suspect - kFirstSuspectCard);
    view.putVictim(kVictimStanding, place.position);
    if (!view.walk(place.ways.empty() ? beside : doorFrom(board, place.ways.front(), beside), beside))
        return;
    view.stand(kArmed + solution.weapon - kFirstWeaponCard, beside);
    view.putVictim(kVictimLying, place.position);
    view.hold(kMurderFrames);
}

} // namespace reluva::cluemd
