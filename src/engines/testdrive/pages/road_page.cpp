// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/pages/viewers.h"

#include "common/maths.h"

#include <algorithm>
#include <numbers>

namespace reluva::testdrive {

namespace {

constexpr Color kRoad = {150, 150, 160};
constexpr Color kThing = {240, 180, 60};
constexpr Color kHere = {240, 80, 70};

struct Spot {
    double x = 0;
    double y = 0;
};

// Draws them as large as fits in the box, across and down scaled alike if `even`.
void drawPath(Surface &screen, const Rect &box, const std::vector<Spot> &path, size_t at, bool even) {
    const auto [left, right] = std::ranges::minmax(path, {}, &Spot::x);
    const auto [top, bottom] = std::ranges::minmax(path, {}, &Spot::y);
    double across = box.width() / std::max(right.x - left.x, 1.0);
    double down = box.height() / std::max(bottom.y - top.y, 1.0);
    if (even)
        across = down = std::min(across, down);
    const auto dot = [&](const Spot &spot, int size, Color color) {
        const int x = box.left + int((spot.x - left.x) * across);
        const int y = box.top + int((spot.y - top.y) * down);
        fillBox(screen, {x - size, y - size, x + size + 1, y + size + 1}, color);
    };
    for (const Spot &spot : path)
        dot(spot, 0, kRoad);
    dot(path[at], 3, kHere);
}

} // namespace

size_t RoadPage::handleKey(uint32_t key, size_t shown) {
    constexpr size_t kStep = 40;
    if (key == key::kUp)
        _at += kStep;
    else if (key == key::kDown)
        _at -= std::min(_at, kStep);
    return shown;
}

void RoadPage::draw(Surface &screen, size_t shown, uint64_t /*now*/) {
    const std::vector<uint8_t> &road = _data.program.roads[shown];
    const auto kind = [&](size_t stretch) -> const RoadKind & { return _data.program.roadKinds[road[stretch]]; };
    _at = std::min(_at, road.size() - 1);

    // How far a curve of 1 turns the road isn't worked out; at a tenth of a
    // degree each stage makes a road that could be driven.
    constexpr double kTurn = std::numbers::pi / 1800;
    std::vector<Spot> above;
    std::vector<Spot> beside;
    Spot place;
    double heading = 0;
    double height = 0;
    for (size_t i = 0; i < road.size(); ++i) {
        above.push_back(place);
        beside.push_back({double(i), -height});
        heading += kind(i).curve * kTurn;
        height += kind(i).slope;
        place.x += maths::sin(heading);
        place.y -= maths::cos(heading);
    }
    drawPath(screen, {16, 40, 624, 216}, above, _at, true);
    drawPath(screen, {16, 244, 624, 284}, beside, _at, false);
    write(screen, 4, 24, "from above, if a curve of 1 turned it a tenth of a degree");
    write(screen, 4, 230, "its height, from the slopes");

    // The stretches from here on, four pixels each: curve up or down from
    // the first line, slope from the second, and what's there under both.
    constexpr int kEach = 4;
    constexpr int kCurves = 326;
    constexpr int kSlopes = 372;
    write(screen, 4, 296, "from here on: curve, slope, and the number of what's there");
    fillBox(screen, {0, kCurves, screen.w, kCurves + 1}, kRoad);
    fillBox(screen, {0, kSlopes, screen.w, kSlopes + 1}, kRoad);
    int free = 0; // how far the last number written reaches
    for (size_t i = _at; i < road.size() && int(i - _at) * kEach < screen.w; ++i) {
        const int x = int(i - _at) * kEach;
        const RoadKind &here = kind(i);
        const auto bar = [&](int middle, int size) {
            fillBox(screen, {x, std::min(middle, middle - size), x + kEach - 1, std::max(middle, middle - size)},
                    kRoad);
        };
        bar(kCurves, here.curve);
        bar(kSlopes, here.slope / 4);
        if (here.object == 0)
            continue;
        fillBox(screen, {x, 392, x + kEach - 1, 396}, kThing);
        const std::string number = std::to_string(here.object);
        if (x >= free) {
            write(screen, x, 400, number);
            free = x + int(number.size() + 1) * 6;
        }
    }
    drawHeading(screen, shown, count(),
                "stage " + std::to_string(shown + 1) + "  " + std::to_string(road.size()) + " stretches  at " +
                    std::to_string(_at) + ", kind " + std::to_string(road[_at]));
    drawKeys(screen, "Left/Right: stage  Up/Down: along the road");
}

} // namespace reluva::testdrive
