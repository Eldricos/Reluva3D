// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's game rules, played on the demo's maps and on small rooms built
// here: doors, keys, lifts, switches, teleporters, secrets, pickups,
// terminals, fighting, damaging floors, a saved game going on as the
// game it was saved from, and the view drawn between ticks.

#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/app/view.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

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
        start(skill);
    }

    // Rooms side by side from x 0, each 128 deep, `gap` apart: with a gap, solid walls between them.
    Play(std::initializer_list<float> widths, float gap, std::initializer_list<Thing> placed) {
        std::string error;
        float x = 0;
        for (float w : widths) {
            CHECK(edit::drawRectangle(level, {x, 0}, {x + w, 128}, style(), error) != kNone);
            x += w + gap;
        }
        level.things = placed;
        level.info.messages = {"Hello."};
        level.rebuild();
        start(kStandard);
    }

    edit::SectorStyle style() const {
        edit::SectorStyle s;
        s.sector.ceilZ = 128;
        s.sector.floorTex = textures.find("FLOOR_TILE");
        s.sector.ceilTex = textures.find("CEIL_TILE");
        s.wall = textures.find("TECH");
        return s;
    }

    void start(int skill) {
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

// A thing in the middle of the rooms' depth, its angle in degrees.
Thing thing(const char *type, float x, float angle, int tag = 0) {
    Thing t;
    t.type = type;
    t.pos = {x, 64};
    t.angle = angle;
    t.tag = tag;
    return t;
}

Thing thingAt(const char *type, float x, float y, float angle) {
    Thing t = thing(type, x, angle);
    t.pos.y = y;
    return t;
}

// The player in god mode, the rocket launcher up.
void arm(const Play &p) {
    p.world->god = true;
    p.world->giveAll();
    TickInput in;
    in.weapon = kLauncher;
    p.run(kTicRate, in);
}

// The catalog changed by a things.ini of `text`, and the world started again with it.
void retune(Play &p, const std::filesystem::path &tmp, const std::string &text) {
    std::ofstream(tmp / "things.ini", std::ios::binary) << text;
    CHECK(p.things.applyOverrides(tmp / "things.ini").empty());
    p.start(kStandard);
}

const Actor *find(const Play &p, const char *type) {
    for (const Actor &a : p.world->actors())
        if (!(a.flags & actorflag::kRemoved) && p.things[a.def].name == type)
            return &a;
    return nullptr;
}

// The hall's door to the corridor opens when used, and lets the player through.
void testDoor(const std::filesystem::path &) {
    Play p("map01");
    p.world->killAll(); // the corridor's grunt would see to the player
    p.at(480, 192, kEast);
    CHECK(p.sector(520, 192).ceilZ == p.sector(520, 192).floorZ);
    p.walk(10);
    CHECK(p.world->player().pos.x < 512); // closed, it stops them
    p.use(120);
    CHECK(p.sector(520, 192).ceilZ > p.sector(520, 192).floorZ + rules::kPlayerHeight);
    p.walk(60);
    CHECK(p.world->player().pos.x > 540);
    // It closes again by itself, and opens from the corridor's side too.
    p.run(rules::kDoorWait + 200);
    CHECK(p.sector(520, 192).ceilZ == p.sector(520, 192).floorZ);
    p.at(560, 192, kWest);
    p.use(120);
    CHECK(p.sector(520, 192).ceilZ > p.sector(520, 192).floorZ + rules::kPlayerHeight);
}

// Used from inside, a door works itself, not the corridor beyond it.
void testDoorFromInside(const std::filesystem::path &) {
    Play p("map01");
    p.at(480, 192, kEast);
    p.use(120);
    const float corridor = p.sector(600, 192).ceilZ;
    const float open = p.sector(520, 192).ceilZ;
    p.at(520, 192, kEast);
    p.use(10);
    CHECK(p.sector(600, 192).ceilZ == corridor);
    CHECK(p.sector(520, 192).ceilZ < open); // shutting, on the player's word
    p.run(rules::kDoorWait + 200);
    CHECK(p.sector(600, 192).ceilZ == corridor);

    // The secret closet's only way in is its door: used from inside the door, the door works, not the closet.
    Play q("map01");
    q.world->killAll();
    const float closet = q.sector(256, -100).ceilZ;
    q.at(256, 40, kSouth);
    q.use(100);
    q.at(256, -8, kSouth);
    q.use(10);
    CHECK(q.sector(256, -100).ceilZ == closet);
    q.at(256, 40, kSouth);
    q.run(rules::kDoorWait + 300);
    CHECK(q.sector(256, -100).ceilZ == closet);
    CHECK(q.sector(256, -8).ceilZ == q.sector(256, -8).floorZ);
    // And it opens again.
    q.use(100);
    CHECK(q.sector(256, -8).ceilZ > q.sector(256, -8).floorZ + rules::kPlayerHeight);

    // A door made before the room beyond it was drawn, so with no special on that side.
    Play r({256}, 0, {thing("player1", 128, 0)});
    std::string error;
    const int door = edit::drawRectangle(r.level, {256, 0}, {272, 128}, r.style(), error);
    CHECK(door != kNone);
    edit::makeDoor(r.level, door, r.textures);
    CHECK(edit::drawRectangle(r.level, {272, 0}, {528, 128}, r.style(), error) != kNone);
    r.level.rebuild();
    r.start(kStandard);
    r.at(220, 64, kEast);
    r.use(120);
    CHECK(r.sector(264, 64).ceilZ > r.sector(264, 64).floorZ + rules::kPlayerHeight);
    const float hall = r.sector(128, 64).ceilZ;
    r.at(264, 64, kWest);
    r.use(10);
    CHECK(r.sector(128, 64).ceilZ == hall);
    r.at(128, 64, kWest);
    r.run(rules::kDoorWait + 300);
    CHECK(r.sector(128, 64).ceilZ == hall);
    CHECK(r.sector(264, 64).ceilZ == r.sector(264, 64).floorZ);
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

// The editor's preview: the blue door opened with no keycard, from the hall, with nothing else of play going on
// (the player and monsters stay where they are), then closing by itself; a wall with no special, or one whose
// special doesn't work sectors, sets off nothing. Looked for by the sector it moves, the door is found from its
// own sector, and nothing from the hall's.
void testPreview(const std::filesystem::path &) {
    Play p("map02");
    const int door = p.sectorAt(256, 1160);
    const int hall = p.sectorAt(256, 1120);
    int wall = kNone;
    int plain = kNone;
    int other = kNone;
    for (size_t i = 0; i < p.level.walls.size(); ++i) {
        const Wall &w = p.level.walls[i];
        if (w.special.key == KeyColor::kBlue && (w.front == door || w.back == door) &&
            (w.front == hall || w.back == hall))
            wall = int(i);
        else if (!w.special && plain == kNone)
            plain = int(i);
        else if (w.special && !worksSectors(w.special.action) && w.special.action != Action::kPush && other == kNone)
            other = int(i);
    }
    CHECK(wall != kNone && plain != kNone && other != kNone);
    const std::vector<Actor> before(p.world->actors().begin(), p.world->actors().end());
    CHECK(!p.world->preview(plain, hall) && !p.world->preview(other, p.level.walls[size_t(other)].front));
    CHECK(!p.world->moving());
    CHECK(p.world->preview(wall, hall) && p.world->moving());
    for (int i = 0; i < 120; ++i)
        p.world->tickMoving();
    CHECK(p.sector(256, 1160).ceilZ > p.sector(256, 1160).floorZ + rules::kPlayerHeight);
    for (size_t i = 0; i < before.size(); ++i)
        CHECK(p.world->actors()[i].pos == before[i].pos);
    for (int i = 0; i < rules::kDoorWait + 300 && p.world->moving(); ++i)
        p.world->tickMoving();
    CHECK(!p.world->moving() && p.sector(256, 1160).ceilZ == p.sector(256, 1160).floorZ);

    // Found from the sector it moves: the door's own, not the hall beside it, which no special moves.
    Play q("map02");
    bool found = false;
    CHECK(q.world->previewSector(hall, found) == kNone && !found && !q.world->moving());
    const int set = q.world->previewSector(door, found);
    CHECK(found && set != kNone && q.level.walls[size_t(set)].special.action == Action::kDoor);
    CHECK(q.world->moving());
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

// The switch in the arena's wall raises the bridge over the trench, and so does the brute's death.
void testBridge(const std::filesystem::path &) {
    Play p("map03");
    p.at(-236, 800, kWest);
    CHECK(p.sector(128, 1088).floorZ == -64);
    p.use(120);
    CHECK(p.sector(128, 1088).floorZ == 0);

    Play q("map03");
    q.world->god = true;
    q.run(60);
    CHECK(q.sector(128, 1088).floorZ == -64);
    q.world->killAll();
    q.run(120);
    CHECK(q.sector(128, 1088).floorZ == 0);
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

// Light goggles and a cloak, picked up: each for its time, saved with the game; cloaked, a grunt's shots go wide,
// so the same fight costs less.
void testGogglesAndCloak(const std::filesystem::path &) {
    Play p({768}, 0, {thing("player1", 64, 0), thing("goggles", 80, 0), thing("cloak", 96, 0)});
    p.walk(10);
    const PlayerState &ps = p.world->playerState();
    CHECK(ps.gogglesTics > 110 * kTicRate && ps.cloakTics > 50 * kTicRate && p.world->shadowy(0));
    p.run(60 * kTicRate);
    CHECK(ps.cloakTics == 0 && !p.world->shadowy(0) && ps.gogglesTics > 0);
    p.run(60 * kTicRate);
    CHECK(ps.gogglesTics == 0);

    Play saved({768}, 0, {thing("player1", 64, 0), thing("goggles", 80, 0), thing("cloak", 96, 0)});
    saved.walk(10);
    Play loaded({768}, 0, {thing("player1", 64, 0), thing("goggles", 80, 0), thing("cloak", 96, 0)});
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    saved.world->sync(save);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    loaded.world->sync(load);
    CHECK(!load.err() && loaded.world->playerState().cloakTics == saved.world->playerState().cloakTics &&
          loaded.world->playerState().gogglesTics == saved.world->playerState().gogglesTics);

    const auto fight = [](bool cloaked) {
        Play f({768}, 0, {thing("player1", 64, 0), thing("grunt", 600, 180)});
        if (cloaked) {
            f.level.things.push_back(thing("cloak", 64, 0));
            f.start(kStandard);
        }
        f.world->deafMonsters = false;
        f.run(6 * kTicRate);
        CHECK(f.world->shadowy(0) == cloaked);
        return f.world->player().health;
    };
    const int seen = fight(false);
    const int cloaked = fight(true);
    CHECK(seen < 100 && cloaked > seen);
}

// Merciless: a monster killed comes back where the map put it twelve seconds on, its body gone, waiting while
// the place is taken; a boss doesn't. On Relentless none comes back. A drone's bolts fly half as fast again.
void testMerciless(const std::filesystem::path &) {
    const auto living = [](const Play &p, const char *type) {
        int n = 0;
        for (const Actor &a : p.world->actors())
            if (!(a.flags & (actorflag::kRemoved | actorflag::kCorpse)) && p.things[a.def].name == type)
                ++n;
        return n;
    };
    const auto bodies = [](const Play &p) {
        int n = 0;
        for (const Actor &a : p.world->actors())
            if (!(a.flags & actorflag::kRemoved) && (a.flags & actorflag::kCorpse) && p.things[a.def].name == "grunt")
                ++n;
        return n;
    };
    for (const int skill : {int(kRelentless), int(kMerciless)}) {
        Play p({768}, 0, {thing("player1", 64, 0), thing("grunt", 600, 180), thing("brute", 400, 180)});
        p.start(skill);
        p.world->god = true;
        p.world->killAll();
        p.run(30);
        CHECK(living(p, "grunt") == 0 && living(p, "brute") == 0 && bodies(p) == 1);
        p.run(12 * kTicRate);
        const bool back = skill == kMerciless;
        CHECK(living(p, "grunt") == (back ? 1 : 0) && bodies(p) == (back ? 0 : 1) && living(p, "brute") == 0);
        if (back)
            for (const Actor &a : p.world->actors())
                if (!(a.flags & actorflag::kRemoved) && p.things[a.def].name == "grunt")
                    CHECK(a.home.x == 600 && a.home.y == 64 && length(a.pos - a.home) < 64);
    }
    // The player standing on its place keeps it away.
    Play held({768}, 0, {thing("player1", 64, 0), thing("grunt", 600, 180)});
    held.start(kMerciless);
    held.world->god = true;
    held.world->killAll();
    held.at(600, 64, 0);
    held.run(14 * kTicRate);
    CHECK(living(held, "grunt") == 0);
    held.at(64, 64, 0);
    held.run(kTicRate + 2);
    CHECK(living(held, "grunt") == 1);

    const auto boltSpeed = [](int skill) {
        Play p({768}, 0, {thing("player1", 64, 0), thing("drone", 500, 180)});
        p.start(skill);
        p.world->god = true;
        p.world->deafMonsters = false;
        for (int i = 0; i < 10 * kTicRate; ++i) {
            p.run(1);
            for (const Actor &a : p.world->actors())
                if (!(a.flags & (actorflag::kRemoved | actorflag::kCorpse)) &&
                    p.things[a.def].kind == ThingKind::kProjectile)
                    return length(a.vel);
        }
        return 0.0f;
    };
    const float hard = boltSpeed(kHardened);
    CHECK(hard > 0 && std::fabs(boltSpeed(kMerciless) - hard * 1.5f) < 0.01f);
    CHECK(std::string(skillName(kMerciless)) == "Merciless" && doublesAmmo(kMerciless));
}

// The pistol's cell: its bullets out, five shots more, then one back each second, full up to five and no more;
// a bullet picked up is spent before the cell. The cell is saved with the game.
void testRecharge(const std::filesystem::path &) {
    Play p({768}, 0, {thing("player1", 64, 0)});
    Inventory empty;
    empty.ammo[kBullets] = 2;
    empty.weapon = kPistol;
    p.world->carry(empty);
    const PlayerState &ps = p.world->playerState();
    CHECK(ps.charge == 5 && p.world->cellSize(0) == 5);
    TickInput fire;
    fire.fire = true;
    int shots = 0;
    for (int i = 0; i < 4 * kTicRate && ps.weapon == kPistol; ++i) {
        const int before = ps.cooldown;
        p.run(1, fire);
        shots += ps.cooldown > before ? 1 : 0;
    }
    // 2 shots from the bullets, 5 from the cell, then one as each is made: the pistol is kept up, never empty.
    CHECK(ps.ammo[kBullets] == 0 && shots >= 9 && ps.weapon == kPistol);
    p.run(10 * kTicRate);
    CHECK(ps.charge == 5);
    Play loaded({768}, 0, {thing("player1", 64, 0)});
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    loaded.world->sync(load);
    CHECK(!load.err() && loaded.world->playerState().charge == 5 && loaded.world->checksum() == p.world->checksum());
    // Without the pistol there's no cell.
    Inventory fists;
    fists.weapons = {true, false, false, false, false, false};
    fists.weapon = kFist;
    p.world->carry(fists);
    CHECK(ps.charge == 0 && p.world->cellSize(0) == 0);
}

// The score: treasure picked up, a monster the player kills, the staff helped and killed, never below 0; a life more each 40,000 points and from an extra life, up to 9; all saved, and carried.
void testScore(const std::filesystem::path &) {
    Play p({768}, 0,
           {thing("player1", 64, 0), thing("credit_chip", 80, 0), thing("gold_bar", 96, 0), thing("jewel", 112, 0),
            thing("strongbox", 128, 0), thing("extra_life", 144, 0), thing("grunt", 600, 180),
            thing("brute", 700, 180)});
    const PlayerState &ps = p.world->playerState();
    CHECK(ps.score == 0 && ps.lives == 3 && p.world->totalItems() == 5);
    p.walk(40);
    CHECK(ps.score == 6600 && ps.lives == 4 && ps.items == 5);
    // The cheat's kills are the player's: the grunt's 100 and the brute's 5000.
    p.world->killAll();
    p.run(5);
    CHECK(ps.score == 11700 && ps.kills == 2);
    p.world->award(0, 28300);
    CHECK(ps.score == 40000 && ps.lives == 5 && ps.message == "An extra life!");
    p.world->award(0, -50000);
    CHECK(ps.score == 0 && ps.lives == 5);
    p.world->award(0, 10 * 40000);
    CHECK(ps.lives == 9);
    const Inventory carried = p.world->inventory();
    CHECK(carried.score == 400000 && carried.lives == 9);

    Play loaded({768}, 0, {thing("player1", 64, 0)});
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    loaded.world->sync(load);
    CHECK(!load.err() && loaded.world->playerState().score == 400000 && loaded.world->playerState().lives == 9);

    // Shot by the player: the grunt's 100 points; a technician helped, then killed.
    Play shot({256}, 0, {thing("player1", 64, 0), thingAt("grunt", 200, 24, 180), thing("technician", 110, 90, 1)});
    shot.world->god = true;
    shot.use();
    CHECK(shot.world->playerState().score == 500);
    TickInput fire;
    fire.fire = true;
    shot.at(64, 24, 0);
    shot.run(kTicRate * 3, fire);
    CHECK(shot.world->playerState().score == 600);
    shot.at(64, 64, 0);
    shot.run(kTicRate * 3, fire);
    CHECK(shot.world->playerState().kills == 1 && shot.world->playerState().harmed == 1);
    CHECK(shot.world->playerState().score == 0);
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

// The index of the first actor of type `type`.
size_t firstOf(const Play &p, const char *type) {
    const auto &actors = p.world->actors();
    for (size_t i = 1; i < actors.size(); ++i)
        if (p.things[actors[i].def].name == type)
            return i;
    CHECK(false);
    return 0;
}

// Seen in `seen`, the player goes to `x`, `y` out of the monster's sight, and it gives chase: whether it reaches
// sector `goal` in `seconds`.
bool chases(Play &p, size_t monster, Vec2 seen, Vec2 to, int goal, int seconds) {
    p.world->god = true;
    p.at(seen.x, seen.y, kEast);
    for (int i = 0; i < kTicRate * 3 && p.world->actors()[monster].target != 0; ++i)
        p.run(1);
    CHECK(p.world->actors()[monster].target == 0);
    p.at(to.x, to.y, kEast);
    for (int i = 0; i < kTicRate * seconds; ++i) {
        p.run(1);
        if (p.world->actors()[monster].sector == goal)
            return true;
    }
    return false;
}

// A monster goes the long way round to a player it can't go straight to: from room B, east and down through D,
// back along C under the solid gap, and up through a door at F (closed: monsters open doors) into room A.
//     A    gap    B   D
//     F           .   D
//     C  C  C  C  C   D
void testMonsterRoute(const std::filesystem::path &) {
    Play p({256}, 0, {thing("player1", 128, 0), thingAt("grunt", 704, 64, 180)});
    std::string error;
    const auto room = [&](float x0, float y0, float x1, float y1) {
        const int s = edit::drawRectangle(p.level, {x0, y0}, {x1, y1}, p.style(), error);
        CHECK(s != kNone);
        return s;
    };
    room(512, 0, 768, 128);
    room(768, 0, 896, 384);
    room(0, 256, 768, 384);
    edit::makeDoor(p.level, room(0, 128, 128, 256), p.textures);
    p.level.rebuild();
    p.start(kStandard);
    const size_t grunt = firstOf(p, "grunt");
    CHECK(p.world->actors()[grunt].sector == p.sectorAt(704, 64));
    CHECK(chases(p, grunt, {600, 64}, {64, 64}, p.sectorAt(64, 64), 30));
}

// One tick of the trigger pulled, then let go long enough for a monster standing to look about (each 12 ticks).
void fireOnce(const Play &p, int weapon = -1) {
    TickInput in;
    in.weapon = weapon;
    if (weapon >= 0)
        p.run(40, in);
    in.weapon = -1;
    in.fire = true;
    p.run(1, in);
    p.run(15);
}

// A shot (at the wall, hitting no one) is heard so far through the openings: a grunt turned away a room beyond
// wakes, one twelve rooms on doesn't; the fists, a short way. A wall that blocks sound stops it.
void testNoiseReach(const std::filesystem::path &) {
    const auto play = [](int weapon) {
        Play p({256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256}, 0,
               {thing("player1", 64, 180), thing("grunt", 400, 0), thing("grunt", 2900, 0)});
        p.world->deafMonsters = false;
        fireOnce(p, weapon);
        const auto &actors = p.world->actors();
        return std::pair{actors[firstOf(p, "grunt")].target == 0, actors[firstOf(p, "grunt") + 1].target == 0};
    };
    CHECK(play(-1) == std::pair(true, false));
    // The fists: 384 by the way, so the grunt 336 off wakes; but one 600 off doesn't.
    CHECK(play(0).first);
    Play far({256, 256, 256}, 0, {thing("player1", 64, 180), thing("grunt", 660, 0)});
    far.world->deafMonsters = false;
    fireOnce(far, 0);
    CHECK(far.world->actors()[firstOf(far, "grunt")].target == kNone);
    Play blocked({256, 256}, 0, {thing("player1", 64, 180), thing("grunt", 400, 0)});
    for (Wall &w : blocked.level.walls)
        if (w.twoSided())
            w.flags |= wallflag::kBlockSound;
    blocked.start(kStandard);
    blocked.world->deafMonsters = false;
    fireOnce(blocked);
    CHECK(blocked.world->actors()[firstOf(blocked, "grunt")].target == kNone);
}

// A noise is heard for four seconds: a grunt that can hear again three seconds after the shot wakes, one that can
// only after five doesn't.
void testNoiseFades(const std::filesystem::path &) {
    for (const int seconds : {3, 5}) {
        Play p({256, 256}, 0, {thing("player1", 64, 180), thing("grunt", 400, 0)});
        fireOnce(p);
        p.run(seconds * 60);
        p.world->deafMonsters = false;
        p.run(15);
        CHECK((p.world->actors()[firstOf(p, "grunt")].target == 0) == (seconds == 3));
    }
}

// A grunt woken by a shot goes to where it was fired from, not to where the player has gone since (the other way,
// out of sight); there, it's no longer going to the noise.
void testNoiseLeads(const std::filesystem::path &) {
    Play p({256, 256, 256, 256}, 0, {thing("player1", 64, 180), thing("grunt", 600, 0)});
    std::string error;
    CHECK(edit::drawRectangle(p.level, {2000, 0}, {2128, 128}, p.style(), error) != kNone);
    p.level.rebuild();
    p.start(kStandard);
    p.world->deafMonsters = false;
    p.world->god = true;
    TickInput fire;
    fire.fire = true;
    p.run(1, fire);
    p.world->placePlayer({2064, 64}, kWest);
    p.run(15);
    const size_t grunt = firstOf(p, "grunt");
    CHECK(p.world->actors()[grunt].hearing);
    float nearest = 1e9f;
    for (int t = 0; t < 600 && p.world->actors()[grunt].hearing; ++t) {
        p.run(1);
        nearest = std::min(nearest, length(p.world->actors()[grunt].pos - Vec2{64, 64}));
    }
    CHECK(nearest < 80);
    CHECK(!p.world->actors()[grunt].hearing);
}

// Steady lights hold flickering and strobing sectors at their full light, and play goes on as it would have: the
// flicker's draws still happen, so a monster shooting at the player does just the same damage.
void testSteadyLights(const std::filesystem::path &) {
    Play steady({256, 256}, 0, {thing("player1", 64, 0), thing("grunt", 400, 180)});
    Play flashing({256, 256}, 0, {thing("player1", 64, 0), thing("grunt", 400, 180)});
    for (Play *p : {&steady, &flashing}) {
        p->level.sectors[0].lightFx = LightFx::kFlicker;
        p->level.sectors[1].lightFx = LightFx::kStrobe;
        p->level.rebuild();
        p->start(kStandard);
    }
    steady.world->steadyLights = true;
    const int full0 = steady.level.sectors[0].light;
    const int full1 = steady.level.sectors[1].light;
    bool dimmed = false;
    for (int t = 0; t < 400; ++t) {
        steady.run(1);
        flashing.run(1);
        CHECK(steady.level.sectors[0].light == full0 && steady.level.sectors[1].light == full1);
        dimmed = dimmed || flashing.level.sectors[0].light != full0 || flashing.level.sectors[1].light != full1;
    }
    CHECK(dimmed);
    const size_t grunt = firstOf(steady, "grunt");
    CHECK(steady.world->actors()[grunt].pos.x == flashing.world->actors()[grunt].pos.x);
    CHECK(steady.world->actors()[grunt].pos.y == flashing.world->actors()[grunt].pos.y);
    CHECK(steady.world->actors()[grunt].angle == flashing.world->actors()[grunt].angle);
    CHECK(steady.world->player().health < 100);
    CHECK(steady.world->player().health == flashing.world->player().health);
}

// A flyer rises over a ledge higher than both it and its target, to get to it.
void testFlyerClimbs(const std::filesystem::path &) {
    Play p({256, 128, 256}, 0, {thing("player1", 128, 0), thing("drone", 580, 180)});
    for (Sector &s : p.level.sectors)
        s.ceilZ = 256;
    p.level.sectors[size_t(p.sectorAt(320, 64))].floorZ = 96;
    p.start(kStandard);
    const size_t drone = firstOf(p, "drone");
    CHECK(chases(p, drone, {450, 64}, {64, 64}, p.sectorAt(64, 64), 20));
}

// A monster asleep keeps its reaction time for when it wakes.
void testReaction(const std::filesystem::path &) {
    Play p("map01");
    p.at(100, 100, kNorth);
    const auto &actors = p.world->actors();
    size_t grunt = 0;
    for (size_t i = 1; i < actors.size(); ++i)
        if (p.things[actors[i].def].name == "grunt" && length(actors[i].pos - Vec2{900, 192}) < 1)
            grunt = i;
    CHECK(grunt != 0);
    p.run(kTicRate * 5);
    CHECK(actors[grunt].target == kNone);
    CHECK(actors[grunt].reaction == rules::kReactionTics);
    p.world->god = true;
    p.at(700, 192, kEast);
    for (int i = 0; i < kTicRate * 3 && actors[grunt].target == kNone; ++i)
        p.run(1);
    CHECK(actors[grunt].target == 0);
    CHECK(actors[grunt].reaction >= rules::kReactionTics - 1);
    Play relentless("map01", kRelentless);
    CHECK(relentless.world->actors()[grunt].reaction == 0);
}

// A rocket's blast hurts a brute too: more than the rocket alone could.
void testBruteSplash(const std::filesystem::path &) {
    Play p({512}, 0, {thing("player1", 64, 0), thing("brute", 400, 180)});
    const Actor *brute = find(p, "brute");
    CHECK(brute != nullptr);
    arm(p);
    TickInput fire;
    fire.fire = true;
    p.run(1, fire);
    p.run(kTicRate * 2);
    CHECK(brute->health < 1000 - 80);

    // A brute's rocket bursting at the player spares the brute beside them, though not a grunt; both face
    // away, so only a blast could wake them.
    Play q(
        {512}, 0,
        {thing("player1", 400, 0), thing("brute", 64, 0), thingAt("brute", 470, 110, 0), thingAt("grunt", 470, 18, 0)});
    q.world->god = true;
    const Actor *near = nullptr;
    const Actor *grunt = find(q, "grunt");
    for (const Actor &a : q.world->actors())
        if (q.things[a.def].name == "brute" && a.pos.x > 400)
            near = &a;
    CHECK(near != nullptr && grunt != nullptr);
    const int gruntHealth = grunt->health;
    bool fired = false;
    for (int i = 0; i < kTicRate * 4; ++i) {
        q.run(1);
        for (const Actor &a : q.world->actors())
            fired = fired || (!(a.flags & actorflag::kRemoved) && q.things[a.def].name == "rocket");
    }
    CHECK(fired);
    CHECK(grunt->health < gruntHealth);
    CHECK(near->health == 1000);
}

// A line that blocks monsters holds a monster knocked back by blasts.
void testKnockback(const std::filesystem::path &) {
    Play p({256, 256}, 0, {thing("player1", 64, 0), thing("brute", 218, 180)});
    for (Wall &w : p.level.walls)
        if (w.twoSided())
            w.flags |= wallflag::kBlockMonsters;
    p.start(kStandard);
    const Actor *brute = find(p, "brute");
    CHECK(brute != nullptr);
    float furthest = 0;
    arm(p);
    TickInput fire;
    fire.fire = true;
    for (int i = 0; i < kTicRate * 2; ++i) {
        p.run(1, fire);
        furthest = std::max(furthest, brute->pos.x);
    }
    CHECK(brute->health < 1000);
    CHECK(furthest < 256);
}

bool nearly(float a, float b) {
    return std::fabs(a - b) < 1e-3f;
}

// The same way, the short way round.
bool sameWay(float a, float b) {
    return std::fabs(wrapAngle(a - b)) < 1e-3f;
}

// The view's bob turned down: half of it bobs half as far, none leaves the eye at its height while walking; the walk
// is the same.
void testViewBob(const std::filesystem::path &) {
    Play full({1024}, 0, {thing("player1", 64, 0)});
    Play half({1024}, 0, {thing("player1", 64, 0)});
    Play none({1024}, 0, {thing("player1", 64, 0)});
    half.world->viewBob = 0.5f;
    none.world->viewBob = 0;
    TickInput in;
    in.forward = 1;
    in.run = true;
    const float rest = none.world->viewZ();
    float most = 0;
    for (int i = 0; i < 60; ++i) {
        for (Play *p : {&full, &half, &none})
            p->run(1, in);
        CHECK(nearly(none.world->viewZ(), rest));
        CHECK(nearly(half.world->viewZ() - rest, (full.world->viewZ() - rest) / 2));
        CHECK(none.world->player().pos == full.world->player().pos);
        most = std::max(most, std::fabs(full.world->viewZ() - rest));
    }
    CHECK(most > 0.5f);
}

// Drawn the same from a tick's start to its end: nothing swept to.
bool still(const World &world) {
    const Camera from = playerCamera(world, 0);
    const Camera to = playerCamera(world, 1);
    return from.pos == to.pos && from.z == to.z && from.angle == to.angle && from.pitch == to.pitch;
}

// Halfway between ticks, the view is halfway turned (the short way, past west), looked up and bobbed; the last
// frame before a tick is the first after it, so nothing moves in steps of a tick.
void testViewBetweenTicks(const std::filesystem::path &) {
    Play p({1024}, 0, {thing("player1", 960, 178)});
    TickInput in;
    in.forward = 1;
    in.turn = 0.02f;
    in.look = 0.01f;
    bool pastWest = false;
    for (int i = 0; i < 40; ++i) {
        const Camera last = playerCamera(*p.world, 1);
        p.run(1, in);
        const Camera from = playerCamera(*p.world, 0);
        const Camera half = playerCamera(*p.world, 0.5f);
        const Camera to = playerCamera(*p.world, 1);
        CHECK(length(from.pos - last.pos) < 1e-3f);
        CHECK(sameWay(from.angle, last.angle));
        CHECK(nearly(from.pitch, last.pitch));
        CHECK(nearly(from.z, last.z));
        CHECK(sameWay(half.angle, from.angle + in.turn / 2));
        CHECK(nearly(half.pitch, (from.pitch + to.pitch) / 2));
        CHECK(nearly(half.z, (from.z + to.z) / 2));
        CHECK(sameWay(to.angle, p.world->player().angle));
        CHECK(nearly(to.pitch, p.world->playerState().pitch));
        CHECK(nearly(to.z, p.world->viewZ()));
        pastWest = pastWest || p.world->player().angle < 0;
    }
    CHECK(pastWest);
    CHECK(p.world->playerState().bob > 1); // walking: the eye bobbed all along
}

// The map's start, the player put somewhere, a teleport and a load are drawn at once, not swept to.
void testViewJumps(const std::filesystem::path &) {
    Play p("map02");
    CHECK(still(*p.world));
    TickInput turn;
    turn.turn = 0.3f;
    turn.look = 0.05f;
    p.run(3, turn);
    CHECK(!still(*p.world));
    p.at(384, 1420, kNorth);
    CHECK(still(*p.world));
    // The reactor's pad, walked onto facing north, puts the player in the hub facing east.
    for (int i = 0; i < 30 && length(p.world->player().pos - Vec2{64, 960}) >= 32; ++i)
        p.walk(1);
    CHECK(length(p.world->player().pos - Vec2{64, 960}) < 32);
    CHECK(sameWay(p.world->player().angle, kEast));
    CHECK(still(*p.world));
    p.run(1, turn);
    CHECK(!still(*p.world));

    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    Play b("map02");
    b.run(3, turn);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    CHECK(still(*b.world));
    const Camera saved = playerCamera(*p.world, 1);
    const Camera loaded = playerCamera(*b.world, 0);
    CHECK(loaded.pos == saved.pos && loaded.z == saved.z && sameWay(loaded.angle, saved.angle));
}

// A tick that takes a mouse turn of more than half a turn, a quick flick: the view, shown turned before the tick,
// stays turned until the next, not swept round the other way.
void testViewMouseFlick(const std::filesystem::path &) {
    Play p({1024}, 0, {thing("player1", 512, 90)});
    TickInput in;
    in.turn = 4;
    p.run(1, in);
    const MouseView mouse{4, 0, 0, 0};
    for (const float frac : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f})
        CHECK(sameWay(playerCamera(*p.world, frac, mouse).angle, p.world->player().angle));
    // Turned by the keys too, only theirs is eased in.
    in.turn = 4.05f;
    p.run(1, in);
    for (const float frac : {0.0f, 0.5f, 1.0f})
        CHECK(sameWay(playerCamera(*p.world, frac, mouse).angle, p.world->player().angle - 0.05f * (1 - frac)));
}

// A tick that teleports the player while the mouse turns and looks is drawn as that tick left the view, not turned
// and looked past it and eased back.
void testViewMouseTeleport(const std::filesystem::path &) {
    Play p("map02");
    p.at(384, 1420, kNorth);
    TickInput in;
    in.forward = 1;
    in.turn = 0.001f;
    in.look = 0.01f;
    for (int i = 0; i < 30 && length(p.world->player().pos - Vec2{64, 960}) >= 32; ++i)
        p.run(1, in);
    CHECK(length(p.world->player().pos - Vec2{64, 960}) < 32);
    const MouseView mouse{in.turn, in.look, 0, 0};
    for (const float frac : {0.0f, 0.5f, 1.0f}) {
        const Camera cam = playerCamera(*p.world, frac, mouse);
        CHECK(sameWay(cam.angle, p.world->player().angle));
        CHECK(nearly(cam.pitch, p.world->playerState().pitch));
    }
}

// A killed wall's teleport set off by Kill Every Monster, between ticks, is drawn at once, as one in a tick is: not
// swept from the old room's eye and facing, nor turned by the mouse's last tick again.
void testViewKilledTeleport(const std::filesystem::path &) {
    Play p({512, 256}, 64, {thing("player1", 64, 0), thing("grunt", 300, 180, 5), thing("teleport_dest", 640, 90, 5)});
    Sector &far = p.level.sectors[size_t(p.sectorAt(640, 64))];
    far.floorZ = -200;
    far.ceilZ = -100;
    p.level.walls[0].special = {Trigger::kKilled, Action::kTeleport};
    p.level.walls[0].tag = 5;
    p.start(kStandard);
    TickInput in;
    in.turn = 0.01f;
    in.look = 0.01f;
    p.run(5, in);
    p.world->killAll();
    CHECK(length(p.world->player().pos - Vec2{640, 64}) < 1);
    CHECK(still(*p.world));
    const MouseView mouse{in.turn, in.look, 0, 0};
    for (const float frac : {0.0f, 0.5f, 1.0f}) {
        const Camera cam = playerCamera(*p.world, frac, mouse);
        CHECK(nearly(cam.z, p.world->viewZ()));
        CHECK(sameWay(cam.angle, kNorth));
        CHECK(nearly(cam.pitch, p.world->playerState().pitch));
    }
}

// An opening door is drawn halfway up between ticks, just as the map would be drawn with it there; its height
// the tick left it to play by; and drawn from where a loaded game had it, not swept to.
void testPlanesBetweenTicks(const std::filesystem::path &) {
    Play p("map01");
    p.world->killAll();
    p.at(480, 192, kEast);
    p.use(10);
    const int door = p.sectorAt(520, 192);
    const float from = p.world->prevCeilZ(door);
    const float to = p.level.sectors[size_t(door)].ceilZ;
    CHECK(to == from + rules::kDoorSpeed);
    std::vector<PlaneHeights> planes;
    drawnPlanes(*p.world, 0.5f, planes);
    CHECK(planes.size() == p.level.sectors.size());
    CHECK(nearly(planes[size_t(door)].ceilZ, (from + to) / 2));
    CHECK(planes[size_t(door)].floorZ == p.level.sectors[size_t(door)].floorZ);

    Renderer renderer(p.palette, p.textures);
    const Camera cam = playerCamera(*p.world, 0.5f);
    Frame between;
    between.create(160, 100);
    renderer.render(p.level, cam, {}, 0, between, nullptr, planes);
    Level halfway = p.level;
    halfway.sectors[size_t(door)].ceilZ = planes[size_t(door)].ceilZ;
    Frame expected;
    expected.create(160, 100);
    renderer.render(halfway, cam, {}, 0, expected);
    CHECK(between.px == expected.px);
    Frame last;
    last.create(160, 100);
    renderer.render(p.level, cam, {}, 0, last);
    CHECK(between.px != last.px);
    // Heights for another map's sectors, or none, aren't drawn: the level's own are.
    const std::vector<PlaneHeights> wrong(3, PlaneHeights{-500, 500});
    renderer.render(p.level, cam, {}, 0, between, nullptr, wrong);
    CHECK(between.px == last.px);
    CHECK(p.level.sectors[size_t(door)].ceilZ == to);

    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    Play b("map01");
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    drawnPlanes(*b.world, 0, planes);
    CHECK(planes[size_t(door)].ceilZ == to);
}

// things.ini's weapon sections change what a weapon does, from the next shot.
void testWeaponsInData(const std::filesystem::path &tmp) {
    // The pistol made a heavy gun firing shells: one shot kills a grunt.
    Play p({512}, 0, {thing("player1", 64, 0), thing("grunt", 300, 180)});
    retune(p, tmp,
           "[weapon:pistol]\ndamage_min=100\ndamage_max=100\nammo=shells\nper_shot=2\ncooldown=3\nsound=bolt\n"
           "label=Hand Cannon\nframes=CANNON CANNON_FIRE\n");
    p.world->giveAll();
    const PlayerState &ps = p.world->playerState();
    const int bullets = ps.ammo[kBullets];
    const int shells = ps.ammo[kShells];
    TickInput fire;
    fire.fire = true;
    p.world->takeSounds();
    p.run(1, fire);
    const auto sounds = p.world->takeSounds();
    CHECK(std::any_of(sounds.begin(), sounds.end(), [](const SoundEvent &e) { return e.sound == Sound::kBolt; }));
    CHECK(ps.cooldown == 3);
    p.run(10);
    CHECK(ps.kills == 1);
    CHECK(ps.ammo[kBullets] == bullets);
    CHECK(ps.ammo[kShells] == shells - 2);
    const WeaponDef &w = p.things.weapon(kPistol);
    CHECK(w.label == "Hand Cannon");
    CHECK(w.frames[0] == "CANNON" && w.frames[1] == "CANNON_FIRE" && w.frames[2] == "CANNON");

    // Firing rockets instead of bullets, three at a time.
    Play r({512}, 0, {thing("player1", 64, 0)});
    retune(r, tmp, "[weapon:pistol]\nprojectile=rocket\npellets=3\nspread=0.2\n");
    r.run(1, fire);
    int rockets = 0;
    for (const Actor &a : r.world->actors())
        rockets += !(a.flags & actorflag::kRemoved) && r.things[a.def].name == "rocket" ? 1 : 0;
    CHECK(rockets == 3);

    // A launcher needing no ammunition is still picked up, giving none.
    Play l({512}, 0, {thing("player1", 64, 0), thing("launcher", 100, 0)});
    retune(l, tmp, "[weapon:launcher]\nammo=none\n");
    const auto ammo = l.world->playerState().ammo;
    l.walk(20);
    CHECK(l.world->playerState().weapons[kLauncher]);
    CHECK(l.world->playerState().ammo == ammo);
}

// The fists show their blow for its first 10 ticks, or all of a shorter cooldown, and their idle frame after it.
void testShortFistCooldown(const std::filesystem::path &tmp) {
    // The fists up and idle, then perhaps `punched` ticks from a blow, as drawn over the view.
    const auto drawn = [&](const std::string &ini, int punched) {
        Play p({512}, 0, {thing("player1", 64, 0)});
        if (!ini.empty())
            retune(p, tmp, ini);
        TickInput in;
        in.weapon = kFist;
        p.run(kTicRate, in);
        CHECK(p.world->playerState().weapon == kFist && p.world->playerState().cooldown == 0);
        if (punched > 0) {
            TickInput fire;
            fire.fire = true;
            p.run(1, fire);
            p.run(punched - 1);
        }
        const SpriteSet sprites(p.palette);
        Frame f;
        f.create(320, 200);
        drawWeapon(f, *p.world, sprites, p.palette, 0);
        return f.px;
    };
    const auto idle = drawn("", 0);
    const auto blow = drawn("[weapon:fist]\nframes=FIST_HIT\n", 0);
    CHECK(blow != idle);
    CHECK(drawn("", 3) == blow);
    CHECK(drawn("", 12) == idle);
    CHECK(drawn("[weapon:fist]\ncooldown=8\n", 0) == idle);
    CHECK(drawn("[weapon:fist]\ncooldown=8\n", 3) == blow);
    CHECK(drawn("[weapon:fist]\ncooldown=8\n", 10) == idle);
}

// A thing things.ini makes from a grunt plays as one, in frames and states of its own, and isn't counted when
// its flags say so.
void testNewThingInPlay(const std::filesystem::path &tmp) {
    Play p({512}, 0, {thing("player1", 64, 0), thing("guard", 300, 180)});
    retune(p, tmp, "[guard]\nbase=grunt\nframes=GUARD\nflags=-countkill\nhealth=500\n");
    const Actor *guard = find(p, "guard");
    CHECK(guard != nullptr);
    if (!guard)
        return;
    const ThingDef &d = p.things[guard->def];
    CHECK(guard->health == 500);
    CHECK(p.world->totalKills() == 0);
    p.world->god = true;
    bool fired = false;
    bool own = true;
    for (int i = 0; i < kTicRate * 4; ++i) {
        p.run(1);
        const std::string &frame = p.things.states()[size_t(guard->state)].frame;
        fired = fired || frame == "GUARD_FIRE";
        own = own && frame.rfind("GUARD_", 0) == 0 && guard->state >= d.firstState &&
              guard->state < d.firstState + d.stateCount;
    }
    CHECK(guard->target == 0);
    CHECK(fired);
    CHECK(own);
}

// A guard given a see run of its own in things.ini chases in it, and a save made then goes on as the world saved.
void testStatesInPlay(const std::filesystem::path &tmp) {
    const std::initializer_list<Thing> placed = {thing("player1", 64, 0), thing("guard", 400, 180)};
    const std::string ini = "[guard]\nbase=grunt\nframes=GUARD\nsee=GUARD_RUN1 3 chase, GUARD_RUN2 3 chase, loop\n";
    Play a({512}, 0, placed);
    retune(a, tmp, ini);
    a.world->god = true;
    const Actor *guard = find(a, "guard");
    CHECK(guard != nullptr);
    if (!guard)
        return;
    bool ran = false;
    for (int i = 0; i < kTicRate * 2; ++i) {
        a.run(1);
        ran = ran || a.things.states()[size_t(guard->state)].frame.rfind("GUARD_RUN", 0) == 0;
    }
    CHECK(ran);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);

    Play b({512}, 0, placed);
    retune(b, tmp, ini);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    a.run(100);
    b.run(100);
    const Actor *other = find(b, "guard");
    CHECK(other != nullptr && other->state == guard->state && length(other->pos - guard->pos) < 0.001f);
}

// A run that leads back to itself as it begins doesn't begin itself without end: a chase in a spawn run with no
// one in sight to chase, and a look in a see run that sees the player, each waits out its step instead.
void testStatesComingBack(const std::filesystem::path &tmp) {
    Play p({256, 256}, 64, {thing("player1", 64, 0), thing("sleeper", 450, 0), thing("watcher", 200, 180)});
    retune(p, tmp, "[sleeper]\nbase=grunt\nspawn=SLEEP 5 chase, loop\n[watcher]\nbase=grunt\nsee=WATCH 3 look, loop\n");
    p.world->god = true;
    const Actor *sleeper = find(p, "sleeper");
    const Actor *watcher = find(p, "watcher");
    CHECK(sleeper && watcher);
    if (!sleeper || !watcher)
        return;
    bool watched = false;
    for (int i = 0; i < 40; ++i) {
        p.run(1);
        CHECK(p.things.states()[size_t(sleeper->state)].frame == "SLEEP");
        watched = watched || p.things.states()[size_t(watcher->state)].frame == "WATCH";
    }
    CHECK(watched);
}

// A terminal is read in reach, and not through a wall.
void testTerminal(const std::filesystem::path &) {
    Play near({128}, 0, {thing("player1", 64, 0), thing("terminal", 110, 180, 1)});
    near.use();
    CHECK(near.world->playerState().terminal == 1);
    Play behind({128, 128}, 8, {thing("player1", 100, 0), thing("terminal", 160, 180, 1)});
    behind.use();
    CHECK(behind.world->playerState().terminal == 0);
    // Down in a pit, under the player's feet, it's out of reach; on a shallow step it isn't.
    for (const float floor : {-80.0f, -16.0f}) {
        Play pit({128, 128}, 0, {thing("player1", 100, 0), thing("terminal", 150, 180, 1)});
        for (Sector &sec : pit.level.sectors)
            if (sec.bounds.min.x >= 128)
                sec.floorZ = floor;
        pit.start(kStandard);
        pit.use();
        CHECK(pit.world->playerState().terminal == (floor < -48 ? 0 : 1));
    }
}

// The actor of type `type`, by its place in the world's actors; 0 for none.
size_t actorOf(const Play &p, const char *type) {
    for (size_t i = 1; i < p.world->actors().size(); ++i)
        if (p.things[p.world->actors()[i].def].name == type)
            return i;
    return 0;
}

// Carried items go into the pack, not into effect: one used takes effect as picking it up would, one that would
// do nothing is kept, and the pack is chosen through. It goes on to the next map and into saves; a full pack
// leaves an item where it is, and one the project doesn't carry is dropped.
void testPack(const std::filesystem::path &) {
    Play p({512}, 0,
           {thing("player1", 32, 0), thing("field_kit", 100, 0), thing("field_kit", 140, 0),
            thing("shield_charge", 180, 0)});
    Inventory hurt;
    hurt.health = 80;
    p.world = std::make_unique<World>(p.level, p.things, p.textures, kStandard, hurt, 1234);
    const int kit = p.things.find("field_kit");
    const int charge = p.things.find("shield_charge");
    for (const float x : {100.0f, 140.0f, 180.0f}) {
        p.at(x, 64, 0);
        p.run(1);
    }
    const PlayerState &ps = p.world->playerState();
    CHECK(p.world->player().health == 80 && ps.shieldTics == 0);
    CHECK((ps.pack == std::vector<Carried>{{kit, 2}, {charge, 1}}));
    CHECK(p.world->actors()[actorOf(p, "field_kit")].flags & actorflag::kRemoved);
    TickInput use;
    use.useItem = true;
    p.run(1, use);
    CHECK(p.world->player().health == 100 && ps.pack[0].count == 1 && ps.message == "Used the field kit.");
    p.run(1, use);
    CHECK(ps.pack[0].count == 1 && ps.message == "You don't need the field kit now.");
    TickInput next;
    next.itemCycle = 1;
    p.run(1, next);
    CHECK(ps.chosen == 1);
    p.run(1, use);
    CHECK(ps.shieldTics > 0 && (ps.pack == std::vector<Carried>{{kit, 1}}) && ps.chosen == 0);
    p.run(1, next);
    CHECK(ps.chosen == 0);

    const Inventory carried = p.world->inventory(0);
    CHECK((carried.pack == std::vector<PackItem>{{"field_kit", 1}}));
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    Play b({512}, 0,
           {thing("player1", 32, 0), thing("field_kit", 100, 0), thing("field_kit", 140, 0),
            thing("shield_charge", 180, 0)});
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err() && b.world->playerState().pack == ps.pack && b.world->checksum() == p.world->checksum());

    Inventory full;
    full.pack = {{"field_kit", 9}, {"no_such_thing", 2}, {"clip", 1}};
    Play q({512}, 0, {thing("player1", 32, 0), thing("field_kit", 100, 0)});
    q.world = std::make_unique<World>(q.level, q.things, q.textures, kStandard, full, 1234);
    CHECK((q.world->playerState().pack == std::vector<Carried>{{kit, 9}}));
    q.at(100, 64, 0);
    q.run(1);
    CHECK(!(q.world->actors()[actorOf(q, "field_kit")].flags & actorflag::kRemoved));
    CHECK(q.world->playerState().pack[0].count == 9);
    // Dead, a player's pack is lost with the rest.
    q.level.sectors[0].damage = 1000;
    q.world = std::make_unique<World>(q.level, q.things, q.textures, kStandard, full, 1234);
    q.run(2 * kTicRate);
    CHECK(q.world->player().health <= 0 && q.world->inventory(0).pack.empty());
}

// A carrying floor moves the player, an item and a corpse east with its scroll, a bolted-down turret not at all,
// and stops at a wall; once off it, the player stays put. A floor that only scrolls moves nothing.
void testCarry(const std::filesystem::path &) {
    Play p({256, 256}, 0, {thing("player1", 64, 0), thingAt("clip", 64, 16, 0), thingAt("turret", 160, 112, 0)});
    p.level.sectors[0].flags |= sectorflag::kCarry;
    p.level.sectors[0].floorScroll = {60, 0};
    p.start(kStandard);
    const Actor &clip = p.world->actors()[actorOf(p, "clip")];
    const Actor &turret = p.world->actors()[actorOf(p, "turret")];
    const Vec2 at = turret.pos;
    p.world->god = true;
    p.run(kTicRate);
    CHECK(std::fabs(p.world->player().pos.x - 124) < 1 && std::fabs(p.world->player().pos.y - 64) < 0.01f);
    CHECK(std::fabs(clip.pos.x - 124) < 1 && turret.pos.x == at.x && turret.pos.y == at.y);
    p.run(4 * kTicRate);
    const float off = p.world->player().pos.x;
    CHECK(off >= 256 && off < 260);
    p.run(kTicRate);
    CHECK(p.world->player().pos.x == off);

    Play wall({256}, 0, {thing("player1", 64, 0)});
    wall.level.sectors[0].flags |= sectorflag::kCarry;
    wall.level.sectors[0].floorScroll = {0, -600};
    wall.start(kStandard);
    wall.run(kTicRate);
    CHECK(std::fabs(wall.world->player().pos.y - 16) < 0.5f && wall.world->player().pos.x == 64);

    Play still({256}, 0, {thing("player1", 64, 0)});
    still.level.sectors[0].floorScroll = {60, 0};
    still.start(kStandard);
    still.run(kTicRate);
    CHECK(still.world->player().pos.x == 64);
}

// A turret turns to the player at its own pace, from facing away, and shoots, never moving, not even by a blast;
// one beyond a wall sees no one. One on the ceiling shoots too, and falls when killed. Killed, either counts.
void testTurret(const std::filesystem::path &) {
    Play p({768}, 0, {thing("player1", 64, 0), thing("turret", 400, 0)});
    const size_t tu = actorOf(p, "turret");
    CHECK(tu != 0);
    if (tu == 0)
        return;
    const Actor &t = p.world->actors()[tu];
    const Vec2 at = t.pos;
    p.run(9);
    CHECK(std::fabs(wrapAngle(t.angle)) > 0.05f && std::fabs(wrapAngle(t.angle)) < 0.45f);
    p.run(3 * kTicRate);
    CHECK(std::fabs(wrapAngle(t.angle - kPi)) < 0.3f && p.world->player().health < 100);
    CHECK(p.world->player().health > 0);
    CHECK(t.pos.x == at.x && t.pos.y == at.y);
    arm(p);
    TickInput fire;
    fire.fire = true;
    p.run(3 * kTicRate, fire);
    CHECK(t.pos.x == at.x && t.pos.y == at.y && (t.flags & actorflag::kCorpse));
    CHECK(p.world->playerState().kills == 1);

    Play walled({256, 256}, 16, {thing("player1", 64, 0), thing("turret", 400, 180)});
    walled.run(5 * kTicRate);
    CHECK(walled.world->player().health == 100);

    Play high({768}, 0, {thing("player1", 64, 0), thing("ceiling_turret", 300, 180)});
    const size_t ct = actorOf(high, "ceiling_turret");
    CHECK(ct != 0);
    if (ct == 0)
        return;
    const Actor &c = high.world->actors()[ct];
    CHECK(c.z == 128 - 32);
    high.run(2 * kTicRate);
    CHECK(high.world->player().health < 100 && high.world->player().health > 0 && c.z == 128 - 32);
    arm(high);
    high.run(3 * kTicRate, fire);
    high.run(2 * kTicRate);
    CHECK((c.flags & actorflag::kCorpse) && c.z == 0);
}

// A dripper drops acid on a player under it, and not on one beside it; it waits to fill again between drops. It
// stays at its ceiling, as every hanging thing does: a hanging light too.
void testDripper(const std::filesystem::path &) {
    Play p({256}, 0, {thing("player1", 64, 0), thing("dripper", 160, 0), thing("hanging_light", 200, 0)});
    p.run(kTicRate);
    CHECK(p.world->actors()[actorOf(p, "dripper")].z == 128 - 16);
    CHECK(p.world->actors()[actorOf(p, "hanging_light")].z == 128 - 32);
    p.run(5 * kTicRate);
    CHECK(p.world->player().health == 100);
    const auto drops = [&p] {
        int n = 0;
        for (const Actor &a : p.world->actors())
            if (!(a.flags & actorflag::kRemoved) && p.things[a.def].name == "acid_drop")
                ++n;
        return n;
    };
    p.at(160, 64, 0);
    p.run(1);
    CHECK(drops() <= 1);
    p.run(kTicRate);
    CHECK(p.world->player().health < 100);
    const int once = p.world->player().health;
    // A second and a half to fill: no second drop yet.
    p.run(kTicRate / 2);
    CHECK(p.world->player().health == once && drops() == 0);
    p.run(2 * kTicRate);
    CHECK(p.world->player().health < once);
}

// A character used turns to the player and says its message, as a terminal shows one, until moved from, and counts
// as helped the first time only; one shot dies uncounted as a kill but counted against the player, and says nothing
// more, and a save keeps who's speaking.
void testCharacter(const std::filesystem::path &) {
    Play p({256}, 0, {thing("player1", 64, 0), thing("technician", 110, 90, 1)});
    const size_t tech = actorOf(p, "technician");
    CHECK(tech != 0);
    if (tech == 0)
        return;
    CHECK(p.world->totalPeople() == 1 && p.world->playerState().helped == 0);
    p.use();
    CHECK(p.world->playerState().terminal == 1);
    CHECK(p.world->playerState().speaker == int(tech));
    CHECK(p.world->playerState().helped == 1);
    CHECK(std::fabs(wrapAngle(p.world->actors()[tech].angle - kPi)) < 0.01f);

    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    Play q({256}, 0, {thing("player1", 64, 0), thing("technician", 110, 90, 1)});
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    q.world->sync(load);
    CHECK(!load.err());
    CHECK(q.world->playerState().speaker == int(tech));

    p.walk(2);
    CHECK(p.world->playerState().terminal == 0);
    CHECK(p.world->playerState().speaker == kNone);
    p.at(64, 64, 0);
    p.use();
    CHECK(p.world->playerState().helped == 1);
    p.walk(2);

    // Aim passes it by, but a shot straight at it hits it all the same.
    p.at(64, 64, 0);
    TickInput fire;
    fire.fire = true;
    p.run(kTicRate * 3, fire);
    CHECK(p.world->actors()[tech].flags & actorflag::kCorpse);
    CHECK(p.world->playerState().kills == 0);
    CHECK(p.world->totalKills() == 0);
    CHECK(p.world->playerState().harmed == 1 && p.world->playerState().message.find("staff") != std::string::npos);
    p.run(kTicRate);
    p.use();
    CHECK(p.world->playerState().terminal == 0);

    // Killed as it speaks, it stops: firing doesn't put the message down.
    Play r({256}, 0, {thing("player1", 64, 0), thing("worker", 110, 90, 1)});
    r.use();
    CHECK(r.world->playerState().speaker != kNone);
    r.run(kTicRate * 3, fire);
    CHECK(r.world->actors()[actorOf(r, "worker")].flags & actorflag::kCorpse);
    CHECK(r.world->playerState().speaker == kNone);
    CHECK(r.world->playerState().terminal == 0);
}

// A station gives what the player lacks of its kind, to the full, from its charge; once empty it shows so and gives
// nothing more, and a save keeps its charge.
void testStation(const std::filesystem::path &) {
    Play p({256}, 0, {thing("player1", 64, 0), thing("health_station", 110, 180)});
    const size_t station = actorOf(p, "health_station");
    CHECK(station != 0);
    if (station == 0)
        return;
    const auto &health = p.world->actors()[0].health;
    p.use();
    CHECK(health == 100);
    CHECK(p.world->actors()[station].health == 100);
    CHECK(p.world->playerState().message == "You need nothing from the health station.");

    Inventory hurt;
    hurt.health = 30;
    p.world->carry(hurt);
    p.use();
    CHECK(health == 100);
    CHECK(p.world->actors()[station].health == 30);
    CHECK(p.world->playerState().message == "The health station gave 70, and has 30 left.");
    p.world->carry(hurt);
    p.use();
    CHECK(health == 60);
    CHECK(p.world->actors()[station].health == 0);
    CHECK(p.things.states()[size_t(p.world->actors()[station].state)].frame == "HEALTH_STATION_EMPTY");

    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    p.world->sync(save);
    Play q({256}, 0, {thing("player1", 64, 0), thing("health_station", 110, 180)});
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    q.world->sync(load);
    CHECK(!load.err());
    q.run(1);
    q.use();
    CHECK(q.world->actors()[0].health == 60);
    CHECK(q.world->playerState().message == "The health station is empty.");

    // The ammunition one gives bullets up to what the player can carry.
    Play a({256}, 0, {thing("player1", 64, 0), thing("ammo_station", 110, 180)});
    a.use();
    CHECK(a.world->playerState().ammo[kBullets] == 200);
    CHECK(a.world->actors()[actorOf(a, "ammo_station")].health == 50);
    CHECK(a.world->playerState().ammo[kShells] == 0);
}

// A project's own station gives what gives= says, from the charge health= gives it; gives= on what isn't a station
// is refused, and the thing gives what it gave.
void testOwnStation(const std::filesystem::path &tmp) {
    Play p({256}, 0, {thing("player1", 64, 0), thing("shell_station", 110, 180)});
    retune(p, tmp, "[shell_station]\nbase=ammo_station\ngives=shells\nhealth=8\n");
    p.use();
    CHECK(p.world->playerState().ammo[kShells] == 8);
    CHECK(p.world->playerState().ammo[kBullets] == 50);

    std::ofstream(tmp / "things.ini", std::ios::binary)
        << "[stimpack]\ngives=rockets\n[odd]\nbase=terminal\nkind=station\n";
    ThingCatalog things;
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warnings.size() == 1 && warnings[0].rfind("things.ini line 2: [stimpack] gives: only a station", 0) == 0);
    CHECK(things[things.find("stimpack")].pickup == Pickup::kHealth);
    CHECK(things[things.find("odd")].kind == ThingKind::kStation);
}

// A shot lights the view by its weapon's flash_light while its flash lasts, half on its last tick, a third with Less
// Flashing, and not at all after it, from the fists, or from things.ini's 0; things.ini's out of range is refused.
void testMuzzleLight(const std::filesystem::path &tmp) {
    Play p({256}, 0, {thing("player1", 64, 0)});
    CHECK(muzzleLight(*p.world, false) == 0);
    TickInput fire;
    fire.fire = true;
    p.run(1, fire);
    const WeaponDef &pistol = p.things.weapon(kPistol);
    CHECK(p.world->playerState().flashTics == pistol.flash);
    CHECK(muzzleLight(*p.world, false) == 32);
    CHECK(muzzleLight(*p.world, true) == 10);
    while (p.world->playerState().flashTics > 1)
        p.run(1);
    CHECK(muzzleLight(*p.world, false) == 16);
    p.run(1);
    CHECK(muzzleLight(*p.world, false) == 0);

    TickInput fists;
    fists.weapon = kFist;
    p.run(kTicRate, fists);
    p.run(1, fire);
    CHECK(p.world->playerState().weapon == kFist);
    CHECK(muzzleLight(*p.world, false) == 0);

    std::ofstream(tmp / "things.ini", std::ios::binary)
        << "[weapon:pistol]\nflash_light=300\n[weapon:autorifle]\nflash_light=0\n[weapon:launcher]\nflash_light=200\n";
    ThingCatalog things;
    const auto warnings = things.applyOverrides(tmp / "things.ini");
    CHECK(warnings.size() == 1 && warnings[0].rfind("things.ini line 2: [weapon:pistol] flash_light:", 0) == 0);
    CHECK(things.weapon(kPistol).flashLight == 32);
    CHECK(things.weapon(kRifle).flashLight == 0);
    CHECK(things.weapon(kLauncher).flashLight == 200);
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

// A save keeps textures by name: a world whose textures are numbered otherwise loads it right.
void testSaveTexturesByName(const std::filesystem::path &) {
    Play a("map01");
    const int extra = a.textures.findOrAdd("EXTRA ONE");
    a.level.walls[0].frontSide.middle = extra;
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);

    Play b("map01");
    b.textures.findOrAdd("EXTRA ZERO"); // takes the number EXTRA ONE had
    const int there = b.textures.findOrAdd("EXTRA ONE");
    CHECK(there != extra);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    CHECK(b.level.walls[0].frontSide.middle == there);
}

// A save keeps an actor's state as a place in its thing's states: a project whose things.ini makes another thing
// first, so the states are numbered otherwise, loads it right, and one whose thing has fewer states refuses it.
void testSaveStatesByThing(const std::filesystem::path &tmp) {
    const std::initializer_list<Thing> placed = {thing("player1", 64, 0), thing("guard", 300, 180)};
    Play a({512}, 0, placed);
    retune(a, tmp, "[guard]\nbase=grunt\nframes=GUARD\n");
    a.world->god = true;
    a.run(kTicRate * 2);
    const Actor *saved = find(a, "guard");
    CHECK(saved != nullptr);
    if (!saved)
        return;
    const int place = saved->state - a.things[saved->def].firstState;
    CHECK(place > 0);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);

    Play b({512}, 0, placed);
    retune(b, tmp, "[alpha]\nbase=crawler\n[guard]\nbase=grunt\nframes=GUARD\n");
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    const Actor *loaded = find(b, "guard");
    CHECK(loaded != nullptr);
    if (loaded) {
        CHECK(loaded->state != saved->state);
        CHECK(loaded->state - b.things[loaded->def].firstState == place);
        CHECK(b.things.states()[size_t(loaded->state)].frame == a.things.states()[size_t(saved->state)].frame);
    }

    Play c({512}, 0, placed);
    retune(c, tmp, "[guard]\nbase=lamp\n");
    MemoryReadStream again(out.data());
    Serializer refuse(&again, nullptr);
    c.world->sync(refuse);
    CHECK(refuse.err());
}

