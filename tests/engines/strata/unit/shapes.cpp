// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's reshaping, gradients and finding, on maps drawn here: sectors turned, mirrored and scaled with what
// stands in them, each side still facing its own sector; light and heights spread along a row of rooms; and what's
// like a sector, wall or thing, or has a tag, found.

#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/editor/shape_ops.h"
#include "engines/strata/world/level.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

int room(Level &level, Vec2 a, Vec2 b, float floorZ = 0, float ceilZ = 128) {
    edit::SectorStyle style;
    style.sector.floorZ = floorZ;
    style.sector.ceilZ = ceilZ;
    std::string error;
    const int s = edit::drawRectangle(level, a, b, style, error);
    CHECK(s != kNone);
    return s;
}

// Whether every wall's front sector is on the side of it that's to the right going from v1 to v2 (`right`), or to
// the left: a map drawn by the editor is one way or the other throughout, and a reshape mustn't change which.
bool sidesFit(const Level &level, bool right) {
    for (const Wall &w : level.walls) {
        const Vec2 a = level.vertices[size_t(w.v1)];
        const Vec2 b = level.vertices[size_t(w.v2)];
        const Vec2 d = b - a;
        const float len = std::sqrt(d.x * d.x + d.y * d.y);
        const Vec2 n = Vec2{d.y, -d.x} * (right ? 1 / len : -1 / len);
        if (level.sectorAt((a + b) * 0.5f + n) != w.front)
            return false;
    }
    return true;
}

bool hasVertex(const Level &level, Vec2 p) {
    return std::any_of(level.vertices.begin(), level.vertices.end(),
                       [p](Vec2 v) { return std::fabs(v.x - p.x) < 0.001f && std::fabs(v.y - p.y) < 0.001f; });
}

// A room of 128 by 64 with a thing facing east in it, turned a right angle about its middle on the grid: its corners
// where they'd be, exactly, the thing with it and facing north; turned back, as it was. The sides face their sectors
// throughout. A turn of 45 degrees goes where the sine and cosine say.
void testTurn(const std::filesystem::path &) {
    Level level;
    const int a = room(level, {0, 0}, {128, 64});
    level.things.push_back({"grunt", {32, 32}, 0});
    const bool right = sidesFit(level, true);
    CHECK(right || sidesFit(level, false));
    const Vec2 about = edit::middleOnGrid(level.sectors[size_t(a)].bounds, 32);
    CHECK(about == Vec2(64, 32));
    std::string error;
    const std::vector<int> moved = edit::reshapeSectors(level, {a}, about, {false, 90, 1}, error);
    CHECK(moved.size() == 4 && error.empty());
    for (const Vec2 p : {Vec2{96, -32}, Vec2{96, 96}, Vec2{32, 96}, Vec2{32, -32}})
        CHECK(hasVertex(level, p));
    CHECK(level.things[0].pos == Vec2(64, 0) && level.things[0].angle == 90);
    CHECK(sidesFit(level, right));
    CHECK(!edit::reshapeSectors(level, {a}, about, {false, -90, 1}, error).empty());
    for (const Vec2 p : {Vec2{0, 0}, Vec2{128, 0}, Vec2{128, 64}, Vec2{0, 64}})
        CHECK(hasVertex(level, p));
    CHECK(level.things[0].pos == Vec2(32, 32) && level.things[0].angle == 0);

    CHECK(!edit::reshapeSectors(level, {a}, about, {false, 45, 1}, error).empty());
    const float h = std::sqrt(2.0f) / 2;
    CHECK(hasVertex(level, about + Vec2{-64 * h + 32 * h, -64 * h - 32 * h}));
    CHECK(std::fabs(level.things[0].angle - 45) < 0.001f && sidesFit(level, right));
}

