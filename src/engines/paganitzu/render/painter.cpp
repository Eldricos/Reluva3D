// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/render/painter.h"

#include "engines/paganitzu/formats/font.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::paganitzu {

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr int kPart = 1;
// How far short of the cell what moves is drawn on its way (0x2f54).
constexpr int kShort = 7;

int left(bool looksRight) {
    return looksRight ? 0 : 2;
}

/** One of the panel's outlines, its corners cut, open at the top where its label is. */
struct Outline {
    int top;
    int bottom;
    int labelLeft;
    int labelRight;
};
constexpr std::array<Outline, 5> kOutlines{
    {{14, 29, 11, 40}, {44, 59, 8, 43}, {75, 97, 9, 43}, {113, 128, 9, 43}, {143, 165, 11, 40}}};
constexpr int kOutlineLeft = 4;
constexpr int kOutlineRight = 47;
constexpr int kCorner = 2;

constexpr Rect kPanel(1, 0, 51, 192);
constexpr int kPanelMessage = 24;
constexpr Point kLivesPicture(6, 79);
constexpr Point kKeysPicture(6, 148);

} // namespace

Painter::Painter(const Artwork &art) : _art(art) {
    draw::create(_screen, kWidth, kHeight);
}

Point Painter::placeOf(int cell) {
    return {kRoomLeft + columnOf(cell) * kCellSize, rowOf(cell) * kCellSize};
}

Rect Painter::areaOf(int first, int last) {
    const Point topLeft = placeOf(first);
    const Point end = placeOf(last);
    return {topLeft.x, topLeft.y, end.x + kCellSize, end.y + kCellSize};
}

void Painter::picture(const std::vector<Surface> &pictures, size_t number, Point at) {
    if (number < pictures.size())
        draw::blit(_screen, pictures[number], at.x, at.y);
}

void Painter::tile(int number, Point at) {
    picture(_art.tiles, size_t(number), at);
}

// By 0986:1f22; what it has no tile for is left as it is.
void Painter::cell(const State &state, int cell) {
    const int what = state.cell(cell);
    if (state.dark || what == thing::kSpearShaft) {
        tile(tile::kFloor, cell);
        if (!state.dark)
            shaft(cell, 0, kCellSize - 1);
    } else if (what == thing::kAlLit) {
        tile(tile::kAl + left(false), cell);
    } else if (what == thing::kOpenDoor) {
        tile(tile::kDoor, cell);
    } else if (const auto number = tileOf(kPart, what)) {
        tile(*number, cell);
    }
}

void Painter::cells(const State &state, int first, int last) {
    for (int number = first; number <= last; ++number)
        cell(state, number);
}

void Painter::al(const State &state, AlsLook look) {
    if (state.dead) {
        tile(look.turnedToStone ? tile::kStoneCrumbles + 3 : tile::kAlsRemains, state.al);
        return;
    }
    const int standing = (state.hair == Hair::kBald ? tile::kBaldAl : tile::kAl) + left(state.looksRight);
    if (look.halfWay)
        halfWay(standing + 1, state.al, state.step);
    else
        tile(standing, state.al);
}

void Painter::room(const State &state, AlsLook look) {
    for (const uint16_t index : _art.rooms.drawOrder())
        cell(state, index + 1);
    al(state, look);
}

namespace {

/** Where a tile short of the cell goes, on the way there by the step. */
Point shortOf(int cell, int step) {
    Point at = Painter::placeOf(cell);
    if (step == 1 || step == -1)
        at.x -= step * kShort;
    else if (step)
        at.y -= (step > 0 ? 1 : -1) * kShort;
    return at;
}

} // namespace

void Painter::halfWay(int number, int cell, int step) {
    if (step)
        tile(number, shortOf(cell, step));
}

void Painter::clearHalfWay(const State &state, int cell, int step) {
    if (step && state.cell(cell - step) == thing::kFloor)
        tile(tile::kFloor, shortOf(cell, step));
}

void Painter::shaft(int cell, int top, int bottom) {
    const Point at = placeOf(cell);
    for (const int x : {4, 8, 12})
        line({at.x + x, at.y + top}, {at.x + x, at.y + bottom}, ega::kCyan);
}

void Painter::invert(Rect area) {
    area.clip({0, 0, _screen.w, _screen.h});
    for (int y = area.top; y < area.bottom; ++y)
        for (int x = area.left; x < area.right; ++x)
            *draw::at(_screen, x, y) ^= ega::kWhite;
}

void Painter::line(Point from, Point to, uint8_t color) {
    drawLine(_screen, from, to, color);
}

// 0986:2c9d
void Painter::panel() {
    message(kPanelMessage);
    tile(tile::kKey, kKeysPicture);
    tile(tile::kAl + 1, kLivesPicture);
    for (const Outline &o : kOutlines) {
        const std::array<Point, 10> corners{{{o.labelLeft, o.top},
                                             {kOutlineLeft + kCorner, o.top},
                                             {kOutlineLeft, o.top + kCorner},
                                             {kOutlineLeft, o.bottom - kCorner},
                                             {kOutlineLeft + kCorner, o.bottom},
                                             {kOutlineRight - kCorner, o.bottom},
                                             {kOutlineRight, o.bottom - kCorner},
                                             {kOutlineRight, o.top + kCorner},
                                             {kOutlineRight - kCorner, o.top},
                                             {o.labelRight, o.top}}};
        for (size_t i = 1; i < corners.size(); ++i)
            line(corners.at(i - 1), corners.at(i), ega::kCyan);
    }
    for (Point times : {Point(24, 90), Point(23, 157)})
        write("X", times, ega::kWhite);
}

