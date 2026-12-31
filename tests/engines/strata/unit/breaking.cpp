// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What breaks: scenery shot apart into pieces that are walked over, and
// openings filled with glass or a cracked wall that stop the player and
// shots until enough damage breaks them; the map file's keys, the checks,
// saves, and how a breaking wall's texture fills its opening.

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
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

struct Room {
    float x0;
    float x1;
};

// Rooms along x, from y 0 to 128, 0 to 128 high, open to the one before where they touch; the player at
// (64, 64) facing east, invulnerable, with every weapon.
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
            s.sector.floorTex = textures.find("FLOOR_TILE");
            s.sector.ceilTex = textures.find("CEIL_TILE");
            s.wall = textures.find("TECH");
            CHECK(edit::drawRectangle(level, {r.x0, 0}, {r.x1, 128}, s, error) != kNone);
        }
        Thing start;
        start.type = "player1";
        start.pos = {64, 64};
        level.things = {start};
    }

    void add(const char *type, float x, float y = 64) {
        Thing t;
        t.type = type;
        t.pos = {x, y};
        level.things.push_back(t);
    }

    // The opening at x 256 made to break after `strength`, its middles `middle`, into `broken`.
    Wall &breaking(int strength, const char *middle, const char *broken, bool seeThrough) {
        for (Wall &w : level.walls)
            if (w.twoSided() && level.start(w).x == 256 && level.end(w).x == 256) {
                w.strength = strength;
                w.frontSide.middle = textures.find(middle);
                w.backSide.middle = w.frontSide.middle;
                w.brokenTex = broken ? textures.find(broken) : kNone;
                if (seeThrough)
                    w.flags |= wallflag::kTranslucent;
                return w;
            }
        test::fail("no opening at x 256");
        return level.walls.front();
    }

    void start() {
        level.rebuild();
        world = std::make_unique<World>(level, things, textures, kStandard, Inventory(), 7);
        world->deafMonsters = true;
        world->god = true;
        world->giveAll();
    }

    void run(int ticks, const TickInput &in = {}) const {
        for (int i = 0; i < ticks; ++i)
            world->tick(in);
    }

    void fire(int weapon, int shots = 1) const {
        TickInput in;
        in.weapon = weapon;
        run(40, in);
        in.weapon = -1;
        for (int i = 0; i < shots; ++i) {
            in.fire = true;
            run(1, in);
            in.fire = false;
            run(40, in);
        }
    }

    const Wall &opening() const {
        for (const Wall &w : world->level().walls)
            if (w.strength > 0)
                return w;
        return world->level().walls.front();
    }

    const Actor *thing(const char *type) const {
        for (const Actor &a : world->actors())
            if (!(a.flags & actorflag::kRemoved) && things[a.def].name == type)
                return &a;
        return nullptr;
    }

    bool heard(Sound s) const {
        const auto sounds = world->takeSounds();
        return std::any_of(sounds.begin(), sounds.end(), [s](const SoundEvent &e) { return e.sound == s; });
    }
};

// A crate stops the player, takes shots until its health is gone, and breaks into pieces with a sound; the
// pieces are walked over. The lamp and the plant break too; the column doesn't.
void testScenery(const std::filesystem::path &) {
    Play p({{0, 512}});
    p.add("crate", 160);
    p.start();
    TickInput walk;
    walk.forward = 1;
    p.run(kTicRate, walk);
    CHECK(p.world->player().pos.x < 160 - 16);
    p.world->placePlayer({64, 64}, 0);
    p.world->takeSounds();
    p.fire(kScattergun, 4);
    const Actor *crate = p.thing("crate");
    CHECK(crate && (crate->flags & actorflag::kCorpse));
    CHECK(p.world->catalog().states()[size_t(crate->state)].frame == "CRATE_BROKEN");
    p.run(1);
    p.world->placePlayer({64, 64}, 0);
    p.run(2 * kTicRate, walk);
    CHECK(p.world->player().pos.x > 200);

    for (const char *type : {"lamp", "plant", "crate"}) {
        const ThingDef &d = p.things[p.things.find(type)];
        CHECK((d.flags & defflag::kShootable) && d.health > 0 && d.death >= 0 && d.deathSound == Sound::kBreak);
    }
    CHECK(!(p.things[p.things.find("column")].flags & defflag::kShootable));
}

// Glass in an opening: the player can't walk through, shots stop at it and break it, with a sound, into its
// broken texture; then the player goes through. A monster beyond sees through it, as it's see-through.
void testGlass(const std::filesystem::path &) {
    Play p({{0, 256}, {256, 512}});
    p.breaking(20, "GLASS", "GLASS_BROKEN", true);
    p.add("grunt", 400);
    p.start();
    const int health = p.thing("grunt")->health;
    TickInput walk;
    walk.forward = 1;
    p.run(2 * kTicRate, walk);
    CHECK(p.world->player().pos.x < 256);
    p.world->placePlayer({64, 64}, 0);
    p.run(10);
    p.world->takeSounds();
    p.fire(kPistol);
    CHECK(p.opening().health > 0 && p.opening().health < 20);
    CHECK(p.thing("grunt")->health == health);
    p.fire(kPistol, 4);
    CHECK(p.opening().health == 0 && p.heard(Sound::kBreak));
    CHECK(p.opening().frontSide.middle == p.textures.find("GLASS_BROKEN"));
    CHECK(p.opening().backSide.middle == p.textures.find("GLASS_BROKEN"));
    p.world->placePlayer({64, 64}, 0);
    p.run(3 * kTicRate, walk);
    CHECK(p.world->player().pos.x > 256);
}

