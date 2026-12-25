// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's window for its agents (0349:0a3c to 0349:0f44).

#include "engines/carmen/game/roster.h"

#include "engines/carmen/render/lettering.h"
#include "engines/carmen/ui/window.h"

#include <algorithm>
#include <array>

namespace reluva::carmen {

namespace {

// Of the program's colours.
constexpr uint8_t kBlack = 0;
constexpr uint8_t kRed = 12;
constexpr uint8_t kWhite = 15;

constexpr Rect kInside{16, 26, 308, 162};   // DS:1f84
constexpr Rect kTitleArea{40, 29, 280, 39}; // DS:1f44
constexpr Rect kTitleLine{64, 39, 256, 41};

struct Column {
    Text heading;
    int left;
    int right; // of the line under its heading
};
// DS:1f54.
constexpr std::array<Column, 4> kColumns = {{{Text::kNameColumn, 23, 52},
                                             {Text::kRankColumn, 128, 156},
                                             {Text::kCasesColumn, 242, 276},
                                             {Text::kFloorColumn, 281, 296}}};
constexpr int kHeadingFoot = 52; // the line its letters stand on
constexpr int kHeadingLine = 54;
constexpr int kCasesRight = 268;

constexpr int kRows = 8;
constexpr Rect kFirstRow{18, 57, 306, 68}; // DS:3818

// DS:3859.
constexpr std::array<Rect, 4> kButtons = {
    {{50, 148, 90, 159}, {110, 148, 150, 159}, {170, 148, 210, 159}, {230, 148, 270, 159}}};
enum ButtonPlace { kPageUpButton, kPageDownButton, kDeleteButton, kDoneButton };

constexpr Rect kUnderButtons{20, 148, 304, 160}; // DS:1f74
constexpr Rect kAnyKeyArea{72, 180, 248, 197};   // DS:206c

constexpr int kFlashes = 6;
constexpr int kDismissTicks = 72;

Rect rowArea(int row) {
    Rect area = kFirstRow;
    area.translate(0, row * area.height());
    return area;
}

} // namespace

RosterWindow::RosterWindow(Screen &screen, Sounds &sounds, Windows &windows, Agency &agency)
    : _screen(screen), _sounds(sounds), _windows(windows), _agency(agency), _button(kDoneButton) {
}

int RosterWindow::pages() const {
    return (int(_agency.agents().size()) + kRows - 1) / kRows;
}

int RosterWindow::rows() const {
    return std::min(int(_agency.agents().size()) - _page * kRows, kRows);
}

size_t RosterWindow::place() const {
    return size_t(_page * kRows + _row);
}

void RosterWindow::run() {
    const bool pointer = _screen.showPointer(false);
    {
        Canvas &canvas = _screen.canvas();
        const Window window(canvas, kInside);
        const Program &program = _screen.data().program();
        const Font &font = _screen.font();
        canvas.fill(kTitleLine, kRed);
        for (const Column &column : kColumns) {
            canvas.fill({column.left, kHeadingLine, column.right, kHeadingLine + 2}, kRed);
            const int top = kHeadingFoot - font.ascent;
            write(canvas, font, program.text(column.heading), {column.left, top, kInside.right, kHeadingLine},
                  Along::kStart, Along::kStart, kWhite);
        }
        if (_agency.agents().empty()) {
            showEmpty();
        } else {
            for (size_t i = 0; i < kButtons.size(); ++i)
                drawButton(canvas, font, kButtons[i], program.text(TextGroup::kRosterButtons, int(i)), false);
            draw();
            if (_windows.keyboard())
                _windows.pointAt(kButtons[size_t(_button)]);
            _screen.showPointer(true);
            while (answer(_screen.idle())) {}
            _screen.showPointer(false);
        }
    }
    _screen.showPointer(pointer);
}

// By 0349:019b.
void RosterWindow::draw() {
    Canvas &canvas = _screen.canvas();
    const Program &program = _screen.data().program();
    std::string title = program.text(Text::kRosterTitle);
    if (int(_agency.agents().size()) > kRows)
        title += fillIn(program.text(Text::kRosterPage), {std::to_string(_page + 1)});
    canvas.fill(kTitleArea, kBlack);
    write(canvas, _screen.font(), title, kTitleArea, Along::kCenter, Along::kCenter, kWhite);
    for (int row = 0; row < kRows; ++row) {
        canvas.fill(rowArea(row), kBlack);
        if (row < rows())
            drawRow(row, _agency.agents()[size_t(_page * kRows + row)]);
    }
    if (!_agency.agents().empty())
        canvas.flip(rowArea(_row), kWhite);
}

void RosterWindow::drawRow(int row, const Agent &agent) {
    const Program &program = _screen.data().program();
    const Rect area = rowArea(row);
    const auto put = [&](const std::string &words, int left, int right, Along across) {
        write(_screen.canvas(), _screen.font(), words, {left, area.top, right, area.bottom}, across, Along::kCenter,
              kWhite);
    };
    put(agent.saved ? agent.name + program.text(Text::kHasCase) : agent.name, kColumns[0].left, area.right,
        Along::kStart);
    put(_screen.data().rankName(agent.rank), kColumns[1].left, area.right, Along::kStart);
    put(std::to_string(agent.cases), kColumns[1].left, kCasesRight, Along::kEnd);
    put(program.text(TextGroup::kFloors, agent.floor() - 2) + " ", kColumns[1].left, area.right, Along::kEnd);
}

void RosterWindow::showEmpty() {
    draw();
    _screen.canvas().fill(kUnderButtons, kBlack);
    write(_screen.canvas(), _screen.font(), _screen.data().program().text(Text::kNoAgents), kInside, Along::kCenter,
          Along::kCenter, kWhite);
    _windows.pressAnyKey(kAnyKeyArea);
}

// By 0349:0aeb.
bool RosterWindow::answer(Input input) {
    const auto point = [&](int button) {
        _button = button;
        _windows.pointAt(kButtons[size_t(button)]);
    };
    constexpr int kCount = int(kButtons.size());
    switch (input) {
    case Input::kChoose:
        click();
        break;
    case Input::kCancel:
        return false;
    case Input::kUp:
        choose((_row + rows() - 1) % rows());
        break;
    case Input::kDown:
        choose((_row + 1) % rows());
        break;
    case Input::kLeft:
        point((_button + kCount - 1) % kCount);
        break;
    case Input::kRight:
    case Input::kNext:
    case Input::kMode:
        point((_button + 1) % kCount);
        break;
    case Input::kPageUp:
        press(kPageUpButton);
        break;
    case Input::kPageDown:
        press(kPageDownButton);
        break;
    case Input::kDelete:
        press(kDeleteButton);
        break;
    default:
        break;
    }
    return !_done;
}

void RosterWindow::click() {
    const Point at = _screen.pointer();
    for (size_t i = 0; i < kButtons.size(); ++i)
        if (kButtons[i].contains(at)) {
            press(int(i));
            return;
        }
    for (int row = 0; row < rows(); ++row)
        if (rowArea(row).contains(at)) {
            choose(row);
            return;
        }
    _sounds.play(kBeep);
}

void RosterWindow::press(int button) {
    const bool pointer = _screen.showPointer(false);
    _windows.press(kButtons[size_t(button)], _screen.data().program().text(TextGroup::kRosterButtons, button));
    _screen.showPointer(pointer);
    switch (button) {
    case kPageUpButton:
        turn(-1);
        break;
    case kPageDownButton:
        turn(1);
        break;
    case kDeleteButton:
        dismiss();
        break;
    default:
        _done = true;
        break;
    }
}

void RosterWindow::turn(int by) {
    if (_page + by < 0 || _page + by >= pages()) {
        _sounds.play(kBeep);
        return;
    }
    _page += by;
    _row = 0;
    draw();
}

void RosterWindow::choose(int row) {
    _screen.canvas().flip(rowArea(_row), kWhite);
    _row = row;
    _screen.canvas().flip(rowArea(_row), kWhite);
}

void RosterWindow::dismiss() {
    if (_agency.current() && sameName(_agency.current()->name, _agency.agents()[place()].name)) {
        _sounds.play(kBeep);
        return;
    }
    const bool pointer = _screen.showPointer(false);
    // Ever faster (0857:0b01).
    for (int ticks = kFlashes; ticks > 0; --ticks)
        for (int i = 0; i < 2; ++i) {
            const uint64_t next = _screen.after(ticks);
            _screen.canvas().flip(rowArea(_row), kWhite);
            _screen.waitTill(next);
        }
    const uint64_t end = _screen.after(kDismissTicks);
    const Error failed = _agency.dismiss(place());
    if (_page > 0 && _page >= pages()) {
        --_page;
        _row = kRows - 1;
    }
    _row = std::clamp(_row, 0, std::max(rows() - 1, 0));
    _screen.waitTill(end);
    if (_agency.agents().empty()) {
        showEmpty();
        _done = true;
    } else {
        draw();
    }
    if (failed)
        _windows.message(failed.message);
    _screen.showPointer(pointer);
}

} // namespace reluva::carmen