void Painter::numbers(const State &state) {
    number(state.roomNumber, 2, {27, 20});
    number(state.score, 6, {38, 50});
    number(std::max(state.lives, 0), 2, {38, 85});
    number(state.bonus, 3, {30, 119});
    number(std::max(state.keys, 0), 2, {38, 152});
}

void Painter::number(int value, int digits, Point ones) {
    constexpr int kDigitWidth = 6;
    for (int i = 0; i < digits; ++i, value /= 10)
        picture(_art.digits, size_t(value % 10), {ones.x - i * kDigitWidth, ones.y});
}

void Painter::text(std::span<const MessageLine> lines, int color) {
    for (const MessageLine &line : lines) {
        Point pen(line.x, line.y);
        write(line.text, pen, uint8_t(color < 0 ? line.egaColor : color));
    }
}

void Painter::outlined(std::span<const MessageLine> lines) {
    for (const MessageLine &line : lines) {
        _art.font.outline(_screen, line.text, {line.x, line.y}, ega::kBlack);
        text({&line, 1});
    }
}

void Painter::fill(Rect area, uint8_t color) {
    draw::fillRect(_screen, area.left, area.top, area.width(), area.height(), color);
}

// 0986:2ef9
void Painter::box(Rect area) {
    fill(area, ega::kBlack);
    const int l = area.left;
    const int t = area.top;
    const int r = area.right - 1;
    const int b = area.bottom - 1;
    line({l, t}, {l, b}, ega::kBlue);
    line({l, b}, {r, b}, ega::kBlue);
    line({r, b}, {r, t}, ega::kLightBlue);
    line({r, t}, {l + 1, t}, ega::kLightBlue);
    line({l + 1, t}, {l + 1, b - 1}, ega::kLightBlue);
    line({l + 1, b - 1}, {r - 1, b - 1}, ega::kLightBlue);
    line({r - 1, b - 1}, {r - 1, t + 1}, ega::kBlue);
    line({r - 1, t + 1}, {l + 1, t + 1}, ega::kBlue);
    line({l, t}, {l + 1, t + 1}, ega::kBlack);
    line({r, t}, {r - 1, t + 1}, ega::kBlack);
    line({l, b}, {l + 1, b - 1}, ega::kBlack);
    line({r, b}, {r - 1, b - 1}, ega::kBlack);
}

void Painter::arrowRight(Point tip, uint8_t color) {
    const auto [x, y] = tip;
    const std::array<Point, 8> corners{{{x, y},
                                        {x - 3, y - 3},
                                        {x - 3, y - 1},
                                        {x - 10, y - 1},
                                        {x - 10, y + 1},
                                        {x - 3, y + 1},
                                        {x - 3, y + 3},
                                        tip}};
    for (size_t i = 1; i < corners.size(); ++i)
        line(corners.at(i - 1), corners.at(i), color);
}

// DRAW's strings at 0x2df3 and 0x2e89 in paga1.001.
void Painter::arrows(Point left, Point right, uint8_t color) {
    arrowRight(left, color);
    const auto [x, y] = right;
    const std::array<Point, 8> corners{{{x, y},
                                        {x + 3, y - 3},
                                        {x + 3, y - 1},
                                        {x + 10, y - 1},
                                        {x + 10, y + 1},
                                        {x + 3, y + 1},
                                        {x + 3, y + 3},
                                        right}};
    for (size_t i = 1; i < corners.size(); ++i)
        line(corners.at(i - 1), corners.at(i), color);
}

void Painter::star(Point middle, uint8_t color) {
    constexpr int kArm = 2;
    const auto [x, y] = middle;
    line({x - kArm, y}, {x + kArm, y}, color);
    line({x, y - kArm}, {x, y + kArm}, color);
}

void Painter::arrowDown(Point tip, uint8_t color) {
    const auto [x, y] = tip;
    const std::array<Point, 8> corners{
        {{x, y}, {x - 3, y - 3}, {x - 1, y - 3}, {x - 1, y - 8}, {x + 1, y - 8}, {x + 1, y - 3}, {x + 3, y - 3}, tip}};
    for (size_t i = 1; i < corners.size(); ++i)
        line(corners.at(i - 1), corners.at(i), color);
}

void Painter::arrowLeft(Point tip, uint8_t color) {
    const auto [x, y] = tip;
    line(tip, {x + 2, y - 2}, color);
    line(tip, {x + 2, y + 2}, color);
    line(tip, {x + 4, y}, color);
}

void Painter::part(const Surface &picture, Rect part, Point at) {
    part.clip({0, 0, picture.w, picture.h});
    Rect shown(at.x, at.y, at.x + part.width(), at.y + part.height());
    shown.clip({0, 0, _screen.w, _screen.h});
    for (int y = shown.top; y < shown.bottom; ++y)
        std::copy_n(draw::at(picture, part.left + shown.left - at.x, part.top + y - at.y), shown.width(),
                    draw::at(_screen, shown.left, y));
}

Surface Painter::grab(Rect area) const {
    area.clip({0, 0, _screen.w, _screen.h});
    Surface picture;
    draw::create(picture, area.width(), area.height());
    for (int y = 0; y < picture.h; ++y)
        std::copy_n(draw::at(_screen, area.left, area.top + y), picture.w, draw::at(picture, 0, y));
    return picture;
}

void Painter::columns(const std::vector<Surface> &tiles, size_t first, Rect area) {
    for (int x = area.left; x < area.right; x += kCellSize)
        for (int y = area.top; y < area.bottom; y += kCellSize)
            picture(tiles, first++, {x, y});
}

} // namespace reluva::paganitzu
