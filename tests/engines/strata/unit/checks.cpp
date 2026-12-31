// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's checks of a map's shapes, heights and names, and of its
// project: each found on a map or project made to have it, and none on
// one without, nor on a map too big to check pair by pair.

#include "common/text.h"
#include "engines/strata/app/content.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/sprites.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/world/specials.h"

#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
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
        level.walls[0].special = *specialNamed("exit");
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

    std::vector<Problem> check(const Level &level, const ProjectFacts *project = nullptr) const {
        return checkMap(level, textures, things, project);
    }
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

// Openings too low for the player even crouching, and steps too high where nothing else leads up (crouching
// under, a ladder or water), are warnings; doors, lifts and windows are meant.
void testHeights(const std::filesystem::path &) {
    Kit k;
    std::string error;
    const auto low = [](const std::vector<Problem> &p) {
        return count(p, "high, too low for the player to get through even crouching (32)", S::kWarning);
    };
    const auto high = [](const std::vector<Problem> &p) {
        return count(p, "higher than the player can step (24), and nothing else leads up to it", S::kWarning);
    };

    // A room beside the first, its ceiling 48 up: crawled into, crouching.
    Level crawl = k.room();
    CHECK(edit::drawRectangle(crawl, {256, 64}, {320, 192}, k.style(0, 48), error) != kNone);
    crawl.rebuild();
    CHECK(k.check(crawl).empty());

    // 24 up, it's too low even so.
    Level vent = k.room();
    CHECK(edit::drawRectangle(vent, {256, 64}, {320, 192}, k.style(0, 24), error) != kNone);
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
    CHECK(edit::drawRectangle(window, {256, 64}, {272, 192}, k.style(48, 72), error) != kNone);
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

    // A ladder up its side, from the room.
    Level ladder = ledge;
    for (Wall &w : ladder.walls)
        if (w.twoSided() && w.front != w.back)
            w.flags |= wallflag::kLadder;
    CHECK(high(k.check(ladder)) == 0);

    // Water beside it, up to 16 below its top: swum up, and climbed out of.
    Level pool = ledge;
    const int water = edit::drawRectangle(pool, {176, 64}, {192, 192}, k.style(), error);
    CHECK(water != kNone);
    pool.rebuild();
    pool.sectors[size_t(water)].flags |= sectorflag::kWater;
    pool.sectors[size_t(water)].waterZ = 16;
    CHECK(high(k.check(pool)) == 0);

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
        teleport.walls[size_t(wi)].special = *specialNamed("teleport");
        teleport.walls[size_t(wi)].tag = 1;
    }
    teleport.things.push_back({"teleport_dest", {216, 128}, 0, thingflag::kAllSkills, 1});
    teleport.rebuild();
    CHECK(high(k.check(teleport)) == 0);

    // A floor with no tag raised as the player walks onto it, up to a ledge beside it: what it moves is the
    // way there. Walked over once from the room, it moves nothing there, so a vent of the room is still said.
    Level raise = k.room();
    const int sill = edit::drawRectangle(raise, {256, 64}, {320, 192}, k.style(), error);
    const int above = edit::drawRectangle(raise, {320, 0}, {512, 256}, k.style(64), error);
    CHECK(sill != kNone && above != kNone);
    CHECK(edit::drawRectangle(raise, {64, -32}, {192, 0}, k.style(0, 24), error) != kNone);
    for (Wall &w : raise.walls)
        if (w.twoSided() && (w.front == sill || w.back == sill) && w.other(sill) == 0)
            w.special = *specialNamed("floor_raise_walk");
    raise.rebuild();
    CHECK(high(k.check(raise)) == 0);
    CHECK(low(k.check(raise)) == 1);
    {
        Level play = raise;
        World world(play, k.things, k.textures, kStandard, Inventory(), 1);
        TickInput forward;
        forward.forward = 1;
        for (int t = 0; t < 400; ++t)
            world.tick(forward);
        CHECK(world.level().sectorAt(world.player().pos) == above);
    }

    // A door made before the room beyond it was drawn has its special on the first room's side only: it
    // opens from there onto the room beyond.
    Level early = k.room();
    const int shut = edit::drawRectangle(early, {256, 64}, {272, 192}, k.style(), error);
    edit::makeDoor(early, shut, k.textures);
    const int beyond = edit::drawRectangle(early, {272, 0}, {528, 256}, k.style(), error);
    CHECK(beyond != kNone);
    early.rebuild();
    CHECK(k.check(early).empty());
    {
        Level play = early;
        World world(play, k.things, k.textures, kStandard, Inventory(), 1);
        TickInput in;
        in.forward = 1;
        for (int t = 0; t < 400; ++t) {
            in.use = t == 30;
            world.tick(in);
        }
        CHECK(world.level().sectorAt(world.player().pos) == beyond);
    }

    // A lift with no tag up to a ledge, used from either side as often as the player likes, and the way up in
    // play: it moves only itself, as no floor beside the room or the ledge is lower than theirs, so a vent of
    // each, and a second ledge off the room with nothing up to it, are still said.
    Level lifting = k.room();
    const int shaft = edit::drawRectangle(lifting, {256, 64}, {320, 192}, k.style(64), error);
    const int top = edit::drawRectangle(lifting, {320, 0}, {512, 256}, k.style(64), error);
    const int shelf = edit::drawRectangle(lifting, {-64, 64}, {0, 192}, k.style(64), error);
    CHECK(shaft != kNone && top != kNone && shelf != kNone);
    CHECK(edit::drawRectangle(lifting, {64, -32}, {192, 0}, k.style(0, 24), error) != kNone);
    CHECK(edit::drawRectangle(lifting, {384, 256}, {448, 288}, k.style(64, 88), error) != kNone);
    for (Wall &w : lifting.walls)
        if (w.twoSided() && (w.front == shaft || w.back == shaft) && w.other(shaft) == 0)
            w.special = *specialNamed("lift");
    lifting.rebuild();
    const auto lifted = k.check(lifting);
    CHECK(lifted.size() == 3);
    CHECK(low(lifted) == 2);
    CHECK(high(lifted) == 1);
    CHECK(count(lifted, ("Sector " + std::to_string(shelf) + " is 64 up").c_str(), S::kWarning) == 1);
    for (Wall &w : lifting.walls)
        if (w.twoSided() && (w.front == shaft || w.back == shaft))
            w.special = *specialNamed("lift");
    const auto both = k.check(lifting);
    CHECK(both.size() == 3);
    CHECK(low(both) == 2);
    CHECK(high(both) == 1);
    CHECK(count(both, ("Sector " + std::to_string(shelf) + " is 64 up").c_str(), S::kWarning) == 1);
    {
        Level play = lifting;
        World world(play, k.things, k.textures, kStandard, Inventory(), 1);
        TickInput in;
        in.forward = 1;
        for (int t = 0; t < 400; ++t) {
            in.use = t == 30;
            world.tick(in);
        }
        CHECK(world.level().sectorAt(world.player().pos) == top);
    }
}

