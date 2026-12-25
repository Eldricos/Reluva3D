// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/road_sight.h"

#include "common/maths.h"

#include <algorithm>
#include <cstdlib>
#include <numbers>

namespace reluva::testdrive {

/** How a view is laid out on the screen. */
struct RoadSight::Lens {
    bool behind;
    int slices;      // as kSlices
    int across;      // quarters of a pixel for something as far to the side as it's away
    int furthest;    // the most of them either way
    int middle;      // straight ahead, in the same
    int horizon;     // the row that's level with the driver's eyes
    int bottom;      // the row below the last
    int left;        // its left edge
    int hiddenCliff; // what's kept for a cliff that hides all of it
    int bendRow;     // for no bend
};

namespace {

constexpr int kDegree = 256;
constexpr int kRight = 320; // the screen's edge

int rounded(double value) {
    constexpr double kAlike = 1e-9; // 15 times the sine of 30 degrees is 7.5
    return int(value + 0.5 + kAlike);
}

/** The original's tables of angles in whole degrees, which are these rounded. */
struct Angles {
    static constexpr int kSteps = 45; ///< From 45 degrees to 90.

    Angles() {
        const auto sine = [](int degrees) { return maths::sin(degrees * std::numbers::pi / 180); };
        for (int i = 0; i <= 180; ++i)
            rise[size_t(i)] = rounded(15 * sine(i));
        for (int i = 0; i <= kSteps; ++i) {
            sineFrom45[size_t(i)] = rounded(46080 * sine(kSteps + i));
            tangentFrom45[size_t(i)] = i == kSteps ? 0xffff : rounded(256 * sine(kSteps + i) / sine(kSteps - i));
        }
    }

    std::array<int, 181> rise{};                 ///< How far a stretch, 15 long, goes up or to the side (DS:0x22f2).
    std::array<int, kSteps + 1> sineFrom45{};    ///< Times 46,080 (DS:0x2420).
    std::array<int, kSteps + 1> tangentFrom45{}; ///< Times 256 (DS:0x24d6).
};

const Angles &angles() {
    static const Angles kAngles;
    return kAngles;
}

int rise(int degrees) {
    const int up = angles().rise[size_t(std::abs(degrees))];
    return degrees < 0 ? -up : up;
}

// 46,080 times the sine of the angle whose tangent is `ratio` / 256, at
// least 1 (0x3a18). From 32,768 the ratio is taken for one below 0, and the
// angle for 68 degrees, though it's all but 90.
int sineOfRatio(int ratio) {
    constexpr int kTurned = 0x8000;
    constexpr int kTurnedMost = 23;
    size_t step = size_t(ratio >= kTurned ? kTurnedMost : Angles::kSteps);
    while (step > 0 && ratio < angles().tangentFrom45[step])
        step--;
    return angles().sineFrom45[step];
}

// What 16-bit division gives, and the program's own handler for when it can't (DS:0x1423).
int divide(int64_t value, int by) {
    constexpr int kMost = 0xffff;
    return by == 0 ? kMost : int(std::min<int64_t>(value / by, kMost));
}

int distanceOf(int slice) {
    constexpr int kFirst = 49;
    constexpr int kStretch = 15;
    return kFirst + (slice - 1) * kStretch;
}

/** An edge of the road between two slices, followed from the far one down (0x3a37). */
class EdgeLine {
public:
    /** Between `from` and `to` across the screen there are `height` rows; past an edge of the screen it stays there. */
    EdgeLine(int from, int to, int height, int left, int right)
        : _at(from), _way(to < from ? -1 : 1), _run(std::abs(to - from)), _height(height),
          _limit(to < from ? left : right) {}

    /** Where it is at the next row. */
    int next() {
        if (_stopped)
            return _limit;
        return _run > _height ? nextFlat() : nextSteep();
    }

private:
    // The original counts in signed bytes, so a run of 256 or more is taken for a shorter one.
    int nextSteep() {
        const int here = _at;
        _over = int8_t(_over + _run);
        if (_over > int8_t(uint8_t(_height) >> 1)) {
            _over = int8_t(_over - _height);
            _at += _way;
            // It's to the right that the limit itself is past the edge already, which is the same.
            _stopped = _way < 0 ? _at < _limit : _at >= _limit;
        }
        return here;
    }