// A cracked wall, not see-through, hides what's beyond it until it breaks; a rocket's blast breaks it, into
// nothing; a monster's walk is stopped by it too.
void testCracked(const std::filesystem::path &) {
    Play p({{0, 256}, {256, 512}});
    p.breaking(60, "CRACKED", nullptr, false);
    p.add("grunt", 400);
    p.start();
    p.fire(kLauncher);
    CHECK(p.opening().health == 0);
    CHECK(p.opening().frontSide.middle == kNone && p.opening().backSide.middle == kNone);

    Play q({{0, 256}, {256, 512}});
    q.breaking(10000, "CRACKED", nullptr, false);
    q.add("grunt", 300);
    q.start();
    q.world->deafMonsters = false;
    q.fire(kPistol);
    q.run(5 * kTicRate);
    CHECK(q.thing("grunt")->pos.x > 256);
}

// What's left of a wall's strength is saved, and in the checksum; a save from before it has the map's.
void testSaved(const std::filesystem::path &) {
    Play a({{0, 256}, {256, 512}});
    a.breaking(100, "CRACKED", nullptr, false);
    a.start();
    a.fire(kPistol);
    const int left = a.opening().health;
    CHECK(left > 0 && left < 100);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    Play b({{0, 256}, {256, 512}});
    b.breaking(100, "CRACKED", nullptr, false);
    b.start();
    // The damage taken alone changes the checksum.
    for (Wall &w : b.world->level().walls)
        if (w.strength > 0) {
            const uint32_t untouched = b.world->checksum();
            w.health -= 1;
            CHECK(b.world->checksum() != untouched);
            w.health += 1;
        }
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err() && b.opening().health == left && b.world->checksum() == a.world->checksum());

    MemoryWriteStream old;
    Serializer oldSave(nullptr, &old);
    oldSave.setVersion(16);
    a.world->sync(oldSave);
    Play c({{0, 256}, {256, 512}});
    c.breaking(100, "CRACKED", nullptr, false);
    c.start();
    MemoryReadStream oldIn(old.data());
    Serializer oldLoad(&oldIn, nullptr);
    oldLoad.setVersion(16);
    c.world->sync(oldLoad);
    CHECK(!oldLoad.err() && c.opening().health == 100);
}

// The map file keeps a wall's strength and broken texture, refuses a strength out of range; the checks warn of
// a solid wall set to break and of an opening that breaks with no middle texture.
void testFileAndChecks(const std::filesystem::path &tmp) {
    Play p({{0, 256}, {256, 512}});
    p.breaking(45, "GLASS", "GLASS_BROKEN", true);
    p.level.rebuild();
    const auto file = tmp / "glass.smap";
    CHECK(!saveMap(file, p.level, p.textures));
    Level back;
    CHECK(!loadMap(file, p.textures, back));
    int found = 0;
    for (const Wall &w : back.walls)
        if (w.strength == 45 && w.brokenTex == p.textures.find("GLASS_BROKEN"))
            ++found;
    CHECK(found == 1);
    for (const char *bad : {"break=0", "break=10001", "break=x"}) {
        const std::string text = "strata-map 1\nvertex 0 0\nvertex 64 0\nvertex 0 64\n"
                                 "sector floor=0 ceiling=64 floortex=FLOOR_TILE ceiltex=CEIL_TILE light=192\n"
                                 "wall 0 1 front=0 fm=TECH " +
                                 std::string(bad) + "\nwall 1 2 front=0 fm=TECH\nwall 2 0 front=0 fm=TECH\n";
        Level l;
        CHECK(parseMap(text, p.textures, l));
    }

    const auto count = [&](const Level &l, const char *text) {
        const std::vector<Problem> problems = checkMap(l, p.textures, p.things);
        return int(std::count_if(problems.begin(), problems.end(),
                                 [&](const Problem &x) { return x.text.find(text) != std::string::npos; }));
    };
    CHECK(count(p.level, "break") == 0);
    Level solid = p.level;
    for (Wall &w : solid.walls)
        if (!w.twoSided()) {
            w.strength = 10;
            break;
        }
    CHECK(count(solid, "is set to break, but it's solid") == 1);
    Level bare = p.level;
    for (Wall &w : bare.walls)
        if (w.strength > 0)
            w.frontSide.middle = w.backSide.middle = kNone;
    CHECK(count(bare, "breaks, but it has no middle texture") == 1);
}

// A breaking wall's texture fills its opening, repeated up it, where a grate's is drawn once.
void testFills(const std::filesystem::path &) {
    Play p({{0, 256}, {256, 512}});
    p.breaking(50, "CRACKED", nullptr, false);
    p.level.rebuild();
    Renderer r(p.palette, p.textures);
    r.picking = true;
    Frame f;
    f.create(160, 100);
    Camera cam;
    cam.pos = {100, 64};
    cam.z = 100;
    r.render(p.level, cam, {}, 0, f);
    // Low down the opening, more than a texture's height under its top.
    const Pick low = r.pick(80, 90);
    CHECK(low.kind == Pick::kMiddle);
    for (Wall &w : p.level.walls)
        w.strength = 0;
    r.render(p.level, cam, {}, 0, f);
    CHECK(r.pick(80, 90).kind != Pick::kMiddle);
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.breaking",
           {
               {"scenery", [](const std::filesystem::path &tmp) { testScenery(tmp); }},
               {"glass", [](const std::filesystem::path &tmp) { testGlass(tmp); }},
               {"cracked", [](const std::filesystem::path &tmp) { testCracked(tmp); }},
               {"saved", [](const std::filesystem::path &tmp) { testSaved(tmp); }},
               {"file and checks", [](const std::filesystem::path &tmp) { testFileAndChecks(tmp); }},
               {"fills", [](const std::filesystem::path &tmp) { testFills(tmp); }},
           });