// The player starts at the first player1, and a teleporter goes to the first teleport_dest with its tag, as
// play has them; what things.ini makes from those does nothing, and is said to.
void testPlaces(const std::filesystem::path &tmp) {
    Kit k;
    std::ofstream(tmp / "things.ini") << "[pad]\nbase=teleport_dest\n[start_b]\nbase=player1\n";
    CHECK(k.things.applyOverrides(tmp / "things.ini").empty());
    const auto high = [](const std::vector<Problem> &p) {
        return count(p, "nothing else leads up to it", S::kWarning);
    };
    std::string error;
    Level ledge = k.room();
    CHECK(edit::drawRectangle(ledge, {192, 64}, {240, 192}, k.style(32), error) != kNone);
    const int pad = edit::drawRectangle(ledge, {16, 16}, {48, 48}, k.style(), error);
    CHECK(pad != kNone);
    for (int wi : ledge.sectors[size_t(pad)].walls) {
        ledge.walls[size_t(wi)].special = *specialNamed("teleport");
        ledge.walls[size_t(wi)].tag = 1;
    }
    ledge.rebuild();

    Level made = ledge;
    made.things = {{"start_b", {128, 128}, 0, thingflag::kAllSkills, 0},
                   {"pad", {216, 128}, 0, thingflag::kAllSkills, 1}};
    const auto nothing = k.check(made);
    CHECK(count(nothing, "The map has no player start", S::kError) == 1);
    CHECK(count(nothing, "teleports to tag 1, but no Teleport Destination has it", S::kError) == 4);
    CHECK(count(nothing, "is made from a place, but play goes by the places' own types", S::kWarning) == 2);

    // The other players' starts and a deathmatch's are places of their own; a second of one is told of.
    Level several = ledge;
    several.things = {{"player1", {128, 128}, 0, thingflag::kAllSkills, 0},
                      {"player2", {100, 100}, 0, thingflag::kAllSkills, 0},
                      {"player2", {100, 150}, 0, thingflag::kAllSkills, 0},
                      {"player4", {150, 100}, 0, thingflag::kAllSkills, 0},
                      {"dm_start", {150, 150}, 0, thingflag::kAllSkills, 0}};
    const auto places = k.check(several);
    CHECK(count(places, "is made from a place", S::kWarning) == 0);
    CHECK(count(places, "The map has 2 Player 2 starts: player 2 starts at the first.", S::kWarning) == 1);
    CHECK(count(places, "Player 4 starts", S::kWarning) == 0);

    // The walk starts at the player1 after a start_b on the ledge.
    Level start = ledge;
    start.things.insert(start.things.begin(), {"start_b", {216, 128}, 0, thingflag::kAllSkills, 0});
    start.things.push_back({"teleport_dest", {100, 200}, 0, thingflag::kAllSkills, 1});
    const auto second = k.check(start);
    CHECK(high(second) == 1);
    CHECK(count(second, "player starts", S::kWarning) == 0);

    // The ledge's teleport_dest comes after one in the room.
    Level destination = ledge;
    destination.things.push_back({"teleport_dest", {100, 200}, 0, thingflag::kAllSkills, 1});
    destination.things.push_back({"teleport_dest", {216, 128}, 0, thingflag::kAllSkills, 1});
    const auto twice = k.check(destination);
    CHECK(high(twice) == 1);
    // The second of tag 1 is never gone to; one of another tag, or made from teleport_dest, is no second.
    CHECK(count(twice, "Teleport destination 2 has tag 1, as destination 1 before it has", S::kWarning) == 1);
    CHECK(count(twice, "as destination", S::kWarning) == 1);
    destination.things[2].tag = 2;
    destination.things.push_back({"pad", {100, 210}, 0, thingflag::kAllSkills, 1});
    CHECK(count(k.check(destination), "as destination", S::kWarning) == 0);
}