    int nextFlat() {
        if (_started)
            _at += _way;
        _started = true;
        do {
            _at += _way;
            if (_way < 0 ? _at < _limit : _at > _limit) {
                _stopped = true;
                return _limit;
            }
            _over = int8_t(_over + _height);
        } while (_over <= uint8_t(_run) >> 1);
        _at -= _way;
        _over = int8_t(_over - _run);
        return _at;
    }

    int _at;
    int _way;
    int _run;
    int _height;
    int _limit;
    int8_t _over = 0;
    bool _started = false;
    bool _stopped = false;
};

} // namespace

const RoadSight::Lens RoadSight::kWindscreen = {.behind = false,
                                                .slices = kSlices,
                                                .across = 600,
                                                .furthest = 3200,
                                                .middle = 120 * 4,
                                                .horizon = 70,
                                                .bottom = kRows,
                                                .left = 0,
                                                .hiddenCliff = -33,
                                                .bendRow = 140};
const RoadSight::Lens RoadSight::kMirror = {.behind = true,
                                            .slices = 25,
                                            .across = 150,
                                            .furthest = 800,
                                            .middle = 280 * 4,
                                            .horizon = 10,
                                            .bottom = 17,
                                            .left = kMirrorLeft,
                                            .hiddenCliff = 230,
                                            .bendRow = 30};

RoadSight::RoadSight(const Program &program, Way way)
    : _program(program), _lens(way == Way::kBehind ? kMirror : kWindscreen) {
}

int RoadSight::halfWidth(int slice) {
    return rounded(40500.0 / distanceOf(slice));
}

// By 0x2421 and 0x285b.
int RoadSight::rowOf(const RoadSlice &slice, int distance) const {
    constexpr int kMost = 0x45;
    const int side = std::abs(slice.x);
    const int further = std::max(side, distance);
    const int sine = sineOfRatio(divide(int64_t(further) * 256, std::min(side, distance)));
    const int down = std::min(divide(int64_t(sine) * std::abs(slice.y), further) >> 8, kMost);
    const int row = slice.y < 0 ? down : -down;
    return _lens.behind ? std::clamp(row >> 2, 0, _lens.bottom) + _lens.horizon : row + _lens.horizon;
}

// By 0x23f2 and 0x282c.
int RoadSight::columnOf(int x, int distance) const {
    const int across = std::min(divide(int64_t(std::abs(x)) * _lens.across, distance), _lens.furthest);
    return _lens.middle + (x < 0 ? -across : across);
}

// By 0x2206 and 0x2639. A shoulder is a quarter of half the road.
void RoadSight::placeEdges(RoadSlice &slice, int distance, int halfWidth) const {
    const int centre = columnOf(slice.x, distance);
    const int outer = halfWidth + (halfWidth + 2) / 4;
    slice.centre = centre >> 2;
    slice.edges = {(centre - outer) >> 2, (centre - halfWidth) >> 2, (centre + halfWidth) >> 2, (centre + outer) >> 2};
}

// By 0x2254 and 0x2689: where the drop shows, and where the cliff hides what's further on.
void RoadSight::limitSight(int slice, bool &hidden) {
    const RoadSlice &here = slices[size_t(slice)];
    const RoadEdges &edges = here.edges;
    if (slice > 1 && edges.outerLeft < slices[size_t(slice) - 1].edges.outerLeft && edges.outerLeft < bend &&
        here.row < bendRow) {
        bend = edges.outerLeft;
        bendRow = here.row;
    }
    if (edges.outerLeft > cliff)
        hidden = true;
    if (edges.outerRight >= cliff)
        return;
    const bool over = here.row <= bendRow;
    if (over) {
        cliff = edges.outerRight;
        cliffRow = here.row;
        cliffSlice = slice;
    }
    if (edges.outerRight > _lens.left)
        return;
    if (over)
        cliff = _lens.hiddenCliff;
    hidden = true;
}

// By 0x2054 and 0x2478.
void RoadSight::look(const DrivingState &state) {
    constexpr int kEyes = -12;
    constexpr int kFurthestTurn = 75 * kDegree;
    constexpr int kNearest = 5; // however little is in sight, it's as far as here
    constexpr int kBehindUs = 2;
    const int endBefore = end;
    int firstChanged = 0;
    bool hidden = false;
    horizon = _lens.bottom;
    cliff = kRight + 1;
    cliffRow = _lens.bottom;
    cliffSlice = 0;
    bend = kRight + 1;
    bendRow = _lens.bendRow;

    const std::vector<uint8_t> &road = _program.roads[state.stage];
    const int way = _lens.behind ? -1 : 1;
    int place = _lens.behind ? state.place - kBehindUs : state.place;
    int slope = 0;
    int angle = state.view * way;
    int x = state.across >> 3;
    int y = kEyes;
    int n = 1;
    for (; n < _lens.slices && (!hidden || n < kNearest); ++n) {
        // Past its end the road goes on straight and level.
        const RoadKind &kind = _program.roadKinds[size_t(place) < road.size() ? road[size_t(place)] : 0];
        place += way;
        slope = int16_t(slope + kind.slope * 4);
        y += rise(slope >> 8);
        angle = std::clamp(angle + kind.curve * 64, -kFurthestTurn, kFurthestTurn);
        x += 2 * rise(angle >> 8);

        RoadSlice &slice = slices[size_t(n)];
        if (firstChanged == 0 && (n >= endBefore || slice.x != x || slice.y != y))
            firstChanged = n;
        slice.x = x;
        slice.y = y;
        slice.object = uint8_t(kind.object);
        const int distance = distanceOf(n);
        slice.row = rowOf(slice, distance);
        if (slice.row < horizon) {
            horizon = slice.row;
            horizonSlice = n;
        }
        if (n > 1 && slice.row == slices[size_t(n) - 1].row) {
            slice.centre = slices[size_t(n) - 1].centre;
            slice.edges = slices[size_t(n) - 1].edges;
            continue;
        }
        placeEdges(slice, distance, _lens.behind ? halfWidth(n) / 2 : halfWidth(n));
        limitSight(n, hidden);
    }
    end = n;
    if (firstChanged != 0)
        fillRows(firstChanged);
}

// By 0x22da and 0x2714. The rows down to the last slice that's as it was are
// left as they are, as in the original: when the nearest slice is above the
// bottom, those below it can be from an earlier step.
void RoadSight::fillRows(int firstChanged) {
    constexpr int kPastCliff = 6;
    int near = 1; // the slice whose row is `bottom`, or the first
    int bottom = _lens.bottom;
    for (int n = 1; n < firstChanged; ++n)
        if (slices[size_t(n)].row < bottom) {
            bottom = slices[size_t(n)].row;
            near = n;
        }
    int right = kRight + 1;
    for (int n = firstChanged; n < end && bottom != horizon; ++n) {
        const RoadSlice &to = slices[size_t(near)];
        const RoadSlice &from = slices[size_t(n)];
        if (from.row >= bottom || from.row == to.row)
            continue;
        if (n >= cliffSlice)
            right = cliff + kPastCliff;
        if (bottom - from.row == 1) {
            const auto limited = [&](int at) { return at < _lens.left ? _lens.left : std::min(at, right); };
            rows[size_t(from.row)] = {limited(from.edges.outerLeft), limited(from.edges.left),
                                      limited(from.edges.right), limited(from.edges.outerRight)};
        } else {
            for (int RoadEdges::*const edge :
                 {&RoadEdges::outerLeft, &RoadEdges::left, &RoadEdges::right, &RoadEdges::outerRight}) {
                EdgeLine line(from.edges.*edge, to.edges.*edge, to.row - from.row, _lens.left, right);
                for (int row = from.row; row < bottom; ++row)
                    rows[size_t(row)].*edge = line.next();
            }
        }
        near = n;
        bottom = from.row;
    }
}

} // namespace reluva::testdrive
