// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's maps: the .smap format read back as written, the editor's
// operations on shapes, and the checks it lists; and a project's
// things.ini and strata.ini read, checked and written back.

#include "engines/strata/content/palette.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/editor/texture_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/tools/render_args.h"
#include "engines/strata/world/specials.h"

#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>

using namespace reluva;
using namespace reluva::strata;

namespace {

struct Kit {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;

    edit::SectorStyle style(float floorZ = 0, float ceilZ = 128) const {
        edit::SectorStyle s;
        s.sector.floorZ = floorZ;
        s.sector.ceilZ = ceilZ;
        s.sector.floorTex = textures.find("FLOOR_TILE");
        s.sector.ceilTex = textures.find("CEIL_TILE");
        s.wall = textures.find("TECH");
        s.upper = textures.find("METAL");
        s.lower = textures.find("STEP");
        return s;
    }
};

int countTwoSided(const Level &level) {
    return int(std::count_if(level.walls.begin(), level.walls.end(), [](const Wall &w) { return w.twoSided(); }));
}

// A point's sector is the same with any hint, right, wrong, stale or out of range, as with none: the editor's 3D
// view keeps each thing's last sector as its hint.
void testSectorHints(const std::filesystem::path &) {
    Kit k;
    for (const auto &[name, level] : Demo::build(k.textures).maps) {
        const Box b = level.bounds();
        const int n = int(level.sectors.size());
        int inside = 0;
        for (float y = b.min.y - 8; y <= b.max.y + 8; y += 48)
            for (float x = b.min.x - 8; x <= b.max.x + 8; x += 48) {
                const int want = level.sectorAt({x, y});
                inside += want != kNone;
                for (int hint = -2; hint <= n + 2; ++hint)
                    if (level.sectorAt({x, y}, hint) != want)
                        return test::fail(name + ": a hint of " + std::to_string(hint) + " changed the sector");
            }
        CHECK(inside > 20);
    }
}

// Every demo map, written and read back, is written the same again.
void testRoundTrip(const std::filesystem::path &tmp) {
    Kit k;
    for (const auto &[name, level] : Demo::build(k.textures).maps) {
        const std::string text = writeMap(level, k.textures);
        Level back;
        CHECK(!parseMap(text, k.textures, back));
        CHECK(writeMap(back, k.textures) == text);
        CHECK(back.walls.size() == level.walls.size());
        CHECK(back.things.size() == level.things.size());
        CHECK(back.info.title == level.info.title);
        CHECK(back.info.messages == level.info.messages);
        // Through a file too.
        const auto file = tmp / (name + kMapExtension);
        CHECK(!saveMap(file, level, k.textures));
        Level loaded;
        CHECK(!loadMap(file, k.textures, loaded));
        CHECK(writeMap(loaded, k.textures) == text);
    }
}

// What isn't a map, or is a broken one, is refused saying why.
void testBadMaps(const std::filesystem::path &) {
    Kit k;
    Level out;
    CHECK(parseMap("hello", k.textures, out));
    const Error e = parseMap("strata-map 1\nvertex 0\n", k.textures, out);
    CHECK(e && e.message.find("line 2") != std::string::npos);
    CHECK(parseMap("strata-map 1\nvertex 0 0\nvertex 1 1\nwall 0 7\n", k.textures, out));
    CHECK(out.walls.empty());
    // A newer version of the format isn't read as this one.
    CHECK(parseMap("strata-map 2\n", k.textures, out));
    // Corners far out would make a wall grid too big to hold: refused.
    const Error far = parseMap("strata-map 1\nvertex -9999999 0\nvertex 9999999 9999999\n", k.textures, out);
    CHECK(far && far.message.find("line 2") != std::string::npos);
    CHECK(!parseMap("strata-map 1\nvertex -32768 0\nvertex 32768 32768\n", k.textures, out));
    // And a level that has them anyway builds its grid at once, at no great size.
    Level wide;
    wide.vertices = {{-9999999, 0}, {9999999, 9999999}};
    const auto start = std::chrono::steady_clock::now();
    wide.rebuild();
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(1));
}

// A sector's floor and ceiling offsets, its floor's scroll, and its light's colour and fog are written and read
// back; none written for a sector with none. Out of range, a scroll not a whole number, or a colour Strata hasn't,
// they're refused.
void testFlatOffsets(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {128, 128}, k.style(), error) != kNone);
    CHECK(edit::drawRectangle(level, {256, 0}, {384, 128}, k.style(), error) != kNone);
    level.rebuild();
    Sector &s = level.sectors[0];
    s.floorOffset = {12.5f, -4096};
    s.ceilOffset = {4096, 3};
    s.floorScroll = {-1024, 16};
    const std::string text = writeMap(level, k.textures);
    CHECK(text.find("floorx=12.5 floory=-4096 ceilx=4096 ceily=3 scrollx=-1024 scrolly=16") != std::string::npos);
    s.tint = tintNamed("green");
    s.fog = fogNamed("blue");
    const std::string coloured = writeMap(level, k.textures);
    CHECK(coloured.find("scrolly=16 tint=green fog=blue\n") != std::string::npos);
    Level tinted;
    CHECK(!parseMap(coloured, k.textures, tinted));
    CHECK(tinted.sectors[0].tint == s.tint && tinted.sectors[0].fog == s.fog && tinted.sectors[1].tint == 0);
    for (const char *bad : {"tint=green", "fog=blue"}) {
        std::string t = coloured;
        const size_t at = t.find(bad);
        t.replace(at, std::string(bad).size(), std::string(bad).substr(0, 4) + "mauve");
        Level out;
        if (!parseMap(t, k.textures, out))
            test::fail(std::string("a sector's ") + bad + " made mauve was read");
    }
    s.tint = 0;
    s.fog = 0;
    s.flags |= sectorflag::kCarry;
    Level carried;
    CHECK(!parseMap(writeMap(level, k.textures), k.textures, carried));
    CHECK(writeMap(level, k.textures).find(" carry=1") != std::string::npos);
    CHECK((carried.sectors[0].flags & sectorflag::kCarry) && !(carried.sectors[1].flags & sectorflag::kCarry));
    s.flags &= ~sectorflag::kCarry;
    Level back;
    CHECK(!parseMap(text, k.textures, back));
    CHECK(back.sectors[0].floorOffset == s.floorOffset && back.sectors[0].ceilOffset == s.ceilOffset &&
          back.sectors[0].floorScroll == s.floorScroll);
    CHECK(back.sectors[1].floorOffset == Vec2{} && back.sectors[1].floorScroll == Vec2{});
    CHECK(writeMap(back, k.textures) == text);
    const size_t line = text.find("floorx=12.5");
    for (const char *bad : {"floorx=4097", "floory=-5000", "ceilx=nan", "scrollx=1025", "scrolly=2.5", "scrollx=x"}) {
        std::string t = text;
        t.replace(line, std::string("floorx=12.5").size(), bad);
        Level out;
        if (!parseMap(t, k.textures, out))
            test::fail(std::string("a sector's ") + bad + " was read");
    }
}

// A texture name none has is kept, and written back, so nothing is lost.
void testUnknownTexture(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::SectorStyle s = k.style();
    s.wall = k.textures.findOrAdd("MY_OWN_WALL");
    CHECK(edit::drawRectangle(level, {0, 0}, {128, 128}, s, error) == 0);
    const std::string text = writeMap(level, k.textures);
    CHECK(text.find("MY_OWN_WALL") != std::string::npos);
    Level back;
    CHECK(!parseMap(text, k.textures, back));
    CHECK(k.textures[back.walls[0].frontSide.middle].missing);

    // A name with a space, as a project's "my wall.png" makes, goes in quotes and reads back.
    s.wall = k.textures.findOrAdd("MY WALL");
    s.sector.floorTex = k.textures.findOrAdd("MY FLOOR");
    Level spaced;
    CHECK(edit::drawRectangle(spaced, {0, 0}, {128, 128}, s, error) == 0);
    const std::string quoted = writeMap(spaced, k.textures);
    CHECK(quoted.find("fm=\"MY WALL\"") != std::string::npos);
    Level again;
    CHECK(!parseMap(quoted, k.textures, again));
    CHECK(k.textures.name(again.walls[0].frontSide.middle) == "MY WALL");
    CHECK(k.textures.name(again.sectors[0].floorTex) == "MY FLOOR");
    CHECK(writeMap(again, k.textures) == quoted);
}

void write(const std::filesystem::path &file, const std::string &text) {
    std::ofstream(file, std::ios::binary) << text;
}

std::string read(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A selection dragged to the map's edge stops there whole, keeping its shape.
void testDragToEdge(const std::filesystem::path &) {
    Box room;
    room.add({32444, 0});
    room.add({32700, 256});
    CHECK(clampMove(room, {400, 0}) == Vec2(68, 0));
    CHECK(clampMove(room, {-100, -50}) == Vec2(-100, -50));
    CHECK(clampMove(room, {0, 1e6f}) == Vec2(0, kMaxCoordinate - 256));
    CHECK(clampMove(Box(), {5, 5}) == Vec2(5, 5));
}

// Deleting several walls at once deletes those, though the first merges away openings numbered before the
// others; splitting walls in half splits each at its middle.
void testManyWalls(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    const int a = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int b = edit::drawRectangle(level, {256, 0}, {512, 256}, k.style(), error);
    const int c = edit::drawRectangle(level, {0, 256}, {256, 512}, k.style(), error);
    CHECK(a != kNone && b != kNone && c != kNone);
    // The A|B opening, split in two by a vertex at its middle.
    int ab = kNone;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.twoSided() && level.start(w).x == 256 && level.end(w).x == 256)
            ab = int(i);
    }
    CHECK(ab != kNone);
    const std::vector<int> made = edit::splitInHalf(level, {ab});
    CHECK(made.size() == 1);
    CHECK(level.vertices[size_t(made[0])] == Vec2(256, 128));
    level.rebuild();
    std::vector<int> halves;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.twoSided() && level.start(w).x == 256 && level.end(w).x == 256)
            halves.push_back(int(i));
    }
    CHECK(halves.size() == 2);
    const size_t sectors = level.sectors.size();
    std::stable_sort(halves.begin(), halves.end(), [](int x, int y) { return x > y; });
    CHECK(edit::deleteWalls(level, halves, error) == 0);
    level.rebuild();
    // A and B are one; C is still its own, through its opening onto them.
    CHECK(level.sectors.size() == sectors - 1);
    CHECK(countTwoSided(level) == 1);
    // Too short to split: left alone.
    Level tiny;
    CHECK(edit::drawSector(tiny, {{0, 0}, {0.9f, 0}, {0, 20}}, k.style(), error) != kNone);
    int shortWall = kNone;
    for (size_t i = 0; i < tiny.walls.size(); ++i)
        if (length(tiny.end(tiny.walls[i]) - tiny.start(tiny.walls[i])) < 1)
            shortWall = int(i);
    CHECK(shortWall != kNone);
    const size_t vertices = tiny.vertices.size();
    const size_t walls = tiny.walls.size();
    CHECK(edit::splitInHalf(tiny, {shortWall}).empty());
    CHECK(tiny.vertices.size() == vertices && tiny.walls.size() == walls);

    // A vertex deleted though another, not joined to it, is in the same place: the one asked for goes.
    Level two;
    edit::drawRectangle(two, {0, 0}, {256, 256}, k.style(), error);
    edit::drawRectangle(two, {1000, 0}, {1256, 256}, k.style(), error);
    const auto at = [&two](Vec2 p) { return int(std::count(two.vertices.begin(), two.vertices.end(), p)); };
    for (Vec2 &v : two.vertices)
        if (v == Vec2(1000, 0))
            v = {256, 128};
    two.rebuild();
    int right = kNone;
    for (size_t i = 0; i < two.walls.size(); ++i)
        if (two.start(two.walls[i]).x == 256 && two.end(two.walls[i]).x == 256)
            right = int(i);
    CHECK(right != kNone);
    const int split = edit::splitWall(two, right, {256, 128});
    CHECK(at({256, 128}) == 2);
    CHECK(edit::deleteVertices(two, {split}, error) == 0);
    CHECK(at({256, 128}) == 1);
    int rights = 0;
    for (const Wall &w : two.walls)
        rights += two.start(w).x == 256 && two.end(w).x == 256 ? 1 : 0;
    CHECK(rights == 1); // the room's side whole again
}

// The vertices of sector `s`, each once.
std::vector<int> sectorVertices(const Level &level, int s) {
    std::vector<int> out;
    for (const Wall &w : level.walls)
        if (w.front == s || w.back == s)
            for (int v : {w.v1, w.v2})
                if (std::find(out.begin(), out.end(), v) == out.end())
                    out.push_back(v);
    return out;
}

// Sector `s`'s vertices moved by `by`, then joined as a drag drops them.
edit::Joined moveAndJoin(Level &level, int s, Vec2 by) {
    const std::vector<int> moved = sectorVertices(level, s);
    for (int v : moved)
        level.vertices[size_t(v)] += by;
    level.rebuild();
    return edit::joinMoved(level, moved);
}

int twoSidedBetween(const Level &level, int a, int b) {
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if ((w.front == a && w.back == b) || (w.front == b && w.back == a))
            return int(i);
    }
    return kNone;
}

// Whether every wall has its front on its left, as level.h has it, and its back (or nothing) on its right.
bool facesRight(const Level &level) {
    for (const Wall &w : level.walls) {
        const Vec2 a = level.start(w);
        const Vec2 b = level.end(w);
        const Vec2 left = normalized(Vec2{a.y - b.y, b.x - a.x});
        const Vec2 mid = (a + b) * 0.5f;
        if (level.sectorAt(mid + left * 2) != w.front || level.sectorAt(mid - left * 2) != w.back)
            return false;
    }
    return true;
}

