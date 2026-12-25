// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's maps: the .smap format read back as written, the editor's
// operations on shapes, and the checks it lists; and a project's
// things.ini and strata.ini read, checked and written back.

#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/editor/texture_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"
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
    CHECK(edit::shownPart(rooms, {opening, false}) == edit::Part::kLower);
    CHECK(edit::shownPart(rooms, {opening, true}) == edit::Part::kUpper);
    CHECK(edit::shownPart(rooms, {south, false}) == edit::Part::kMiddle);
    CHECK(!edit::shownPart(rooms, {south, true}));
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
    from.special = lineSpecialId("door");
    from.tag = 3;
    from.flags = wallflag::kBlockMonsters;
    w = solid;
    edit::pasteWall(w, from, false);
    CHECK(w.special == 0 && w.tag == 0 && w.flags == 0);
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
               {"remove message", [](const std::filesystem::path &tmp) { testRemoveMessage(tmp); }},
               {"things.ini", [](const std::filesystem::path &tmp) { testThingsIni(tmp); }},
               {"project file", [](const std::filesystem::path &tmp) { testProjectFile(tmp); }},
               {"align across", [](const std::filesystem::path &tmp) { testAlignAcross(tmp); }},
               {"replace texture", [](const std::filesystem::path &tmp) { testReplaceTexture(tmp); }},
               {"paste the look", [](const std::filesystem::path &tmp) { testPasteLook(tmp); }},
           });
