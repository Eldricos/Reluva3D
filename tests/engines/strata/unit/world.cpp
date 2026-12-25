// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's game rules, played on the demo's maps: doors, keys, lifts,
// switches, teleporters, secrets, pickups, fighting, damaging floors,
// and a saved game going on as the game it was saved from.

#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <cmath>
#include <memory>

using namespace reluva;
using namespace reluva::strata;

namespace {

constexpr float kEast = 0;
constexpr float kNorth = kPi / 2;
constexpr float kWest = kPi;
constexpr float kSouth = -kPi / 2;

// One of the demo's maps in play, with the player put somewhere.
struct Play {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
    Level level;
    std::unique_ptr<World> world;

    explicit Play(const char *map, int skill = kStandard) {
        for (auto &[name, l] : Demo::build(textures).maps)
            if (name == map)
                level = std::move(l);
        world = std::make_unique<World>(level, things, textures, skill, Inventory(), 1234);
        world->deafMonsters = true;
    }

    void at(float x, float y, float angle) const { world->placePlayer({x, y}, angle); }

    void run(int ticks, TickInput in = {}) const {
        for (int i = 0; i < ticks; ++i)
            world->tick(in);
    }

    // Use pressed, then let go.
    void use(int after = 1) const {
        TickInput in;
        in.use = true;
        run(1, in);
        run(after);
    }

    void walk(int ticks) const {
        TickInput in;
        in.forward = 1;
        run(ticks, in);
    }