// A save damaged anywhere is refused or loads into a world that plays on; never more than that.
void testDamagedSaves(const std::filesystem::path &) {
    Play a("map01");
    a.world->god = true;
    a.at(700, 192, kEast);
    TickInput in;
    in.fire = true;
    a.run(120, in);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    const std::vector<uint8_t> good = out.data();

    Play b("map01");
    int refused = 0;
    const size_t step = std::max<size_t>(1, good.size() / 300);
    for (size_t at = 0; at < good.size(); at += step) {
        std::vector<uint8_t> bad = good;
        bad[at] ^= 0xa5;
        Level level = b.level;
        World world(level, b.things, b.textures, kStandard, Inventory(), 1234);
        MemoryReadStream bytes(std::move(bad));
        Serializer load(&bytes, nullptr);
        world.sync(load);
        if (load.err()) {
            ++refused;
            continue;
        }
        for (int i = 0; i < 10; ++i)
            world.tick(in);
    }
    CHECK(refused > 0);
    // Cut short, it's refused.
    std::vector<uint8_t> half(good.begin(), good.begin() + std::ptrdiff_t(good.size() / 2));
    Level level = b.level;
    World world(level, b.things, b.textures, kStandard, Inventory(), 1234);
    MemoryReadStream bytes(std::move(half));
    Serializer load(&bytes, nullptr);
    world.sync(load);
    CHECK(load.err());
}

