// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How the player gets about besides walking: crouching under what's too
// low to stand in, climbing ladders, and swimming, with the breath held
// under water; the water's surface as it's drawn, the map file's keys and
// the editor's checks of them.

#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"
#include "engines/strata/render/renderer.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

struct Room {
    float x0;
    float x1;
    float floorZ;
    float ceilZ;
};

// Rooms side by side from x 0, each 128 deep and open to the next, the player in the first at (64, 64) facing
// east.
struct Play {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
    Level level;
    std::unique_ptr<World> world;

    explicit Play(std::initializer_list<Room> rooms) {
        std::string error;
        for (const Room &r : rooms) {
            edit::SectorStyle s;
            s.sector.floorZ = r.floorZ;
            s.sector.ceilZ = r.ceilZ;
            s.sector.floorTex = textures.find("FLOOR_TILE");
            s.sector.ceilTex = textures.find("CEIL_TILE");
            s.wall = textures.find("TECH");
            CHECK(edit::drawRectangle(level, {r.x0, 0}, {r.x1, 128}, s, error) != kNone);
        }
        Thing start;
        start.type = "player1";
        start.pos = {64, 64};
        level.things = {start};
        level.rebuild();
    }

    void start() {
        world = std::make_unique<World>(level, things, textures, kStandard, Inventory(), 7);
        world->deafMonsters = true;
    }

    // The wall between the rooms that meet at `x`.
    Wall &wallAt(float x) {
        for (Wall &w : level.walls)
            if (w.twoSided() && level.start(w).x == x && level.end(w).x == x)
                return w;
        test::fail("no wall at x " + std::to_string(x));
        return level.walls.front();
    }

    Sector &sectorAt(float x) { return level.sectors[size_t(level.sectorAt({x, 64}))]; }

    void run(int ticks, const TickInput &in = {}) const {
        for (int i = 0; i < ticks; ++i)
            world->tick(in);
    }

    const Actor &me() const { return world->player(); }
    const PlayerState &state() const { return world->playerState(); }
    void put(float x, float angle) const { world->placePlayer({x, 64}, angle); }
};

TickInput walking(float forward = 1) {
    TickInput in;
    in.forward = forward;
    return in;
}

// Under an opening 40 high, only crouching; there, crouching still with the key let go, the eye low; out from
// under it, standing again. Crouched, the player goes at half the speed, and doesn't jump.
void testCrouch(const std::filesystem::path &) {
    Play p({{0, 256, 0, 128}, {256, 384, 0, 40}, {384, 640, 0, 128}});
    p.start();
    p.run(3 * kTicRate, walking());
    CHECK(p.me().pos.x < 256);
    CHECK(!(p.me().flags & actorflag::kCrouched) && p.state().viewHeight == rules::kViewHeight);

    TickInput crawl = walking();
    crawl.crouch = true;
    for (int i = 0; i < 6 * kTicRate && p.me().pos.x < 320; ++i)
        p.world->tick(crawl);
    CHECK(p.me().pos.x >= 320 && p.me().pos.x < 384);
    // Let go under it: still crouched, as there's no room to stand.
    p.run(kTicRate);
    CHECK((p.me().flags & actorflag::kCrouched) && std::fabs(p.state().viewHeight - rules::kCrouchViewHeight) < 0.1f);
    CHECK(p.world->viewZ() < 40);
    for (int i = 0; i < 6 * kTicRate && p.me().pos.x < 450; ++i)
        p.world->tick(crawl);
    p.run(kTicRate);
    CHECK(p.me().pos.x >= 450 && !(p.me().flags & actorflag::kCrouched));
    CHECK(std::fabs(p.state().viewHeight - rules::kViewHeight) < 0.1f);

    // Half as far in a second, from a stand.
    const auto distance = [&](bool crouch) {
        p.put(400, 0);
        p.run(30);
        TickInput in = walking();
        in.crouch = crouch;
        p.run(kTicRate, in);
        const float d = p.me().pos.x - 400;
        p.run(30);
        return d;
    };
    const float standing = distance(false);
    const float crouching = distance(true);
    CHECK(crouching > standing * 0.4f && crouching < standing * 0.6f);

    TickInput hop;
    hop.crouch = true;
    hop.jump = true;
    p.put(500, 0);
    p.run(20, hop);
    CHECK(p.me().z == 0);
    hop.crouch = false;
    p.run(10);
    p.run(5, hop);
    CHECK(p.me().z > 0);
}