// A room dropped against another opens onto it, whole or in part; one collapsed by a vertex dropped on its
// neighbour goes; two drawn over each other aren't joined.
void testJoining(const std::filesystem::path &) {
    Kit k;
    std::string error;
    const int tech = k.textures.find("TECH");

    // Moved against the middle of A's east wall: the wall splits round it, and the two become one opening, A's
    // wall texture above and below it where B's floor is higher and its ceiling lower.
    Level level;
    const int a = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int b = edit::drawRectangle(level, {300, 64}, {428, 192}, k.style(16, 96), error);
    CHECK(countTwoSided(level) == 0);
    const edit::Joined side = moveAndJoin(level, b, {-44, 0});
    CHECK(side.splits == 2 && side.openings == 1 && side.vertices == 0 && side.goneSectors.empty());
    CHECK(level.walls.size() == 9 && level.vertices.size() == 8);
    const int opening = twoSidedBetween(level, a, b);
    CHECK(opening != kNone && countTwoSided(level) == 1);
    if (opening != kNone) {
        const Wall &w = level.walls[size_t(opening)];
        CHECK(std::min(level.start(w).y, level.end(w).y) == 64 && std::max(level.start(w).y, level.end(w).y) == 192);
        CHECK(w.sideFacing(a).upper == tech && w.sideFacing(a).lower == tech && w.sideFacing(a).middle == kNone);
        CHECK(w.sideFacing(b).middle == kNone && w.sideFacing(b).upper == kNone && w.sideFacing(b).lower == kNone);
    }
    CHECK(facesRight(level));
    CHECK(level.sectorAt({128, 128}) == a && level.sectorAt({300, 128}) == b);

    // Overlapping A's wall in part: both walls split, the halves that meet one opening, the rest solid.
    Level part;
    const int pa = edit::drawRectangle(part, {0, 0}, {256, 256}, k.style(), error);
    const int pb = edit::drawRectangle(part, {300, 128}, {428, 384}, k.style(), error);
    const edit::Joined overlap = moveAndJoin(part, pb, {-44, 0});
    CHECK(overlap.splits == 2 && overlap.openings == 1);
    const int half = twoSidedBetween(part, pa, pb);
    CHECK(half != kNone && countTwoSided(part) == 1);
    if (half != kNone) {
        const Wall &w = part.walls[size_t(half)];
        CHECK(std::min(part.start(w).y, part.end(w).y) == 128 && std::max(part.start(w).y, part.end(w).y) == 256);
    }
    CHECK(facesRight(part));

    // A corner dropped on another's: the two vertices become one, and nothing else changes.
    Level corner;
    edit::drawRectangle(corner, {0, 0}, {256, 256}, k.style(), error);
    const int cb = edit::drawSector(corner, {{300, 300}, {400, 300}, {400, 400}}, k.style(), error);
    const edit::Joined corners = moveAndJoin(corner, cb, {-44, -44});
    CHECK(corners.vertices == 1 && corners.splits == 0 && corners.openings == 0);
    CHECK(corner.vertices.size() == 6 && corner.walls.size() == 7);

    // A triangle's corner dropped on another: it has no area left, and goes with its walls.
    Level alone;
    edit::drawSector(alone, {{0, 0}, {128, 0}, {64, 64}}, k.style(), error);
    const edit::Joined collapsed = edit::joinMoved(alone, {});
    CHECK(!collapsed.any());
    alone.vertices[2] = {0, 0};
    const edit::Joined gone = edit::joinMoved(alone, {2});
    CHECK(gone.goneSectors == std::vector<int>({0}));
    CHECK(alone.walls.empty() && alone.sectors.empty() && alone.vertices.empty());

    // One opening onto A, collapsed onto A's side: A has its wall back, solid, in the triangle's texture.
    Level between;
    edit::drawRectangle(between, {0, 0}, {128, 128}, k.style(), error);
    edit::SectorStyle other = k.style();
    other.wall = k.textures.find("BRICK");
    const int tri = edit::drawSector(between, {{128, 0}, {192, 64}, {128, 128}}, other, error);
    CHECK(countTwoSided(between) == 1);
    int apex = kNone;
    for (size_t v = 0; v < between.vertices.size(); ++v)
        if (between.vertices[v] == Vec2(192, 64))
            apex = int(v);
    CHECK(apex != kNone);
    between.vertices[size_t(apex)] = {128, 64};
    const edit::Joined squashed = edit::joinMoved(between, {apex});
    CHECK(squashed.goneSectors == std::vector<int>({tri}));
    CHECK(between.sectors.size() == 1 && countTwoSided(between) == 0 && between.walls.size() == 5);
    for (const Wall &w : between.walls) {
        CHECK(w.front == 0);
        if (between.start(w).x == 128 && between.end(w).x == 128)
            CHECK(w.frontSide.middle == k.textures.find("BRICK"));
    }
    CHECK(facesRight(between));

    // Two rooms dropped one over the other share their corners, but their walls, facing the same way, stay two.
    Level over;
    edit::drawRectangle(over, {0, 0}, {128, 128}, k.style(), error);
    const int ob = edit::drawRectangle(over, {200, 0}, {328, 128}, k.style(), error);
    const edit::Joined onTop = moveAndJoin(over, ob, {-200, 0});
    CHECK(onTop.vertices == 4 && onTop.openings == 0 && onTop.removed == 0);
    CHECK(over.walls.size() == 8 && over.sectors.size() == 2);
}

// Only what moved is joined, with what it touches: two rooms elsewhere whose walls lie back to back, and vertices
// no wall uses, are left as they are, when nothing moved (a thing dragged) and when a room is dropped on another.
void testJoinOnlyMoved(const std::filesystem::path &) {
    Kit k;
    std::string error;
    Level level;
    edit::drawRectangle(level, {0, 0}, {128, 128}, k.style(), error);
    edit::drawRectangle(level, {300, 0}, {428, 128}, k.style(), error);
    const auto at = [&level](Vec2 p) {
        for (size_t v = 0; v < level.vertices.size(); ++v)
            if (level.vertices[v] == p)
                return int(v);
        return int(kNone);
    };
    // The second room's west corners made the first's east ones, leaving its own unused.
    const int a0 = at({128, 0});
    const int a1 = at({128, 128});
    const int b0 = at({300, 0});
    const int b1 = at({300, 128});
    for (Wall &w : level.walls)
        for (int *v : {&w.v1, &w.v2})
            *v = *v == b0 ? a0 : *v == b1 ? a1 : *v;
    level.rebuild();
    CHECK(countTwoSided(level) == 0 && level.walls.size() == 8 && level.vertices.size() == 8);
    const std::string before = writeMap(level, k.textures);
    CHECK(!edit::joinMoved(level, {}).any());
    CHECK(writeMap(level, k.textures) == before);

    const int c = edit::drawRectangle(level, {0, 1000}, {128, 1128}, k.style(), error);
    const int d = edit::drawRectangle(level, {200, 1000}, {328, 1128}, k.style(), error);
    const edit::Joined joined = moveAndJoin(level, d, {-72, 0});
    CHECK(joined.vertices == 2 && joined.openings == 1 && joined.removed == 0);
    CHECK(twoSidedBetween(level, c, d) != kNone && countTwoSided(level) == 1);
    CHECK(level.walls.size() == 15 && level.vertices.size() == 14);
}

// `n` by `n` rooms 64 square, 64 apart, none touching another.
Level separateRooms(const Kit &k, int n) {
    Level level;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const int s = int(level.sectors.size());
            level.sectors.push_back(k.style().sector);
            const int v = int(level.vertices.size());
            const float x0 = float(x * 128);
            const float y0 = float(y * 128);
            for (Vec2 p : {Vec2{x0, y0}, Vec2{x0 + 64, y0}, Vec2{x0 + 64, y0 + 64}, Vec2{x0, y0 + 64}})
                level.vertices.push_back(p);
            for (int i = 0; i < 4; ++i) {
                Wall w;
                w.v1 = v + i;
                w.v2 = v + (i + 1) % 4;
                w.front = s;
                w.frontSide.middle = k.style().wall;
                level.walls.push_back(w);
            }
        }
    level.rebuild();
    return level;
}

// A map of 45,000 walls dragged whole a step, and a copy of it pasted beside it and into the gaps between its
// rooms, opening onto each, are each joined at once: wall by wall, they would take a minute.
void testJoinBigMap(const std::filesystem::path &) {
    // Each takes about 0.1 s in a release build, and up to 1 s with the address and undefined-behaviour checks.
    const auto limit = std::chrono::seconds(3);
    Kit k;
    std::string error;
    const int n = 106;
    Level level = separateRooms(k, n);
    CHECK(level.walls.size() > 44000);
    std::vector<int> all(level.sectors.size());
    for (size_t s = 0; s < all.size(); ++s)
        all[s] = int(s);
    const Level copy = edit::copySectors(level, all, k.things, k.style().wall);
    std::vector<int> moved(level.vertices.size());
    for (size_t v = 0; v < moved.size(); ++v) {
        moved[v] = int(v);
        level.vertices[v] += Vec2{8, 0};
    }
    level.rebuild();
    const auto took = [](auto start) { return std::chrono::steady_clock::now() - start; };
    auto start = std::chrono::steady_clock::now();
    CHECK(!edit::joinMoved(level, moved).any());
    CHECK(took(start) < limit);

    start = std::chrono::steady_clock::now();
    CHECK(edit::pasteSectors(level, copy, {float(n * 128 + 512), 0}, k.things, error).size() == size_t(n * n));
    CHECK(took(start) < limit);

    Level gaps = separateRooms(k, n);
    edit::Joined joined;
    start = std::chrono::steady_clock::now();
    CHECK(edit::pasteSectors(gaps, copy, {64, 0}, k.things, error, &joined).size() == size_t(n * n));
    CHECK(took(start) < limit);
    CHECK(joined.openings == n * (2 * n - 1) && countTwoSided(gaps) == joined.openings);
}

// Copied sectors keep their walls, things and messages, an opening onto what isn't copied made solid; pasted,
// they join what they touch, their own tags renumbered and the others kept; a paste that would cross or cover
// what's there is refused, and one inside a room opens onto it.
void testCopyPaste(const std::filesystem::path &) {
    Kit k;
    std::string error;
    const int wall = k.textures.find("SUPPORT");
    Level level;
    const int a = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int lift = edit::drawRectangle(level, {64, 64}, {128, 128}, k.style(64), error);
    const int b = edit::drawRectangle(level, {256, 64}, {384, 192}, k.style(), error);
    edit::makeLift(level, lift, k.textures);
    const int liftTag = level.sectors[size_t(lift)].tag;
    level.sectors[size_t(b)].tag = 7;
    level.info.messages = {"one", "two"};
    for (Wall &w : level.walls) {
        // A switch on A's west wall raising B; a teleporter in A's opening onto B.
        if (level.start(w).x == 0 && level.end(w).x == 0) {
            w.special = *specialNamed("floor_raise_switch");
            w.tag = 7;
        }
        if (w.twoSided() && level.start(w).x == 256) {
            w.special = *specialNamed("teleport");
            w.tag = 3;
        }
    }
    level.things.push_back({"player1", {32, 32}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"terminal", {200, 200}, 0, thingflag::kAllSkills, 2});
    level.things.push_back({"teleport_dest", {32, 200}, 0, thingflag::kAllSkills, 3});
    level.things.push_back({"grunt", {320, 128}, 0, thingflag::kAllSkills, 0});
    level.rebuild();

    const Level copy = edit::copySectors(level, {lift, a}, k.things, wall);
    CHECK(copy.sectors.size() == 2 && copy.walls.size() == 10 && copy.vertices.size() == 10);
    CHECK(countTwoSided(copy) == 4);
    CHECK(copy.things.size() == 3);
    CHECK(copy.info.messages == std::vector<std::string>({"two"}));
    for (const Thing &t : copy.things)
        if (t.type == "terminal")
            CHECK(t.tag == 1);
    int solid = 0;
    for (const Wall &w : copy.walls)
        if (copy.start(w).x == 256 && copy.end(w).x == 256 && std::min(copy.start(w).y, copy.end(w).y) == 64) {
            ++solid;
            CHECK(!w.twoSided() && w.front == 0 && w.frontSide.middle == wall);
            CHECK(w.special == *specialNamed("teleport") && w.tag == 3);
        }
    CHECK(solid == 1);
    CHECK(facesRight(copy));

    // Pasted north of A: back to back with A's north wall, an opening; the lift and its walls get a tag of their
    // own, as does the teleport destination with its teleporter; the switch still raises B; the terminal shows
    // the map's "two".
    const size_t walls = level.walls.size();
    const int openings = countTwoSided(level);
    edit::Joined joined;
    const std::vector<int> made = edit::pasteSectors(level, copy, {0, 256}, k.things, error, &joined);
    CHECK(made == std::vector<int>({3, 4}));
    CHECK(joined.openings == 1 && joined.vertices == 2);
    CHECK(level.walls.size() == walls + 9 && countTwoSided(level) == openings + 5);
    CHECK(level.info.messages.size() == 2);
    const int newLift = level.sectorAt({96, 352});
    CHECK(newLift == 4 && level.sectors[size_t(newLift)].tag != liftTag && level.sectors[size_t(newLift)].tag > 7);
    std::vector<int> switches;
    std::vector<int> teleporters;
    for (const Wall &w : level.walls) {
        if (w.special == *specialNamed("lift"))
            CHECK(w.tag == level.sectors[size_t(w.front == a || w.back == a ? lift : newLift)].tag);
        if (w.special == *specialNamed("floor_raise_switch"))
            switches.push_back(w.tag);
        if (w.special == *specialNamed("teleport"))
            teleporters.push_back(w.tag);
    }
    CHECK(switches == std::vector<int>({7, 7}));
    CHECK(teleporters.size() == 2 && teleporters[0] == 3 && teleporters[1] != 3);
    int destinations = 0;
    for (const Thing &t : level.things) {
        if (t.type == "terminal")
            CHECK(t.tag == 2);
        if (t.type == "teleport_dest" && t.pos.y > 256) {
            CHECK(teleporters.size() == 2 && t.tag == teleporters[1]);
            ++destinations;
        }
    }
    CHECK(destinations == 1 && level.things.size() == 7);
    CHECK(facesRight(level));

    // Into another map: the message is added there.
    Level other;
    CHECK(edit::pasteSectors(other, copy, {1000, 1000}, k.things, error).size() == 2);
    CHECK(other.info.messages == std::vector<std::string>({"two"}));

    // Refused, the map as it was: over A's walls, around a room, on top of one, and nothing.
    const std::string before = writeMap(level, k.textures);
    error.clear();
    CHECK(edit::pasteSectors(level, copy, {100, 30}, k.things, error).empty());
    CHECK(error.find("cross") != std::string::npos);
    Level big;
    edit::drawRectangle(big, {0, 0}, {1024, 1024}, k.style(), error);
    CHECK(edit::pasteSectors(level, big, {-512, -512}, k.things, error).empty());
    CHECK(error.find("cover a wall") != std::string::npos);
    Level same;
    edit::drawRectangle(same, {0, 0}, {128, 128}, k.style(), error);
    CHECK(edit::pasteSectors(level, same, {256, 64}, k.things, error).empty());
    CHECK(error.find("cover a sector") != std::string::npos);
    CHECK(edit::pasteSectors(level, Level(), {0, 0}, k.things, error).empty());
    CHECK(writeMap(level, k.textures) == before);

    // A crate pasted in a room opens onto it all round; against the room's wall, that wall is the crate's.
    Level crate;
    edit::drawRectangle(crate, {0, 0}, {32, 32}, k.style(32), error);
    Level room;
    edit::drawRectangle(room, {0, 0}, {256, 256}, k.style(), error);
    const std::vector<int> in = edit::pasteSectors(room, crate, {100, 100}, k.things, error);
    CHECK(in == std::vector<int>({1}) && countTwoSided(room) == 4);
    CHECK(room.sectorAt({116, 116}) == 1 && room.sectorAt({50, 50}) == 0);
    for (const Wall &w : room.walls)
        if (w.twoSided())
            CHECK(w.sideFacing(0).lower == k.textures.find("TECH"));
    const std::vector<int> against = edit::pasteSectors(room, crate, {224, 0}, k.things, error);
    CHECK(against == std::vector<int>({2}) && countTwoSided(room) == 4 + 2);
    CHECK(room.sectorAt({240, 16}) == 2 && room.sectorAt({200, 16}) == 0);
    CHECK(facesRight(room));
}