// A wall with a sector behind it but none in front, which map files refuse: that's all that's said of it, as
// the heights leave it out (had they not, their checked reads of sector -1 would throw).
void testNoFront(const std::filesystem::path &) {
    Kit k;
    Level level = k.room();
    const int v = int(level.vertices.size());
    level.vertices.push_back({64, 64});
    level.vertices.push_back({192, 64});
    Wall w;
    w.v1 = v;
    w.v2 = v + 1;
    w.back = 0;
    level.walls.push_back(w);
    level.rebuild();
    std::vector<Problem> problems;
    try {
        problems = k.check(level);
    } catch (const std::out_of_range &) {
        test::fail("the checks read a sector a wall has none of");
        return;
    }
    CHECK(count(problems, "Wall 4 has no sector in front of it", S::kError) == 1);
    CHECK(count(problems, "isn't closed", S::kError) == 1);
    CHECK(problems.size() == 2);
}

// Names that name nothing are errors: a texture no file provides, the sky, and in a project, the maps an exit
// goes to and the music. A secret exit with nowhere of its own to go, or a secret next map no exit goes to,
// is a warning.
void testNames(const std::filesystem::path &tmp) {
    Kit k;
    std::filesystem::create_directories(tmp / "music");
    std::ofstream(tmp / "music" / "Theme.OGG") << "not read by the checks";
    const ProjectFacts facts{{"map01", "map02"}, {{"Episode", "map01"}}, tmp / "music"};
    Level good = k.room();
    good.info.next = "MAP02"; // found in any case, as play finds it
    good.info.music = "theme.ogg";
    CHECK(k.check(good, &facts).empty());
    good.info.music = "@pulse";
    CHECK(k.check(good, &facts).empty());

    // A texture no file has, on a floor and two walls: said once, where it's first found.
    Level textured = k.room();
    const int mine = k.textures.findOrAdd("NO_SUCH_WALL");
    textured.sectors[0].floorTex = mine;
    textured.walls[1].frontSide.middle = mine;
    textured.walls[2].frontSide.middle = mine;
    const auto missing = k.check(textured);
    CHECK(count(missing, "Texture NO_SUCH_WALL, on sector 0 and 2 more places", S::kError) == 1);
    CHECK(missing.size() == 1);
    // On a solid wall's back, which is never drawn, nor kept in its file, it's no matter.
    Level back = k.room();
    back.walls[1].backSide.middle = mine;
    CHECK(k.check(back).empty());

    Level sky = k.room();
    sky.info.sky = "NO_SUCH_SKY";
    CHECK(count(k.check(sky), "The map's sky, NO_SUCH_SKY, is no texture", S::kError) == 1);
    sky.info.sky = "";
    CHECK(count(k.check(sky), "The map names no sky", S::kError) == 1);
    sky.info.sky = "SKY2";
    CHECK(k.check(sky).empty());

    Level secret = k.room();
    secret.walls[1].special = *specialNamed("exit_secret");
    CHECK(count(k.check(secret), "Wall 1 is a secret exit, but the map has no secret next map", S::kWarning) == 1);
    secret.info.secretNext = "map02";
    CHECK(k.check(secret, &facts).empty());
    Level unreached = k.room();
    unreached.info.secretNext = "map02";
    CHECK(count(k.check(unreached), "secret next map is map02, but the map has no secret exit", S::kWarning) == 1);

    // In the project, what isn't there; out of one, nothing to look in.
    Level lost = secret;
    lost.info.next = "map09";
    lost.info.secretNext = "map08";
    lost.info.music = "missing.ogg";
    const auto inProject = k.check(lost, &facts);
    CHECK(count(inProject, "next map, map09, isn't in maps/, so its exit ends the episode", S::kError) == 1);
    CHECK(count(inProject, "secret next map, map08, isn't in maps/", S::kError) == 1);
    CHECK(count(inProject, "music, missing.ogg, is neither one of Strata's own nor a file in music/", S::kError) == 1);
    CHECK(inProject.size() == 3);
    CHECK(k.check(lost).empty());
    lost.info.music = "@no_such_tune";
    CHECK(count(k.check(lost, &facts), "music, @no_such_tune, is neither", S::kError) == 1);
}

