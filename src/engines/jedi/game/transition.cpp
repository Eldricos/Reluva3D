// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/transition.h"

#include <algorithm>
#include <utility>

namespace reluva::jedi {

namespace {

// Where the part shown grows from, along one side of the screen.
enum class Side { kWhole, kStart, kEnd, kMiddle };

struct Opening {
    Side across = Side::kWhole; // from the left
    Side down = Side::kWhole;   // from the top
    bool slides = false;        // the picture moves in, rather than being uncovered
};

// By a CUT's number, from 4 on (0xc63f8).
constexpr int kFirstOpening = 4;
constexpr Opening kOpenings[] = {
    {Side::kEnd, Side::kWhole, true},     // 4
    {Side::kStart, Side::kWhole, true},   // 5
    {Side::kWhole, Side::kStart, true},   // 6
    {Side::kWhole, Side::kEnd, true},     // 7
    {Side::kStart, Side::kEnd, true},     // 8
    {Side::kEnd, Side::kEnd, true},       // 9
    {Side::kStart, Side::kStart, true},   // 10
    {Side::kEnd, Side::kStart, true},     // 11
    {Side::kStart, Side::kWhole, false},  // 12
    {Side::kEnd, Side::kWhole, false},    // 13
    {Side::kWhole, Side::kEnd, false},    // 14
    {Side::kWhole, Side::kStart, false},  // 15
    {Side::kStart, Side::kEnd, false},    // 16
    {Side::kEnd, Side::kEnd, false},      // 17
    {Side::kStart, Side::kStart, false},  // 18
    {Side::kEnd, Side::kStart, false},    // 19
    {Side::kMiddle, Side::kWhole, false}, // 20
    {Side::kWhole, Side::kMiddle, false}, // 21
    {Side::kMiddle, Side::kMiddle, false} // 22
};
constexpr int kPastOpenings = 23;
constexpr int kPastNothing = 26; // 23 to 25 show nothing

// The columns or rows shown, and which of the picture's the first of them has.
struct Span {
    int from = 0;
    int to = 0;
    int source = 0;
};

Span spanAt(Side side, bool slides, int size, int step, int steps) {
    const int length = step * size / steps;
    switch (side) {
    case Side::kStart:
        return {0, length, slides ? size - length : 0};
    case Side::kEnd:
        return {size - length, size, slides ? 0 : size - length};
    case Side::kMiddle: {
        const int hidden = (steps - step) * (size / 2) / steps;
        return {hidden, size - hidden, hidden};
    }
    default:
        return {0, size, 0};
    }
}

// A colour on its way to another, `at` of 256.
uint8_t between(int from, int to, int at) {
    return uint8_t(from + (to - from) * at / 256);
}

int stepsOf(int picture) { // 0xc5c21
    return picture <= 1 ? 1 : picture == 2 ? 16 : 32;
}

} // namespace

// 0xa1a0e, whose overlaps are measured from the older area's left and top.
void Screen::add(Area area) {
    area = {std::max(area.left, 0), std::max(area.top, 0), std::min(area.right, kScreenWidth),
            std::min(area.bottom, kScreenHeight)};
    if (area.left >= area.right || area.top >= area.bottom)
        return;
    for (size_t i = 0; i < drawn.size();) {
        const Area &old = drawn[i];
        const int across = area.right - old.left;
        const int down = area.bottom - old.top;
        const bool apart = across <= 0 || down <= 0 || area.left >= old.right || area.top >= old.bottom;
        if (apart || across < std::min(area.right - area.left, old.right - old.left) / 2 ||
            down < std::min(area.bottom - area.top, old.bottom - old.top) / 2) {
            ++i;
            continue;
        }
        area = {std::min(area.left, old.left), std::min(area.top, old.top), std::max(area.right, old.right),
                std::max(area.bottom, old.bottom)};
        drawn[i] = drawn.back();
        drawn.pop_back();
        i = 0;
    }
    drawn.push_back(area);
}

Transition::Transition(const Colors &from, const FilmPicture &to, Cut cut)
    : _from(from), _to(to), _cut{cut.picture & 0xff, cut.colors}, _steps(cut ? stepsOf(_cut.picture) : 0) {
}

bool Transition::step(Screen &screen) {
    const Colors next = colorsAt(_step);
    const bool changed = next != screen.colors;
    screen.colors = next;
    if (_step == 0)
        for (const Area &area : _to.drawn)
            screen.add(area);
    if (_cut)
        showPart(screen);
    else
        showDrawn(screen);
    ++_step;
    return changed;
}

// 0xc5c79
Colors Transition::colorsAt(int step) const {
    const Colors black{};
    const int half = _steps / 2;
    const Colors *from = &_from;
    const Colors *to = &_to.colors;
    int at = step * 256 / std::max(_steps, 1);
    switch (_cut.colors) {
    case 2:
        if (step < half) {
            to = &black;
            at = step * 256 / half;
        } else {
            from = &black;
            at = (step - half) * 256 / (_steps - half);
        }
        break;
    case 3:
        to = &black;
        break;
    case 4:
        from = &black;
        break;
    case 5:
        break;
    default:
        at = step < half ? 0 : 256;
        break;
    }
    Colors out;
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = between((*from)[i], (*to)[i], at);
    return out;
}

// 0x9fcd8. The original compares four pixels at a time where it can, so that
// one that differs brings its neighbours along (0xd16a4).
void Transition::showDrawn(Screen &screen) const {
    for (const Area &area : screen.drawn)
        for (int y = area.top; y < area.bottom; ++y)
            for (int x = area.left, length = 0; x < area.right; x += length) {
                length = x % 4 == 0 && x + 4 <= area.right ? 4 : 1;
                const int at = y * kScreenWidth + x;
                const auto from = _to.pixels.begin() + at;
                if (screen.compares && std::equal(from, from + length, screen.assumed.begin() + at))
                    continue;
                std::copy_n(from, length, screen.pixels.begin() + at);
                std::copy_n(from, length, screen.assumed.begin() + at);
            }
    screen.compares = true;
    screen.drawn.clear();
}

// 0xc63f8
void Transition::showPart(Screen &screen) const {
    const int picture = _cut.picture;
    const bool opens = picture >= kFirstOpening;
    if (!opens) { // the others leave the areas for the next picture, too
        screen.compares = false;
        screen.drawn.clear();
    }
    if ((picture == 2 || picture == 3) && _step != _steps / 2 && _step != _steps)
        return;
    if (picture >= kPastOpenings && picture < kPastNothing)
        return;
    Opening opening;
    if (opens && picture < kPastOpenings)
        opening = kOpenings[picture - kFirstOpening];
    const Span across = spanAt(opening.across, opening.slides, kScreenWidth, _step, _steps);
    const Span down = spanAt(opening.down, opening.slides, kScreenHeight, _step, _steps);
    for (int y = down.from; y < down.to; ++y) {
        const auto from = _to.pixels.begin() + (down.source + y - down.from) * kScreenWidth + across.source;
        const auto to = y * kScreenWidth + across.from;
        std::copy_n(from, across.to - across.from, screen.pixels.begin() + to);
        if (opens)
            std::copy_n(from, across.to - across.from, screen.assumed.begin() + to);
    }
}

} // namespace reluva::jedi