    int sectorAt(float x, float y) const { return level.sectorAt({x, y}); }
    const Sector &sector(float x, float y) const { return level.sectors[size_t(sectorAt(x, y))]; }
};

// The hall's door to the corridor opens when used, and lets the player through.
void testDoor(const std::filesystem::path &) {
    Play p("map01");
    p.at(480, 192, kEast);
    CHECK(p.sector(520, 192).ceilZ == p.sector(520, 192).floorZ);
    p.walk(10);
    CHECK(p.world->player().pos.x < 512); // closed, it stops them
    p.use(120);
    CHECK(p.sector(520, 192).ceilZ > p.sector(520, 192).floorZ + rules::kPlayerHeight);
    p.walk(60);
    CHECK(p.world->player().pos.x > 540);
    // It closes again by itself.
    p.run(rules::kDoorWait + 200);
    CHECK(p.sector(520, 192).ceilZ == p.sector(520, 192).floorZ);
}

// The blue door wants the blue keycard.
void testKeyDoor(const std::filesystem::path &) {
    Play p("map02");
    p.at(256, 1120, kNorth);
    p.use(120);
    CHECK(p.sector(256, 1160).ceilZ == p.sector(256, 1160).floorZ);
    CHECK(p.world->playerState().message.find("blue keycard") != std::string::npos);
    p.world->giveAll();
    p.use(120);
    CHECK(p.sector(256, 1160).ceilZ > p.sector(256, 1160).floorZ + rules::kPlayerHeight);
}

// The courtyard's lift comes down when used, and goes back up.
void testLift(const std::filesystem::path &) {
    Play p("map01");
    p.at(812, 576, kEast);
    const float top = p.sector(872, 576).floorZ;
    CHECK(top == 64);
    p.use(60);
    CHECK(p.sector(872, 576).floorZ < top);
    p.run(400);
    CHECK(p.sector(872, 576).floorZ == top);
}

// The exit room's switch ends the map.
void testExit(const std::filesystem::path &) {
    Play p("map01");
    p.at(832, 830, kNorth);
    CHECK(p.world->exit() == Exit::kNone);
    p.use();
    CHECK(p.world->exit() == Exit::kNormal);
}

// The switch in the arena's wall raises the bridge over the trench.
void testBridge(const std::filesystem::path &) {
    Play p("map03");
    p.at(-236, 800, kWest);
    CHECK(p.sector(128, 1088).floorZ == -64);
    p.use(120);
    CHECK(p.sector(128, 1088).floorZ == 0);
}

// Walking onto the reactor's pad goes to the hub.
void testTeleport(const std::filesystem::path &) {
    Play p("map02");
    p.at(384, 1420, kNorth);
    p.walk(30);
    const Vec2 pos = p.world->player().pos;
    CHECK(length(pos - Vec2{64, 960}) < 32);
}

// The closet behind the hall's south wall is a secret, found by going in.
void testSecret(const std::filesystem::path &) {
    Play p("map01");
    CHECK(p.world->totalSecrets() == 1);
    p.at(256, 40, kSouth);
    p.use(100);
    p.walk(40);
    CHECK(p.world->playerState().secrets == 1);
}

// Walking over a clip adds to the bullets.
void testPickup(const std::filesystem::path &) {
    Play p("map01");
    p.at(300, 250, kNorth);
    const int before = p.world->playerState().ammo[kBullets];
    p.walk(30);
    CHECK(p.world->playerState().ammo[kBullets] == before + 10);
}

// The coolant pit hurts, and not in the hazard suit.
void testDamagingFloor(const std::filesystem::path &) {
    Play p("map02");
    p.world->killAll(); // so that only the floor hurts
    p.at(256, 960, kNorth);
    p.run(kTicRate * 2);
    CHECK(p.world->player().health < 100);
    Play suited("map02");
    suited.world->killAll();
    suited.at(40, 1080, kNorth);
    suited.walk(20); // onto the suit
    CHECK(suited.world->playerState().suitTics > 0);
    suited.at(256, 960, kNorth);
    suited.run(kTicRate * 2);
    CHECK(suited.world->player().health == 100);
}

// The pistol kills the corridor's grunt.
void testShooting(const std::filesystem::path &) {
    Play p("map01");
    p.world->god = true;
    p.at(700, 192, kEast);
    CHECK(p.world->playerState().kills == 0);
    TickInput fire;
    fire.fire = true;
    p.run(kTicRate * 6, fire);
    CHECK(p.world->playerState().kills >= 1);
    CHECK(p.world->playerState().ammo[kBullets] < 50);
}

// Monsters see the player and come for them.
void testMonstersWake(const std::filesystem::path &) {
    Play p("map01");
    p.world->god = true;
    p.at(700, 192, kEast);
    const auto &actors = p.world->actors();
    size_t grunt = 0;
    for (size_t i = 1; i < actors.size(); ++i)
        if (p.things[actors[i].def].name == "grunt" && length(actors[i].pos - Vec2{900, 192}) < 1)
            grunt = i;
    CHECK(grunt != 0);
    p.run(kTicRate * 3);
    CHECK(actors[grunt].target == 0);
    CHECK(actors[grunt].pos.x < 900);
}

// The skills: what's on the easy ones only isn't on the hard, and the other way round.
void testSkills(const std::filesystem::path &) {
    Play easy("map01", kEasy);
    Play hard("map01", kRelentless);
    CHECK(easy.world->totalKills() < hard.world->totalKills());
}

// A saved world, loaded into a fresh one for its map, goes on just as the one saved.
void testSaveGoesOn(const std::filesystem::path &) {
    Play a("map01");
    a.world->god = true;
    a.at(700, 192, kEast);
    TickInput in;
    in.forward = 0.5f;
    in.fire = true;
    in.turn = 0.01f;
    a.run(100, in);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    CHECK(!save.err());

    Play b("map01");
    MemoryReadStream in2(out.data());
    Serializer load(&in2, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    a.run(200, in);
    b.run(200, in);
    CHECK(length(a.world->player().pos - b.world->player().pos) < 0.001f);
    CHECK(a.world->player().health == b.world->player().health);
    CHECK(a.world->playerState().kills == b.world->playerState().kills);
    CHECK(a.world->actors().size() == b.world->actors().size());
    for (size_t i = 0; i < a.world->actors().size() && i < b.world->actors().size(); ++i) {
        CHECK(a.world->actors()[i].state == b.world->actors()[i].state);
        CHECK(length(a.world->actors()[i].pos - b.world->actors()[i].pos) < 0.001f);
    }
}

// A save of another map's shape is refused, not loaded wrong.
void testSaveOfAnotherMap(const std::filesystem::path &) {
    Play a("map01");
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    Play b("map02");
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(load.err());
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.world",
           {
               {"door", [](const std::filesystem::path &tmp) { testDoor(tmp); }},
               {"key door", [](const std::filesystem::path &tmp) { testKeyDoor(tmp); }},
               {"lift", [](const std::filesystem::path &tmp) { testLift(tmp); }},
               {"exit switch", [](const std::filesystem::path &tmp) { testExit(tmp); }},
               {"bridge", [](const std::filesystem::path &tmp) { testBridge(tmp); }},
               {"teleport", [](const std::filesystem::path &tmp) { testTeleport(tmp); }},
               {"secret", [](const std::filesystem::path &tmp) { testSecret(tmp); }},
               {"pickup", [](const std::filesystem::path &tmp) { testPickup(tmp); }},
               {"damaging floor", [](const std::filesystem::path &tmp) { testDamagingFloor(tmp); }},
               {"shooting", [](const std::filesystem::path &tmp) { testShooting(tmp); }},
               {"monsters wake", [](const std::filesystem::path &tmp) { testMonstersWake(tmp); }},
               {"skills", [](const std::filesystem::path &tmp) { testSkills(tmp); }},
               {"save goes on", [](const std::filesystem::path &tmp) { testSaveGoesOn(tmp); }},
               {"save of another map", [](const std::filesystem::path &tmp) { testSaveOfAnotherMap(tmp); }},
           });
