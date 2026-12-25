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
constexpr Point kKeysPicture(6, 148);

} // namespace

Painter::Painter(const Artwork &art) : _art(art), _tiles(&art.tiles) {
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
    picture(*_tiles, size_t(number), at);
}

void Painter::tile(int number, int cell, Put how) {
    if (size_t(number) >= _tiles->size())
        return;
    const Surface &tile = (*_tiles)[size_t(number)];
    const Rect area = areaOf(cell, cell);
    for (int y = 0; y < std::min(tile.h, area.height()); ++y)
        for (int x = 0; x < std::min(tile.w, area.width()); ++x) {
            uint8_t &shown = *draw::at(_screen, area.left + x, area.top + y);
            const uint8_t color = *draw::at(tile, x, y);
            shown = how == Put::kOr ? shown | color : how == Put::kAnd ? shown & color : shown ^ color;
        }
}

void Painter::invert(Rect area) {
    area.clip({0, 0, _screen.w, _screen.h});
    const uint8_t opposite = shade(ega::kWhite);
    for (int y = area.top; y < area.bottom; ++y)
        for (int x = area.left; x < area.right; ++x)
            *draw::at(_screen, x, y) ^= opposite;
}

void Painter::line(Point from, Point to, Ink ink) {
    drawLine(_screen, from, to, shade(ink));
}

// 0986:2c9d in paga1.002, 0xa50c in paga2.002
void Painter::panel(const PanelLook &look) {
    constexpr int kAlHalfWay = 1;
    message(look.message);
    tile(look.key, kKeysPicture);
    tile(kAlHalfWay, {kLivesPicture.left, kLivesPicture.top});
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
            line(corners.at(i - 1), corners.at(i), look.color);
    }
    for (Point times : {Point(24, 90), Point(23, 157)})
        write("X", times, ega::kWhite);
}

void Painter::number(PanelNumber which, const PartState &state) {
    switch (which) {
    case PanelNumber::kRoom:
        return number(state.roomNumber, 2, {27, 20});
    case PanelNumber::kScore:
        return number(state.score, 6, {38, 50});
    case PanelNumber::kLives:
        return number(std::max(state.lives, 0), 2, {38, 85});
    case PanelNumber::kBonus:
        return number(state.bonus, 3, {30, 119});
    case PanelNumber::kKeys:
        return number(std::max(state.keys, 0), 2, {38, 152});
    }
}

void Painter::number(int value, int digits, Point ones) {
    constexpr int kDigitWidth = 6;
    for (int i = 0; i < digits; ++i, value /= 10)
        picture(_art.digits, size_t(value % 10), {ones.x - i * kDigitWidth, ones.y});
}

void Painter::text(std::span<const MessageLine> lines) {
    for (const MessageLine &line : lines)
        text({&line, 1}, {uint8_t(line.egaColor), uint8_t(line.cgaColor)});
}

void Painter::text(std::span<const MessageLine> lines, Ink ink) {
    for (const MessageLine &line : lines) {
        Point pen(line.x, line.y);
        write(line.text, pen, ink);
    }
}

void Painter::outlined(std::span<const MessageLine> lines) {
    for (const MessageLine &line : lines) {
        _art.font.outline(_screen, line.text, {line.x, line.y}, ega::kBlack);
        text({&line, 1});
    }
}

void Painter::fill(Rect area, Ink ink) {
    draw::fillRect(_screen, area.left, area.top, area.width(), area.height(), shade(ink));
}

void Painter::outline(Rect area, Ink ink) {
    draw::frameRect(_screen, area.left, area.top, area.width(), area.height(), shade(ink));
}

// 0986:2ef9
Painter::Edges Painter::edges() const {
    if (_art.part == 1)
        return {ega::kBlue, ega::kLightBlue};
    if (_art.part == 2)
        return {{ega::kRed, cga::kRed}, ega::kLightRed};
    return {{ega::kMagenta, cga::kRed}, {ega::kLightMagenta, cga::kGreen}};
}

void Painter::box(Rect area, Edges edges) {
    const auto [dark, bright] = edges;
    fill(area, ega::kBlack);
    const int l = area.left;
    const int t = area.top;
    const int r = area.right - 1;
    const int b = area.bottom - 1;
    line({l, t}, {l, b}, dark);
    line({l, b}, {r, b}, dark);
    line({r, b}, {r, t}, bright);
    line({r, t}, {l + 1, t}, bright);
    line({l + 1, t}, {l + 1, b - 1}, bright);
    line({l + 1, b - 1}, {r - 1, b - 1}, bright);
    line({r - 1, b - 1}, {r - 1, t + 1}, dark);
    line({r - 1, t + 1}, {l + 1, t + 1}, dark);
    line({l, t}, {l + 1, t + 1}, ega::kBlack);
    line({r, t}, {r - 1, t + 1}, ega::kBlack);
    line({l, b}, {l + 1, b - 1}, ega::kBlack);
    line({r, b}, {r - 1, b - 1}, ega::kBlack);
}

void Painter::arrowRight(Point tip, Ink ink) {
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
        line(corners.at(i - 1), corners.at(i), ink);
}

// DRAW's strings at 0x2df3 and 0x2e89 in paga1.001.
void Painter::arrows(Point left, Point right, Ink ink) {
    arrowRight(left, ink);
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
        line(corners.at(i - 1), corners.at(i), ink);
}

void Painter::star(Point middle, Ink ink) {
    constexpr int kArm = 2;
    const auto [x, y] = middle;
    line({x - kArm, y}, {x + kArm, y}, ink);
    line({x, y - kArm}, {x, y + kArm}, ink);
}

void Painter::arrowDown(Point tip, Ink ink) {
    const auto [x, y] = tip;
    const std::array<Point, 8> corners{
        {{x, y}, {x - 3, y - 3}, {x - 1, y - 3}, {x - 1, y - 8}, {x + 1, y - 8}, {x + 1, y - 3}, {x + 3, y - 3}, tip}};
    for (size_t i = 1; i < corners.size(); ++i)
        line(corners.at(i - 1), corners.at(i), ink);
}

void Painter::arrowLeft(Point tip, Ink ink) {
    const auto [x, y] = tip;
    line(tip, {x + 2, y - 2}, ink);
    line(tip, {x + 2, y + 2}, ink);
    line(tip, {x + 4, y}, ink);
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