// Two rooms side by side, an opening between them, both mirrored east-west, then north-south: their corners mirrored,
// the opening still one between them, each side still facing its own sector, and a thing facing 30 degrees facing 150,
// then 210. A room scaled by 2 doubles about its middle; a scale past 16 or under 1/16, or one that would go past the
// map's edge, is refused, the map left as it was.
void testMirrorScale(const std::filesystem::path &) {
    Level level;
    const int a = room(level, {0, 0}, {128, 128});
    const int b = room(level, {128, 0}, {192, 64});
    level.things.push_back({"grunt", {32, 32}, 30});
    const bool right = sidesFit(level, true);
    const auto openings = [&] {
        return std::count_if(level.walls.begin(), level.walls.end(), [](const Wall &w) { return w.twoSided(); });
    };
    const auto before = openings();
    CHECK(before == 1);
    std::string error;
    Box box;
    box.add({0, 0});
    box.add({192, 128});
    const Vec2 about = edit::middleOnGrid(box, 32);
    CHECK(about == Vec2(96, 64));
    CHECK(!edit::reshapeSectors(level, {a, b}, about, {true, 0, 1}, error).empty());
    CHECK(hasVertex(level, {192, 128}) && hasVertex(level, {0, 64}) && hasVertex(level, {64, 0}));
    CHECK(sidesFit(level, right) && openings() == before);
    CHECK(level.sectorAt({150, 100}) == a && level.sectorAt({30, 30}) == b);
    CHECK(level.things[0].pos == Vec2(160, 32) && level.things[0].angle == 150);
    CHECK(!edit::reshapeSectors(level, {a, b}, about, {true, 180, 1}, error).empty());
    CHECK(sidesFit(level, right) && openings() == before);
    CHECK(level.things[0].pos == Vec2(160, 96) && level.things[0].angle == 210);

    Level solo;
    const int s = room(solo, {0, 0}, {64, 64});
    CHECK(!edit::reshapeSectors(solo, {s}, {32, 32}, {false, 0, 2}, error).empty());
    CHECK(hasVertex(solo, {-32, -32}) && hasVertex(solo, {96, 96}) && sidesFit(solo, sidesFit(solo, true)));
    const std::vector<Vec2> kept = solo.vertices;
    for (const float scale : {17.0f, 0.05f, -1.0f}) {
        CHECK(edit::reshapeSectors(solo, {s}, {32, 32}, {false, 0, scale}, error).empty() && !error.empty());
        CHECK(solo.vertices == kept);
    }
    CHECK(edit::reshapeSectors(solo, {s}, {-4000, 0}, {false, 0, 16}, error).empty());
    CHECK(error == "That would go past the map's edge." && solo.vertices == kept);
}

// Things alone turned about their middle, facing round with it; one that would end up outside every sector is
// refused, none moved.
void testThings(const std::filesystem::path &) {
    Level level;
    room(level, {0, 0}, {256, 256});
    level.things.push_back({"grunt", {96, 128}, 0});
    level.things.push_back({"grunt", {160, 128}, 90});
    std::string error;
    CHECK(edit::reshapeThings(level, {0, 1}, {128, 128}, {false, 90, 1}, error));
    CHECK(level.things[0].pos == Vec2(128, 96) && level.things[1].pos == Vec2(128, 160));
    CHECK(level.things[0].angle == 90 && level.things[1].angle == 180);
    CHECK(!edit::reshapeThings(level, {0, 1}, {128, 128}, {false, 0, 8}, error) && !error.empty());
    CHECK(level.things[0].pos == Vec2(128, 96));
}

// Five rooms in a row: light spread from the first's 100 to the last's 200, floors from 0 to 30 in whole units,
// ceilings likewise; with two, or a floor that would go over its ceiling, refused, the map left as it was.
void testGradient(const std::filesystem::path &) {
    Level level;
    std::vector<int> row;
    for (int i = 0; i < 5; ++i)
        row.push_back(room(level, {float(i * 64), 0}, {float(i * 64 + 64), 64}));
    level.sectors[size_t(row[0])].light = 100;
    level.sectors[size_t(row[4])].light = 200;
    level.sectors[size_t(row[4])].floorZ = 30;
    level.sectors[size_t(row[4])].ceilZ = 96;
    std::string error;
    CHECK(edit::gradient(level, row, edit::Graded::kLight, error));
    std::vector<int> lights;
    for (int s : row)
        lights.push_back(level.sectors[size_t(s)].light);
    CHECK(lights == std::vector<int>({100, 125, 150, 175, 200}));
    CHECK(edit::gradient(level, row, edit::Graded::kFloor, error));
    std::vector<float> floors;
    for (int s : row)
        floors.push_back(level.sectors[size_t(s)].floorZ);
    CHECK(floors == std::vector<float>({0, 8, 15, 23, 30}));
    CHECK(edit::gradient(level, row, edit::Graded::kCeiling, error));
    CHECK(level.sectors[size_t(row[2])].ceilZ == 112);
    // Reversed, from the last to the first: the same, as it's even.
    CHECK(edit::gradient(level, {row.rbegin(), row.rend()}, edit::Graded::kLight, error));
    CHECK(level.sectors[size_t(row[1])].light == 125);

    CHECK(!edit::gradient(level, {row[0], row[1]}, edit::Graded::kLight, error) && !error.empty());
    level.sectors[size_t(row[2])].ceilZ = 10;
    level.sectors[size_t(row[4])].floorZ = 60;
    CHECK(!edit::gradient(level, row, edit::Graded::kFloor, error));
    CHECK(error == "Sector " + std::to_string(row[2]) + "'s floor would be above its ceiling.");
    CHECK(level.sectors[size_t(row[1])].floorZ == 8);
}

