// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's maps: the .smap format read back as written, the editor's
// operations on shapes, and the checks it lists.

#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/world/specials.h"

#include "tests/support/test.h"

#include <algorithm>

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
           });