// A paste a long wall would go in and out of through two of its corners, its ends and middle outside it, is
// refused, the map as it was; one against that wall, its corners on it, opens onto it, every sector closed.
void testPasteOverLongWall(const std::filesystem::path &) {
    Kit k;
    std::string error;
    Level level;
    edit::drawRectangle(level, {-1024, -512}, {1024, 128}, k.style(), error);
    edit::drawRectangle(level, {-1024, 128}, {1024, 512}, k.style(), error);
    CHECK(level.walls.size() == 7 && countTwoSided(level) == 1);
    Level piece;
    CHECK(edit::drawSector(piece, {{256, 0}, {512, 0}, {512, 128}, {512, 256}, {256, 256}, {256, 128}}, k.style(),
                           error) == 0);
    const std::string before = writeMap(level, k.textures);
    error.clear();
    CHECK(edit::pasteSectors(level, piece, {0, 0}, k.things, error).empty());
    CHECK(error.find("cover a wall") != std::string::npos);
    CHECK(writeMap(level, k.textures) == before);

    Level against;
    edit::drawRectangle(against, {256, 128}, {512, 256}, k.style(16), error);
    CHECK(edit::pasteSectors(level, against, {0, 0}, k.things, error).size() == 1);
    CHECK(countTwoSided(level) == 6);
    for (const Problem &p : checkMap(level, k.textures, k.things))
        CHECK(p.text.find("isn't closed") == std::string::npos);
}

// A terminal and a message wall pasted into a map without their text show it, added after the map's own.
void testPasteMessageTag(const std::filesystem::path &) {
    Kit k;
    std::string error;
    Level level;
    const int room = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    level.info.messages = {"one", "two"};
    level.things.push_back({"terminal", {128, 128}, 0, thingflag::kAllSkills, 2});
    level.walls[0].special = *specialNamed("message");
    level.walls[0].tag = 2;
    level.rebuild();
    const Level copy = edit::copySectors(level, {room}, k.things, k.textures.find("SUPPORT"));
    CHECK(copy.info.messages == std::vector<std::string>({"two"}));
    for (size_t held = 0; held <= 5; ++held) {
        Level other;
        for (size_t m = 0; m < held; ++m)
            other.info.messages.push_back("m" + std::to_string(m));
        CHECK(edit::pasteSectors(other, copy, {1000, 1000}, k.things, error).size() == 1);
        CHECK(other.info.messages.size() == held + 1 && other.info.messages.back() == "two");
        CHECK(other.things.size() == 1 && other.things[0].tag == int(held) + 1);
        int shown = 0;
        for (const Wall &w : other.walls)
            if (w.special == *specialNamed("message"))
                shown = w.tag;
        CHECK(shown == int(held) + 1);
    }
}

// Pasted into another map, the tags a piece keeps aren't handed to its own sectors and destinations: a switch
// naming a door not copied, and a teleporter whose destination wasn't, still name neither.
void testPasteKeptTag(const std::filesystem::path &) {
    Kit k;
    std::string error;
    Level level;
    const int room = edit::drawRectangle(level, {0, 0}, {512, 512}, k.style(), error);
    const int l1 = edit::drawRectangle(level, {64, 64}, {128, 128}, k.style(32), error);
    const int l2 = edit::drawRectangle(level, {256, 64}, {320, 128}, k.style(32), error);
    const int door = edit::drawRectangle(level, {1000, 0}, {1128, 128}, k.style(), error);
    level.sectors[size_t(l1)].tag = 1;
    level.sectors[size_t(door)].tag = 2;
    level.sectors[size_t(l2)].tag = 5;
    for (Wall &w : level.walls) {
        if (level.start(w).x == 0 && level.end(w).x == 0) {
            w.special = *specialNamed("door_open_switch");
            w.tag = 2;
        }
        if (level.start(w).x == 512 && level.end(w).x == 512) {
            w.special = *specialNamed("teleport");
            w.tag = 3;
        }
    }
    level.things.push_back({"teleport_dest", {1064, 64}, 0, thingflag::kAllSkills, 3});
    level.things.push_back({"teleport_dest", {400, 400}, 0, thingflag::kAllSkills, 6});
    level.rebuild();
    const Level copy = edit::copySectors(level, {room, l1, l2}, k.things, k.textures.find("SUPPORT"));
    Level other;
    CHECK(edit::pasteSectors(other, copy, {2000, 2000}, k.things, error).size() == 3);
    for (const Wall &w : other.walls) {
        if (w.special == *specialNamed("door_open_switch"))
            CHECK(w.tag == 2);
        if (w.special == *specialNamed("teleport"))
            CHECK(w.tag == 3);
    }
    for (const Sector &s : other.sectors)
        CHECK(s.tag != 2 && s.tag != 3);
    CHECK(other.things.size() == 1 && other.things[0].tag != 2 && other.things[0].tag != 3);
}

// A prefab is a map file in the project's prefabs folder, read back as saved; one damaged, missing, or with
// nothing to insert is refused, naming the file and what's wrong.
void testPrefabs(const std::filesystem::path &tmp) {
    Kit k;
    std::string error;
    Level level;
    edit::drawRectangle(level, {0, 0}, {128, 128}, k.style(), error);
    const int crate = edit::drawRectangle(level, {32, 32}, {64, 64}, k.style(32), error);
    level.things.push_back({"crate", {48, 48}, 0, thingflag::kAllSkills, 0});
    level.rebuild();
    const Level piece = edit::copySectors(level, {crate}, k.things, k.textures.find("TECH"));

    Project project;
    project.dir = tmp / "game";
    const auto folder = project.folder(kPrefabsFolder);
    std::filesystem::create_directories(folder);
    CHECK(project.prefabs().empty());
    CHECK(!saveMap(project.prefabFile("crate"), piece, k.textures));
    write(folder / "Broken.smap", "strata-map 1\nvertex 0 0\nwall 0 1\n");
    write(folder / "empty.smap", "strata-map 1\nvertex 0 0\n");
    write(folder / "bare.smap", "strata-map 1\nsector floor=0 ceiling=128 floortex=- ceiltex=- light=1\n");
    write(folder / "far.smap", writeMap(piece, k.textures) + "thing crate 99999 0 angle=0\n");
    write(folder / "not a name.smap", writeMap(piece, k.textures));
    write(folder / "notes.txt", "not a prefab");
    CHECK(project.prefabs() == std::vector<std::string>({"Broken", "bare", "crate", "empty", "far"}));
    CHECK(project.prefabFile("CRATE") == folder / "crate.smap");

    Level back;
    CHECK(!loadPrefab(project.prefabFile("crate"), k.textures, back));
    CHECK(writeMap(back, k.textures) == writeMap(piece, k.textures));
    CHECK(back.sectors.size() == 1 && back.things.size() == 1);

    const auto refused = [&](const char *name, const char *why) {
        Level out;
        out.vertices.push_back({1, 1});
        const Error e = loadPrefab(project.prefabFile(name), k.textures, out);
        CHECK(e && e.message.find(why) != std::string::npos);
        CHECK(out.vertices.empty() && out.walls.empty() && out.sectors.empty());
    };
    refused("broken", "Broken.smap, line 3");
    refused("empty", "has no sectors");
    refused("bare", "sector 0 has no walls");
    refused("far", "thing 1 is further from 0");
    refused("missing", "missing.smap: can't be opened");
}

// A prefab whose only sector has no area reads, but pasting it is refused with the reason, the map as it was.
void testPasteCollapses(const std::filesystem::path &tmp) {
    Kit k;
    std::string error;
    write(tmp / "flat.smap", "strata-map 1\nvertex 0 0\nvertex 64 0\n"
                             "sector floor=0 ceiling=128 floortex=- ceiltex=- light=1\n"
                             "wall 0 1 front=0 fm=TECH\nwall 1 0 front=0 fm=TECH\n"
                             "message \"Hello\"\nthing crate 32 0 angle=0\n");
    Level flat;
    CHECK(!loadPrefab(tmp / "flat.smap", k.textures, flat));
    Level level;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    level.info.messages = {"one"};
    const std::string before = writeMap(level, k.textures);
    error.clear();
    CHECK(edit::pasteSectors(level, flat, {1000, 1000}, k.things, error).empty());
    CHECK(error.find("no area") != std::string::npos);
    CHECK(writeMap(level, k.textures) == before);
}

// Removing a message renumbers what shows the ones after it; what showed it shows none.
void testRemoveMessage(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    level.info.messages = {"one", "two", "three"};
    level.things.push_back({"terminal", {64, 64}, 0, thingflag::kAllSkills, 3});
    level.things.push_back({"terminal", {96, 64}, 0, thingflag::kAllSkills, 2});
    level.things.push_back({"teleport_dest", {128, 64}, 0, thingflag::kAllSkills, 3});
    level.walls[0].special = *specialNamed("message");
    level.walls[0].tag = 3;
    edit::removeMessage(level, 1, k.things);
    CHECK(level.info.messages == std::vector<std::string>({"one", "three"}));
    CHECK(level.things[0].tag == 2);
    CHECK(level.things[1].tag == 0);
    CHECK(level.things[2].tag == 3); // not a terminal: its tag is a teleporter's
    CHECK(level.walls[0].tag == 2);
}

// A killed message's tag names its monsters too: removing a message before it renumbers them with it, but not
// the monsters of another killed wall; removing its own leaves it tag 0 and its monsters theirs, unless another
// killed message wall's group moves onto it.
void testRemoveMessageKilled(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    level.info.messages = {"first", "The guards are down."};
    level.things.push_back({"grunt", {64, 64}, 0, thingflag::kAllSkills, 2});
    level.things.push_back({"grunt", {96, 64}, 0, thingflag::kAllSkills, 3});
    level.walls[0].special = {Trigger::kKilled, Action::kMessage};
    level.walls[0].tag = 2;
    level.walls[1].special = {Trigger::kKilled, Action::kExit};
    level.walls[1].tag = 3;
    edit::removeMessage(level, 0, k.things);
    CHECK(level.walls[0].tag == 1 && level.things[0].tag == 1);
    CHECK(level.walls[1].tag == 3 && level.things[1].tag == 3);
    edit::removeMessage(level, 0, k.things);
    CHECK(level.walls[0].tag == 0 && level.things[0].tag == 1);

    // Two killed message groups in turn: the first's message removed, the second's wall and grunt move onto its
    // number, and the first's grunt takes one of its own rather than join them.
    Level rooms;
    edit::drawRectangle(rooms, {0, 0}, {256, 256}, k.style(), error);
    rooms.info.messages = {"first", "second"};
    for (int g = 1; g <= 2; ++g) {
        rooms.walls[size_t(g - 1)].special = {Trigger::kKilled, Action::kMessage};
        rooms.walls[size_t(g - 1)].tag = g;
        rooms.things.push_back({"grunt", {float(64 * g), 64}, 0, thingflag::kAllSkills, g});
    }
    Level kept = rooms;
    edit::removeMessage(rooms, 0, k.things);
    CHECK(rooms.walls[0].tag == 0 && rooms.walls[1].tag == 1 && rooms.things[1].tag == 1);
    CHECK(rooms.things[0].tag > 2);
    // Where a killed exit keeps that number, the first's grunt stays with it.
    kept.walls[2].special = {Trigger::kKilled, Action::kExit};
    kept.walls[2].tag = 1;
    edit::removeMessage(kept, 0, k.things);
    CHECK(kept.things[0].tag == 1);

    // A grunt whose death sets off a floor and a message, which can't keep one tag: it keeps the lower numbered
    // wall's.
    for (const bool floorFirst : {true, false}) {
        Level both;
        edit::drawRectangle(both, {0, 0}, {256, 256}, k.style(), error);
        both.sectors[0].tag = 2;
        both.info.messages = {"first", "The guards are down."};
        both.things.push_back({"grunt", {64, 64}, 0, thingflag::kAllSkills, 2});
        both.walls[floorFirst ? 0 : 1].special = {Trigger::kKilled, Action::kFloorRaise};
        both.walls[floorFirst ? 1 : 0].special = {Trigger::kKilled, Action::kMessage};
        both.walls[0].tag = both.walls[1].tag = 2;
        edit::removeMessage(both, 0, k.things);
        CHECK(both.things[0].tag == (floorFirst ? 2 : 1));
    }
}

// Whether one of `warnings` starts with `start`.
// A wall flagged half see-through keeps it through its map's text; a thing made so in things.ini is.
void testTranslucentFlags(const std::filesystem::path &tmp) {
    Kit k;
    Level level;
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {128, 128}, k.style(), error) != kNone);
    level.rebuild();
    level.walls[0].flags |= wallflag::kTranslucent | wallflag::kBlockSound;
    const std::string text = writeMap(level, k.textures);
    CHECK(text.find("flags=blocksound,translucent") != std::string::npos);
    Level back;
    CHECK(!parseMap(text, k.textures, back));
    CHECK(back.walls[0].flags == (wallflag::kTranslucent | wallflag::kBlockSound));
    CHECK(!(back.walls[1].flags & wallflag::kTranslucent));

    ThingCatalog things;
    CHECK(!(things[things.find("drone")].flags & defflag::kTranslucent));
    write(tmp / "things.ini", "[drone]\nflags=+translucent\n");
    CHECK(things.applyOverrides(tmp / "things.ini").empty());
    CHECK(things[things.find("drone")].flags & defflag::kTranslucent);
    CHECK(things[things.find("drone")].flags & defflag::kFlying);
}