// Whether `save`, with its first float `was` made `now`, loads into a fresh `map`.
bool loadsChanged(std::vector<uint8_t> save, float was, float now, const char *map = "map01") {
    uint8_t from[4];
    uint8_t to[4];
    std::memcpy(from, &was, 4);
    std::memcpy(to, &now, 4);
    const auto at = std::search(save.begin(), save.end(), std::begin(from), std::end(from));
    CHECK(at != save.end());
    if (at == save.end())
        return false;
    std::copy(std::begin(to), std::end(to), at);
    Play b(map);
    MemoryReadStream in(std::move(save));
    Serializer load(&in, nullptr);
    b.world->sync(load);
    return !load.err();
}

// A save whose angle, place, speed or pitch is no number, or one no tick could go on with (an angle wrapped a turn
// at a time, a move made in steps), or whose floor damage still to come isn't under 1, is refused rather than played;
// one a map could give is loaded.
void testSaveOutOfReach(const std::filesystem::path &) {
    Play a("map01");
    a.at(700.25f, 192.75f, 0.6875f);
    TickInput in;
    in.look = 0.3125f;
    in.forward = 1;
    a.run(1, in);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    const std::vector<uint8_t> good = out.data();
    const Actor &p = a.world->player();
    const float pitch = a.world->playerState().pitch;
    CHECK(pitch == 0.3125f);
    CHECK(loadsChanged(good, p.angle, p.angle));
    for (const float angle : {1e30f, INFINITY, -INFINITY, NAN})
        CHECK(!loadsChanged(good, p.angle, angle));
    CHECK(loadsChanged(good, p.angle, radians(1e6f))); // a map's thing can face so
    for (const float x : {1e30f, INFINITY, NAN})
        CHECK(!loadsChanged(good, p.pos.x, x));
    CHECK(p.vel.x != 0);
    for (const float speed : {1e30f, NAN})
        CHECK(!loadsChanged(good, p.vel.x, speed));
    for (const float look : {NAN, 1.0f})
        CHECK(!loadsChanged(good, pitch, look));

    Play hurt("map02");
    hurt.world->killAll(); // so that only the floor hurts
    hurt.at(256, 960, kNorth);
    hurt.run(1);
    const float owed = hurt.world->playerState().floorDamage;
    CHECK(owed > 0 && owed < 1);
    MemoryWriteStream hurtOut;
    Serializer hurtSave(nullptr, &hurtOut);
    hurt.world->sync(hurtSave);
    const std::vector<uint8_t> burnt = hurtOut.data();
    CHECK(loadsChanged(burnt, owed, 0.5f, "map02"));
    for (const float left : {1.0f, 5.0f, -0.5f, NAN})
        CHECK(!loadsChanged(burnt, owed, left, "map02"));
}

