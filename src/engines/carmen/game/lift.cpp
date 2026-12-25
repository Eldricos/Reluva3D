// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's lift (0444:0000) and its doors (0444:07ac).

#include "engines/carmen/game/lift.h"

#include <algorithm>
#include <array>
#include <span>
#include <vector>

namespace reluva::carmen {

namespace {

constexpr int kFloors = 6;
constexpr int kLobby = 1;

// The hall: its pictures, and in what order its set has them.
constexpr uint16_t kHallSet = 80;
constexpr int kHallBank = 5;
constexpr int kHallLit = 3; // the lamps over the door, one for each floor
constexpr int kHallUnlit = 9;
constexpr int kCallButton = 15;
constexpr int kCallPressed = 16;
constexpr Rect kHallDoor{128, 55, 208, 179}; // DS:2038
constexpr Point kCallAt{248, 119};
constexpr std::array<Button, 1> kCall = {{{{244, 110, 261, 135}}}}; // DS:3879
constexpr int kHallTicks = 36;

// The lift's inside.
constexpr uint16_t kLiftSet = 100;
constexpr int kLiftBank = 7;
constexpr int kLit = 3; // the lamps: an arrow down, one for each floor, and an arrow up
constexpr int kUnlit = 11;
constexpr int kArrowUp = 7;
constexpr Rect kLiftDoor{112, 31, 240, 200}; // DS:2040
constexpr int kLampsTop = 16;                // DS:3aaa
constexpr std::array<int, 8> kLampsLeft = {124, 140, 153, 166, 179, 192, 205, 217};
constexpr int kSameFloorTicks = 12;
constexpr int kFirstFloorTicks = 36;
constexpr int kFloorTicks = 54;

// Each floor's view, a few pixels in from the doors' edges.
constexpr uint16_t kViewSets = 140;
constexpr int kSetsApart = 5;
constexpr int kViewIndent = 4;

// What moves in the lowest two (DS:207c, DS:2084 and DS:2088).
constexpr int kMovingPictures = 3;
constexpr std::array<Point, 2> kMovingAt = {{{178, 137}, {142, 62}}};
constexpr std::array<int, 2> kMovingTicks = {20, 10};

// The sounds. The doors have one for opening only if it can't be digitised (0444:0053).
constexpr uint16_t kBell = 10010;
constexpr uint16_t kClosing = 10200;
constexpr uint16_t kMoving = 10225;
constexpr uint16_t kOpening = 10250;

constexpr int kDoorStep = 8;
constexpr int kDoorTicks = 6;

// The panel's buttons, one for each floor (DS:3886), whose way to the left depends on the floor the lift is at...
constexpr std::array<Button, kFloors> kPanel = {{{{251, 171, 260, 181}, 0, 0, 1, 5},
                                                 {{251, 159, 260, 169}, 0, 1, 2, 0},
                                                 {{251, 147, 260, 157}, 0, 2, 3, 1},
                                                 {{251, 135, 260, 145}, 0, 3, 4, 2},
                                                 {{251, 123, 260, 133}, 0, 4, 5, 3},
                                                 {{251, 111, 260, 121}, 0, 5, 0, 4}}};
constexpr std::array<int, kFloors> kLeftOfPanel = {6, 6, 6, 6, 7, 6}; // DS:2766
// ...and after them the ways out onto that floor (DS:38f3).
constexpr std::array<Button, 1> kBasementWays = {{{{120, 89, 169, 171}, 6, 2, 6, 6}}};
constexpr std::array<Button, 1> kLobbyWays = {{{{129, 55, 221, 148}, 6, 2, 6, 6}}};
constexpr std::array<Button, 2> kSecondWays = {{{{194, 69, 232, 109}, 7, 2, 6, 6}, {{120, 37, 172, 154}, 7, 6, 7, 7}}};
constexpr std::array<Button, 2> kThirdWays = {{{{193, 68, 232, 110}, 7, 2, 6, 6}, {{120, 38, 171, 154}, 7, 6, 7, 7}}};
constexpr std::array<Button, 2> kFourthWays = {{{{120, 57, 159, 90}, 6, 7, 6, 6}, {{182, 39, 232, 154}, 6, 2, 7, 7}}};
constexpr std::array<Button, 2> kFifthWays = {{{{192, 61, 232, 82}, 7, 2, 6, 6}, {{120, 40, 172, 155}, 7, 6, 7, 7}}};
constexpr std::array<std::span<const Button>, kFloors> kWays = {kBasementWays, kLobbyWays,  kSecondWays,
                                                                kThirdWays,    kFourthWays, kFifthWays};

} // namespace

void Lift::run() {
    hall();
    inside();
}

void Lift::hall() {
    _floor = _chance.upTo(1) + 4;
    _pictures.emplace(_screen.load(DataFile::kInterface, kHallSet, kHallBank));
    const PictureBank &pictures = *_pictures;
    Canvas &canvas = _screen.canvas();
    const auto lamp = [&](int floor, bool lit) {
        canvas.picture(136 + 11 * floor, 43, pictures[(lit ? kHallLit : kHallUnlit) + floor]); // DS:3aca
    };

    _doors = {kHallDoor, &pictures[1], &pictures[2], {}};
    _doors.behind.picture(0, 0, pictures[0]);
    Canvas next = _doors.behind;
    drawDoors(next, _doors, 0);
    _screen.reveal(next);
    lamp(_floor, true);
    while (_windows.choose(kCall, 0) < 0) {}
    canvas.picture(kCallAt.x, kCallAt.y, pictures[kCallPressed]);
    while (_floor > kLobby) {
        lamp(_floor, false);
        --_floor;
        lamp(_floor, true);
        if (_floor == kLobby)
            _sounds.play(kBell);
        _screen.wait(kHallTicks);
    }
    canvas.picture(kCallAt.x, kCallAt.y, pictures[kCallButton]);
    openDoors(_doors);
}

void Lift::inside() {
    // The set that the hall's doors are in goes, and the lift's comes.
    _pictures.reset();
    _pictures.emplace(_screen.load(DataFile::kInterface, kLiftSet, kLiftBank));
    const PictureBank &pictures = *_pictures;
    _doors = {kLiftDoor, &pictures[1], &pictures[2], {}};
    arrive(kLobby);

    Canvas next;
    next.picture(0, 0, pictures[0]);
    drawArrow(next, false, true);
    drawFloorLamp(next, _floor, true);
    next.copy(_doors.behind, _doors.way);
    drawDoors(next, _doors, _doors.open());
    _screen.reveal(next);

    for (;;) {
        std::vector<Button> buttons(kPanel.begin(), kPanel.end());
        for (Button &button : buttons)
            button.left = kLeftOfPanel[size_t(_floor)];
        // The way back to the panel is to the floor's own button (0444:0faa).
        const std::span<const Button> ways = kWays[size_t(_floor)];
        buttons.insert(buttons.end(), ways.begin(), ways.end());
        buttons[size_t(kLeftOfPanel[size_t(_floor)])].right = _floor;

        const WhileWaiting living(_screen, floorLife());
        const int chosen = _windows.choose(buttons, _floor);
        if (chosen < 0)
            continue;
        if (chosen < kFloors)
            ride(chosen);
        else if (_floor != kLobby)
            enter(chosen - kFloors);
        else if (_windows.ask(_screen.data().program().text(Text::kLeave)))
            return;
    }
}

// The view outside the doors, which are closed.
void Lift::arrive(int floor) {
    _floor = floor;
    _view.reset();
    _view.emplace(_screen.load(DataFile::kInterface, uint16_t(kViewSets + kSetsApart * floor)));
    _doors.behind = {};
    _doors.behind.picture(_doors.way.left + kViewIndent, _doors.way.top, (*_view)[0]);
    _movesAt = 0;
    _seen = _doors.way;
}

void Lift::ride(int floor) {
    lightButton(floor, true);
    if (floor == _floor) {
        _screen.wait(kSameFloorTicks);
        lightButton(floor, false);
        return;
    }
    closeDoors(_doors);
    _sounds.play(kMoving);
    _screen.setIdle({});

    Canvas &canvas = _screen.canvas();
    int passing = _floor;
    const int step = floor > passing ? 1 : -1;
    drawArrow(canvas, false, step < 0);
    drawArrow(canvas, true, step > 0);
    arrive(floor);
    _screen.wait(kFirstFloorTicks);
    for (;;) {
        drawFloorLamp(canvas, passing, false);
        passing += step;
        drawFloorLamp(canvas, passing, true);
        if (passing == floor)
            break;
        _screen.wait(kFloorTicks);
    }
    ringAndWait();
    lightButton(floor, false);
    _screen.setIdle(floorLife());
    openDoors(_doors);
}

// The rooms come later (docs/engines/carmen/PLAN.md), so a door says so.
void Lift::enter(int /*button*/) {
    _windows.message("This room isn't in Reluva yet.");
}

// By 0857:001e: nothing else happens till it's over, or the player does something.
void Lift::ringAndWait() {
    _sounds.play(kBell);
    while (!_sounds.playing().empty())
        if (_screen.poll() != Input::kNone)
            _sounds.stop();
}

void Lift::drawDoors(Canvas &canvas, const Doors &doors, int apart) const {
    canvas.setClip(doors.way);
    canvas.picture(doors.way.left - apart, doors.way.top - 1, *doors.left);
    canvas.picture((doors.way.left + doors.way.right) / 2 + apart, doors.way.top - 1, *doors.right);
    canvas.clearClip();
}

void Lift::showDoors(const Doors &doors, int apart) {
    Canvas next = doors.behind;
    drawDoors(next, doors, apart);
    if (_view && moves()) {
        const int middle = (doors.way.left + doors.way.right) / 2;
        _seen = {middle - apart, doors.way.top, middle + apart, doors.way.bottom};
        drawMoving(next);
    }
    _screen.canvas().copy(next, doors.way);
}

void Lift::slideDoors(const Doors &doors, int apart) {
    const uint64_t end = _screen.after(kDoorTicks);
    showDoors(doors, apart);
    _screen.waitTill(end);
}

void Lift::openDoors(const Doors &doors) {
    _sounds.play(_sounds.digitised() ? kClosing : kOpening);
    for (int apart = kDoorStep; apart < doors.full(); apart += kDoorStep)
        slideDoors(doors, apart);
    slideDoors(doors, doors.full());
    // Back a little, where they stay.
    showDoors(doors, doors.open());
    _sounds.stop();
}

void Lift::closeDoors(const Doors &doors) {
    _sounds.play(kClosing);
    for (int apart = doors.full() - kDoorStep; apart > 0; apart -= kDoorStep)
        slideDoors(doors, apart);
    slideDoors(doors, 0);
    _sounds.stop();
}

void Lift::drawArrow(Canvas &canvas, bool up, bool lit) const {
    const int lamp = up ? kArrowUp : 0;
    canvas.picture(kLampsLeft[size_t(lamp)], kLampsTop, (*_pictures)[(lit ? kLit : kUnlit) + lamp]);
}

void Lift::drawFloorLamp(Canvas &canvas, int floor, bool lit) const {
    canvas.picture(kLampsLeft[size_t(floor) + 1], kLampsTop, (*_pictures)[(lit ? kLit : kUnlit) + floor + 1]);
}

void Lift::lightButton(int floor, bool lit) {
    const Rect &at = kPanel[size_t(floor)].area;
    _screen.canvas().picture(at.left, at.top, (*_pictures)[(lit ? kLit : kUnlit) + floor + 1]);
}

void Lift::drawMoving(Canvas &canvas) const {
    const Point at = kMovingAt[size_t(_floor)];
    canvas.setClip(_seen);
    canvas.picture(at.x, at.y, (*_view)[1 + _moving]);
    canvas.clearClip();
}

// By 0444:10bd.
Screen::Idle Lift::floorLife() {
    if (!moves())
        return {};
    return [this] {
        if (_screen.over(_movesAt)) {
            _moving = (_moving + 1) % kMovingPictures;
            drawMoving(_screen.canvas());
            _movesAt = _screen.after(kMovingTicks[size_t(_floor)]);
        }
        return _screen.poll();
    };
}

} // namespace reluva::carmen