bool warned(const std::vector<std::string> &warnings, const std::string &start) {
    return std::any_of(warnings.begin(), warnings.end(), [&](const std::string &w) { return w.rfind(start, 0) == 0; });
}

// things.ini: what's out of range, the wrong way round or naming nothing is left as it was, with a warning
// naming its line.
void testThingsIni(const std::filesystem::path &tmp) {
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    const ThingDef brute = things[things.find("brute")];
    write(tmp / "things.ini", "speed=2\n[grunt]\nhealth=40\ndamage_min=1e20\npellets=nan\nspeed=inf\nradius=-3\n"
                              "drop=no_such_thing\nprojectile=medkit\njust words\n"
                              "[brute]\ndamage_min=50\ndamage_max=40\nmelee_min=9\nmelee_max=8\n");
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    const ThingDef &g = things[things.find("grunt")];
    const ThingDef &b = things[things.find("brute")];
    CHECK(g.health == 40);
    CHECK(g.damageMin == grunt.damageMin);
    CHECK(g.pellets == grunt.pellets);
    CHECK(g.speed == grunt.speed);
    CHECK(g.radius == grunt.radius);
    CHECK(g.drop == grunt.drop);
    CHECK(g.projectile == grunt.projectile);
    CHECK(b.damageMin == brute.damageMin && b.damageMax == brute.damageMax);
    CHECK(b.meleeMin == brute.meleeMin && b.meleeMax == brute.meleeMax);
    CHECK(warnings.size() == 10);
    CHECK(warned(warnings, "things.ini line 1: "));
    CHECK(warned(warnings, "things.ini line 4: [grunt] damage_min: 1e20 is outside 0 to 10000"));
    CHECK(warned(warnings, "things.ini line 9: [grunt] projectile: "));
    CHECK(warned(warnings, "things.ini line 10: "));
    CHECK(warned(warnings, "things.ini line 13: [brute] damage_min: "));
    CHECK(warned(warnings, "things.ini line 15: [brute] melee_min: "));
}

// A thing's hit-scan spread, which its shoot uses, set in radians from 0 to 1.
void testThingSpread(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[grunt]\nspread=0.2\n[enforcer]\nspread=2\n");
    ThingCatalog things;
    const float enforcer = things[things.find("enforcer")].spread;
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warnings.size() == 1);
    CHECK(warned(warnings, "things.ini line 4: [enforcer] spread: 2 is outside 0 to 1"));
    CHECK(things[things.find("grunt")].spread == 0.2f);
    CHECK(things[things.find("enforcer")].spread == enforcer);
}

// things.ini's weapon sections: what a weapon can't have, or no weapon has, is left as it was, with a warning.
void testWeaponsIni(const std::filesystem::path &tmp) {
    ThingCatalog things;
    const WeaponDef fist = things.weapon(kFist);
    const WeaponDef pistol = things.weapon(kPistol);
    write(tmp / "things.ini", "[weapon:sword]\ndamage_min=1\n"
                              "[weapon:fist]\npellets=3\nprojectile=rocket\nberserk=4\n"
                              "[weapon:pistol]\nberserk=2\nammo=gold\nframes=A B C D\nsound=no_such_sound\n"
                              "projectile=medkit\nspread=2\nsteady_first=2\ncooldown=0\n"
                              "damage_min=20\ndamage_max=10\nframes=BAD-NAME\n");
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 1: no weapon called [weapon:sword]"));
    CHECK(warned(warnings, "things.ini line 4: [weapon:fist] pellets: "));
    CHECK(warned(warnings, "things.ini line 5: [weapon:fist] projectile: "));
    CHECK(warned(warnings, "things.ini line 8: [weapon:pistol] berserk: "));
    CHECK(warned(warnings, "things.ini line 17: [weapon:pistol] damage_min: more than damage_max"));
    CHECK(warnings.size() == 13);
    const WeaponDef &f = things.weapon(kFist);
    CHECK(f.pellets == fist.pellets && f.projectile.empty() && f.berserk == 4);
    const WeaponDef &w = things.weapon(kPistol);
    CHECK(w.berserk == pistol.berserk && w.ammo == pistol.ammo && w.frames == pistol.frames);
    CHECK(w.sound == pistol.sound && w.projectile == pistol.projectile && w.spread == pistol.spread);
    CHECK(w.steadyFirst == pistol.steadyFirst && w.cooldown == pistol.cooldown);
    CHECK(w.damageMin == pistol.damageMin && w.damageMax == pistol.damageMax);
}

// A WAV of `samples` 16-bit samples of silence, at 22050 a second.
std::string wav(uint32_t samples) {
    std::string w(44 + samples * 2, '\0');
    const auto le = [&](size_t at, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            w[at + size_t(i)] = char((v >> (8 * i)) & 0xff);
    };
    w.replace(0, 4, "RIFF");
    le(4, uint32_t(w.size()) - 8, 4);
    w.replace(8, 8, "WAVEfmt ");
    le(16, 16, 4);
    le(20, 1, 2); // PCM
    le(22, 1, 2); // mono
    le(24, 22050, 4);
    le(28, 44100, 4);
    le(32, 2, 2);
    le(34, 16, 2);
    w.replace(36, 4, "data");
    le(40, samples * 2, 4);
    return w;
}

// Every sound Strata makes in play has a caption, the menus' none; a project's captions.txt names its own sounds'
// and gives Strata's others, cut at a whole character past kMaxCaption, and says which of its lines it can't use.
void testCaptions(const std::filesystem::path &tmp) {
    SoundBank built;
    for (int i = 1; i < int(Sound::kCount); ++i) {
        const Sound s = Sound(i);
        const bool menu = s == Sound::kMenu || s == Sound::kMenuChoose || s == Sound::kMessage;
        if (built.caption(s).empty() != menu)
            test::fail(std::string("the caption of ") + soundName(s) + " is " + built.caption(s));
    }
    CHECK(built.caption(Sound::kDoorOpen) == "Door opens" && built.caption(Sound(60000)).empty());
    const auto dir = tmp / "sounds";
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "hiss.wav", std::ios::binary) << wav(100);
    std::string accents;
    for (int i = 0; i < 40; ++i)
        accents += "\xc3\xa9";
    std::ofstream(dir / kCaptionsFile) << "# Our sounds\n\nHISS = Gas hisses\ndoor_open=Gate opens\nnope=Something\n"
                                       << "just words\ndoor_close=" << accents << "\n";
    SoundBank bank;
    std::vector<std::string> warnings;
    bank.loadFolder(dir, warnings);
    const auto hiss = std::find(bank.names().begin(), bank.names().end(), "hiss");
    CHECK(hiss != bank.names().end());
    CHECK(bank.caption(Sound(hiss - bank.names().begin())) == "Gas hisses");
    CHECK(bank.caption(Sound::kDoorOpen) == "Gate opens" && bank.caption(Sound::kLift) == "Lift moves");
    const std::string &cut = bank.caption(Sound::kDoorClose);
    CHECK(cut.size() == kMaxCaption && cut == accents.substr(0, kMaxCaption));
    CHECK(warnings.size() == 2);
    CHECK(warned(warnings, "captions.txt line 5: no sound named nope"));
    CHECK(warned(warnings, "captions.txt line 6: not name=Caption"));
}

// A sound file named as none of Strata's is a new sound, which things.ini gives a thing or a weapon by name.
void testSoundsByName(const std::filesystem::path &tmp) {
    const auto dir = tmp / "sounds";
    std::filesystem::create_directories(dir);
    write(dir / "Growl.wav", wav(300));
    write(dir / "pistol.wav", wav(200));
    write(dir / "zap.ogg", "not a sound");
    write(dir / "notes.txt", "not a sound either");
    SoundBank bank;
    std::vector<std::string> warnings;
    bank.loadFolder(dir, warnings);
    const std::vector<std::string> &names = bank.names();
    const size_t first = size_t(Sound::kCount);
    CHECK(names.size() == first + 2);
    CHECK(names.size() > first + 1 && names[first] == "growl" && names[first + 1] == "zap");
    CHECK(names == soundNames(dir));
    CHECK(warnings.size() == 1); // zap.ogg can't be read: a new sound, silent
    const Sound growl = Sound(first);
    const Sound zap = Sound(first + 1);
    CHECK(bank.get(growl)->samples.size() == 300);
    CHECK(bank.get(Sound::kPistol)->samples.size() == 200);
    CHECK(bank.get(zap) == bank.get(Sound::kNone));
    CHECK(bank.get(Sound(first + 2)) == bank.get(Sound::kNone));

    write(tmp / "things.ini", "[grunt]\nsight_sound=GROWL\npain_sound=-\ndeath_sound=no_such_sound\n"
                              "loud_sound=pistol\n[weapon:pistol]\nsound=zap\n");
    ThingCatalog things;
    const ThingDef before = things[things.find("grunt")];
    const auto problems = things.applyOverrides(tmp / "things.ini", names);
    const ThingDef &grunt = things[things.find("grunt")];
    CHECK(grunt.sightSound == growl);
    CHECK(grunt.painSound == Sound::kNone);
    CHECK(grunt.deathSound == before.deathSound);
    CHECK(things.weapon(kPistol).sound == zap);
    CHECK(problems.size() == 2);
    CHECK(warned(problems, "things.ini line 4: [grunt] death_sound: no sound called no_such_sound"));
    CHECK(warned(problems, "things.ini line 5: [grunt] loud_sound: no such setting"));
    // Without the project's names, only Strata's own sounds are known.
    ThingCatalog plain;
    CHECK(plain.applyOverrides(tmp / "things.ini").size() == 4);
}

// Files of one sound's name: the first of WAV, OGG, FLAC, MP3 and VOC that can be read is the sound, and with
// none, a sound of Strata's own stays as it is.
void testSoundFiles(const std::filesystem::path &tmp) {
    const auto dir = tmp / "sounds";
    std::filesystem::create_directories(dir);
    write(dir / "growl.wav", "not a sound");
    write(dir / "growl.ogg", wav(300)); // read by what it holds, not by its ending
    write(dir / "growl.flac", wav(100));
    write(dir / "pistol.wav", "not a sound either");
    const SoundBank plain;
    SoundBank bank;
    std::vector<std::string> warnings;
    bank.loadFolder(dir, warnings);
    CHECK(bank.names().size() == size_t(Sound::kCount) + 1);
    CHECK(warnings.size() == 2 && warned(warnings, "growl.wav: ") && warned(warnings, "pistol.wav: "));
    CHECK(bank.get(Sound(size_t(Sound::kCount)))->samples.size() == 300);
    CHECK(bank.get(Sound::kPistol) != bank.get(Sound::kNone));
    CHECK(bank.get(Sound::kPistol)->samples == plain.get(Sound::kPistol)->samples);
}

// things.ini makes new things from others: their states copied with frames renamed, made in the order their
// bases need whatever the file's, and with the settings only a new thing may have.
void testNewThings(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[captain]\nbase=guard\nlabel=Captain\n"
                              "[guard]\nbase=grunt\nframes=GUARD\nhealth=45\nflags=+shadow,-countkill\n"
                              "category=Guards\nsight_sound=human_pain\neditor_frame=guard_aim\n"
                              "[grunt]\ndrop=gem\n"
                              "[dead_guard]\nbase=dead_grunt\nframes=GUARD\n"
                              "[gem]\nbase=key_red\nframes=KEY_RED:GEM\nkind=decoration\nflags=solid\n"
                              "[orb]\nbase=plasma\nframes=ORB\n"
                              "[drone]\nprojectile=orb\n[weapon:plasma_gun]\nprojectile=orb\n");
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    CHECK(things.applyOverrides(tmp / "things.ini").empty());
    CHECK(things.find("guard") >= 0 && things.find("captain") >= 0 && things.find("gem") >= 0);
    if (things.find("guard") < 0 || things.find("captain") < 0 || things.find("gem") < 0 || things.find("orb") < 0)
        return;
    const ThingDef &guard = things[things.find("guard")];
    const auto &states = things.states();
    CHECK(guard.kind == ThingKind::kMonster && guard.health == 45 && guard.label == "guard");
    CHECK(guard.flags == ((grunt.flags | defflag::kShadow) & ~defflag::kCountKill));
    CHECK(guard.category == "Guards" && guard.editorFrame == "GUARD_AIM");
    CHECK(guard.sightSound == Sound::kHumanPain && guard.deathSound == grunt.deathSound);
    CHECK(guard.damageMin == grunt.damageMin && guard.drop == "gem"); // as its base is in this project
    CHECK(guard.stateCount == grunt.stateCount && guard.firstState != grunt.firstState);
    for (int i = 0; i < guard.stateCount; ++i) {
        const State &mine = states[size_t(guard.firstState + i)];
        const State &its = states[size_t(grunt.firstState + i)];
        CHECK(mine.frame == "GUARD" + its.frame.substr(5));
        CHECK(mine.tics == its.tics && mine.act == its.act);
        CHECK(mine.next == (its.next < 0 ? its.next : its.next - grunt.firstState + guard.firstState));
    }
    CHECK(guard.see - guard.firstState == grunt.see - grunt.firstState);

    const ThingDef &captain = things[things.find("captain")];
    CHECK(captain.label == "Captain" && captain.health == 45 && captain.firstState != guard.firstState);
    CHECK(states[size_t(captain.spawn)].frame == "GUARD_STAND");
    CHECK(states[size_t(things[things.find("dead_guard")].spawn)].frame == "GUARD_DEAD");
    const ThingDef &gem = things[things.find("gem")];
    CHECK(gem.kind == ThingKind::kDecoration && gem.flags == defflag::kSolid && gem.editorFrame == "GEM");
    CHECK(states[size_t(gem.spawn)].frame == "GEM" && states[size_t(states[size_t(gem.spawn)].next)].frame == "GEM2");
    CHECK(things[things.find("orb")].kind == ThingKind::kProjectile);
    CHECK(states[size_t(things[things.find("orb")].spawn)].frame == "ORB1");
    CHECK(things[things.find("drone")].projectile == "orb" && things.weapon(kPlasmaGun).projectile == "orb");

    // A map may hold them, and the editor's checks know them.
    Kit k;
    Level level;
    std::string error;
    CHECK(edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error) != kNone);
    level.things.push_back({"player1", {64, 64}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"guard", {128, 128}, 0, thingflag::kAllSkills, 0});
    level.rebuild();
    Level back;
    CHECK(!parseMap(writeMap(level, k.textures), k.textures, back));
    CHECK(back.things.size() == 2 && back.things[1].type == "guard");
    back.rebuild();
    for (const Problem &p : checkMap(back, k.textures, things))
        CHECK(p.text.find("isn't a kind of thing") == std::string::npos);
    bool unknown = false;
    for (const Problem &p : checkMap(back, k.textures, k.things))
        unknown = unknown || p.text.find("isn't a kind of thing") != std::string::npos;
    CHECK(unknown);
}