// A ladder up to a ledge 96 above: pushing forward climbs, onto the ledge; let go, the player hangs there;
// looking down, forward climbs down; a jump lets go, pushed back off it. Without its flag, or facing away from
// it, there's no climbing.
void testLadder(const std::filesystem::path &) {
    Play p({{0, 256, 0, 256}, {256, 512, 96, 256}});
    p.wallAt(256).flags |= wallflag::kLadder;
    p.start();
    p.put(200, 0);
    for (int i = 0; i < 2 * kTicRate && p.me().pos.x < 280; ++i)
        p.world->tick(walking());
    CHECK(p.me().pos.x >= 280 && p.me().z == 96);

    // Half way up: hanging, then down as the view looks down, and down by pushing back. At 236, the player's
    // edge is 4 from it: in reach, and over the room's floor.
    p.put(236, 0);
    p.run(30);
    p.run(15, walking());
    const float halfway = p.me().z;
    CHECK(halfway > 10 && halfway < 90);
    p.run(30);
    CHECK(p.me().z == halfway && p.state().climbing);
    TickInput down = walking();
    down.look = -0.3f;
    p.run(1, down);
    p.run(10, walking());
    CHECK(p.me().z < halfway);
    TickInput level;
    level.centre = true;
    p.run(1, level);
    p.run(10, walking(-1));
    CHECK(p.me().z < halfway - 20 || p.me().z == 0);

    // A jump: off it, falling, and away from it.
    p.put(236, 0);
    p.run(30);
    p.run(15, walking());
    const float x = p.me().pos.x;
    TickInput jump;
    jump.jump = true;
    p.run(1, jump);
    p.run(kTicRate);
    CHECK(p.me().z == 0 && p.me().pos.x < x - 4);

    // Facing away, pushing back: no climbing.
    p.put(236, kPi);
    p.run(30);
    p.run(kTicRate, walking(-1));
    CHECK(p.me().z == 0);

    Play plain({{0, 256, 0, 256}, {256, 512, 96, 256}});
    plain.start();
    plain.put(200, 0);
    plain.run(2 * kTicRate, walking());
    CHECK(plain.me().pos.x < 256 && plain.me().z == 0);
}

