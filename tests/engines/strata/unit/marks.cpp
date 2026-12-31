// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The marks shots and blasts leave on the walls: where they go, which part
// of a wall they're on, how many are kept, saved games keeping them, and
// how they're drawn, moving with what they're on.

#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/edit_ops.h"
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

// Rooms along x, each from y 0 to 128, open to the one before it if they touch, the player at (64, 64) facing
// east, invulnerable and carrying every weapon.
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
            s.lower = s.wall;
            s.upper = s.wall;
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
        world->god = true;
        world->giveAll();
    }

    void run(int ticks, const TickInput &in = {}) const {
        for (int i = 0; i < ticks; ++i)
            world->tick(in);
    }

    // Weapon `weapon` up, then one pull of the trigger, and time for what it fired to land.
    void fire(int weapon) const {
        TickInput in;
        in.weapon = weapon;
        run(40, in);
        in.weapon = -1;
        in.fire = true;
        run(1, in);
        run(40);
    }

    int wallAt(float x) const {
        for (size_t i = 0; i < level.walls.size(); ++i) {
            const Wall &w = level.walls[i];
            if (level.start(w).x == x && level.end(w).x == x)
                return int(i);
        }
        return kNone;
    }

    // The view from the player's start, the marks drawn or not.
    Frame draw(bool marks) const {
        Renderer r(palette, textures);
        Frame f;
        f.create(160, 100);
        Camera cam;
        cam.pos = {64, 64};
        cam.z = rules::kViewHeight;
        r.render(world->level(), cam, {}, 0, f, nullptr, {},
                 marks ? std::span<const WallMark>(world->marks()) : std::span<const WallMark>());
        return f;
    }
};

// The rows of column `x` that differ between two frames, first and last, or -1, -1.
std::pair<int, int> changedRows(Frame &a, Frame &b, int x) {
    int first = -1;
    int last = -1;
    for (int y = 0; y < a.h; ++y)
        if (a.row(y)[x] != b.row(y)[x]) {
            first = first < 0 ? y : first;
            last = y;
        }
    return {first, last};
}

// A bullet leaves a hole where it hits a solid wall, at the shot's height; a punch leaves none; the hole is
// drawn darker than the wall around it, and only there.
void testHole(const std::filesystem::path &) {
    Play p({{0, 256, 0, 128}});
    p.start();
    p.fire(kFist);
    CHECK(p.world->marks().empty());
    p.fire(kPistol);
    CHECK(p.world->marks().size() == 1);
    const WallMark &m = p.world->marks().front();
    CHECK(m.wall == p.wallAt(256) && !m.back && m.part == WallMark::kMiddle && m.kind == WallMark::kHole);
    CHECK(std::fabs(m.along - 64) < 12 && std::fabs(m.height - (rules::kViewHeight - 6)) < 4);
    CHECK(m.radius == rules::kHoleRadius);

    Frame with = p.draw(true);
    Frame without = p.draw(false);
    int columns = 0;
    for (int x = 0; x < with.w; ++x) {
        const auto [first, last] = changedRows(with, without, x);
        if (first < 0)
            continue;
        ++columns;
        CHECK(x > 60 && x < 100 && first > 40 && last < 70 && last - first < 6);
        for (int y = first; y <= last; ++y)
            CHECK(p.palette.colors()[with.row(y)[x]].r <= p.palette.colors()[without.row(y)[x]].r);
    }
    CHECK(columns > 0 && columns < 6);
}

// A shot at a step up leaves its hole on the step's lower part, and it rises with the step's floor; one at a
// lower ceiling ahead, on its upper part, held to its bottom edge.
void testParts(const std::filesystem::path &) {
    Play p({{0, 256, 0, 128}, {256, 512, 48, 128}});
    p.start();
    p.fire(kPistol);
    CHECK(p.world->marks().size() == 1);
    const WallMark m = p.world->marks().front();
    CHECK(m.wall == p.wallAt(256) && m.part == WallMark::kLower);
    CHECK(std::fabs(m.height - (rules::kViewHeight - 6 - 48)) < 4);
    CHECK(m.back == (p.level.walls[size_t(m.wall)].back == 0));

    Frame without = p.draw(false);
    Frame low = p.draw(true);
    const int x = 80;
    const auto before = changedRows(low, without, x);
    CHECK(before.first >= 0);
    // The step rises 16: its hole with it, up the picture.
    p.world->level().sectors[1].floorZ = 64;
    Frame raisedWithout = p.draw(false);
    Frame raised = p.draw(true);
    const auto after = changedRows(raised, raisedWithout, x);
    CHECK(after.first >= 0 && after.first < before.first && after.second < before.second);

    Play q({{0, 256, 0, 128}, {256, 512, 0, 24}});
    q.start();
    TickInput up;
    up.look = 0.2f;
    q.run(1, up);
    q.fire(kPistol);
    CHECK(q.world->marks().size() == 1 && q.world->marks().front().part == WallMark::kUpper);
    CHECK(q.world->marks().front().height > 0);
}

