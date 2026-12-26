// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How Test Drive's shapes, lines and letters are put on the screen, and
// where the road is on it. That the whole screen is the original's is
// checked with the original's program (tools/testdrive-re/).

#include "engines/testdrive/game/canvas.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/moment.h"
#include "engines/testdrive/game/road_sight.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <vector>

using namespace reluva;
using namespace reluva::testdrive;

namespace {

using Way = Canvas::Way;
using Pixels = std::vector<uint8_t>;

/** A shape of one row. */
Shape rowShape(const Pixels &pixels, Point place = {}) {
    Shape shape;
    shape.width = int(pixels.size());
    shape.height = 1;
    shape.place = place;
    shape.pixels = pixels;
    return shape;
}

Pixels join(std::initializer_list<Pixels> parts) {
    Pixels out;
    for (const Pixels &part : parts)
        out.insert(out.end(), part.begin(), part.end());
    return out;
}

void testWays() {
    const Shape shape = rowShape({0, 1, 2, 4, 8, 15, 3, 12});
    const auto drawn = [&](Way way) {
        Canvas canvas(8, 1);
        canvas.fill(5);
        canvas.draw(shape, {}, way);
        return canvas.pixels();
    };
    CHECK(drawn(Way::kCopy) == shape.pixels);
    CHECK(drawn(Way::kAnd) == Pixels({0, 1, 0, 4, 0, 5, 1, 4}));
    CHECK(drawn(Way::kOr) == Pixels({5, 5, 7, 5, 13, 15, 7, 13}));
    CHECK(drawn(Way::kXor) == Pixels({5, 4, 7, 1, 13, 10, 6, 9}));

    // An outline is see-through where it's 15.
    Canvas canvas(8, 1);
    canvas.fill(5);
    canvas.draw(rowShape({15, 15, 0, 0, 0, 0, 15, 15}), rowShape({0, 0, 1, 2, 3, 4, 0, 0}), {});
    CHECK(canvas.pixels() == Pixels({5, 5, 1, 2, 3, 4, 5, 5}));
}

void testPlaces() {
    Shape shape = rowShape(Pixels(8, 9), {7, 1});
    shape.hotSpot = {2, -1};
    Canvas canvas(16, 3);
    canvas.draw(shape, {5, 1}, Way::kCopy);
    CHECK(canvas.pixels() == join({Pixels(35, 0), Pixels(8, 9), Pixels(5, 0)}));
    // A place of its own counts from the fourth pixel before.
    canvas.fill(0);
    canvas.drawInPlace(shape, Way::kCopy);
    CHECK(canvas.pixels() == join({Pixels(20, 0), Pixels(8, 9), Pixels(20, 0)}));
    // Only the window's are touched.
    canvas.setWindow({6, 0, 9, 99});
    CHECK(canvas.window().bottom == 3);
    canvas.fill(0);
    CHECK(canvas.pixels() == join({Pixels(20, 0), {9, 9, 0, 0, 0, 9, 9, 9}, Pixels(20, 0)}));
    // A run that starts before a row's start starts in the row above, and none goes past the canvas.
    Canvas rows(8, 2);
    rows.addRun(-2, 1, 4, 5);
    rows.addRun(6, 1, 100, 2);
    CHECK(rows.pixels() == Pixels({0, 0, 0, 0, 0, 0, 5, 5, 5, 5, 0, 0, 0, 0, 2, 2}));
}

// The planes that a canvas lacks aren't drawn, nor changed on the one it's copied to.
void testPlanes() {
    Canvas road(8, 1, 7);
    road.draw(rowShape({0, 1, 7, 8, 9, 15, 2, 3}), {}, Way::kCopy);
    CHECK(road.pixels() == Pixels({0, 1, 7, 0, 1, 7, 2, 3}));
    Canvas screen(16, 1);
    screen.fill(12);
    screen.copy(road, {4, 0});
    CHECK(screen.pixels() == join({Pixels(4, 12), {8, 9, 15, 8, 9, 15, 10, 11}, Pixels(4, 12)}));
}

// What the window's left edge cuts is drawn wrongly, as in the original.
void testLeftEdge() {
    const Shape shape = rowShape(join({Pixels(8, 1), Pixels(8, 2)}));
    const auto drawnAt = [&](int x, Way way = Way::kOr) {
        Canvas canvas(32, 1);
        canvas.setWindow({8, 0, 16, 1});
        canvas.draw(shape, {x, 0}, way);
        return canvas.pixels();
    };
    CHECK(drawnAt(8) == join({Pixels(8, 0), Pixels(8, 1), Pixels(16, 0)}));
    // Past the window's right edge.
    CHECK(drawnAt(6) == join({Pixels(8, 0), Pixels(6, 1), Pixels(8, 2), Pixels(10, 0)}));
    CHECK(drawnAt(0) == join({Pixels(8, 0), Pixels(8, 2), Pixels(16, 0)}));
    // Up to 3 pixels from a multiple of 8, the part that's cut off comes over the rest, but not if it's copied.
    CHECK(drawnAt(1) == join({Pixels(9, 0), Pixels(7, 3), {2}, Pixels(15, 0)}));
    CHECK(drawnAt(3) == join({Pixels(11, 0), Pixels(5, 3), Pixels(3, 2), Pixels(13, 0)}));
    CHECK(drawnAt(3, Way::kCopy) == join({Pixels(8, 0), Pixels(3, 1), Pixels(8, 2), Pixels(13, 0)}));
    CHECK(drawnAt(4) == join({Pixels(8, 0), Pixels(4, 1), Pixels(8, 2), Pixels(12, 0)}));
    // Not at all with 7 pixels left.
    CHECK(drawnAt(-1) == Pixels(32, 0));
}

void testLines() {
    const auto drawn = [](const Line &line) {
        Canvas canvas(8, 4, 7);
        canvas.drawLine(line);
        Pixels out;
        for (size_t i = 0; i < canvas.pixels().size(); ++i)
            if (canvas.pixels()[i] == 7)
                out.push_back(uint8_t(i / 8 * 10 + i % 8));
        return out;
    };
    CHECK(drawn({{2, 1}, {5, 1}}) == Pixels({12, 13, 14, 15}));
    CHECK(drawn({{2, 3}, {2, 1}}) == Pixels({12, 22, 32}));
    CHECK(drawn({{0, 0}, {3, 3}}) == Pixels({0, 11, 22, 33}));
    CHECK(drawn({{3, 0}, {0, 3}}) == drawn({{0, 3}, {3, 0}}));
    CHECK(drawn({{0, 0}, {7, 1}}) == Pixels({0, 1, 2, 3, 14, 15, 16, 17}));
    // Outside the window there's nothing of it.
    CHECK(drawn({{6, 2}, {9, 2}}) == Pixels({26, 27}));
}

void testText() {
    Program program;
    program.letters['A'] = {0x81, 0, 0, 0, 0, 0, 0, 0xf0};
    Canvas canvas(16, 8);
    canvas.fill(9);
    canvas.drawText(program, "A", {8, 0}, 3, 1);
    CHECK(canvas.pixels()[7] == 9 && canvas.pixels()[8] == 3 && canvas.pixels()[9] == 1);
    CHECK(canvas.pixels()[15] == 3 && canvas.pixels()[7 * 16 + 11] == 3 && canvas.pixels()[7 * 16 + 12] == 1);
}

/** A road of one kind of stretch, seen from its start. */
struct Seen {
    Program program;
    CarFigures car;
    RoadSight ahead{program, RoadSight::Way::kAhead};
    RoadSight behind{program, RoadSight::Way::kBehind};