// What a new thing can't be made from, or can't have, is left out with a warning naming its line.
void testNewThingsRefused(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[nobase]\nhealth=3\n"                                                     // 1-2
                              "[Bad Name]\nbase=grunt\n"                                                 // 3-4
                              "[a]\nbase=b\n[b]\nbase=a\n"                                               // 5-8
                              "[c]\nbase=a\n[d]\nbase=nothing\n"                                         // 9-12
                              "[e]\nbase=grunt\nframes=bad-name\nflags=+shadow,solid\nkind=projectile\n" // 13-17
                              "editor_frame=a b\n"                                                       // 18
                              "[f]\nbase=rocket\nkind=monster\n"                                         // 19-21
                              "[grunt]\nbase=crawler\nframes=X\nkind=decoration\nflags=+nothing\n"       // 22-26
                              "[player1]\nflags=solid\n");                                               // 27-28
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 1: no thing called [nobase]"));
    CHECK(warned(warnings, "things.ini line 3: [Bad Name]: "));
    CHECK(warned(warnings, "things.ini line 6: [a] base: made from itself: a from b from a"));
    CHECK(warned(warnings, "things.ini line 8: [b] base: made from itself: b from a from b"));
    CHECK(warned(warnings, "things.ini line 10: [c] base: a can't be made"));
    CHECK(warned(warnings, "things.ini line 12: [d] base: no thing called nothing"));
    CHECK(warned(warnings, "things.ini line 15: [e] frames: "));
    CHECK(warned(warnings, "things.ini line 16: [e] flags: "));
    CHECK(warned(warnings, "things.ini line 17: [e] kind: "));
    CHECK(warned(warnings, "things.ini line 18: [e] editor_frame: "));
    CHECK(warned(warnings, "things.ini line 21: [f] kind: "));
    CHECK(warned(warnings, "things.ini line 23: [grunt] base: "));
    CHECK(warned(warnings, "things.ini line 24: [grunt] frames: "));
    CHECK(warned(warnings, "things.ini line 25: [grunt] kind: "));
    CHECK(warned(warnings, "things.ini line 26: [grunt] flags: "));
    CHECK(warned(warnings, "things.ini line 28: [player1] flags: "));
    CHECK(warnings.size() == 16);
    for (const char *never : {"nobase", "Bad Name", "a", "b", "c", "d"})
        CHECK(things.find(never) < 0);
    // What's wrong in a new thing's section leaves it made, as its base.
    CHECK(things.find("e") >= 0 && things.find("f") >= 0);
    if (things.find("e") >= 0) {
        const ThingDef &e = things[things.find("e")];
        CHECK(e.kind == grunt.kind && e.flags == grunt.flags && e.editorFrame == grunt.editorFrame);
        CHECK(things.states()[size_t(e.spawn)].frame == "GRUNT_STAND");
    }
    const ThingDef &now = things[things.find("grunt")];
    CHECK(now.kind == grunt.kind && now.flags == grunt.flags && now.spawn == grunt.spawn);
    CHECK(things[things.find("player1")].flags == ThingCatalog()[things.find("player1")].flags);
}

// frames=OLD:NEW with a good OLD and no good NEW renames nothing: the new thing's frames are its base's.
void testFramesWithoutNewPart(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[guard]\nbase=grunt\nframes=GRUNT:\n[sentry]\nbase=grunt\nframes=GRUNT:gu-ard\n"
                              "[keeper]\nbase=grunt\nframes=GRUNT:KEEPER:X\n");
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 3: [guard] frames: "));
    CHECK(warned(warnings, "things.ini line 6: [sentry] frames: "));
    CHECK(warned(warnings, "things.ini line 9: [keeper] frames: "));
    CHECK(warnings.size() == 3);
    for (const char *name : {"guard", "sentry", "keeper"}) {
        const ThingDef &d = things[things.find(name)];
        CHECK(things.states()[size_t(d.spawn)].frame == "GRUNT_STAND");
        CHECK(d.editorFrame == grunt.editorFrame);
    }
}

// The states along a run: the run's first, then each it goes on to until one it's been at or the end.
std::vector<const State *> along(const ThingCatalog &things, int run) {
    std::vector<const State *> out;
    std::vector<int> seen;
    for (int st = run; st >= 0 && std::find(seen.begin(), seen.end(), st) == seen.end();
         st = things.states()[size_t(st)].next) {
        seen.push_back(st);
        out.push_back(&things.states()[size_t(st)]);
    }
    return out;
}

// things.ini gives a thing runs of states of its own, new things and Strata's: each goes where its last says,
// and what went to a run replaced goes to the new one.
void testStatesInData(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[guard]\nbase=grunt\nframes=GUARD\n"
                              "see=guard_run1 4 chase, GUARD_RUN2 4 chase bright, loop\n"
                              "pain=GUARD_OUCH 3 pain, see\n"
                              "melee=GUARD_KICK 6 face, GUARD_KICK2 6 melee, missile\n"
                              "[grunt]\ndeath=GRUNT_POP 5 scream, GRUNT_GONE 5 fall, GRUNT_GONE -1\n"
                              "[brute]\nmissile=BRUTE_AIM 10 face, BRUTE_FIRE 6 missile bright, see\n"
                              "[blinker]\nbase=lamp\nspawn=BLINK_ON 10 bright, BLINK_OFF 10, loop\n"
                              "[drone]\npain=-\n");
    ThingCatalog things;
    const ThingCatalog plain;
    CHECK(things.applyOverrides(tmp / "things.ini").empty());
    const auto &states = things.states();
    const ThingDef &guard = things[things.find("guard")];
    const auto see = along(things, guard.see);
    CHECK(see.size() == 2 && see[0]->frame == "GUARD_RUN1" && see[1]->frame == "GUARD_RUN2");
    CHECK(see.size() == 2 && see[0]->tics == 4 && see[0]->act == Act::kChase && !see[0]->bright && see[1]->bright);
    CHECK(states[size_t(guard.see + 1)].next == guard.see);
    const auto pain = along(things, guard.pain);
    CHECK(pain.size() == 3 && pain[0]->frame == "GUARD_OUCH" && pain[0]->act == Act::kPain && pain[1] == see[0]);
    const auto melee = along(things, guard.melee);
    CHECK(melee.size() >= 3 && melee[1]->act == Act::kMelee && melee[2] == &states[size_t(guard.missile)]);
    // The copied missile run, which went on to the grunt's see, goes on to the guard's new one.
    const auto missile = along(things, guard.missile);
    CHECK(missile.size() == 5 && missile[0]->frame == "GUARD_AIM" && missile[3] == see[0]);
    for (int run : {guard.spawn, guard.see, guard.melee, guard.missile, guard.pain, guard.death})
        for (const State *st : along(things, run))
            CHECK(st >= &states[size_t(guard.firstState)] && st < &states[size_t(guard.firstState + guard.stateCount)]);

    // Strata's grunt gets a death of its own; its corpse, which shared its states, keeps the one it had.
    const auto death = along(things, things[things.find("grunt")].death);
    CHECK(death.size() == 3 && death[2]->tics == -1 && death[2]->next == kNone && death[1]->act == Act::kFall);
    CHECK(states[size_t(things[things.find("dead_grunt")].spawn)].frame == "GRUNT_DEAD");
    // The brute's close attack was its missile: it's the new one too.
    const ThingDef &brute = things[things.find("brute")];
    CHECK(brute.melee == brute.missile && states[size_t(brute.missile)].frame == "BRUTE_AIM");
    CHECK(states[size_t(brute.missile)].tics == 10 && brute.missile != plain[plain.find("brute")].missile);
    const ThingDef &blinker = things[things.find("blinker")];
    CHECK(blinker.editorFrame == "BLINK_ON" && along(things, blinker.spawn).size() == 2);
    CHECK(things[things.find("drone")].pain == kNone);
}

// A run going on to the brute's melee, which was its missile, goes on to the new missile, not the old one's copy.
void testRunToSharedRun(const std::filesystem::path &tmp) {
    write(tmp / "things.ini",
          "[brute]\nmissile=NEWAIM 5 face, NEWFIRE 5 missile, see\npain=BRUTE_PAIN 6 pain, melee\n");
    ThingCatalog things;
    CHECK(things.applyOverrides(tmp / "things.ini").empty());
    const ThingDef &brute = things[things.find("brute")];
    CHECK(brute.melee == brute.missile && things.states()[size_t(brute.missile)].frame == "NEWAIM");
    const auto pain = along(things, brute.pain);
    CHECK(pain.size() >= 2 && pain[1] == &things.states()[size_t(brute.melee)]);
}

// An editor_frame left out leaves the editor showing the new spawn's first frame, as if it weren't given.
void testRefusedEditorFrame(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[lamp]\neditor_frame=x-y\nspawn=NEWLAMP 5, NEWLAMP2 5, loop\n"
                              "[guard]\nbase=grunt\neditor_frame=a b\nspawn=GSTAND 10 look, loop\n");
    ThingCatalog things;
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 2: [lamp] editor_frame: "));
    CHECK(warned(warnings, "things.ini line 6: [guard] editor_frame: "));
    CHECK(warnings.size() == 2);
    CHECK(things[things.find("lamp")].editorFrame == "NEWLAMP");
    CHECK(things[things.find("guard")].editorFrame == "GSTAND");
}

// A run of states that can't be read, or would leave its thing stuck, is left out with a warning naming its line.
void testStatesInDataRefused(const std::filesystem::path &tmp) {
    write(tmp / "things.ini", "[x]\nbase=grunt\n"                                // 1-2
                              "see=-\nspawn=-\n"                                 // 3-4
                              "pain=GRUNT_A 5 dance\n"                           // 5
                              "melee=GRUNT_A five\n"                             // 6
                              "missile=GRUNT_A 0\n"                              // 7
                              "death=GRUNT_A 5, nowhere\n"                       // 8
                              "pain=, see\n"                                     // 9
                              "melee=GRUNT_A 5 face face\n"                      // 10
                              "[y]\nbase=lamp\nspawn=Y 5 look, loop\n"           // 11-13
                              "[z]\nbase=lamp\nspawn=Z 5, Z2 5, pain\n"          // 14-16
                              "[w]\nbase=lamp\npain=W 5, see\nspawn=W 5, pain\n" // 17-20
                              "[v]\nbase=lamp\nsee=-\nspawn=V 5 bright bright\n" // 21-24
                              "[player1]\nspawn=P 5\n");                         // 25-26
    ThingCatalog things;
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warned(warnings, "things.ini line 3: [x] see: a thing can't be without its see run"));
    CHECK(warned(warnings, "things.ini line 4: [x] spawn: "));
    CHECK(warned(warnings, "things.ini line 5: [x] pain: dance "));
    CHECK(warned(warnings, "things.ini line 6: [x] melee: five "));
    CHECK(warned(warnings, "things.ini line 7: [x] missile: 0 "));
    CHECK(warned(warnings, "things.ini line 8: [x] death: nowhere "));
    CHECK(warned(warnings, "things.ini line 9: [x] pain: "));
    CHECK(warned(warnings, "things.ini line 10: [x] melee: face: a step does one thing"));
    CHECK(warned(warnings, "things.ini line 13: [y] spawn: look "));
    CHECK(warned(warnings, "things.ini line 16: [z] spawn: goes on to a pain run "));
    // The lamp has no see run, so w's pain can't go on to one; then its spawn can't go on to that pain.
    CHECK(warned(warnings, "things.ini line 19: [w] pain: goes on to a see run "));
    CHECK(warned(warnings, "things.ini line 20: [w] spawn: goes on to a pain run "));
    CHECK(warned(warnings, "things.ini line 24: [v] spawn: bright twice"));
    CHECK(warned(warnings, "things.ini line 26: [player1] spawn: a place's states stay as they are"));
    CHECK(warnings.size() == 14);
    const ThingDef &grunt = things[things.find("grunt")];
    for (const char *name : {"x", "y", "z", "w", "v"}) {
        const ThingDef &d = things[things.find(name)];
        const ThingDef &base = name[0] == 'x' ? grunt : things[things.find("lamp")];
        CHECK(d.stateCount == base.stateCount);
        CHECK(things.states()[size_t(d.spawn)].frame == things.states()[size_t(base.spawn)].frame);
        CHECK(d.pain - d.firstState == base.pain - base.firstState || (d.pain < 0 && base.pain < 0));
    }
}

// An episode's floors: read from its section, or [game]'s for the lone episode, names no map could have left out,
// found in any case, and written back as they were read; one no map could have is refused.
void testProjectFloors(const std::filesystem::path &tmp) {
    const auto dir = tmp / "game";
    std::filesystem::create_directories(dir / kMapsFolder);
    write(dir / kProjectFile, "[game]\ntitle=Game\n\n[episode1]\ntitle=One\nstart=base1\n"
                              "floors=base1, base2\tbase3,,bad!name\n\n[episode2]\ntitle=Two\nstart=other\n");
    Project p;
    CHECK(!Project::load(dir, p));
    CHECK(p.episodes.size() == 2 && p.unknown.empty());
    CHECK((p.episodes[0].floors == std::vector<std::string>{"base1", "base2", "base3"}));
    CHECK(p.episodes[1].floors.empty());
    CHECK(p.episodes[0].floorOf("BASE2") == 2 && p.episodes[0].floorOf("base4") == 0);
    CHECK(p.episodes[1].floorOf("other") == 0);
    CHECK(!p.save());
    CHECK(read(dir / kProjectFile).find("start=base1\nfloors=base1 base2 base3\n") != std::string::npos);
    CHECK(read(dir / kProjectFile).find("start=other\nfloors") == std::string::npos);
    Project back;
    CHECK(!Project::load(dir, back));
    CHECK(back.episodes[0].floors == p.episodes[0].floors);
    back.episodes[0].floors.emplace_back("no good");
    CHECK(back.save());
    CHECK(read(dir / kProjectFile).find("no good") == std::string::npos);

    write(dir / kProjectFile, "[game]\ntitle=Game\nstart=a\nfloors=a b\n");
    Project lone;
    CHECK(!Project::load(dir, lone));
    CHECK(lone.episodes.size() == 1 && lone.unknown.empty());
    CHECK((lone.episodes[0].floors == std::vector<std::string>{"a", "b"}));
    CHECK(!lone.save());
    CHECK(read(dir / kProjectFile).find("start=a\nfloors=a b\n") != std::string::npos);
    CHECK((splitFloors(" a,b\tc ,") == std::vector<std::string>{"a", "b", "c"}));
    CHECK(splitFloors("").empty() && joinFloors({"a", "b"}) == "a b");
}