// A monster's shot that hurts the player keeps when it was, and where the monster was then, for the view's arc;
// a hurting floor, with nobody to point at, keeps nothing.
void testHurtFrom(const std::filesystem::path &) {
    Play p({768}, 0, {thing("player1", 64, 0), thing("grunt", 600, 180)});
    for (int i = 0; i < kTicRate * 10 && p.world->playerState().hurtAt == 0; ++i)
        p.run(1);
    const PlayerState &ps = p.world->playerState();
    CHECK(ps.hurtAt == p.world->time() && ps.damageFlash > 0);
    const Actor *grunt = nullptr;
    for (const Actor &a : p.world->actors())
        if (p.things[a.def].name == "grunt")
            grunt = &a;
    CHECK(grunt != nullptr && length(ps.hurtFrom - grunt->pos) < 1);
    CHECK(ps.attacker != kNone && &p.world->actors()[size_t(ps.attacker)] == grunt);

    Play floor({256}, 0, {thing("player1", 64, 0)});
    floor.level.sectors[0].damage = 20;
    floor.start(kStandard);
    floor.run(kTicRate * 2);
    CHECK(floor.world->player().health < 100 && floor.world->playerState().hurtAt == 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.world",
           {
               {"door", [](const std::filesystem::path &tmp) { testDoor(tmp); }},
               {"door from inside", [](const std::filesystem::path &tmp) { testDoorFromInside(tmp); }},
               {"key door", [](const std::filesystem::path &tmp) { testKeyDoor(tmp); }},
               {"lift", [](const std::filesystem::path &tmp) { testLift(tmp); }},
               {"preview", [](const std::filesystem::path &tmp) { testPreview(tmp); }},
               {"exit switch", [](const std::filesystem::path &tmp) { testExit(tmp); }},
               {"bridge", [](const std::filesystem::path &tmp) { testBridge(tmp); }},
               {"teleport", [](const std::filesystem::path &tmp) { testTeleport(tmp); }},
               {"secret", [](const std::filesystem::path &tmp) { testSecret(tmp); }},
               {"pickup", [](const std::filesystem::path &tmp) { testPickup(tmp); }},
               {"pack", [](const std::filesystem::path &tmp) { testPack(tmp); }},
               {"carry", [](const std::filesystem::path &tmp) { testCarry(tmp); }},
               {"turret", [](const std::filesystem::path &tmp) { testTurret(tmp); }},
               {"dripper", [](const std::filesystem::path &tmp) { testDripper(tmp); }},
               {"score", [](const std::filesystem::path &tmp) { testScore(tmp); }},
               {"recharge", [](const std::filesystem::path &tmp) { testRecharge(tmp); }},
               {"merciless", [](const std::filesystem::path &tmp) { testMerciless(tmp); }},
               {"goggles and cloak", [](const std::filesystem::path &tmp) { testGogglesAndCloak(tmp); }},
               {"damaging floor", [](const std::filesystem::path &tmp) { testDamagingFloor(tmp); }},
               {"shooting", [](const std::filesystem::path &tmp) { testShooting(tmp); }},
               {"monsters wake", [](const std::filesystem::path &tmp) { testMonstersWake(tmp); }},
               {"monster route", [](const std::filesystem::path &tmp) { testMonsterRoute(tmp); }},
               {"steady lights", [](const std::filesystem::path &tmp) { testSteadyLights(tmp); }},
               {"noise reach", [](const std::filesystem::path &tmp) { testNoiseReach(tmp); }},
               {"noise fades", [](const std::filesystem::path &tmp) { testNoiseFades(tmp); }},
               {"noise leads", [](const std::filesystem::path &tmp) { testNoiseLeads(tmp); }},
               {"view bob", [](const std::filesystem::path &tmp) { testViewBob(tmp); }},
               {"flyer climbs", [](const std::filesystem::path &tmp) { testFlyerClimbs(tmp); }},
               {"reaction", [](const std::filesystem::path &tmp) { testReaction(tmp); }},
               {"brute splash", [](const std::filesystem::path &tmp) { testBruteSplash(tmp); }},
               {"knockback", [](const std::filesystem::path &tmp) { testKnockback(tmp); }},
               {"view between ticks", [](const std::filesystem::path &tmp) { testViewBetweenTicks(tmp); }},
               {"view jumps", [](const std::filesystem::path &tmp) { testViewJumps(tmp); }},
               {"view mouse flick", [](const std::filesystem::path &tmp) { testViewMouseFlick(tmp); }},
               {"view mouse teleport", [](const std::filesystem::path &tmp) { testViewMouseTeleport(tmp); }},
               {"view killed teleport", [](const std::filesystem::path &tmp) { testViewKilledTeleport(tmp); }},
               {"planes between ticks", [](const std::filesystem::path &tmp) { testPlanesBetweenTicks(tmp); }},
               {"weapons in data", [](const std::filesystem::path &tmp) { testWeaponsInData(tmp); }},
               {"short fist cooldown", [](const std::filesystem::path &tmp) { testShortFistCooldown(tmp); }},
               {"new thing in play", [](const std::filesystem::path &tmp) { testNewThingInPlay(tmp); }},
               {"states in play", [](const std::filesystem::path &tmp) { testStatesInPlay(tmp); }},
               {"states coming back", [](const std::filesystem::path &tmp) { testStatesComingBack(tmp); }},
               {"terminal", [](const std::filesystem::path &tmp) { testTerminal(tmp); }},
               {"character", [](const std::filesystem::path &tmp) { testCharacter(tmp); }},
               {"station", [](const std::filesystem::path &tmp) { testStation(tmp); }},
               {"own station", [](const std::filesystem::path &tmp) { testOwnStation(tmp); }},
               {"muzzle light", [](const std::filesystem::path &tmp) { testMuzzleLight(tmp); }},
               {"skills", [](const std::filesystem::path &tmp) { testSkills(tmp); }},
               {"save goes on", [](const std::filesystem::path &tmp) { testSaveGoesOn(tmp); }},
               {"save of another map", [](const std::filesystem::path &tmp) { testSaveOfAnotherMap(tmp); }},
               {"save textures by name", [](const std::filesystem::path &tmp) { testSaveTexturesByName(tmp); }},
               {"save states by thing", [](const std::filesystem::path &tmp) { testSaveStatesByThing(tmp); }},
               {"damaged saves", [](const std::filesystem::path &tmp) { testDamagedSaves(tmp); }},
               {"save out of reach", [](const std::filesystem::path &tmp) { testSaveOutOfReach(tmp); }},
               {"hurt from", [](const std::filesystem::path &tmp) { testHurtFrom(tmp); }},
           });