// A rocket bursting at a wall scorches it, a wide mark, and not a wall beyond it that the blast can't see;
// a shot that doesn't burst leaves a small one.
void testScorch(const std::filesystem::path &) {
    Play p({{0, 256, 0, 128}, {264, 512, 0, 128}});
    p.start();
    p.fire(kLauncher);
    CHECK(p.world->marks().size() == 1);
    const WallMark &m = p.world->marks().front();
    CHECK(m.kind == WallMark::kScorch && m.wall == p.wallAt(256) && m.part == WallMark::kMiddle);
    CHECK(m.radius > 20 && m.radius <= rules::kScorchMost);
    for (const WallMark &k : p.world->marks())
        CHECK(k.wall != p.wallAt(264));

    Frame with = p.draw(true);
    Frame without = p.draw(false);
    const auto [first, last] = changedRows(with, without, 80);
    CHECK(first >= 0 && last - first > 10);

    Play q({{0, 256, 0, 128}});
    q.start();
    q.fire(kPlasmaGun);
    CHECK(q.world->marks().size() == 1 && q.world->marks().front().kind == WallMark::kScorch);
    CHECK(q.world->marks().front().radius < 20);
}

// No more than kMarksMost are kept: the oldest go first.
void testMost(const std::filesystem::path &) {
    Play p({{0, 256, 0, 128}});
    p.start();
    p.fire(kPistol);
    const uint32_t first = p.world->marks().front().seed;
    TickInput in;
    in.weapon = kRifle;
    p.run(40, in);
    in.weapon = -1;
    in.fire = true;
    for (int i = 0; i < 40 && p.world->marks().size() < size_t(rules::kMarksMost); ++i)
        p.run(kTicRate, in);
    p.run(kTicRate, in);
    CHECK(p.world->marks().size() == size_t(rules::kMarksMost));
    for (const WallMark &m : p.world->marks())
        CHECK(m.seed != first);
}

// A save keeps the marks, and one older than them has none; they're not in the checksum, as they change
// nothing in play.
void testSaved(const std::filesystem::path &) {
    Play a({{0, 256, 0, 128}});
    a.start();
    const uint32_t clean = a.world->checksum();
    a.fire(kPistol);
    a.fire(kLauncher);
    CHECK(a.world->marks().size() == 2);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);

    Play b({{0, 256, 0, 128}});
    b.start();
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err() && b.world->marks().size() == 2);
    for (size_t i = 0; i < 2; ++i) {
        const WallMark &x = a.world->marks()[i];
        const WallMark &y = b.world->marks()[i];
        CHECK(x.wall == y.wall && x.part == y.part && x.kind == y.kind && x.along == y.along && x.height == y.height &&
              x.radius == y.radius && x.seed == y.seed && x.back == y.back);
    }
    CHECK(b.world->checksum() == a.world->checksum());
    a.fire(kPistol);
    b.fire(kPistol);
    CHECK(b.world->marks().back().seed == a.world->marks().back().seed);

    // With no marks, the same world's checksum: none of them is in it.
    Play c({{0, 256, 0, 128}});
    c.start();
    CHECK(c.world->checksum() == clean);

    MemoryWriteStream old;
    Serializer oldSave(nullptr, &old);
    oldSave.setVersion(15);
    a.world->sync(oldSave);
    Play d({{0, 256, 0, 128}});
    d.start();
    MemoryReadStream oldIn(old.data());
    Serializer oldLoad(&oldIn, nullptr);
    oldLoad.setVersion(15);
    d.world->sync(oldLoad);
    CHECK(!oldLoad.err() && d.world->marks().empty());
}

// The renderer leaves out a mark on a wall the level hasn't, and draws the rest.
void testStrayMark(const std::filesystem::path &) {
    Play p({{0, 256, 0, 128}});
    p.start();
    Renderer r(p.palette, p.textures);
    Frame f;
    f.create(160, 100);
    Frame g;
    g.create(160, 100);
    Camera cam;
    cam.pos = {64, 64};
    std::vector<WallMark> marks(2);
    marks[0].wall = 999;
    marks[1].wall = p.wallAt(256);
    marks[1].along = 64;
    marks[1].height = 41;
    marks[1].radius = 30;
    marks[1].kind = WallMark::kScorch;
    r.render(p.level, cam, {}, 0, f, nullptr, {}, marks);
    r.render(p.level, cam, {}, 0, g);
    CHECK(f.px != g.px);
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.marks", {
                                    {"hole", [](const std::filesystem::path &tmp) { testHole(tmp); }},
                                    {"parts", [](const std::filesystem::path &tmp) { testParts(tmp); }},
                                    {"scorch", [](const std::filesystem::path &tmp) { testScorch(tmp); }},
                                    {"most", [](const std::filesystem::path &tmp) { testMost(tmp); }},
                                    {"saved", [](const std::filesystem::path &tmp) { testSaved(tmp); }},
                                    {"stray mark", [](const std::filesystem::path &tmp) { testStrayMark(tmp); }},
                                });