// The project's own: episodes that start at no map, and frames no sprite has.
void testProject(const std::filesystem::path &) {
    Kit k;
    const SpriteSet sprites(k.palette);
    const ProjectFacts facts{{"map01"}, {{"First", "map01"}, {"Second", "map05"}}, {}};
    const auto problems = checkProject(facts, k.things, sprites);
    CHECK(count(problems, "Episode 2, Second, starts at map05, which isn't in maps/.", S::kError) == 1);
    CHECK(problems.size() == 1); // every frame Strata's things and weapons show is one of its sprites

    // Frames gone: each said once, by the first to show it.
    const auto weapon =
        checkFrames(k.things, [](std::string_view f) { return !text::equalsIgnoreCase(f, "pistol_fire"); });
    CHECK(weapon.size() == 1);
    CHECK(count(weapon, "Frame PISTOL_FIRE, shown by the pistol", S::kError) == 1);
    const std::string grunt = k.things[k.things.find("grunt")].label;
    const auto thing = checkFrames(k.things, [](std::string_view f) { return f != "GRUNT_WALK2"; });
    CHECK(thing.size() == 1);
    CHECK(count(thing, ("Frame GRUNT_WALK2, shown by " + grunt).c_str(), S::kError) == 1);
}

// A travel needs an episode with floors, as many as its tag says, and is the map's way out; one for monsters too is
// the player's alone; an episode's floor that isn't a map is the project's error.
void testTravel(const std::filesystem::path &) {
    Kit k;
    Level level = k.room();
    level.walls[0].special = {Trigger::kUseRepeat, Action::kTravel};
    level.walls[0].tag = 3;
    ProjectFacts facts{{"map01", "map02"}, {{"Episode", "map01"}}, {}};
    auto problems = k.check(level, &facts);
    CHECK(count(problems, "travels to a floor, but no episode has floors, so it goes nowhere.", S::kWarning) == 1);
    CHECK(count(problems, "has no exit", S::kWarning) == 0 && problems.size() == 1);
    facts.episodes[0].floors = {"map01", "map02"};
    problems = k.check(level, &facts);
    CHECK(count(problems, "travels to floor 3, but no episode has that many floors.", S::kWarning) == 1);
    CHECK(problems.size() == 1);
    for (const int tag : {0, 1, 2}) {
        level.walls[0].tag = tag;
        CHECK(k.check(level, &facts).empty());
    }
    level.walls[0].special.monsters = true;
    CHECK(count(k.check(level, &facts), "an exit, a travel or a message is only the player's", S::kWarning) == 1);
    // Checked alone, with no project, there's nothing to go by.
    level.walls[0].special.monsters = false;
    level.walls[0].tag = 9;
    CHECK(k.check(level).empty());

    facts.episodes[0].floors.emplace_back("map09");
    const SpriteSet sprites(k.palette);
    const auto project = checkProject(facts, k.things, sprites);
    CHECK(project.size() == 1);
    CHECK(count(project, "Episode 1's floor 3, map09, isn't in maps/, so it can't be travelled to.", S::kError) == 1);
}