// strata.ini: a lone episode's own title and keys Strata doesn't know survive a save, and a start
// no map can have is refused.
void testProjectFile(const std::filesystem::path &tmp) {
    const auto dir = tmp / "game";
    std::filesystem::create_directories(dir / kMapsFolder);
    write(dir / kProjectFile, "[game]\ntitle=Game\nwebsite=example\n\n[episode1]\ntitle=Part One\nstart=map01\n"
                              "colour=red\n\n[credits]\nmusic=Someone\n");
    Project p;
    CHECK(!Project::load(dir, p));
    CHECK(p.episodes.size() == 1 && p.episodes[0].title == "Part One");
    CHECK(!p.save());
    Project back;
    CHECK(!Project::load(dir, back));
    CHECK(back.episodes.size() == 1 && back.episodes[0].title == "Part One");
    const std::string text = read(dir / kProjectFile);
    CHECK(text.find("website=example") != std::string::npos);
    CHECK(text.find("colour=red") != std::string::npos);
    CHECK(text.find("[credits]\nmusic=Someone") != std::string::npos);
    // Named as the game, it needs no section of its own.
    back.episodes[0].title = "Game";
    CHECK(!back.save());
    CHECK(read(dir / kProjectFile).find("[episode1]\ntitle") == std::string::npos);
    back.episodes[0].start = "map 2";
    CHECK(back.save());
    CHECK(read(dir / kProjectFile).find("map 2") == std::string::npos);

    // A new project isn't written over one that's there.
    const auto made = tmp / "made";
    CHECK(!writeStarterProject(made, true));
    const std::string before = read(made / kProjectFile);
    CHECK(writeStarterProject(made, false));
    CHECK(read(made / kProjectFile) == before);
    // Nor are maps with no project, whatever the case of their names, as they're found in any case.
    const auto loose = tmp / "loose";
    std::filesystem::create_directories(loose / kMapsFolder);
    std::ofstream(loose / kMapsFolder / "MAP01.SMAP") << "mine";
    CHECK(writeStarterProject(loose, false));
    CHECK(read(loose / kMapsFolder / "MAP01.SMAP") == "mine");
}

// Two rooms side by side share their wall as an opening; one inside another is a platform in it.
void testDrawing(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    const int a = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    CHECK(a == 0);
    CHECK(countTwoSided(level) == 0);
    const int b = edit::drawRectangle(level, {256, 64}, {384, 192}, k.style(16), error);
    CHECK(b == 1);
    CHECK(countTwoSided(level) == 1);
    const int c = edit::drawRectangle(level, {64, 64}, {128, 128}, k.style(24), error);
    CHECK(c == 2);
    CHECK(countTwoSided(level) == 5);
    CHECK(level.sectorAt({96, 96}) == c);
    CHECK(level.sectorAt({32, 32}) == a);
    CHECK(level.sectorAt({300, 100}) == b);
    // The step up into b has the lower texture.
    for (const Wall &w : level.walls)
        if (w.twoSided() && (w.front == b || w.back == b))
            CHECK(w.sideFacing(a).lower == k.textures.find("STEP"));
    // A sector crossing walls can't be drawn.
    CHECK(edit::drawSector(level, {{200, 200}, {300, 300}, {200, 300}}, k.style(), error) == kNone);
    CHECK(!error.empty());
    CHECK(edit::drawSector(level, {{0, 0}, {1, 1}}, k.style(), error) == kNone);
}

// Deleting: an inner sector leaves a pillar; a vertex between two walls merges them.
void testDeleting(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int inner = edit::drawRectangle(level, {64, 64}, {128, 128}, k.style(), error);
    edit::deleteSector(level, inner, k.textures.find("SUPPORT"));
    CHECK(level.sectors.size() == 1);
    CHECK(countTwoSided(level) == 0);
    CHECK(level.sectorAt({96, 96}) == kNone);
    CHECK(level.walls.size() == 8);
    // Split a wall, then take the vertex away again.
    const size_t walls = level.walls.size();
    const int v = edit::splitWall(level, 0, (level.start(level.walls[0]) + level.end(level.walls[0])) * 0.5f);
    CHECK(level.walls.size() == walls + 1);
    CHECK(edit::deleteVertex(level, v, error));
    CHECK(level.walls.size() == walls);
    // A solid wall can't go: its sector would be open.
    CHECK(!edit::deleteWall(level, 0, error));
}

// No errors from the checks but the missing player start, which these maps don't need.
bool sound(const Level &level, const Kit &k) {
    const auto problems = checkMap(level, k.textures, k.things);
    return std::none_of(problems.begin(), problems.end(), [](const Problem &p) {
        return p.severity == Problem::Severity::kError && p.text.find("player start") == std::string::npos;
    });
}

// Stairs: the flight found by its openings from the first sector, whatever order the rest were chosen in; each step
// up, with a step's texture below it, and a ceiling raised where it would be too low. A step too high, or a sector
// off the flight, is refused with the map as it was.
void testStairs(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    for (int i = 0; i < 4; ++i)
        CHECK(edit::drawRectangle(level, {float(i) * 64, 0}, {float(i + 1) * 64, 128}, k.style(0, 64), error) == i);
    const int far = edit::drawRectangle(level, {512, 0}, {576, 128}, k.style(0, 64), error);
    level.rebuild();
    CHECK(edit::buildStairs(level, {0, 1}, 30, k.style().upper, k.style().lower, error).empty());
    CHECK(edit::buildStairs(level, {0, 1, far}, 16, k.style().upper, k.style().lower, error).empty());
    CHECK(error.find(std::to_string(far)) != std::string::npos);
    CHECK(level.sectors[1].floorZ == 0);
    const auto flight = edit::buildStairs(level, {0, 2, 3, 1}, 16, k.style().upper, k.style().lower, error);
    CHECK(flight == std::vector<int>({0, 1, 2, 3}));
    for (int i = 0; i < 4; ++i) {
        CHECK(level.sectors[size_t(i)].floorZ == float(16 * i));
        CHECK(level.sectors[size_t(i)].ceilZ >= level.sectors[size_t(i)].floorZ + 56);
    }
    CHECK(level.sectors[0].ceilZ == 64);
    for (const Wall &w : level.walls)
        if (w.twoSided()) {
            const int low = std::min(w.front, w.back);
            CHECK(w.sideFacing(low).lower == k.style().lower);
            CHECK(w.sideFacing(std::max(w.front, w.back)).lower == kNone);
        }
    CHECK(sound(level, k));
    // Down from the top.
    CHECK(edit::buildStairs(level, {3, 2, 1, 0}, -8, k.style().upper, k.style().lower, error).size() == 4);
    CHECK(level.sectors[0].floorZ == 48 - 24);
}

// Join: sectors made one, the first's settings kept, the openings between them gone; ones apart become one sector
// in two pieces.
void testJoinSectors(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {128, 128}, k.style(), error);
    edit::drawRectangle(level, {128, 0}, {256, 128}, k.style(), error);
    edit::drawRectangle(level, {512, 0}, {640, 128}, k.style(), error);
    level.sectors[1].light = 100;
    level.rebuild();
    CHECK(edit::joinSectors(level, {1}, error) == kNone);
    const int joined = edit::joinSectors(level, {1, 0, 2}, error);
    CHECK(joined == 0);
    CHECK(level.sectors.size() == 1);
    CHECK(level.sectors[0].light == 100);
    CHECK(countTwoSided(level) == 0);
    CHECK(level.walls.size() == 10); // the middle wall gone, the two rooms' outer walls joined at its ends
    for (Vec2 p : {Vec2{64, 64}, Vec2{192, 64}, Vec2{576, 64}})
        CHECK(level.sectorAt(p) == 0);
    CHECK(sound(level, k));
}

// Split: a wall from one of a sector's walls to another cuts it in two, the part on the cut's left new and taking the
// hole in it. Cuts that cross a wall, end off the sector's walls, go over a corner or end at a hole are refused, the
// map as it was.
void testSplitSector(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 128}, k.style(), error);
    edit::deleteSector(level, edit::drawRectangle(level, {40, 40}, {80, 80}, k.style(), error), k.style().wall);
    level.rebuild();
    const std::string before = writeMap(level, k.textures);
    CHECK(edit::splitSector(level, {100, 10}, {128, 128}, error) == kNone);
    CHECK(edit::splitSector(level, {0, 60}, {40, 60}, error) == kNone);
    CHECK(edit::splitSector(level, {0, 40}, {256, 40}, error) == kNone); // over the hole's corner
    CHECK(edit::splitSector(level, {20, 0}, {20, 200}, error) == kNone); // out of the map
    CHECK(writeMap(level, k.textures) == before);
    const int made = edit::splitSector(level, {128, 0}, {128, 128}, error);
    CHECK(made == 1);
    CHECK(level.sectors.size() == 2);
    CHECK(level.sectorAt({20, 20}) == made);
    CHECK(level.sectorAt({100, 100}) == made);
    CHECK(level.sectorAt({200, 64}) == 0);
    CHECK(level.sectorAt({60, 60}) == kNone);
    CHECK(countTwoSided(level) == 1);
    for (const Wall &w : level.walls) {
        const Vec2 mid = (level.start(w) + level.end(w)) * 0.5f;
        if (mid.x < 128)
            CHECK(w.front == made && !w.twoSided());
    }
    CHECK(sound(level, k));
    // The new part cut again, the other way: its left is the bottom.
    const int third = edit::splitSector(level, {128, 20}, {0, 20}, error);
    CHECK(third == 2 && level.sectorAt({20, 10}) == third && level.sectorAt({20, 100}) == made);
    CHECK(sound(level, k));
}

// A door is closed, with the door special on its faces; a lift is tagged with the lift special.
void testDoorAndLift(const std::filesystem::path &) {
    Kit k;
    Level level;
    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int door = edit::drawRectangle(level, {256, 96}, {272, 160}, k.style(), error);
    edit::drawRectangle(level, {272, 0}, {528, 256}, k.style(), error);
    edit::makeDoor(level, door, k.textures, 2);
    const Sector &d = level.sectors[size_t(door)];
    CHECK(d.ceilZ == d.floorZ);
    int faces = 0;
    for (int wi : d.walls)
        if (level.walls[size_t(wi)].twoSided()) {
            CHECK(level.walls[size_t(wi)].special == specialNamed("door_blue"));
            ++faces;
        }
    CHECK(faces == 2);

    Level lifts;
    edit::drawRectangle(lifts, {0, 0}, {256, 256}, k.style(), error);
    const int lift = edit::drawRectangle(lifts, {64, 64}, {128, 128}, k.style(64), error);
    edit::makeLift(lifts, lift, k.textures);
    CHECK(lifts.sectors[size_t(lift)].tag != 0);
    for (int wi : lifts.sectors[size_t(lift)].walls)
        CHECK(lifts.walls[size_t(wi)].special == specialNamed("lift"));
}

// The checks: what stops a map playing, and what's likely a mistake.
void testChecks(const std::filesystem::path &) {
    Kit k;
    Level level;
    auto has = [&](const std::vector<Problem> &problems, const char *text, Problem::Severity sev) {
        return std::any_of(problems.begin(), problems.end(), [&](const Problem &p) {
            return p.severity == sev && p.text.find(text) != std::string::npos;
        });
    };
    level.rebuild();
    auto problems = checkMap(level, k.textures, k.things);
    CHECK(has(problems, "no player start", Problem::Severity::kError));

    std::string error;
    edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    level.things.push_back({"player1", {128, 128}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"grunt", {1000, 1000}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"no_such_thing", {64, 64}, 0, thingflag::kAllSkills, 0});
    level.things.push_back({"grunt", {4, 128}, 0, thingflag::kAllSkills, 0});
    level.walls[0].special = *specialNamed("door_red");
    level.walls[1].special = *specialNamed("floor_raise_switch");
    level.walls[1].tag = 9;
    problems = checkMap(level, k.textures, k.things);
    CHECK(!has(problems, "no player start", Problem::Severity::kError));
    CHECK(has(problems, "outside the map", Problem::Severity::kError));
    CHECK(has(problems, "isn't a kind of thing", Problem::Severity::kError));
    CHECK(has(problems, "stuck in a wall", Problem::Severity::kWarning));
    CHECK(has(problems, "red key door but no red keycard", Problem::Severity::kWarning));
    CHECK(has(problems, "tag 9, which no sector has", Problem::Severity::kError));
    CHECK(has(problems, "no exit", Problem::Severity::kWarning));
    // Errors come first.
    CHECK(problems.front().severity == Problem::Severity::kError);

    // The demo's maps have none.
    for (const auto &[name, map] : Demo::build(k.textures).maps)
        CHECK(checkMap(map, k.textures, k.things).empty());
}

// Two rooms side by side, opening onto each other at x 200: the first 200 by 120, its floor 0 and ceiling 128;
// the second 130 by 120, its floor 16 and ceiling 160.
Level twoRooms(const Kit &k, int &a, int &b) {
    Level level;
    std::string error;
    a = edit::drawRectangle(level, {0, 0}, {200, 120}, k.style(), error);
    b = edit::drawRectangle(level, {200, 0}, {330, 120}, k.style(16, 160), error);
    CHECK(a != kNone && b != kNone);
    return level;
}

int wallFrom(const Level &level, Vec2 from, Vec2 to) {
    for (size_t i = 0; i < level.walls.size(); ++i)
        if (level.start(level.walls[i]) == from && level.end(level.walls[i]) == to)
            return int(i);
    CHECK(false);
    return 0;
}

// An offset as the renderer wraps it, 0 to `size`.
float wrap(float v, int size) {
    return v - std::floor(v / float(size)) * float(size);
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-3f;
}