    explicit Seen(const RoadKind &kind, size_t length = 200) {
        program.roadKinds[1] = kind;
        program.roads[0].assign(length, 1);
        Driving driving(program);
        driving.startStage(car, 0);
        DrivingState state = driving.state();
        state.across = 0;
        ahead.look(state);
        behind.look(state);
    }
};

void testRoad() {
    const Seen flat({});
    CHECK(flat.ahead.end == RoadSight::kSlices && flat.ahead.horizon > 19 && flat.ahead.horizon < 90);
    for (int i = 1; i < RoadSight::kSlices; ++i) {
        const RoadSlice &slice = flat.ahead.slices[size_t(i)];
        CHECK(slice.y == flat.ahead.slices[1].y);
        CHECK(slice.edges.outerLeft <= slice.edges.left && slice.edges.left < slice.edges.right);
        CHECK(slice.edges.right <= slice.edges.outerRight);
        CHECK(i == 1 || slice.row <= flat.ahead.slices[size_t(i - 1)].row);
        CHECK(i == 1 || flat.ahead.halfWidth(i) <= flat.ahead.halfWidth(i - 1));
    }
    // It goes straight away from us, and narrows all the way up.
    for (int row = flat.ahead.horizon + 1; row < RoadSight::kRows; ++row) {
        const auto width = [&](int at) { return flat.ahead.rows[size_t(at)].right - flat.ahead.rows[size_t(at)].left; };
        CHECK(width(row) >= width(row - 1));
    }

    const Seen up({.slope = 8});
    const Seen down({.slope = -8});
    CHECK(up.ahead.horizon < flat.ahead.horizon && down.ahead.horizon > flat.ahead.horizon);
    const Seen oneWay({.curve = 4});
    const Seen otherWay({.curve = -4});
    const auto centre = [](const Seen &seen) { return seen.ahead.slices[20].centre; };
    CHECK((centre(oneWay) < centre(flat)) != (centre(otherWay) < centre(flat)));
    // Behind, it's in the mirror's part of the screen.
    CHECK(flat.behind.slices[5].centre > RoadSight::kMirrorLeft && flat.behind.end > 5);
    // Past its end the road's kind 0, which here is flat.
    const Seen ends({.slope = 8}, 60);
    CHECK(ends.ahead.slices[39].y < up.ahead.slices[39].y || ends.ahead.end < up.ahead.end);
}

// Between two steps everything goes on evenly, and gets to where the next one has it.
void testMoments() {
    constexpr int kParts = Driving::kTicksPerStep;
    DrivingState before;
    before.place = 50;
    before.into = 10;
    before.stretchCount = 200;
    before.things[DrivingState::kOncoming] = {60, 20, 3, 0};
    before.things[DrivingState::kSameWay] = {52, 5, 7, 0};
    before.things[DrivingState::kObstacle] = {50, 0, 1, 2};
    before.police = Police::kPassing;
    before.policePlace = 49;
    before.policeInto = 10;
    before.policeAcross = 8;
    DrivingState after = before;
    after.place = 51;
    after.into = 30; // 70 further
    after.stretchCount = 201;
    after.things[DrivingState::kOncoming].into = 0;
    // Another came in before it in the list.
    after.things[DrivingState::kOncoming + 1] = after.things[DrivingState::kOncoming];
    after.things[DrivingState::kOncoming] = {105, 0, 4, 0};
    after.things[DrivingState::kSameWay] = {53, 45, 7, 0};
    after.things[DrivingState::kObstacle] = {};
    after.policePlace = 50;
    after.policeInto = 30;
    after.policeAcross = 9;

    const auto along = [](int place, int into) { return (place + 1) * Driving::kStretch - into; };
    const auto at = [&](const DrivingState &state, size_t thing) {
        return along(state.things[thing].place, state.things[thing].into);
    };
    for (int part = 0; part <= kParts; ++part) {
        const DrivingState moment = momentBetween(before, after, part, kParts);
        CHECK(along(moment.place, moment.into) == along(50, 10) + 70 * part / kParts);
        CHECK(moment.stretchCount == 200 + moment.place - 50 && moment.into > 0);
        // What comes towards us counts down as it does.
        CHECK(at(moment, DrivingState::kOncoming + 1) == 60 * 90 + 20 - 20 * part / kParts);
        CHECK(at(moment, DrivingState::kOncoming) == 105 * 90);
        CHECK(at(moment, DrivingState::kSameWay) == along(52, 5) + 50 * part / kParts);
        CHECK(moment.things[DrivingState::kObstacle].place == 50);
        CHECK(along(moment.policePlace, moment.policeInto) == along(49, 10) + 70 * part / kParts);
        CHECK(moment.policeAcross == (kMomentLane / 16) * 8 + kMomentLane / 16 * part / kParts);
    }
    // One that has hit us is where we are, whichever way it came.
    after.outcome = Outcome::kWrecked;
    after.things[DrivingState::kOncoming + 1] = {52, 30, 3, 0};
    const DrivingState hit = momentBetween(before, after, 1, 1);
    CHECK(at(hit, DrivingState::kOncoming + 1) - along(hit.place, hit.into) == Driving::kStretch);
}

// Going along a road, nothing on it jumps, least of all from one stretch to the next.
void testMovingRoad() {
    constexpr int kStretch = Driving::kStretch;
    Program program;
    program.roadKinds[1] = {.curve = 6, .slope = 3};
    program.roadKinds[2] = {.curve = -9, .slope = -2};
    program.roads[0].assign(200, 0);
    for (size_t i = 60; i < 140; ++i)
        program.roads[0][i] = i < 90 ? 1 : 2;
    RoadSight ahead(program, RoadSight::Way::kAhead);
    RoadSight behind(program, RoadSight::Way::kBehind);
    const auto lookFrom = [&](int along) {
        DrivingState state;
        state.across = -100;
        state.place = along / kStretch;
        state.into = kStretch - along % kStretch;
        ahead.lookBetween(state);
        behind.lookBetween(state);
    };
    for (int along = 50 * kStretch; along < 130 * kStretch; along += 9) {
        lookFrom(along);
        const RoadSight aheadBefore = ahead;
        const RoadSight behindBefore = behind;
        lookFrom(along + 9);
        const int passed = (along + 9) / kStretch - along / kStretch;
        const auto isNear = [](const RoadSlice &a, const RoadSlice &b, int within) {
            return std::abs(a.row - b.row) <= within && std::abs(a.centre - b.centre) <= within;
        };
        for (int n = 4; n < std::min(ahead.end, aheadBefore.end) - 1; ++n)
            CHECK(isNear(ahead.slices[size_t(n)], aheadBefore.slices[size_t(n + passed)], 6));
        for (int n = 4; n < std::min(behind.end, behindBefore.end) - 1; ++n)
            CHECK(isNear(behind.slices[size_t(n + passed)], behindBefore.slices[size_t(n)], 3));
        CHECK(std::abs(ahead.horizon - aheadBefore.horizon) <= 2);
        // Where the cliff hides all of it, they're as they come.
        for (int row = ahead.horizon; ahead.cliff >= 0 && row < RoadSight::kRows; ++row) {
            const RoadEdges &edges = ahead.rows[size_t(row)];
            CHECK(edges.outerLeft <= edges.left && edges.left <= edges.right && edges.right <= edges.outerRight);
        }
    }
    // Between two slices it's between them.
    const RoadSlice middle = ahead.between(6, 0.5);
    CHECK(middle.row <= ahead.slices[5].row && middle.row >= ahead.slices[6].row);
    CHECK(ahead.between(6, 0).centre == ahead.slices[6].centre && ahead.between(6, 1).row == ahead.slices[5].row);
}

// What the screens but the road's do with the picture.
void testMoves() {
    Canvas canvas(8, 3);
    for (int y = 0; y < 3; ++y)
        canvas.fill({0, y, 8, y + 1}, uint8_t(y + 1));
    const auto rows = [&] { return Pixels({canvas.pixels()[0], canvas.pixels()[8], canvas.pixels()[16]}); };
    canvas.moveUp(0, 3);
    CHECK(rows() == Pixels({2, 3, 3}));
    canvas.moveDown(0, 2);
    CHECK(rows() == Pixels({2, 2, 3}));
    Canvas other(8, 1);
    other.fill(9);
    canvas.copyRow(other, 0, 1);
    CHECK(rows() == Pixels({2, 9, 3}));
    canvas.invert({0, 1, 8, 3});
    CHECK(rows() == Pixels({2, 6, 12}));
    // The window cuts what's filled, but not what's cleared.
    canvas.setWindow({0, 1, 8, 2});
    canvas.fill(5);
    CHECK(rows() == Pixels({2, 5, 12}));
    canvas.clear();
    CHECK(rows() == Pixels({0, 0, 0}));
}

// Each pixel changes in one of the steps, an eighth of them in each.
void testDissolve() {
    constexpr int kWidth = 320;
    constexpr int kHeight = 200;
    Canvas canvas(kWidth, kHeight);
    Canvas to(kWidth, kHeight);
    to.fill(7);
    for (int step = 0; step < 8; ++step) {
        CHECK(std::ranges::count(canvas.pixels(), 7) == ptrdiff_t(kWidth) * kHeight / 8 * step);
        canvas.dissolveTo(to, step);
    }
    CHECK(canvas.pixels() == to.pixels());
}

void testTextPlaces() {
    Program program;
    program.letters['l'].fill(0x80);
    Canvas canvas(32, 8);
    canvas.setWindow({0, 0, 8, 8});
    canvas.drawText(program, "l", {15, 0}, 3, 1);
    CHECK(canvas.pixels()[7] == 0 && canvas.pixels()[8] == 3 && canvas.pixels()[9] == 1 && canvas.pixels()[16] == 0);
    canvas.clear();
    // The middle of three letters would be 4 pixels on.
    canvas.drawCentred(program, "lll", 0, 3, 0);
    CHECK(canvas.pixels()[0] == 3 && canvas.pixels()[16] == 3 && canvas.pixels()[24] == 0);
}

} // namespace

static const test::Suite kSuite("testdrive.unit.drawing",
                                {{"ways", [](const std::filesystem::path &) { testWays(); }},
                                 {"places", [](const std::filesystem::path &) { testPlaces(); }},
                                 {"planes", [](const std::filesystem::path &) { testPlanes(); }},
                                 {"left edge", [](const std::filesystem::path &) { testLeftEdge(); }},
                                 {"lines", [](const std::filesystem::path &) { testLines(); }},
                                 {"text", [](const std::filesystem::path &) { testText(); }},
                                 {"text's places", [](const std::filesystem::path &) { testTextPlaces(); }},
                                 {"moves", [](const std::filesystem::path &) { testMoves(); }},
                                 {"dissolve", [](const std::filesystem::path &) { testDissolve(); }},
                                 {"moments", [](const std::filesystem::path &) { testMoments(); }},
                                 {"moving road", [](const std::filesystem::path &) { testMovingRoad(); }},
                                 {"road", [](const std::filesystem::path &) { testRoad(); }}});
