// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's checks of a map's shapes and heights: each found on a map
// made to have it, and none on one without, nor on a map too big to
// check pair by pair.

#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/game/things.h"
#include "engines/strata/world/specials.h"

#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <utility>

using namespace reluva;
using namespace reluva::strata;

namespace {

using S = Problem::Severity;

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

    // A room from (0, 0) to (256, 256) with a player start and an exit switch on its first wall: no problems.
    Level room() const {
        Level level;
        std::string error;
        edit::drawRectangle(level, {0, 0}, {256, 256}, style(), error);
        level.things.push_back({"player1", {128, 128}, 0, thingflag::kAllSkills, 0});
        level.walls[0].special = lineSpecialId("exit");
        level.rebuild();
        return level;
    }

    // Another room drawn as `drawn`, then moved, each vertex for itself, as `move` says.
    template<typename Move>
    void dragged(Level &level, const std::vector<Vec2> &drawn, Move move) const {
        std::string error;
        const size_t first = level.vertices.size();
        CHECK(edit::drawSector(level, drawn, style(), error) != kNone);
        for (size_t v = first; v < level.vertices.size(); ++v)
            level.vertices[v] = move(level.vertices[v]);
        level.rebuild();
    }

    std::vector<Problem> check(const Level &level) const { return checkMap(level, textures, things); }
};

int count(const std::vector<Problem> &problems, const char *text, S severity) {
    return int(std::count_if(problems.begin(), problems.end(), [&](const Problem &p) {
        return p.severity == severity && p.text.find(text) != std::string::npos;
    }));
}

// Walls crossing or lying along each other are errors, as is a room lying on another; corners that should
// be joined are warnings.
void testShapes(const std::filesystem::path &) {
    Kit k;
    std::string error;
    // Rooms beside and inside each other, and a pillar, as the editor draws them: nothing found.
    Level good = k.room();
    CHECK(edit::drawRectangle(good, {256, 64}, {384, 192}, k.style(16), error) != kNone);
    CHECK(edit::drawRectangle(good, {64, 64}, {128, 128}, k.style(24), error) != kNone);
    const int pillar = edit::drawRectangle(good, {160, 160}, {200, 200}, k.style(), error);
    edit::deleteSector(good, pillar, k.textures.find("SUPPORT"));
    good.rebuild();
    CHECK(k.check(good).empty());

    // A room's corner dragged into the first: two of its walls cross the first's east wall.
    Level crossed = k.room();
    k.dragged(crossed, {{512, 0}, {768, 0}, {768, 256}, {512, 256}},
              [](Vec2 v) { return v == Vec2(512, 0) ? Vec2(160, 100) : v; });
    const auto crossings = k.check(crossed);
    CHECK(count(crossings, "cross, so the sectors beside them overlap", S::kError) == 2);
    CHECK(crossings.size() == 2); // nothing more said of the sectors either side, whose inside means nothing now

    // A room pushed against the first, not joined to it: two walls on each other, with corners not joined.
    Level along = k.room();
    k.dragged(along, {{300, 0}, {556, 0}, {556, 256}, {300, 256}},
              [](Vec2 v) { return v.x == 300 ? Vec2(256, v.y) : v; });
    const auto doubled = k.check(along);
    CHECK(count(doubled, "lie along each other", S::kError) == 1);
    CHECK(count(doubled, "in the same place but not joined", S::kWarning) == 2);
    // A smaller one, its corners on the first's wall: the walls on each other say it all.
    Level part = k.room();
    k.dragged(part, {{300, 64}, {400, 64}, {400, 192}, {300, 192}},
              [](Vec2 v) { return v.x == 300 ? Vec2(256, v.y) : v; });
    const auto partly = k.check(part);
    CHECK(count(partly, "lie along each other", S::kError) == 1);
    CHECK(count(partly, "isn't split there", S::kWarning) == 0);

    // A triangle's corner pushed onto the first room's east wall.
    Level touching = k.room();
    k.dragged(touching, {{300, 100}, {400, 50}, {400, 150}},
              [](Vec2 v) { return v == Vec2(300, 100) ? Vec2(256, 128) : v; });
    const auto onWall = k.check(touching);
    CHECK(count(onWall, "isn't split there", S::kWarning) == 1);
    CHECK(count(onWall, "cross", S::kError) == 0);
    CHECK(count(onWall, "lie along", S::kError) == 0);

    // A room's corner pushed to within kMerge of the first's, but not onto it.
    Level corner = k.room();
    k.dragged(corner, {{600, 600}, {856, 600}, {856, 856}, {600, 856}},
              [](Vec2 v) { return v == Vec2(600, 600) ? Vec2(256.25f, 256.25f) : v; });
    CHECK(count(k.check(corner), "in the same place but not joined", S::kWarning) == 1);

    // A whole room dragged inside the first, crossing nothing: it lies on the first, not cut out of it.
    Level over = k.room();
    k.dragged(over, {{600, 600}, {664, 600}, {664, 664}, {600, 664}}, [](Vec2 v) { return v - Vec2(500, 500); });
    const auto lying = k.check(over);
    CHECK(count(lying, "is solid, but sector 0 is behind it: sector 1 lies on it", S::kError) == 1);
    CHECK(count(lying, "cross", S::kError) == 0);
}