// Lining a texture up across walls: round a room, each wall's offset across its texture carried on from the one
// before; a back side runs from its wall's end to its start; at a corner the straightest goes on, into the next
// room; the offsets up hang the rows at the same heights, pegged or not.
void testAlignAcross(const std::filesystem::path &) {
    Kit k;
    const Texture &tech = k.textures[k.textures.find("TECH")];
    std::string error;
    Level room;
    edit::drawRectangle(room, {0, 0}, {200, 120}, k.style(), error);
    const int bottom = wallFrom(room, {0, 0}, {200, 0});
    room.walls[size_t(bottom)].frontSide.offsetX = 10;
    const auto reached = edit::alignAcross(room, {bottom, false}, edit::Part::kMiddle, k.textures, false);
    CHECK(reached.size() == 4 && reached[0] == (edit::SideRef{bottom, false}));
    const auto offsetX = [](const Level &l, int w, bool back = false) {
        return (back ? l.walls[size_t(w)].backSide : l.walls[size_t(w)].frontSide).offsetX;
    };
    CHECK(offsetX(room, bottom) == 10);
    CHECK(near(offsetX(room, wallFrom(room, {200, 0}, {200, 120})), wrap(210, tech.width)));
    CHECK(near(offsetX(room, wallFrom(room, {200, 120}, {0, 120})), wrap(330, tech.width)));
    CHECK(near(offsetX(room, wallFrom(room, {0, 120}, {0, 0})), wrap(530, tech.width)));

    // The opening's back faces the second room, running down from (200, 120) to (200, 0); the first room's north
    // wall, which would go straight on, is another texture.
    int a = kNone;
    int b = kNone;
    Level rooms = twoRooms(k, a, b);
    const int opening = wallFrom(rooms, {200, 0}, {200, 120});
    rooms.walls[size_t(opening)].backSide.upper = k.textures.find("TECH");
    rooms.walls[size_t(wallFrom(rooms, {200, 120}, {0, 120}))].frontSide.middle = k.textures.find("BRICK");
    const int top = wallFrom(rooms, {330, 120}, {200, 120});
    rooms.walls[size_t(top)].frontSide.offsetX = 7;
    CHECK(edit::alignAcross(rooms, {top, false}, edit::Part::kMiddle, k.textures, false).size() == 4);
    CHECK(near(offsetX(rooms, opening, true), wrap(137, tech.width)));
    CHECK(near(offsetX(rooms, wallFrom(rooms, {200, 0}, {330, 0})), wrap(257, tech.width)));
    CHECK(near(offsetX(rooms, wallFrom(rooms, {330, 0}, {330, 120})), wrap(387, tech.width)));

    // From the first room's south wall: on into the second room, straight, rather than up the step's face, which
    // has the texture too; round the second and back along the first's north wall.
    rooms = twoRooms(k, a, b);
    rooms.walls[size_t(opening)].frontSide.lower = k.textures.find("TECH");
    const int east = wallFrom(rooms, {330, 0}, {330, 120});
    rooms.walls[size_t(east)].flags |= wallflag::kLowerUnpegged;
    const int south = wallFrom(rooms, {0, 0}, {200, 0});
    CHECK(edit::alignAcross(rooms, {south, false}, edit::Part::kMiddle, k.textures, true).size() == 6);
    const Wall &step = rooms.walls[size_t(opening)];
    CHECK(step.frontSide.offsetX == 0 && step.frontSide.offsetY == 0);
    const Wall &south2 = rooms.walls[size_t(wallFrom(rooms, {200, 0}, {330, 0}))];
    CHECK(near(south2.frontSide.offsetX, wrap(200, tech.width)));
    // Hung from a ceiling 32 higher; standing on a floor of 16 with the texture's height above it; from a ceiling
    // of the same height.
    CHECK(near(south2.frontSide.offsetY, wrap(32, tech.height)));
    CHECK(near(rooms.walls[size_t(east)].frontSide.offsetY, wrap(16 + float(tech.height) - 128, tech.height)));
    CHECK(near(rooms.walls[size_t(wallFrom(rooms, {200, 120}, {0, 120}))].frontSide.offsetY, 0));
    CHECK(near(offsetX(rooms, wallFrom(rooms, {0, 120}, {0, 0})), wrap(200 + 130 + 120 + 130 + 200, tech.width)));

    // Only the walls given; and nothing from a part with no texture, a solid wall's back, or no wall.
    rooms = twoRooms(k, a, b);
    CHECK(edit::alignAcross(rooms, {south, false}, edit::Part::kMiddle, k.textures, false,
                            {south, wallFrom(rooms, {200, 0}, {330, 0})})
              .size() == 2);
    CHECK(edit::alignAcross(rooms, {opening, false}, edit::Part::kUpper, k.textures, false).empty());
    CHECK(edit::alignAcross(rooms, {south, true}, edit::Part::kMiddle, k.textures, false).empty());
    CHECK(edit::alignAcross(rooms, {int(rooms.walls.size()), false}, edit::Part::kMiddle, k.textures, false).empty());
    CHECK(edit::shownPart(rooms, {opening, false}, k.textures) == edit::Part::kLower);
    CHECK(edit::shownPart(rooms, {opening, true}, k.textures) == edit::Part::kUpper);
    CHECK(edit::shownPart(rooms, {south, false}, k.textures) == edit::Part::kMiddle);
    CHECK(!edit::shownPart(rooms, {south, true}, k.textures));
}

// An opening shows its upper only where the ceiling beyond is lower, but not between two skies, and its lower
// only where the floor beyond is higher, as the renderer draws them: a texture on a part not shown is neither
// lined up from nor lined up.
void testAlignShown(const std::filesystem::path &) {
    Kit k;
    const int height = k.textures[k.textures.find("TECH")].height;
    std::string error;
    Level level;
    const int room = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int alcove = edit::drawRectangle(level, {64, -64}, {192, 0}, k.style(16, 128), error);
    CHECK(room != kNone && alcove != kNone);
    int opening = kNone;
    for (size_t i = 0; i < level.walls.size(); ++i)
        if (level.walls[i].twoSided() && level.walls[i].front != level.walls[i].back)
            opening = int(i);
    CHECK(opening != kNone);
    if (opening == kNone)
        return;
    const edit::SideRef inside{opening, level.walls[size_t(opening)].back == room};
    const auto sideOf = [&](const Level &l) {
        return inside.back ? l.walls[size_t(opening)].backSide : l.walls[size_t(opening)].frontSide;
    };

    // The look of the solid wall beside it pasted on: its texture above and below, of which only the step shows.
    const int west = wallFrom(level, {0, 0}, {64, 0});
    edit::pasteWall(level.walls[size_t(opening)], level.walls[size_t(west)], false);
    CHECK(edit::shownPart(level, inside, k.textures) == edit::Part::kLower);
    Level step = level;
    edit::alignAcross(step, {west, false}, edit::Part::kMiddle, k.textures, true);
    CHECK(near(sideOf(step).offsetY, wrap(16 - 128, height)));

    // A lower ceiling beyond, both the sky: still only the step.
    Level sky = level;
    sky.sectors[size_t(room)].ceilTex = k.textures.sky();
    sky.sectors[size_t(alcove)].ceilTex = k.textures.sky();
    sky.sectors[size_t(alcove)].ceilZ = 96;
    CHECK(edit::shownPart(sky, inside, k.textures) == edit::Part::kLower);
    sky.sectors[size_t(room)].ceilTex = k.textures.find("CEIL_TILE");
    CHECK(edit::shownPart(sky, inside, k.textures) == edit::Part::kUpper);

    // The same heights both sides, a doorway: nothing shown, so the run doesn't go on across it.
    Level door = level;
    door.sectors[size_t(alcove)].floorZ = 0;
    CHECK(!edit::shownPart(door, inside, k.textures));
    const auto run = edit::alignAcross(door, {west, false}, edit::Part::kMiddle, k.textures, false);
    CHECK(std::find(run.begin(), run.end(), inside) == run.end());
}

// Replacing a texture: none for one, or one for none, is refused; a sector's walls are the sides facing it.
void testReplaceTexture(const std::filesystem::path &) {
    Kit k;
    int a = kNone;
    int b = kNone;
    Level level = twoRooms(k, a, b);
    const int tech = k.textures.find("TECH");
    const int brick = k.textures.find("BRICK");
    const int metal = k.textures.find("METAL");
    const int tile = k.textures.find("FLOOR_TILE");
    const int opening = wallFrom(level, {200, 0}, {200, 120});
    const auto same = [](edit::Replaced r, int walls, int sectors) { return r.walls == walls && r.sectors == sectors; };
    const std::string before = writeMap(level, k.textures);
    CHECK(same(edit::replaceTexture(level, kNone, brick, {}), 0, 0));
    CHECK(same(edit::replaceTexture(level, tech, kNone, {}), 0, 0));
    CHECK(same(edit::replaceTexture(level, tech, tech, {}), 0, 0));
    CHECK(writeMap(level, k.textures) == before);

    edit::TextureScope second;
    second.wholeMap = false;
    second.sectors = {b};
    CHECK(same(edit::replaceTexture(level, metal, brick, second), 1, 0));
    CHECK(level.walls[size_t(opening)].backSide.upper == brick);
    CHECK(same(edit::replaceTexture(level, tech, brick, second), 3, 0));
    CHECK(same(edit::replaceTexture(level, tile, brick, second), 0, 1));
    CHECK(level.sectors[size_t(a)].floorTex == tile);
    CHECK(same(edit::replaceTexture(level, tech, brick, {}), 3, 0));
    CHECK(edit::wallsUsing(level, tech).empty());
    CHECK(edit::wallsUsing(level, brick).size() == 7);
    CHECK(edit::sectorsUsing(level, brick) == std::vector<int>{b});
    CHECK(edit::sectorsUsing(level, tile) == std::vector<int>{a});
    CHECK(edit::wallsUsing(level, kNone).empty());

    edit::TextureScope walls;
    walls.wholeMap = false;
    walls.walls = {opening};
    CHECK(same(edit::replaceTexture(level, k.textures.find("STEP"), tech, walls), 1, 0));
    CHECK(level.walls[size_t(opening)].frontSide.lower == tech);
}

// A pasted room's monsters keep the tag of the wall their deaths set off, renumbered with it.
void testPasteKilled(const std::filesystem::path &) {
    Kit k;
    std::string error;
    Level level;
    const int room = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int bridge = edit::drawRectangle(level, {96, 96}, {160, 160}, k.style(-64), error);
    level.sectors[size_t(bridge)].tag = 5;
    for (Wall &w : level.walls)
        if (!w.twoSided() && level.start(w).y == 0 && level.end(w).y == 0) {
            w.special = {Trigger::kKilled, Action::kFloorRaise};
            w.tag = 5;
        }
    level.things.push_back({"grunt", {32, 32}, 0, thingflag::kAllSkills, 5});
    level.rebuild();

    const Level copy = edit::copySectors(level, {room, bridge}, k.things, k.textures.find("SUPPORT"));
    CHECK(edit::pasteSectors(level, copy, {512, 0}, k.things, error).size() == 2);
    const int pasted = level.sectorAt({640, 128});
    const int tag = level.sectors[size_t(pasted)].tag;
    CHECK(tag != 5 && tag != 0);
    int killed = 0;
    for (const Wall &w : level.walls)
        if (w.special.trigger == Trigger::kKilled) {
            CHECK(w.tag == (level.start(w).x >= 512 ? tag : 5));
            ++killed;
        }
    CHECK(killed == 2);
    CHECK(level.things.size() == 2 && level.things[0].tag == 5 && level.things[1].tag == tag);
}

// The tags of the walls `l`'s monsters' deaths set off, and of its grunts, from x `from` on.
std::pair<std::vector<int>, std::vector<int>> killedTags(const Level &l, float from = -1e9f) {
    std::pair<std::vector<int>, std::vector<int>> out;
    for (const Wall &w : l.walls)
        if (w.special.trigger == Trigger::kKilled && l.start(w).x >= from)
            out.first.push_back(w.tag);
    for (const Thing &t : l.things)
        if (t.type == "grunt" && t.pos.x >= from)
            out.second.push_back(t.tag);
    return out;
}

