// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's maps: the .smap format read back as written, the editor's
// operations on shapes, and the checks it lists; and a project's
// things.ini and strata.ini read, checked and written back.

#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/world/specials.h"

#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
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
            w.special = lineSpecialId("floor_raise_switch");
            w.tag = 7;
        }
        if (w.twoSided() && level.start(w).x == 256) {
            w.special = lineSpecialId("teleport");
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
            CHECK(w.special == lineSpecialId("teleport") && w.tag == 3);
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
        if (w.special == lineSpecialId("lift"))
            CHECK(w.tag == level.sectors[size_t(w.front == a || w.back == a ? lift : newLift)].tag);
        if (w.special == lineSpecialId("floor_raise_switch"))
            switches.push_back(w.tag);
        if (w.special == lineSpecialId("teleport"))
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
    level.walls[0].special = lineSpecialId("message");
    level.walls[0].tag = 3;
    edit::removeMessage(level, 1, k.things);
    CHECK(level.info.messages == std::vector<std::string>({"one", "three"}));
    CHECK(level.things[0].tag == 2);
    CHECK(level.things[1].tag == 0);
    CHECK(level.things[2].tag == 3); // not a terminal: its tag is a teleporter's
    CHECK(level.walls[0].tag == 2);
}

// things.ini: what's out of range, the wrong way round or naming nothing is left as it was, with a warning.
void testThingsIni(const std::filesystem::path &tmp) {
    ThingCatalog things;
    const ThingDef grunt = things[things.find("grunt")];
    const ThingDef brute = things[things.find("brute")];
    write(tmp / "things.ini", "[grunt]\nhealth=40\ndamage_min=1e20\npellets=nan\nspeed=inf\nradius=-3\n"
                              "drop=no_such_thing\nprojectile=medkit\n"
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
    CHECK(warnings.size() == 8);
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
            CHECK(level.walls[size_t(wi)].special == lineSpecialId("door_blue"));
            ++faces;
        }
    CHECK(faces == 2);

    Level lifts;
    edit::drawRectangle(lifts, {0, 0}, {256, 256}, k.style(), error);
    const int lift = edit::drawRectangle(lifts, {64, 64}, {128, 128}, k.style(64), error);
    edit::makeLift(lifts, lift, k.textures);
    CHECK(lifts.sectors[size_t(lift)].tag != 0);
    for (int wi : lifts.sectors[size_t(lift)].walls)
        CHECK(lifts.walls[size_t(wi)].special == lineSpecialId("lift"));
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
    level.walls[0].special = lineSpecialId("door_red");
    level.walls[1].special = lineSpecialId("floor_raise_switch");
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

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.maps",
           {
               {"round trip", [](const std::filesystem::path &tmp) { testRoundTrip(tmp); }},
               {"bad maps", [](const std::filesystem::path &tmp) { testBadMaps(tmp); }},
               {"unknown texture", [](const std::filesystem::path &tmp) { testUnknownTexture(tmp); }},
               {"drawing", [](const std::filesystem::path &tmp) { testDrawing(tmp); }},
               {"deleting", [](const std::filesystem::path &tmp) { testDeleting(tmp); }},
               {"door and lift", [](const std::filesystem::path &tmp) { testDoorAndLift(tmp); }},
               {"checks", [](const std::filesystem::path &tmp) { testChecks(tmp); }},
               {"drag to the edge", [](const std::filesystem::path &tmp) { testDragToEdge(tmp); }},
               {"many walls", [](const std::filesystem::path &tmp) { testManyWalls(tmp); }},
               {"joining", [](const std::filesystem::path &tmp) { testJoining(tmp); }},
               {"copy and paste", [](const std::filesystem::path &tmp) { testCopyPaste(tmp); }},
               {"prefabs", [](const std::filesystem::path &tmp) { testPrefabs(tmp); }},
               {"remove message", [](const std::filesystem::path &tmp) { testRemoveMessage(tmp); }},
               {"things.ini", [](const std::filesystem::path &tmp) { testThingsIni(tmp); }},
               {"project file", [](const std::filesystem::path &tmp) { testProjectFile(tmp); }},
           });