// What the editor lists for a map: the map's problems in its project, then the project's, errors first.
void testInProject(const std::filesystem::path &tmp) {
    CHECK(!writeStarterProject(tmp / "game", false));
    Project project;
    CHECK(!Project::load(tmp / "game", project));
    Content content;
    content.load(project);
    Level map;
    CHECK(!loadMap(project.mapFile("map01"), content.textures, map));
    CHECK(checkMapInProject(map, content).empty());
    map.info.next = "map09";
    map.walls[0].frontSide.middle = content.textures.findOrAdd("NO_SUCH_WALL");
    content.project.episodes.push_back({"More", "map07"});
    const auto problems = checkMapInProject(map, content);
    CHECK(count(problems, "next map, map09, isn't in maps/", S::kError) == 1);
    CHECK(count(problems, "Texture NO_SUCH_WALL", S::kError) == 1);
    CHECK(count(problems, "Episode 2, More, starts at map07", S::kError) == 1);
    CHECK(problems.size() == 3);
}

// reluva-tool strata check: the project's problems and each map's, a map that doesn't load among them, and
// what of the content couldn't be used; and none of the demo's.
void testTool(const std::filesystem::path &tmp) {
    CheckReport demo;
    CHECK(!checkAll("demo", demo));
    CHECK(demo.errors == 0);
    const std::vector<std::string> quiet{"map01: no problems", "map02: no problems", "map03: no problems"};
    CHECK(demo.lines == quiet);

    const std::filesystem::path dir = tmp / "game";
    CHECK(!writeStarterProject(dir, false));
    Project project;
    CHECK(!Project::load(dir, project));
    project.episodes.push_back({"More", "map07"});
    CHECK(!project.save());
    Palette palette;
    TextureSet textures(palette);
    Level map;
    CHECK(!loadMap(project.mapFile("map01"), textures, map));
    map.info.next = "map09";
    CHECK(!saveMap(project.mapFile("map01"), map, textures));
    std::ofstream(dir / "maps" / "broken.smap") << "strata-map 1\nvertex 0\n";
    std::ofstream(dir / "textures" / "BAD.png") << "not a picture";

    CheckReport report;
    CHECK(!checkAll(dir.string(), report));
    CHECK(report.lines.size() == 6);
    CHECK(report.errors == 3);
    const auto said = [&](const std::string &start) {
        return std::count_if(report.lines.begin(), report.lines.end(),
                             [&](const std::string &line) { return line.rfind(start, 0) == 0; });
    };
    CHECK(said("warning: ") == 1);
    CHECK(said("error: Episode 2, More, starts at map07, which isn't in maps/.") == 1);
    CHECK(said("broken: error: broken.smap, line 2") == 1);
    CHECK(said("map01: error: The map's next map, map09, isn't in maps/") == 1);
    CHECK(said("map02: no problems") == 1);
    CHECK(said("map03: no problems") == 1);

    CHECK(checkAll((tmp / "nothing").string(), report));
    CHECK(report.lines.empty());
}