// What's like a sector in its tag, light, heights and textures; a wall in its special, tag and textures; a thing in
// its kind and tag: itself among them; and what has a tag, of each kind.
void testLike(const std::filesystem::path &) {
    Level level;
    std::vector<int> s;
    for (int i = 0; i < 4; ++i)
        s.push_back(room(level, {float(i * 64), 0}, {float(i * 64 + 64), 64}));
    level.sectors[size_t(s[0])].tag = 3;
    level.sectors[size_t(s[2])].tag = 3;
    level.sectors[size_t(s[1])].light = 80;
    level.sectors[size_t(s[3])].floorZ = 16;
    level.sectors[size_t(s[3])].floorTex = 5;
    using edit::Same;
    CHECK(edit::sectorsLike(level, s[0], Same::kTag) == std::vector<int>({s[0], s[2]}));
    CHECK(edit::sectorsLike(level, s[1], Same::kLight) == std::vector<int>({s[1]}));
    CHECK(edit::sectorsLike(level, s[0], Same::kLight).size() == 3);
    CHECK(edit::sectorsLike(level, s[3], Same::kHeights) == std::vector<int>({s[3]}));
    CHECK(edit::sectorsLike(level, s[0], Same::kLook).size() == 3);

    level.walls[0].special.action = Action::kDoor;
    level.walls[3].special.action = Action::kDoor;
    level.walls[3].tag = 3;
    level.walls[1].frontSide.middle = 7;
    CHECK(edit::wallsLike(level, 0, Same::kSpecial) == std::vector<int>({0, 3}));
    CHECK(edit::wallsLike(level, 1, Same::kLook) == std::vector<int>({1}));
    CHECK(edit::wallsLike(level, 2, Same::kSpecial).size() == level.walls.size() - 2);

    level.things.push_back({"grunt", {32, 32}, 0});
    level.things.push_back({"medkit", {96, 32}, 0});
    level.things.push_back({"grunt", {160, 32}, 0, thingflag::kAllSkills, 3});
    CHECK(edit::thingsLike(level, 0, Same::kKind) == std::vector<int>({0, 2}));
    CHECK(edit::thingsLike(level, 2, Same::kTag) == std::vector<int>({2}));
    const edit::Tagged tagged = edit::withTag(level, 3);
    CHECK(tagged.sectors == std::vector<int>({s[0], s[2]}) && tagged.walls == std::vector<int>({3}));
    CHECK(tagged.things == std::vector<int>({2}));
    CHECK(edit::withTag(level, 9).sectors.empty());
}

// Regular shapes: a square's corners exact, an octagon's each a whole unit within half a unit of its circle, drawn as
// a sector; too few or too many sides, too small for its sides, or past the map's edge, refused.
void testRegularShape(const std::filesystem::path &) {
    std::string error;
    CHECK(edit::regularShape({0, 0}, {64, 0}, 4, error) == std::vector<Vec2>({{64, 0}, {0, 64}, {-64, 0}, {0, -64}}));
    const std::vector<Vec2> eight = edit::regularShape({32, 32}, {96, 32}, 8, error);
    CHECK(eight.size() == 8);
    for (const Vec2 p : eight) {
        CHECK(p.x == std::floor(p.x) && p.y == std::floor(p.y));
        CHECK(std::fabs(length(p - Vec2{32, 32}) - 64) < 0.71f);
    }
    Level level;
    edit::SectorStyle style;
    const int s = edit::drawSector(level, eight, style, error);
    CHECK(s != kNone && level.sectors[size_t(s)].walls.size() == 8 && level.sectorAt({32, 32}) == s);
    for (const int sides : {2, 65}) {
        CHECK(edit::regularShape({0, 0}, {64, 0}, sides, error).empty());
        CHECK(error == "A shape has 3 to 64 sides.");
    }
    CHECK(edit::regularShape({0, 0}, {5, 0}, 64, error).empty() && error == "That's too small for 64 sides.");
    CHECK(edit::regularShape({32600, 0}, {32900, 0}, 6, error).empty() &&
          error == "That would go past the map's edge.");
}