// Into deep water from the side: swimming, down with Crouch and up with Jump, up or down as the view looks,
// sinking slowly doing nothing; the breath held with the eye under, and drowning when it's gone, back above;
// out onto the side with a jump.
void testSwim(const std::filesystem::path &) {
    Play p({{0, 256, 0, 256}, {256, 768, -192, 256}});
    Sector &pool = p.sectorAt(400);
    pool.flags |= sectorflag::kWater;
    pool.waterZ = 0;
    pool.waterTex = p.textures.find("WATER");
    p.start();
    p.put(200, 0);
    p.run(30);
    p.run(kTicRate, walking());
    p.run(kTicRate);
    CHECK(p.me().pos.x > 256 && p.state().swimming && p.me().z < -28 && p.me().z > -150);

    TickInput dive;
    dive.crouch = true;
    p.run(4 * kTicRate, dive);
    CHECK(p.me().z == -192 && !(p.me().flags & actorflag::kCrouched));
    CHECK(p.state().air < rules::kAirTics - 3 * kTicRate);

    TickInput rise;
    rise.jump = true;
    p.run(30, rise);
    p.run(20);
    const float middle = p.me().z;
    CHECK(middle > -150 && middle < -40);
    // Doing nothing, slowly down.
    p.run(kTicRate);
    CHECK(p.me().z < middle && p.me().z > middle - 20);

    // Along the view: looking up, forward rises; looking down, it sinks.
    const auto along = [&](float pitch) {
        p.put(400, 0);
        p.run(30, rise);
        p.run(20);
        TickInput look;
        look.centre = true;
        p.run(1, look);
        look.centre = false;
        look.look = pitch;
        p.run(1, look);
        const float from = p.me().z;
        p.run(30, walking());
        return p.me().z - from;
    };
    CHECK(along(0.45f) > 10);
    CHECK(along(-0.45f) < -10);

    // Out of breath at the bottom: hurt each second; back up, it comes back.
    p.put(400, 0);
    for (int i = 0; i < rules::kAirTics + kTicRate && p.state().air > 0; ++i)
        p.world->tick(dive);
    p.run(3 * kTicRate, dive);
    CHECK(p.me().health >= 100 - 4 * rules::kDrownDamage && p.me().health <= 100 - 2 * rules::kDrownDamage);
    CHECK(p.state().air == 0 && p.me().health < 100 && p.me().health > 0);
    for (int i = 0; i < 6 * kTicRate && p.me().z < -40; ++i)
        p.world->tick(rise);
    p.run(kTicRate, rise);
    CHECK(p.state().air > 0);

    // To the side and out: at the surface, a jump climbs onto the floor beside it.
    TickInput level;
    level.centre = true;
    p.run(1, level);
    p.put(290, kPi);
    for (int i = 0; i < 4 * kTicRate && p.me().z < -30; ++i)
        p.world->tick(rise);
    TickInput out = walking();
    out.jump = true;
    p.run(kTicRate, walking());
    CHECK(p.me().pos.x < 274);
    for (int i = 0; i < 3 * kTicRate && p.me().pos.x > 250; ++i)
        p.world->tick(out);
    p.run(kTicRate);
    CHECK(p.me().pos.x < 256 && p.me().z == 0 && !p.state().swimming);
}

// A save under water, half out of breath, crouched or climbing, goes on as the game saved.
void testSaveGoesOn(const std::filesystem::path &) {
    const auto make = [](Play &p) {
        Sector &pool = p.sectorAt(400);
        pool.flags |= sectorflag::kWater;
        pool.waterZ = 0;
        p.start();
        p.put(400, 0);
    };
    Play a({{0, 256, 0, 256}, {256, 768, -192, 256}});
    make(a);
    TickInput dive;
    dive.crouch = true;
    a.run(5 * kTicRate, dive);
    CHECK(a.state().air < rules::kAirTics);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    Play b({{0, 256, 0, 256}, {256, 768, -192, 256}});
    make(b);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err() && b.world->checksum() == a.world->checksum() && b.state().air == a.state().air);
    TickInput rise;
    rise.jump = true;
    a.run(3 * kTicRate, rise);
    b.run(3 * kTicRate, rise);
    CHECK(b.world->checksum() == a.world->checksum());

    // Crouched under a low ceiling: kept crouched.
    Play c({{0, 256, 0, 40}});
    c.start();
    TickInput crouch;
    crouch.crouch = true;
    c.run(10, crouch);
    MemoryWriteStream cOut;
    Serializer cSave(nullptr, &cOut);
    c.world->sync(cSave);
    Play d({{0, 256, 0, 40}});
    d.start();
    MemoryReadStream cIn(cOut.data());
    Serializer cLoad(&cIn, nullptr);
    d.world->sync(cLoad);
    CHECK(!cLoad.err() && (d.me().flags & actorflag::kCrouched));
}