// A thing things.ini makes with frames of its own, which sprites/ doesn't have: each frame said once, by the
// thing, and none of the thing it was made from.
void testMadeFrames(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    CHECK(!writeStarterProject(dir, false));
    std::ofstream(dir / "things.ini") << "[guard]\nbase=grunt\nframes=GUARD\nlabel=Guard\n";
    CheckReport report;
    CHECK(!checkAll(dir.string(), report));
    int guard = 0;
    for (const std::string &line : report.lines) {
        CHECK(line.find("Frame GRUNT") == std::string::npos);
        if (line.rfind("error: Frame GUARD_", 0) == 0 && line.find("shown by Guard,") != std::string::npos)
            ++guard;
    }
    Content content;
    Project project;
    CHECK(!Project::load(dir, project));
    content.load(project);
    std::set<std::string> frames;
    const ThingDef &d = content.things[content.things.find("guard")];
    for (int first : {d.spawn, d.see, d.melee, d.missile, d.pain, d.death})
        for (int s = first, n = 0; s >= 0 && n < 64; s = content.things.states()[size_t(s)].next, ++n)
            frames.insert(content.things.states()[size_t(s)].frame);
    CHECK(guard > 0 && size_t(guard) == frames.size());
    CHECK(report.errors == guard);
}

// The frame things.ini gives the editor to show a thing by is checked as the frames of its states are.
void testEditorFrame(const std::filesystem::path &tmp) {
    Kit k;
    const SpriteSet sprites(k.palette);
    std::ofstream(tmp / "things.ini") << "[grunt]\neditor_frame=NOPE_PORTRAIT\n";
    ThingCatalog things;
    CHECK(things.applyOverrides(tmp / "things.ini").empty());
    const std::string grunt = things[things.find("grunt")].label;
    const auto problems = checkFrames(things, [&](std::string_view f) { return sprites.has(f); });
    CHECK(problems.size() == 1);
    CHECK(count(problems, ("Frame NOPE_PORTRAIT, shown by " + grunt).c_str(), S::kError) == 1);
}

// The map panel's totals at a skill: only the things on it, monsters with their health, the health, armour and
// ammunition of the pickups (a weapon's ammunition too), the ammunition doubled where the skill doubles it, and
// decorations, starts and things with no kind counting for nothing.
// A character with no message to say is warned of, as a terminal is; so is a station that gives nothing.
void testCharacters(const std::filesystem::path &tmp) {
    Kit k;
    Level level = k.room();
    level.info.messages = {"Hello."};
    level.things.push_back({"technician", {64, 64}, 0, thingflag::kAllSkills, 1});
    level.things.push_back({"worker", {64, 200}, 0, thingflag::kAllSkills, 2});
    level.things.push_back({"health_station", {200, 200}, 0, thingflag::kAllSkills, 0});
    level.rebuild();
    const auto problems = k.check(level);
    CHECK(count(problems, "Character 2 (Worker (says message by tag)) has tag 2", S::kWarning) == 1);
    CHECK(count(problems, "Character 1", S::kWarning) == 0);
    CHECK(count(problems, "station", S::kWarning) == 0);

    std::ofstream(tmp / "things.ini") << "[odd]\nbase=terminal\nkind=station\n";
    ThingCatalog mine;
    CHECK(mine.applyOverrides(tmp / "things.ini").empty());
    level.things.push_back({"odd", {200, 64}, 0, thingflag::kAllSkills, 0});
    level.rebuild();
    CHECK(count(checkMap(level, k.textures, mine), "is a station that gives neither", S::kWarning) == 1);
}