// The south wall of a room 256 by 128 bent out, into 4 pieces with a bulge of 32: its middle 32 south of the wall's,
// each corner within half a unit of the circle through the ends and middle, the room still closed and facing in, and
// the textures going on along it. Bent in with a thing in the way, too far, across another room, into too many
// pieces: refused, the map as it was. A wall between two rooms bent: both still closed.
void testCurve(const std::filesystem::path &) {
    // The wall along y = 0, and which way a bulge goes south along it: the front is on its left.
    const auto southWall = [](const Level &level) {
        for (size_t i = 0; i < level.walls.size(); ++i)
            if (level.start(level.walls[i]).y == 0 && level.end(level.walls[i]).y == 0)
                return int(i);
        return int(kNone);
    };
    Level level;
    const int a = room(level, {0, 0}, {256, 128});
    const bool right = sidesFit(level, true);
    const int south = southWall(level);
    CHECK(south != kNone);
    level.walls[size_t(south)].frontSide.offsetX = 8;
    const float out = level.start(level.walls[size_t(south)]).x == 0 ? 32.0f : -32.0f;
    std::string error;
    const std::vector<int> pieces = edit::curveWall(level, south, 4, out, error);
    CHECK(pieces.size() == 4 && error.empty());
    CHECK(hasVertex(level, {128, -32}) && level.sectorAt({128, -16}) == a);
    const Vec2 centre{128, 240}; // of the circle through the ends and (128, -32): its radius (128² + 32²) / 64
    float along = 8;
    for (const int w : pieces) {
        CHECK(std::fabs(length(level.start(level.walls[size_t(w)]) - centre) - 272) < 0.71f);
        CHECK(std::fabs(level.walls[size_t(w)].frontSide.offsetX - along) < 0.01f);
        along += length(level.end(level.walls[size_t(w)]) - level.start(level.walls[size_t(w)]));
        CHECK(level.walls[size_t(w)].front == a);
    }
    CHECK(sidesFit(level, right) && level.sectors[size_t(a)].walls.size() == 7);

    Level in;
    room(in, {0, 0}, {256, 128});
    in.things.push_back({"grunt", {128, 8}, 90});
    const int wall = southWall(in);
    const std::vector<Vec2> kept = in.vertices;
    CHECK(edit::curveWall(in, wall, 4, -out, error).empty());
    CHECK(error == "A thing would be left outside every sector." && in.vertices == kept && in.walls.size() == 4);
    CHECK(edit::curveWall(in, wall, 4, 129, error).empty() && in.vertices == kept);
    CHECK(edit::curveWall(in, wall, 65, 32, error).empty() && error == "A curve has 2 to 64 pieces.");
    room(in, {0, -64}, {256, -16});
    CHECK(edit::curveWall(in, wall, 4, out, error).empty());
    CHECK(error.starts_with("The curve would cross wall "));
    Level small;
    room(small, {0, 0}, {32, 32});
    CHECK(edit::curveWall(small, southWall(small), 64, 8, error).empty() &&
          error == "The wall's too short for 64 pieces.");

    Level two;
    const int left = room(two, {0, 0}, {128, 128});
    const int east = room(two, {128, 0}, {256, 128});
    int shared = kNone;
    for (size_t i = 0; i < two.walls.size(); ++i)
        if (two.walls[i].twoSided())
            shared = int(i);
    CHECK(shared != kNone);
    // Into the room to the east, whichever of the two is in front.
    const float intoEast =
        (two.walls[size_t(shared)].front == left) == (two.start(two.walls[size_t(shared)]).y == 0) ? 32.0f : -32.0f;
    CHECK(edit::curveWall(two, shared, 8, intoEast, error).size() == 8);
    CHECK(two.sectorAt({150, 64}) == left && two.sectorAt({170, 64}) == east && two.sectorAt({100, 64}) == left);
    CHECK(sidesFit(two, sidesFit(two, true)));
}

static const test::Suite
    kSuite("strata.unit.shapes",
           {
               {"turn", [](const std::filesystem::path &tmp) { testTurn(tmp); }},
               {"mirror and scale", [](const std::filesystem::path &tmp) { testMirrorScale(tmp); }},
               {"things", [](const std::filesystem::path &tmp) { testThings(tmp); }},
               {"gradient", [](const std::filesystem::path &tmp) { testGradient(tmp); }},
               {"like", [](const std::filesystem::path &tmp) { testLike(tmp); }},
               {"regular shape", [](const std::filesystem::path &tmp) { testRegularShape(tmp); }},
               {"curve", [](const std::filesystem::path &tmp) { testCurve(tmp); }},
           });

} // namespace