// A wall's front sector is on its left, its back on its right.
void testSides(const std::filesystem::path &) {
    Kit k;
    // A solid wall turned round.
    Level solid = k.room();
    std::swap(solid.walls[1].v1, solid.walls[1].v2);
    solid.rebuild();
    const auto turned = k.check(solid);
    CHECK(count(turned, "Wall 1's front sector, 0, isn't on its left", S::kError) == 1);
    CHECK(turned.size() == 1);

    // An opening's sectors the wrong way round.
    Level opening = k.room();
    std::string error;
    const int east = edit::drawRectangle(opening, {256, 0}, {512, 256}, k.style(), error);
    CHECK(east != kNone);
    CHECK(k.check(opening).empty());
    for (Wall &w : opening.walls)
        if (w.twoSided())
            std::swap(w.front, w.back);
    opening.rebuild();
    CHECK(count(k.check(opening), "isn't on its left", S::kError) == 1);

    // A triangle lying on the room's east side, the room's east wall made an opening onto it: both sectors
    // are west of the wall, nothing is east of it.
    Level lying = k.room();
    int eastWall = kNone;
    for (size_t i = 0; i < lying.walls.size(); ++i)
        if (lying.start(lying.walls[i]).x == 256 && lying.end(lying.walls[i]).x == 256)
            eastWall = int(i);
    CHECK(eastWall != kNone);
    const int top = lying.walls[size_t(eastWall)].v2;
    const int bottom = lying.walls[size_t(eastWall)].v1;
    const int tip = int(lying.vertices.size());
    lying.vertices.push_back({128, 128});
    lying.sectors.push_back(lying.sectors[0]);
    lying.walls[size_t(eastWall)].back = 1;
    for (const auto &[v1, v2] : {std::pair(top, tip), std::pair(tip, bottom)}) {
        Wall w;
        w.v1 = v1;
        w.v2 = v2;
        w.front = 1;
        w.frontSide.middle = k.textures.find("TECH");
        lying.walls.push_back(w);
    }
    lying.rebuild();
    const auto behind = k.check(lying);
    CHECK(count(behind, "back sector, 1, isn't on its right", S::kError) == 1);
    CHECK(count(behind, "sector 1 lies on it", S::kError) == 1);
}

// Openings too low for the player, and steps too high where nothing else leads up, are warnings; doors,
// lifts and windows are meant.
void testHeights(const std::filesystem::path &) {
    Kit k;
    std::string error;
    const auto low = [](const std::vector<Problem> &p) {
        return count(p, "high, too low for the player (56) to get through", S::kWarning);
    };
    const auto high = [](const std::vector<Problem> &p) {
        return count(p, "higher than the player can step (24), and nothing else leads up to it", S::kWarning);
    };

    // A room beside the first, its ceiling 48 up.
    Level vent = k.room();
    CHECK(edit::drawRectangle(vent, {256, 64}, {320, 192}, k.style(0, 48), error) != kNone);
    vent.rebuild();
    CHECK(low(k.check(vent)) == 1);
    CHECK(k.check(vent).size() == 1);
    for (Wall &w : vent.walls)
        if (w.twoSided())
            w.flags |= wallflag::kImpassable;
    CHECK(k.check(vent).empty());

    // A door: shut until it opens, and the way to the room beyond.
    Level door = k.room();
    const int d = edit::drawRectangle(door, {256, 64}, {272, 192}, k.style(), error);
    CHECK(edit::drawRectangle(door, {272, 0}, {528, 256}, k.style(), error) != kNone);
    edit::makeDoor(door, d, k.textures);
    door.rebuild();
    CHECK(k.check(door).empty());

    // A window: its sill too high to climb, and too low to get through: the player can't reach it to try.
    Level window = k.room();
    CHECK(edit::drawRectangle(window, {256, 64}, {272, 192}, k.style(48, 96), error) != kNone);
    window.rebuild();
    CHECK(k.check(window).empty());

    // A platform 32 up, with nothing to climb it by: said once, though each of its four sides is too high.
    Level ledge = k.room();
    const int platform = edit::drawRectangle(ledge, {192, 64}, {240, 192}, k.style(32), error);
    CHECK(platform != kNone);
    ledge.rebuild();
    CHECK(high(k.check(ledge)) == 1);
    CHECK(k.check(ledge).size() == 1);

    // 24 up, it's a step.
    Level step = k.room();
    CHECK(edit::drawRectangle(step, {192, 64}, {240, 192}, k.style(24), error) != kNone);
    step.rebuild();
    CHECK(k.check(step).empty());

    // A stair up to it.
    Level stairs = ledge;
    CHECK(edit::drawRectangle(stairs, {176, 64}, {192, 192}, k.style(16), error) != kNone);
    stairs.rebuild();
    CHECK(high(k.check(stairs)) == 0);

    // A lift onto it, beside it: the way there is through what the lift moves.
    Level lift = ledge;
    const int car = edit::drawRectangle(lift, {176, 64}, {192, 192}, k.style(32), error);
    CHECK(car != kNone);
    edit::makeLift(lift, car, k.textures);
    lift.rebuild();
    CHECK(high(k.check(lift)) == 0);

    // A teleporter onto it.
    Level teleport = ledge;
    const int pad = edit::drawRectangle(teleport, {16, 16}, {48, 48}, k.style(), error);
    CHECK(pad != kNone);
    for (int wi : teleport.sectors[size_t(pad)].walls) {
        teleport.walls[size_t(wi)].special = lineSpecialId("teleport");
        teleport.walls[size_t(wi)].tag = 1;
    }
    teleport.things.push_back({"teleport_dest", {216, 128}, 0, thingflag::kAllSkills, 1});
    teleport.rebuild();
    CHECK(high(k.check(teleport)) == 0);
}