// Seen from above, the surface is drawn as the floor, nearer than the floor under it; from below, as the
// ceiling, nearer than the ceiling over it.
void testSurfaceDrawn(const std::filesystem::path &) {
    Play p({{0, 256, 0, 256}, {256, 768, -192, 256}});
    const int pool = p.level.sectorAt({400, 64});
    Renderer r(p.palette, p.textures);
    r.picking = true;
    Frame f;
    f.create(160, 100);
    const auto look = [&](float z, float pitch, int y) {
        Camera cam;
        cam.pos = {300, 64};
        cam.z = z;
        cam.pitch = pitch;
        r.render(p.level, cam, {}, 0, f);
        return r.pick(80, y);
    };
    const Pick dryDown = look(41, -0.4f, 95);
    const Pick dryUp = look(-100, 0.4f, 5);
    Sector &s = p.level.sectors[size_t(pool)];
    s.flags |= sectorflag::kWater;
    s.waterZ = 0;
    s.waterTex = p.textures.find("WATER");
    const Pick wetDown = look(41, -0.4f, 95);
    const Pick wetUp = look(-100, 0.4f, 5);
    CHECK(dryDown.kind == Pick::kFloor && wetDown.kind == Pick::kFloor && wetDown.index == pool);
    CHECK(wetDown.depth < dryDown.depth * 0.5f);
    CHECK(dryUp.kind == Pick::kCeiling && wetUp.kind == Pick::kCeiling && wetUp.index == pool);
    CHECK(wetUp.depth < dryUp.depth * 0.5f);
}

// A sector's water and a wall's ladder are kept in the map file; the checks find a ladder with nothing to
// climb, water under its floor, and a surface above the floor beside it with no lower texture.
void testFileAndChecks(const std::filesystem::path &tmp) {
    Play p({{0, 256, 0, 256}, {256, 512, 96, 256}, {512, 768, 96, 256}});
    p.wallAt(256).flags |= wallflag::kLadder;
    Sector &pool = p.sectorAt(600);
    pool.flags |= sectorflag::kWater;
    pool.waterZ = 160;
    pool.waterTex = p.textures.find("SLIME");
    const auto file = tmp / "wet.smap";
    CHECK(!saveMap(file, p.level, p.textures));
    Level back;
    CHECK(!loadMap(file, p.textures, back));
    const Sector &read = back.sectors[size_t(back.sectorAt({600, 64}))];
    CHECK((read.flags & sectorflag::kWater) && read.waterZ == 160 && read.waterTex == p.textures.find("SLIME"));
    int ladders = 0;
    for (const Wall &w : back.walls)
        ladders += (w.flags & wallflag::kLadder) != 0;
    CHECK(ladders == 1);

    const auto count = [&](const Level &l, const char *text) {
        const std::vector<Problem> problems = checkMap(l, p.textures, p.things);
        return int(std::count_if(problems.begin(), problems.end(),
                                 [&](const Problem &x) { return x.text.find(text) != std::string::npos; }));
    };
    CHECK(count(p.level, "nothing to climb") == 0);
    CHECK(count(p.level, "step up to the water's surface with no lower texture") == 1);
    Level flat = p.level;
    flat.walls[size_t(&p.wallAt(512) - p.level.walls.data())].flags |= wallflag::kLadder;
    CHECK(count(flat, "is a ladder, but the floors either side of it are level: there's nothing to climb") == 1);
    Level dry = p.level;
    dry.sectors[size_t(dry.sectorAt({600, 64}))].waterZ = 96;
    CHECK(count(dry, "'s water is at its floor or under it") == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.moves",
           {
               {"crouch", [](const std::filesystem::path &tmp) { testCrouch(tmp); }},
               {"ladder", [](const std::filesystem::path &tmp) { testLadder(tmp); }},
               {"swim", [](const std::filesystem::path &tmp) { testSwim(tmp); }},
               {"save goes on", [](const std::filesystem::path &tmp) { testSaveGoesOn(tmp); }},
               {"surface drawn", [](const std::filesystem::path &tmp) { testSurfaceDrawn(tmp); }},
               {"file and checks", [](const std::filesystem::path &tmp) { testFileAndChecks(tmp); }},
           });