// A special for monsters too that monsters can't set off: with a key, an exit or a message, or shot.
void testMonsterSpecials(const std::filesystem::path &) {
    Kit k;
    const auto warned = [&](Special sp) {
        Level level = k.room();
        sp.monsters = true;
        for (Wall &w : level.walls)
            if (!w.special) {
                w.special = sp;
                break;
            }
        return count(k.check(level), "is for monsters too, but", S::kWarning);
    };
    CHECK(warned({Trigger::kUseOnce, Action::kLift}) == 0);
    CHECK(warned({Trigger::kUseOnce, Action::kLift, KeyColor::kRed}) == 1);
    CHECK(warned({Trigger::kUseOnce, Action::kMessage}) == 1);
    CHECK(warned({Trigger::kShoot, Action::kFloorLower}) == 1);
}

void testSkillTotals(const std::filesystem::path &) {
    Kit k;
    Level level = k.room();
    const auto add = [&](const char *type, uint32_t skills) { level.things.push_back({type, {64, 64}, 0, skills, 0}); };
    add("grunt", thingflag::kAllSkills);
    add("grunt", thingflag::kHard);
    add("medkit", thingflag::kAllSkills);
    add("stimpack", thingflag::kEasy);
    add("armor_light", thingflag::kMedium);
    add("shells", thingflag::kAllSkills);
    add("scattergun", thingflag::kHard);
    add("no_such_thing", thingflag::kAllSkills);
    const ThingDef &grunt = k.things[k.things.find("grunt")];
    const int scatterAmmo = k.things[k.things.find("scattergun")].amount;
    CHECK(k.things.weapon(kScattergun).ammo == kShells);

    SkillTotals s = skillTotals(level, k.things, kStandard);
    CHECK(s.monsters == 1 && s.monsterHealth == grunt.health);
    CHECK(s.health == 25 && s.armor == 100);
    CHECK(s.ammo[kShells] == 4 && s.ammo[kBullets] == 0);
    s = skillTotals(level, k.things, kTrainee);
    CHECK(s.monsters == 1 && s.health == 35 && s.armor == 0);
    CHECK(s.ammo[kShells] == 8);
    s = skillTotals(level, k.things, kHardened);
    CHECK(s.monsters == 2 && s.monsterHealth == 2 * grunt.health);
    CHECK(s.ammo[kShells] == 4 + scatterAmmo);
    s = skillTotals(level, k.things, kRelentless);
    CHECK(s.ammo[kShells] == 2 * (4 + scatterAmmo));
}