// A killed teleport's or message's tag names its monsters too: copied and pasted, in the same map and another,
// the wall and its grunt keep one tag, the copy's apart from the original's, and the wall still shows its text or
// has its destination. A grunt whose death sets off a floor and a teleport keeps one tag for both.
void testPasteKilledTags(const std::filesystem::path &) {
    Kit k;
    std::string error;
    const std::string down = "The guards are down.";
    for (const Action action : {Action::kTeleport, Action::kMessage}) {
        Level level;
        const int room = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
        const int tag = action == Action::kTeleport ? 5 : 2;
        for (Wall &w : level.walls)
            if (level.start(w).y == 0 && level.end(w).y == 0) {
                w.special = {Trigger::kKilled, action};
                w.tag = tag;
            }
        level.info.messages = {"first", down};
        level.things.push_back({"grunt", {32, 32}, 0, thingflag::kAllSkills, tag});
        if (action == Action::kTeleport)
            level.things.push_back({"teleport_dest", {200, 200}, 0, thingflag::kAllSkills, tag});
        level.rebuild();

        const Level copy = edit::copySectors(level, {room}, k.things, k.textures.find("SUPPORT"));
        const auto copied = killedTags(copy);
        CHECK(copied.first.size() == 1 && copied.second == copied.first);

        Level other;
        other.info.messages = {"a", "b", "c"};
        CHECK(edit::pasteSectors(other, copy, {1000, 0}, k.things, error).size() == 1);
        CHECK(edit::pasteSectors(level, copy, {1000, 0}, k.things, error).size() == 1);
        for (Level *l : {&other, &level}) {
            const auto pasted = killedTags(*l, 1000);
            CHECK(pasted.first.size() == 1 && pasted.second == pasted.first);
            if (pasted.first.empty())
                continue;
            const int now = pasted.first[0];
            if (action == Action::kMessage)
                CHECK(now >= 1 && size_t(now) <= l->info.messages.size() && l->info.messages[size_t(now) - 1] == down);
            else
                CHECK(std::count_if(l->things.begin(), l->things.end(), [now](const Thing &t) {
                          return t.type == "teleport_dest" && t.tag == now && t.pos.x >= 1000;
                      }) == 1);
        }
        const auto original = killedTags(level);
        CHECK(original.first.size() == 2 && original.first[0] == tag && original.first[1] != tag);
        CHECK(std::count(original.second.begin(), original.second.end(), tag) == 1);
    }

    // Two groups, their messages the same text: pasted, still two.
    Level twice;
    edit::drawRectangle(twice, {0, 0}, {256, 256}, k.style(), error);
    twice.info.messages = {down, down};
    for (int g = 1; g <= 2; ++g) {
        twice.walls[size_t(g)].special = {Trigger::kKilled, Action::kMessage};
        twice.walls[size_t(g)].tag = g;
        twice.things.push_back({"grunt", {float(64 * g), 64}, 0, thingflag::kAllSkills, g});
    }
    twice.rebuild();
    Level empty;
    CHECK(edit::pasteSectors(empty, twice, {0, 0}, k.things, error).size() == 1);
    const auto groups = killedTags(empty);
    CHECK(groups.first.size() == 2 && groups.first[0] != groups.first[1] && groups.second == groups.first);
    for (int t : groups.first)
        CHECK(t >= 1 && size_t(t) <= empty.info.messages.size() && empty.info.messages[size_t(t) - 1] == down);

    // A map whose killed exits' groups have the numbers the text would take: the text added past them. Where a
    // copy of the text has a number no group has, that one shows it, and nothing is added.
    Level piece;
    edit::drawRectangle(piece, {0, 0}, {256, 256}, k.style(), error);
    piece.info.messages = {down};
    piece.walls[0].special = {Trigger::kKilled, Action::kMessage};
    piece.walls[0].tag = 1;
    piece.things.push_back({"grunt", {64, 64}, 0, thingflag::kAllSkills, 1});
    piece.rebuild();
    for (const bool spare : {false, true}) {
        Level taken;
        edit::drawRectangle(taken, {0, 0}, {256, 256}, k.style(), error);
        taken.info.messages = spare ? std::vector<std::string>{down, down} : std::vector<std::string>{"a"};
        const std::vector<int> exits = spare ? std::vector<int>{1} : std::vector<int>{2, 3};
        for (size_t g = 0; g < exits.size(); ++g) {
            taken.walls[g].special = {Trigger::kKilled, Action::kExit};
            taken.walls[g].tag = exits[g];
            taken.things.push_back({"grunt", {float(64 + 32 * g), 64}, 0, thingflag::kAllSkills, exits[g]});
        }
        taken.rebuild();
        CHECK(edit::pasteSectors(taken, piece, {1000, 0}, k.things, error).size() == 1);
        const auto pasted = killedTags(taken, 1000);
        CHECK(pasted.first.size() == 1 && pasted.second == pasted.first);
        for (int t : pasted.first) {
            CHECK(std::find(exits.begin(), exits.end(), t) == exits.end());
            CHECK(t >= 1 && size_t(t) <= taken.info.messages.size() && taken.info.messages[size_t(t) - 1] == down);
        }
        if (spare)
            CHECK(taken.info.messages.size() == 2);
    }

    // One grunt, tag 4, setting off a floor raising the bridge and a teleport to the destination.
    Level both;
    const int room = edit::drawRectangle(both, {0, 0}, {256, 256}, k.style(), error);
    const int bridge = edit::drawRectangle(both, {96, 96}, {160, 160}, k.style(-64), error);
    both.sectors[size_t(bridge)].tag = 4;
    for (Wall &w : both.walls) {
        if (!w.twoSided() && both.start(w).y == 0 && both.end(w).y == 0)
            w.special = {Trigger::kKilled, Action::kFloorRaise};
        if (!w.twoSided() && both.start(w).y == 256 && both.end(w).y == 256)
            w.special = {Trigger::kKilled, Action::kTeleport};
        if (w.special)
            w.tag = 4;
    }
    both.things.push_back({"grunt", {32, 32}, 0, thingflag::kAllSkills, 4});
    both.things.push_back({"teleport_dest", {200, 200}, 0, thingflag::kAllSkills, 4});
    both.rebuild();
    const Level copy = edit::copySectors(both, {room, bridge}, k.things, k.textures.find("SUPPORT"));
    CHECK(edit::pasteSectors(both, copy, {512, 0}, k.things, error).size() == 2);
    const auto pasted = killedTags(both, 512);
    CHECK(pasted.first.size() == 2 && pasted.second.size() == 1);
    for (int t : pasted.first)
        CHECK(t != 4 && pasted.second == std::vector<int>({t}));
    CHECK(both.sectors[size_t(both.sectorAt({640, 128}))].tag == pasted.second[0]);
}

// Pasting a wall's look part by part: a solid wall keeps a texture, an opening its upper and lower and its back;
// pasting everything takes its special, tag and flags too. A sector's look is its floor and ceiling.
void testPasteLook(const std::filesystem::path &) {
    Kit k;
    int a = kNone;
    int b = kNone;
    const Level level = twoRooms(k, a, b);
    const int tech = k.textures.find("TECH");
    const int step = k.textures.find("STEP");
    const int metal = k.textures.find("METAL");
    const int grate = k.textures.find("GRATE");
    const Wall solid = level.walls[size_t(wallFrom(level, {0, 0}, {200, 0}))];
    Wall opening = level.walls[size_t(wallFrom(level, {200, 0}, {200, 120}))];
    CHECK(opening.frontSide.lower == step && opening.backSide.upper == metal);

    Wall w = solid;
    edit::pasteWall(w, opening, false);
    CHECK(w.frontSide.middle == step);
    Wall bare = opening;
    bare.frontSide = Side();
    bare.frontSide.offsetX = 5;
    w = solid;
    edit::pasteWall(w, bare, false);
    CHECK(w.frontSide.middle == tech && w.frontSide.offsetX == 5);

    opening.frontSide.middle = grate;
    w = opening;
    Wall from = solid;
    from.frontSide.offsetY = 3;
    edit::pasteWall(w, from, false);
    CHECK(w.frontSide.upper == tech && w.frontSide.lower == tech && w.frontSide.middle == grate);
    CHECK(w.backSide.upper == tech && w.backSide.lower == tech && w.backSide.offsetY == 3);
    CHECK(w.front == opening.front && w.back == opening.back);

    // Opening onto opening: each side's, but none for a part that has one; the grate as it is.
    w = opening;
    from = level.walls[size_t(wallFrom(level, {200, 0}, {200, 120}))];
    from.backSide.upper = kNone;
    from.frontSide.lower = tech;
    edit::pasteWall(w, from, false);
    CHECK(w.backSide.upper == metal && w.frontSide.lower == tech && w.frontSide.middle == kNone);

    from = opening;
    from.special = *specialNamed("door");
    from.tag = 3;
    from.flags = wallflag::kBlockMonsters;
    w = solid;
    edit::pasteWall(w, from, false);
    CHECK(!w.special && w.tag == 0 && w.flags == 0);
    edit::pasteWall(w, from, true);
    CHECK(w.special == from.special && w.tag == 3 && w.flags == wallflag::kBlockMonsters);
    CHECK(w.frontSide.middle == step);

    Sector s = level.sectors[size_t(a)];
    Sector like = level.sectors[size_t(b)];
    like.floorTex = k.textures.find("DIRT");
    like.ceilTex = kNone;
    like.tag = 4;
    edit::pasteSector(s, like, false);
    CHECK(s.floorTex == like.floorTex && s.ceilTex == level.sectors[size_t(a)].ceilTex);
    CHECK(s.floorZ == 0 && s.ceilZ == 128 && s.tag == 0);
    edit::pasteSector(s, like, true);
    CHECK(s.floorZ == 16 && s.ceilZ == 160 && s.tag == 4 && s.ceilTex != kNone);
}

// reluva-tool strata render's place and size, and plan's and sprites' scales: read in full, or refused, which
// the command answers with its usage rather than drawing from a place no map has or into a frame it can't make.
void testRenderArguments(const std::filesystem::path &) {
    RenderArguments a;
    CHECK(readRenderArguments({}, a) && !a.from && a.width == 640 && a.height == 400);
    CHECK(readRenderArguments({"10", "-20", "41", "90", "0.25", "320", "200"}, a));
    CHECK(a.from && a.from->pos == (Vec2{10, -20}) && a.from->z == 41 && a.from->pitch == 0.25f);
    CHECK(a.width == 320 && a.height == 200);
    const std::vector<std::vector<std::string>> refused = {
        {"1", "2", "3"},
        {"0", "0", "41", "0", "0", "640"},
        {"0", "0", "41", "0", "0", "-5", "10"},
        {"0", "0", "41", "0", "0", "0", "10"},
        {"0", "0", "41", "0", "0", "640", "99999"},
        {"0", "0", "41", "0", "0", "64.5", "40"},
        {"inf", "0", "41", "0", "0"},
        {"nan", "0", "41", "0", "0"},
        {"1e30", "0", "41", "0", "0"},
        {"0", "0", "41", "1e30", "0"},
        {"0", "0", "41", "0", "2"},
        {"0", "0", "41x", "0", "0"},
        {"0", "", "41", "0", "0"},
    };
    for (const std::vector<std::string> &args : refused) {
        RenderArguments b;
        b.width = 7;
        if (readRenderArguments(args, b) || b.width != 7)
            test::fail("render took " + std::to_string(args.size()) + " arguments it should refuse, " + args[0]);
    }
    // plan's and sprites' scales.
    CHECK(readNumber("0.5", 1.0f / 64, 16, false) == 0.5f);
    CHECK(readNumber("16", 1.0f / 64, 16, false) == 16.0f);
    CHECK(readNumber("4", 1, 5, true) == 4.0f);
    for (const char *text : {"", "0", "17", "-1", "nan", "inf", "1e9", "2x"})
        if (readNumber(text, 1.0f / 64, 16, false))
            test::fail(std::string("a scale of \"") + text + "\" was taken");
    CHECK(!readNumber("1.5", 1, 5, true));
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.maps",
           {
               {"round trip", [](const std::filesystem::path &tmp) { testRoundTrip(tmp); }},
               {"bad maps", [](const std::filesystem::path &tmp) { testBadMaps(tmp); }},
               {"flat offsets", [](const std::filesystem::path &tmp) { testFlatOffsets(tmp); }},
               {"translucent flags", [](const std::filesystem::path &tmp) { testTranslucentFlags(tmp); }},
               {"unknown texture", [](const std::filesystem::path &tmp) { testUnknownTexture(tmp); }},
               {"drawing", [](const std::filesystem::path &tmp) { testDrawing(tmp); }},
               {"deleting", [](const std::filesystem::path &tmp) { testDeleting(tmp); }},
               {"door and lift", [](const std::filesystem::path &tmp) { testDoorAndLift(tmp); }},
               {"checks", [](const std::filesystem::path &tmp) { testChecks(tmp); }},
               {"drag to the edge", [](const std::filesystem::path &tmp) { testDragToEdge(tmp); }},
               {"many walls", [](const std::filesystem::path &tmp) { testManyWalls(tmp); }},
               {"joining", [](const std::filesystem::path &tmp) { testJoining(tmp); }},
               {"joining only what moved", [](const std::filesystem::path &tmp) { testJoinOnlyMoved(tmp); }},
               {"joining a big map", [](const std::filesystem::path &tmp) { testJoinBigMap(tmp); }},
               {"copy and paste", [](const std::filesystem::path &tmp) { testCopyPaste(tmp); }},
               {"paste over a long wall", [](const std::filesystem::path &tmp) { testPasteOverLongWall(tmp); }},
               {"paste message tag", [](const std::filesystem::path &tmp) { testPasteMessageTag(tmp); }},
               {"paste kept tag", [](const std::filesystem::path &tmp) { testPasteKeptTag(tmp); }},
               {"prefabs", [](const std::filesystem::path &tmp) { testPrefabs(tmp); }},
               {"paste collapses", [](const std::filesystem::path &tmp) { testPasteCollapses(tmp); }},
               {"remove message", [](const std::filesystem::path &tmp) { testRemoveMessage(tmp); }},
               {"stairs", [](const std::filesystem::path &tmp) { testStairs(tmp); }},
               {"join sectors", [](const std::filesystem::path &tmp) { testJoinSectors(tmp); }},
               {"split sector", [](const std::filesystem::path &tmp) { testSplitSector(tmp); }},
               {"remove message killed", [](const std::filesystem::path &tmp) { testRemoveMessageKilled(tmp); }},
               {"new things", [](const std::filesystem::path &tmp) { testNewThings(tmp); }},
               {"new things refused", [](const std::filesystem::path &tmp) { testNewThingsRefused(tmp); }},
               {"frames without a new part", [](const std::filesystem::path &tmp) { testFramesWithoutNewPart(tmp); }},
               {"states in data", [](const std::filesystem::path &tmp) { testStatesInData(tmp); }},
               {"run to a shared run", [](const std::filesystem::path &tmp) { testRunToSharedRun(tmp); }},
               {"refused editor frame", [](const std::filesystem::path &tmp) { testRefusedEditorFrame(tmp); }},
               {"states in data refused", [](const std::filesystem::path &tmp) { testStatesInDataRefused(tmp); }},
               {"sounds by name", [](const std::filesystem::path &tmp) { testSoundsByName(tmp); }},
               {"sound files", [](const std::filesystem::path &tmp) { testSoundFiles(tmp); }},
               {"weapons in things.ini", [](const std::filesystem::path &tmp) { testWeaponsIni(tmp); }},
               {"things.ini", [](const std::filesystem::path &tmp) { testThingsIni(tmp); }},
               {"thing spread", [](const std::filesystem::path &tmp) { testThingSpread(tmp); }},
               {"project floors", [](const std::filesystem::path &tmp) { testProjectFloors(tmp); }},
               {"project file", [](const std::filesystem::path &tmp) { testProjectFile(tmp); }},
               {"align across", [](const std::filesystem::path &tmp) { testAlignAcross(tmp); }},
               {"align what's shown", [](const std::filesystem::path &tmp) { testAlignShown(tmp); }},
               {"replace texture", [](const std::filesystem::path &tmp) { testReplaceTexture(tmp); }},
               {"paste killed", [](const std::filesystem::path &tmp) { testPasteKilled(tmp); }},
               {"paste killed tags", [](const std::filesystem::path &tmp) { testPasteKilledTags(tmp); }},
               {"paste the look", [](const std::filesystem::path &tmp) { testPasteLook(tmp); }},
               {"render arguments", [](const std::filesystem::path &tmp) { testRenderArguments(tmp); }},
               {"captions", [](const std::filesystem::path &tmp) { testCaptions(tmp); }},
               {"sector hints", [](const std::filesystem::path &tmp) { testSectorHints(tmp); }},
           });