// A map of n by n square rooms `size` across, each open onto the next, but for every seventh, which is a
// pillar: built straight, as drawing so many with the editor's operations would take minutes.
Level gridMap(const Kit &k, int n, float size) {
    Level level;
    const auto vertex = [n](int x, int y) { return y * (n + 1) + x; };
    for (int y = 0; y <= n; ++y)
        for (int x = 0; x <= n; ++x)
            level.vertices.push_back({float(x) * size, float(y) * size});
    std::vector<int> cells(size_t(n) * size_t(n), kNone);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if ((x + 3 * y) % 7 != 3) {
                cells[size_t(y * n + x)] = int(level.sectors.size());
                Sector s;
                s.floorTex = k.textures.find("FLOOR_TILE");
                s.ceilTex = k.textures.find("CEIL_TILE");
                level.sectors.push_back(s);
            }
    const auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= n || y >= n ? kNone : cells[size_t(y * n + x)]; };
    const auto wall = [&](int v1, int v2, int left, int right) {
        if (left == kNone && right == kNone)
            return;
        if (left == kNone) {
            std::swap(v1, v2);
            std::swap(left, right);
        }
        Wall w;
        w.v1 = v1;
        w.v2 = v2;
        w.front = left;
        w.back = right;
        if (right == kNone)
            w.frontSide.middle = k.textures.find("TECH");
        level.walls.push_back(w);
    };
    // Going east the room north is on the left; going north the room west.
    for (int y = 0; y <= n; ++y)
        for (int x = 0; x < n; ++x)
            wall(vertex(x, y), vertex(x + 1, y), at(x, y), at(x, y - 1));
    for (int x = 0; x <= n; ++x)
        for (int y = 0; y < n; ++y)
            wall(vertex(x, y), vertex(x, y + 1), at(x - 1, y), at(x, y));
    level.walls[0].special = lineSpecialId("exit");
    level.things.push_back({"player1", {size / 2, size / 2}, 0, thingflag::kAllSkills, 0});
    level.rebuild();
    return level;
}

// A map of 45,000 walls is checked at once: pair by pair, its walls would take seconds.
void testBigMap(const std::filesystem::path &) {
    Kit k;
    const Level level = gridMap(k, 150, 64);
    CHECK(level.walls.size() > 40000);
    const auto start = std::chrono::steady_clock::now();
    const auto problems = k.check(level);
    const auto took = std::chrono::steady_clock::now() - start;
    CHECK(problems.empty());
    CHECK(took < std::chrono::seconds(1));
}

} // namespace

static const reluva::test::Suite kSuite("strata.unit.checks",
                                        {
                                            {"shapes", [](const std::filesystem::path &tmp) { testShapes(tmp); }},
                                            {"sides", [](const std::filesystem::path &tmp) { testSides(tmp); }},
                                            {"heights", [](const std::filesystem::path &tmp) { testHeights(tmp); }},
                                            {"big map", [](const std::filesystem::path &tmp) { testBigMap(tmp); }},
                                        });