// What the editor shows a tag links: a wall's special to the sectors with its tag, or with tag 0 those either side;
// a teleport to its destinations; a killed wall to its monsters and its sectors; each the other way too, and a wall
// with no special, or a thing with another's tag, to nothing.
void testTagLinks(const std::filesystem::path &) {
    Kit k;
    std::string error;
    Level level;
    const int outer = edit::drawRectangle(level, {0, 0}, {256, 256}, k.style(), error);
    const int inner = edit::drawRectangle(level, {64, 64}, {128, 128}, k.style(32), error);
    level.sectors[size_t(inner)].tag = 5;
    int westWall = kNone;
    int eastWall = kNone;
    int southWall = kNone;
    int innerWall = kNone;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (level.start(w).x == 0 && level.end(w).x == 0)
            westWall = int(i);
        else if (level.start(w).x == 256 && level.end(w).x == 256)
            eastWall = int(i);
        else if (level.start(w).y == 0 && level.end(w).y == 0)
            southWall = int(i);
        else if (w.twoSided() && innerWall == kNone)
            innerWall = int(i);
    }
    CHECK(westWall != kNone && eastWall != kNone && southWall != kNone && innerWall != kNone);
    level.walls[size_t(westWall)].special = *specialNamed("floor_raise_switch");
    level.walls[size_t(westWall)].tag = 5;
    level.walls[size_t(innerWall)].special = *specialNamed("door_open_switch");
    level.walls[size_t(eastWall)].special = *specialNamed("teleport");
    level.walls[size_t(eastWall)].tag = 7;
    level.walls[size_t(southWall)].special = {Trigger::kKilled, Action::kFloorLower};
    level.walls[size_t(southWall)].tag = 5;
    level.things.push_back({"teleport_dest", {200, 200}, 0, thingflag::kAllSkills, 7});
    level.things.push_back({"grunt", {32, 200}, 0, thingflag::kAllSkills, 5});
    level.things.push_back({"grunt", {32, 32}, 0, thingflag::kAllSkills, 7});
    level.rebuild();

    using W = Problem::Where;
    const auto links = [&](W where, int index) { return tagLinks(level, k.things, where, index); };
    const auto sorted = [](std::vector<int> v) {
        std::stable_sort(v.begin(), v.end(), [](int a, int b) { return a < b; });
        return v;
    };
    TagLinks l = links(W::kWall, westWall);
    CHECK(l.sectors == std::vector<int>({inner}) && l.things.empty() && l.walls.empty());
    l = links(W::kWall, innerWall);
    CHECK(sorted(l.sectors) == sorted({outer, inner}));
    l = links(W::kWall, eastWall);
    CHECK(l.sectors.empty() && l.things == std::vector<int>({0}));
    l = links(W::kWall, southWall);
    CHECK(l.sectors == std::vector<int>({inner}) && l.things == std::vector<int>({1}));
    CHECK(sorted(links(W::kSector, inner).walls) == sorted({westWall, innerWall, southWall}));
    CHECK(links(W::kSector, outer).walls == std::vector<int>({innerWall}));
    CHECK(links(W::kThing, 0).walls == std::vector<int>({eastWall}));
    CHECK(links(W::kThing, 1).walls == std::vector<int>({southWall}));
    CHECK(links(W::kThing, 2).walls.empty()); // a monster with the teleport's tag isn't the teleport's
    for (size_t i = 0; i < level.walls.size(); ++i)
        if (!level.walls[i].special)
            CHECK(links(W::kWall, int(i)).sectors.empty() && links(W::kWall, int(i)).things.empty());
    CHECK(links(W::kWall, int(level.walls.size())).sectors.empty());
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
    level.walls[0].special = *specialNamed("exit");
    level.things.push_back({"player1", {size / 2, size / 2}, 0, thingflag::kAllSkills, 0});
    level.rebuild();
    return level;
}

// A carrying floor that doesn't scroll carries nothing, which is warned of; one that scrolls isn't.
void testCarry(const std::filesystem::path &) {
    Kit k;
    Level level = k.room();
    level.sectors[0].flags |= sectorflag::kCarry;
    const char *still = "floor carries things, but doesn't scroll";
    CHECK(count(k.check(level), still, S::kWarning) == 1);
    level.sectors[0].floorScroll = {0, 32};
    CHECK(count(k.check(level), still, S::kWarning) == 0);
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

static const reluva::test::Suite
    kSuite("strata.unit.checks",
           {
               {"shapes", [](const std::filesystem::path &tmp) { testShapes(tmp); }},
               {"sides", [](const std::filesystem::path &tmp) { testSides(tmp); }},
               {"heights", [](const std::filesystem::path &tmp) { testHeights(tmp); }},
               {"names", [](const std::filesystem::path &tmp) { testNames(tmp); }},
               {"travel", [](const std::filesystem::path &tmp) { testTravel(tmp); }},
               {"project", [](const std::filesystem::path &tmp) { testProject(tmp); }},
               {"in the project", [](const std::filesystem::path &tmp) { testInProject(tmp); }},
               {"tool", [](const std::filesystem::path &tmp) { testTool(tmp); }},
               {"made frames", [](const std::filesystem::path &tmp) { testMadeFrames(tmp); }},
               {"editor frame", [](const std::filesystem::path &tmp) { testEditorFrame(tmp); }},
               {"carry", [](const std::filesystem::path &tmp) { testCarry(tmp); }},
               {"big map", [](const std::filesystem::path &tmp) { testBigMap(tmp); }},
               {"no front", [](const std::filesystem::path &tmp) { testNoFront(tmp); }},
               {"places", [](const std::filesystem::path &tmp) { testPlaces(tmp); }},
               {"tag links", [](const std::filesystem::path &tmp) { testTagLinks(tmp); }},
               {"skill totals", [](const std::filesystem::path &tmp) { testSkillTotals(tmp); }},
               {"monster specials", [](const std::filesystem::path &tmp) { testMonsterSpecials(tmp); }},
               {"characters", [](const std::filesystem::path &tmp) { testCharacters(tmp); }},
           });
