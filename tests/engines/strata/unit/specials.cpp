// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's wall specials: any trigger with any action and key, as maps
// name them now and as they named them before; played in rooms built
// here, kept in saves, and checked by the editor.

#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

constexpr float kEast = 0;

// A special, for CHECK, which takes braces' commas for its own.
Special made(Trigger t, Action a, KeyColor k = KeyColor::kNone, float speed = 0, float wait = 0) {
    return {t, a, k, speed, wait};
}

Thing thing(const char *type, float x, float y, int tag = 0) {
    Thing t;
    t.type = type;
    t.pos = {x, y};
    t.tag = tag;
    return t;
}

// The textures and things every test shares, as they take a while to make.
struct Kit {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
};

Kit &kit() {
    static Kit k;
    return k;
}

// Four rooms in a row, each 128 square: the player's two (from x 0 and
// 128), the target (from 256, tagged 1) and one beyond it (from 384). The
// opening at x 128 carries the special, its front the player's side; the
// player stands at x 100 facing it.
struct Rooms {
    TextureSet &textures = kit().textures;
    const ThingCatalog &things = kit().things;
    Level level;
    std::unique_ptr<World> world;
    int wall = kNone;   // the opening at x 128
    int target = kNone; // the sector from x 256
    int beyond = kNone; // the sector from x 384

    Rooms() {
        edit::SectorStyle s;
        s.sector.ceilZ = 128;
        s.sector.floorTex = textures.find("FLOOR_TILE");
        s.sector.ceilTex = textures.find("CEIL_TILE");
        s.wall = textures.find("TECH");
        std::string error;
        for (const float x : {0.0f, 128.0f, 256.0f, 384.0f})
            CHECK(edit::drawRectangle(level, {x, 0}, {x + 128, 128}, s, error) != kNone);
        level.info.messages = {"Hello."};
        level.things = {thing("player1", 100, 64)};
        level.rebuild();
        target = level.sectorAt({320, 64});
        beyond = level.sectorAt({448, 64});
        level.sectors[size_t(target)].tag = 1;
        for (size_t i = 0; i < level.walls.size(); ++i) {
            const Wall &w = level.walls[i];
            if (w.twoSided() && level.start(w).x == 128 && level.end(w).x == 128)
                wall = int(i);
        }
        CHECK(wall != kNone);
        if (level.walls[size_t(wall)].front != level.sectorAt({64, 64}))
            edit::flipWall(level, wall);
    }

    Sector &sector(int s) { return level.sectors[size_t(s)]; }
    Wall &special() { return level.walls[size_t(wall)]; }

    void start() {
        world = std::make_unique<World>(level, things, textures, kStandard, Inventory(), 1234);
        world->deafMonsters = true;
    }

    void run(int ticks, TickInput in = {}) const {
        for (int i = 0; i < ticks; ++i)
            world->tick(in);
    }

    // The player back at x 100, facing the special's wall, sets it off as `how` says.
    void setOff(Trigger how) const {
        world->placePlayer({100, 64}, kEast);
        TickInput in;
        switch (how) {
        case Trigger::kWalkOnce:
        case Trigger::kWalkRepeat:
            in.forward = 1;
            for (int i = 0; i < 60 && world->player().pos.x < 136; ++i)
                world->tick(in);
            CHECK(world->player().pos.x >= 136);
            return;
        case Trigger::kUseOnce:
        case Trigger::kUseRepeat:
            in.use = true;
            break;
        case Trigger::kShoot:
        case Trigger::kShootRepeat:
            in.fire = true;
            break;
        default:
            return;
        }
        run(1, in);
        run(1);
    }
};

// What each action does to the target, or the player, once set off: set up before play, then checked.
struct Effect {
    Action action;
    void (*setUp)(Rooms &r);
    bool (*done)(Rooms &r);
};

const Effect kEffects[] = {
    {Action::kDoor, [](Rooms &r) { r.sector(r.target).ceilZ = 0; },
     [](Rooms &r) { return r.sector(r.target).ceilZ > 0; }},
    {Action::kDoorOpen, [](Rooms &r) { r.sector(r.target).ceilZ = 0; },
     [](Rooms &r) { return r.sector(r.target).ceilZ > 0; }},
    {Action::kDoorClose, [](Rooms &) {}, [](Rooms &r) { return r.sector(r.target).ceilZ < 128; }},
    {Action::kLift, [](Rooms &r) { r.sector(r.target).floorZ = 64; },
     [](Rooms &r) { return r.sector(r.target).floorZ < 64; }},
    {Action::kFloorRaise, [](Rooms &r) { r.sector(r.target).floorZ = -64; },
     [](Rooms &r) { return r.sector(r.target).floorZ > -64; }},
    {Action::kFloorLower, [](Rooms &r) { r.sector(r.target).floorZ = 32; },
     [](Rooms &r) { return r.sector(r.target).floorZ < 32; }},
    {Action::kCrusher, [](Rooms &) {}, [](Rooms &r) { return r.sector(r.target).ceilZ < 128; }},
    {Action::kLightsOn, [](Rooms &r) { r.sector(r.target).light = 64; },
     [](Rooms &r) { return r.sector(r.target).light == 192; }},
    {Action::kLightsOff, [](Rooms &r) { r.sector(r.beyond).light = 32; },
     [](Rooms &r) { return r.sector(r.target).light == 32; }},
    {Action::kTeleport, [](Rooms &r) { r.level.things.push_back(thing("teleport_dest", 448, 32, 1)); },
     [](Rooms &r) { return length(r.world->player().pos - Vec2{448, 32}) < 1; }},
    {Action::kExit, [](Rooms &) {}, [](Rooms &r) { return r.world->exit() == Exit::kNormal; }},
    {Action::kSecretExit, [](Rooms &) {}, [](Rooms &r) { return r.world->exit() == Exit::kSecret; }},
    {Action::kTravel, [](Rooms &) {},
     [](Rooms &r) { return r.world->exit() == Exit::kTravel && r.world->travelTo() == 1; }},
    {Action::kMessage, [](Rooms &) {},
     [](Rooms &r) { return r.world->playerState().terminal == 1 || r.world->playerState().message == "Hello."; }},
};

const Trigger kTriggers[] = {Trigger::kWalkOnce,  Trigger::kWalkRepeat, Trigger::kUseOnce,
                             Trigger::kUseRepeat, Trigger::kShoot,      Trigger::kShootRepeat};

// Every action works by every trigger, and the ones that go once are used up.
void testEveryPairing(const std::filesystem::path &) {
    for (const Effect &e : kEffects)
        for (const Trigger t : kTriggers) {
            Rooms r;
            r.special().special = {t, e.action};
            r.special().tag = 1;
            e.setUp(r);
            r.start();
            CHECK(!e.done(r));
            r.setOff(t);
            r.run(30);
            if (!e.done(r))
                test::fail(std::string(actionName(e.action)) + " by " + triggerName(t) + " did nothing");
            CHECK(bool(r.special().special) == repeats(t));
        }
}

// A shoot wall is set off by a hit-scan shot of the player's passing through its opening, but by a bolt or
// rocket only hitting it: here above the opening, the room past it brought down to 16 high.
void testShotThrough(const std::filesystem::path &) {
    for (const int weapon : {int(kPistol), int(kPlasmaGun), int(kLauncher)})
        for (const bool through : {true, false}) {
            Rooms r;
            r.special().special = {Trigger::kShoot, Action::kDoorOpen};
            r.special().tag = 1;
            r.sector(r.target).ceilZ = 0;
            if (!through)
                r.sector(r.level.sectorAt({192, 64})).ceilZ = 16;
            Inventory inv;
            inv.weapons.fill(true);
            inv.ammo.fill(50);
            inv.weapon = weapon;
            r.world = std::make_unique<World>(r.level, r.things, r.textures, kStandard, inv, 1234);
            r.world->deafMonsters = true;
            r.world->god = true;
            r.world->placePlayer({100, 64}, kEast);
            TickInput in;
            in.fire = true;
            r.run(1, in);
            const auto &actors = r.world->actors();
            CHECK(weapon == kPistol || std::any_of(actors.begin(), actors.end(), [&](const Actor &a) {
                      return r.world->catalog()[a.def].kind == ThingKind::kProjectile;
                  }));
            r.run(60);
            const bool opened = r.sector(r.target).ceilZ > 0;
            if (opened != (weapon == kPistol || !through))
                test::fail("weapon " + std::to_string(weapon) + (through ? " through" : " at") +
                           " the opening: " + (opened ? "opened" : "nothing"));
        }
}

// Set off again, a repeating special does it again; one that goes once doesn't.
void testRepeats(const std::filesystem::path &) {
    for (const Trigger t : kTriggers) {
        Rooms r;
        r.special().special = {t, Action::kLift};
        r.special().tag = 1;
        r.sector(r.target).floorZ = 64;
        r.start();
        r.setOff(t);
        r.run(30);
        CHECK(r.sector(r.target).floorZ < 64);
        r.run(kTicRate * 5); // down, its wait, and up
        CHECK(r.sector(r.target).floorZ == 64);
        r.setOff(t);
        r.run(30);
        CHECK((r.sector(r.target).floorZ < 64) == repeats(t));
    }
}

// A key on any trigger wants the keycard, and works once it's carried.
void testKeys(const std::filesystem::path &) {
    for (const Trigger t : {Trigger::kWalkOnce, Trigger::kUseOnce, Trigger::kShoot}) {
        Rooms r;
        r.special().special = {t, Action::kFloorRaise, KeyColor::kYellow};
        r.special().tag = 1;
        r.sector(r.target).floorZ = -64;
        r.start();
        r.setOff(t);
        r.run(30);
        CHECK(r.sector(r.target).floorZ == -64);
        CHECK(r.world->playerState().message.find("yellow keycard") != std::string::npos);
        CHECK(r.special().special);
        r.world->giveAll();
        r.setOff(t);
        r.run(30);
        CHECK(r.sector(r.target).floorZ > -64);
    }
}

// What a mover has done, `ticks` after it's set off by using the wall, with the special's speed and wait.
template<typename Measure>
float after(Action action, float speed, float wait, int ticks, void (*setUp)(Rooms &), Measure measure) {
    Rooms r;
    r.special().special = {Trigger::kUseRepeat, action, KeyColor::kNone, speed, wait};
    r.special().tag = 1;
    setUp(r);
    r.start();
    r.setOff(Trigger::kUseRepeat);
    r.run(ticks - 2);
    return measure(r);
}

// A wall's own speed moves its doors, lifts, floors and crushers, and scrolls its texture, that fast.
void testSpeed(const std::filesystem::path &) {
    auto closed = [](Rooms &r) { r.sector(r.target).ceilZ = 0; };
    auto ceiling = [](Rooms &r) { return r.sector(r.target).ceilZ; };
    auto floor = [](Rooms &r) { return r.sector(r.target).floorZ; };
    // 240 a second is 4 units a tick: open in 31 ticks, where the door's own 2 a tick takes 62.
    CHECK(after(Action::kDoor, 240, 0, 32, closed, ceiling) == 124);
    CHECK(after(Action::kDoor, 0, 0, 32, closed, ceiling) < 70);
    CHECK(after(Action::kDoorOpen, 240, 0, 32, closed, ceiling) == 124);
    CHECK(after(Action::kDoorClose, 240, 0, 32, [](Rooms &) {}, ceiling) == 0);
    CHECK(after(Action::kDoorClose, 0, 0, 32, [](Rooms &) {}, ceiling) > 0);
    auto high = [](Rooms &r) { r.sector(r.target).floorZ = 64; };
    CHECK(after(Action::kLift, 600, 0, 8, high, floor) == 0);
    CHECK(after(Action::kLift, 0, 0, 8, high, floor) > 40);
    auto pit = [](Rooms &r) { r.sector(r.target).floorZ = -64; };
    CHECK(after(Action::kFloorRaise, 600, 0, 8, pit, floor) == 0);
    CHECK(after(Action::kFloorRaise, 0, 0, 8, pit, floor) < -50);
    CHECK(after(Action::kFloorLower, 600, 0, 8, high, floor) == 0);
    CHECK(after(Action::kCrusher, 120, 0, 12, [](Rooms &) {}, ceiling) < 110);
    CHECK(after(Action::kCrusher, 0, 0, 12, [](Rooms &) {}, ceiling) > 115);

    // A scroll's speed is in texels a second.
    for (const float speed : {120.0f, 0.0f}) {
        Rooms r;
        Wall &w = r.level.walls[0];
        w.special = {Trigger::kNone, Action::kScroll, KeyColor::kNone, speed};
        r.start();
        r.run(30);
        CHECK(std::fabs(w.frontSide.offsetX - (speed > 0 ? 60.0f : 18.0f)) < 0.01f);
    }
}

// A wall's own wait holds its doors open and its lifts down that long.
void testWait(const std::filesystem::path &) {
    auto closed = [](Rooms &r) { r.sector(r.target).ceilZ = 0; };
    auto ceiling = [](Rooms &r) { return r.sector(r.target).ceilZ; };
    // Open in 62 ticks, a second's wait and 62 ticks to close; its own wait is 4 seconds.
    CHECK(after(Action::kDoor, 0, 1, 200, closed, ceiling) == 0);
    CHECK(after(Action::kDoor, 0, 0, 200, closed, ceiling) == 124);
    auto high = [](Rooms &r) { r.sector(r.target).floorZ = 64; };
    auto floor = [](Rooms &r) { return r.sector(r.target).floorZ; };
    // Down in 26 ticks, half a second and up in 26 more; its own wait is 3 seconds.
    CHECK(after(Action::kLift, 0, 0.5f, 100, high, floor) == 64);
    CHECK(after(Action::kLift, 0, 0, 100, high, floor) == 0);
    // Both together.
    CHECK(after(Action::kLift, 640, 0.25f, 40, high, floor) == 64);
}

// A mover saved midway goes on at the speed and wait it started with, whatever its wall has after.
void testMoverSaved(const std::filesystem::path &) {
    Rooms a;
    a.special().special = {Trigger::kUseRepeat, Action::kLift, KeyColor::kNone, 60, 0.5f};
    a.special().tag = 1;
    a.sector(a.target).floorZ = 64;
    Rooms b;
    b.level = a.level;
    a.start();
    b.start();
    a.setOff(Trigger::kUseRepeat);
    a.run(70); // down at 64 ticks, waiting until 94
    CHECK(a.sector(a.target).floorZ == 0);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    CHECK(b.special().special == a.special().special);
    b.special().special.speed = 0;
    b.special().special.wait = 0;
    for (int i = 0; i < 60; ++i) {
        a.run(1);
        b.run(1);
        CHECK(a.sector(a.target).floorZ == b.sector(b.target).floorZ);
    }
    CHECK(b.sector(b.target).floorZ > 0);
}

// Speeds and waits out of range in a save are refused, a wall's and a mover's alike.
void testBadSavedPace(const std::filesystem::path &) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (const auto &[speed, wait] : std::initializer_list<std::pair<float, float>>{
             {-1, 0}, {0.5f, 0}, {5000, 0}, {nan, 0}, {0, -1}, {0, 0.001f}, {0, 4000}, {0, nan}}) {
        Rooms a;
        a.start();
        a.level.walls[0].special = {Trigger::kUseOnce, Action::kLift, KeyColor::kNone, speed, wait};
        MemoryWriteStream out;
        Serializer save(nullptr, &out);
        a.world->sync(save);
        Rooms b;
        b.start();
        MemoryReadStream in(out.data());
        Serializer load(&in, nullptr);
        b.world->sync(load);
        CHECK(load.err());
    }

    // A lift waiting 3333 seconds holds 199980 ticks: found in the save, and made too long or less than none.
    for (const int32_t bad : {-1, 3600 * kTicRate + 1}) {
        Rooms a;
        a.special().special = {Trigger::kUseRepeat, Action::kLift, KeyColor::kNone, 0, 3333};
        a.special().tag = 1;
        a.sector(a.target).floorZ = 64;
        a.start();
        a.setOff(Trigger::kUseRepeat);
        MemoryWriteStream out;
        Serializer save(nullptr, &out);
        a.world->sync(save);
        std::vector<uint8_t> bytes = out.data();
        const uint8_t hold[] = {0x2c, 0x0d, 0x03, 0x00};
        std::vector<size_t> at;
        for (size_t i = 0; i + 4 <= bytes.size(); ++i)
            if (std::equal(hold, hold + 4, bytes.begin() + std::ptrdiff_t(i)))
                at.push_back(i);
        CHECK(at.size() == 1);
        if (at.size() != 1)
            continue;
        for (int i = 0; i < 4; ++i)
            bytes[at[0] + size_t(i)] = uint8_t(uint32_t(bad) >> (8 * i));
        Rooms b;
        b.level = a.level;
        b.start();
        MemoryReadStream in(std::move(bytes));
        Serializer load(&in, nullptr);
        b.world->sync(load);
        CHECK(load.err());
    }
}

// The west wall of the player's room, one-sided: a wall nothing crosses, to set off by killing.
int westWall(const Rooms &r) {
    for (size_t i = 0; i < r.level.walls.size(); ++i)
        if (r.level.start(r.level.walls[i]).x == 0 && r.level.end(r.level.walls[i]).x == 0)
            return int(i);
    return kNone;
}

// Whether every monster with `tag` is dead.
bool allDead(const World &world, int tag) {
    for (const Actor &a : world.actors())
        if (a.tag == tag && world.catalog()[a.def].kind == ThingKind::kMonster &&
            !(a.flags & (actorflag::kCorpse | actorflag::kRemoved)))
            return false;
    return true;
}

// Rooms with grunts tagged 1, facing away from the player so they keep still, and the west wall set off when
// they're killed to raise the target's floor, sunk to -64.
struct KillRooms : Rooms {
    int killed = kNone;

    explicit KillRooms(std::initializer_list<Vec2> grunts) {
        for (const Vec2 at : grunts)
            level.things.push_back(thing("grunt", at.x, at.y, 1));
        killed = westWall(*this);
        CHECK(killed != kNone);
        level.walls[size_t(killed)].special = {Trigger::kKilled, Action::kFloorRaise};
        level.walls[size_t(killed)].tag = 1;
        sector(target).floorZ = -64;
    }

    void start() {
        Rooms::start();
        world->god = true;
    }
    bool fired() { return sector(target).floorZ > -64; }
    bool armed() { return bool(level.walls[size_t(killed)].special); }
};

// Every action is set off by its tagged monsters all dying, and only by that: once, and used up. A key does
// nothing, as the player needn't be the killer.
void testKilledPairing(const std::filesystem::path &) {
    for (const Effect &e : kEffects) {
        Rooms r;
        r.special().special = {Trigger::kKilled, e.action, KeyColor::kRed};
        r.special().tag = 1;
        r.level.things.push_back(thing("grunt", 448, 100, 1));
        e.setUp(r);
        r.start();
        for (const Trigger t : {Trigger::kWalkOnce, Trigger::kUseOnce, Trigger::kShoot})
            r.setOff(t);
        r.run(30);
        if (e.done(r) || !r.special().special)
            test::fail(std::string(actionName(e.action)) + " went off with its monster alive");
        r.world->placePlayer({100, 64}, kEast);
        r.world->killAll();
        CHECK(!r.special().special);
        r.run(30);
        if (!e.done(r))
            test::fail(std::string(actionName(e.action)) + " by killed did nothing");
    }
}

// However the last tagged monster dies, its walls go off; not before.
void testKilledCauses(const std::filesystem::path &) {
    {
        // A lamp tagged 1 is no monster, so it needn't die.
        KillRooms r({{448, 64}});
        r.level.things.push_back(thing("lamp", 300, 16, 1));
        r.start();
        for (int i = 0; i < 20 * kTicRate && !allDead(*r.world, 1); ++i) {
            TickInput in;
            in.fire = true;
            r.world->tick(in);
            if (!allDead(*r.world, 1))
                CHECK(r.armed());
        }
        CHECK(allDead(*r.world, 1));
        r.run(30);
        if (!r.fired())
            test::fail("shot dead: nothing");
    }
    {
        // The barrel's tag 1 doesn't count: it's no monster.
        KillRooms r({{448, 104}});
        r.level.things.push_back(thing("barrel", 400, 64, 1));
        r.start();
        TickInput in;
        in.fire = true;
        for (int i = 0; i < 5 * kTicRate && !allDead(*r.world, 1); ++i) {
            r.world->tick(in);
            if (!allDead(*r.world, 1))
                CHECK(r.armed());
        }
        CHECK(allDead(*r.world, 1));
        r.run(30);
        if (!r.fired())
            test::fail("splash: nothing");
    }
    {
        KillRooms r({{448, 64}});
        r.sector(r.beyond).tag = 2;
        r.special().special = {Trigger::kUseOnce, Action::kCrusher};
        r.special().tag = 2;
        r.start();
        r.setOff(Trigger::kUseOnce);
        for (int i = 0; i < 20 * kTicRate && !allDead(*r.world, 1); ++i) {
            r.run(1);
            if (!allDead(*r.world, 1))
                CHECK(r.armed());
        }
        CHECK(allDead(*r.world, 1));
        r.run(30);
        if (!r.fired())
            test::fail("crushed: nothing");
    }
    {
        KillRooms r({{448, 64}});
        r.level.things.push_back(thing("teleport_dest", 448, 64, 2));
        r.special().special = {Trigger::kWalkOnce, Action::kTeleport};
        r.special().tag = 2;
        r.start();
        r.setOff(Trigger::kWalkOnce);
        CHECK(length(r.world->player().pos - Vec2{448, 64}) < 1);
        CHECK(allDead(*r.world, 1));
        r.run(30);
        if (!r.fired())
            test::fail("telefragged: nothing");
    }
}

// Two tagged monsters: the first death sets nothing off, the second does. A killed wall can set off another,
// its teleport's telefrag killing the next tag's last.
void testKilledLast(const std::filesystem::path &) {
    KillRooms r({{448, 64}, {300, 100}});
    r.sector(r.beyond).tag = 2;
    r.special().special = {Trigger::kUseOnce, Action::kCrusher};
    r.special().tag = 2;
    r.start();
    r.setOff(Trigger::kUseOnce);
    const Actor &first = r.world->actors()[1];
    for (int i = 0; i < 20 * kTicRate && !(first.flags & actorflag::kCorpse); ++i)
        r.run(1);
    CHECK(first.flags & actorflag::kCorpse);
    r.run(30);
    CHECK(!r.fired());
    CHECK(r.armed());
    r.world->killAll();
    r.run(30);
    CHECK(r.fired());

    // Grunt 2 dies by a teleport the death of grunt 1 sets off; that sets off the floor.
    KillRooms c({{200, 104}});
    c.level.things.push_back(thing("grunt", 448, 64, 2));
    c.level.things.push_back(thing("teleport_dest", 448, 64, 1));
    c.level.walls[size_t(c.killed)].tag = 2;
    c.sector(c.target).tag = 2;
    c.special().special = {Trigger::kKilled, Action::kTeleport};
    c.special().tag = 1;
    c.start();
    TickInput in;
    in.fire = true;
    c.world->placePlayer({100, 104}, kEast);
    for (int i = 0; i < 20 * kTicRate && !allDead(*c.world, 1); ++i)
        c.world->tick(in);
    CHECK(allDead(*c.world, 1));
    CHECK(length(c.world->player().pos - Vec2{448, 64}) < 1);
    CHECK(allDead(*c.world, 2));
    CHECK(!c.armed());
    c.run(30);
    CHECK(c.fired());

    // One that does nothing then, a floor already down, is used up all the same.
    KillRooms d({{448, 64}});
    d.level.walls[size_t(d.killed)].special.action = Action::kFloorLower;
    d.start();
    d.world->killAll();
    CHECK(!d.armed());
}

// Use taken as held, as on coming to a floor, sets off nothing until it's let go: the press that travelled doesn't
// travel again from a panel the player arrives before.
void testHeldUse(const std::filesystem::path &) {
    Rooms r;
    r.special().special = {Trigger::kUseRepeat, Action::kTravel};
    r.special().tag = 2;
    r.start();
    r.world->holdUse();
    r.world->placePlayer({100, 64}, kEast);
    TickInput use;
    use.use = true;
    r.run(5, use);
    CHECK(r.world->exit() == Exit::kNone);
    r.run(1);
    r.run(1, use);
    CHECK(r.world->exit() == Exit::kTravel && r.world->travelTo() == 2);
    r.world->stay();
    CHECK(r.world->exit() == Exit::kNone);
}

// Dying starts the map again, so a death while the player lies dead sets nothing off: a killed exit doesn't
// end the map, nor a killed teleport move the body.
void testKilledPlayerDead(const std::filesystem::path &) {
    for (const Action action : {Action::kExit, Action::kTeleport, Action::kTravel}) {
        KillRooms r({{448, 64}});
        r.level.walls[size_t(r.killed)].special = {Trigger::kKilled, action};
        r.level.things.push_back(thing("teleport_dest", 448, 32, 1));
        r.sector(r.level.sectorAt({64, 64})).damage = 1000;
        r.Rooms::start();
        for (int i = 0; i < 5 * kTicRate && r.world->player().health > 0; ++i)
            r.run(1);
        CHECK(r.world->player().health <= 0);
        const Vec2 at = r.world->player().pos;
        r.world->killAll();
        r.run(30);
        CHECK(allDead(*r.world, 1));
        if (r.world->exit() != Exit::kNone)
            test::fail("a killed exit ended the map with the player dead");
        if (length(r.world->player().pos - at) > 1)
            test::fail("a killed teleport moved the dead player");
    }
}

// Nothing else goes off for a dead player either: not its body sliding over a walk exit or teleport, nor a
// bolt fired as it died hitting a shoot exit. Alive, the same slide and bolt set them off.
void testDeadPlayer(const std::filesystem::path &) {
    auto make = [](Rooms &r, int weapon) {
        r.sector(r.level.sectorAt({64, 64})).damage = 1000;
        Inventory inv;
        inv.health = 1;
        inv.weapons.fill(true);
        inv.ammo.fill(50);
        inv.weapon = weapon;
        r.world = std::make_unique<World>(r.level, r.things, r.textures, kStandard, inv, 1234);
        r.world->god = true;
    };
    for (const Action action : {Action::kExit, Action::kTeleport})
        for (const bool dead : {false, true}) {
            Rooms r;
            r.special().special = {Trigger::kWalkOnce, action};
            r.special().tag = 1;
            r.level.things.push_back(thing("teleport_dest", 448, 64, 1));
            make(r, kPistol);
            r.world->placePlayer({20, 64}, kEast);
            TickInput in;
            in.forward = 1;
            in.run = true;
            for (int i = 0; i < kTicRate && r.world->player().pos.x < 80; ++i)
                r.world->tick(in);
            r.world->god = !dead;
            r.run(1);
            CHECK((r.world->player().health <= 0) == dead);
            CHECK(r.world->player().pos.x < 128);
            r.run(2 * kTicRate);
            const bool sent = r.world->player().pos.x > 384;
            if (!sent)
                CHECK(r.world->player().pos.x > 136);
            if ((r.world->exit() != Exit::kNone || sent) != !dead)
                test::fail(std::string("walk ") + actionName(action) +
                           (dead ? " went off for the sliding body" : " didn't go off for the player"));
        }
    for (const bool dead : {false, true}) {
        Rooms r;
        r.special().special = {Trigger::kShoot, Action::kExit};
        // Low enough beyond that the bolt hits the wall, as one through the opening sets nothing off.
        r.sector(r.level.sectorAt({192, 64})).ceilZ = 16;
        make(r, kPlasmaGun);
        r.world->god = !dead;
        r.world->placePlayer({20, 64}, kEast);
        TickInput in;
        in.fire = true;
        r.run(1, in);
        CHECK((r.world->player().health <= 0) == dead);
        CHECK(r.world->exit() == Exit::kNone);
        r.run(60);
        if ((r.world->exit() != Exit::kNone) != !dead)
            test::fail(dead ? "a bolt ended the map after the player died" : "a bolt didn't end the map");
    }
}

// Set off by a player who dies in the same tick, here crossing a walk exit into a room that kills at once, an
// exit doesn't end the map: dying starts it again.
void testExitAsDying(const std::filesystem::path &) {
    for (const bool dies : {false, true}) {
        Rooms r;
        r.special().special = {Trigger::kWalkOnce, Action::kExit};
        r.sector(r.level.sectorAt({192, 64})).damage = 1000;
        Inventory inv;
        inv.health = 1;
        r.world = std::make_unique<World>(r.level, r.things, r.textures, kStandard, inv, 1234);
        r.world->god = !dies;
        r.world->placePlayer({100, 64}, kEast);
        TickInput in;
        in.forward = 1;
        for (int i = 0; i < kTicRate && r.world->player().pos.x < 128; ++i)
            r.world->tick(in);
        CHECK(r.world->player().pos.x >= 128);
        CHECK((r.world->player().health <= 0) == dies);
        if ((r.world->exit() != Exit::kNone) == dies)
            test::fail(dies ? "the exit ended the map for a player who died crossing it" : "the exit didn't go off");
    }
}

// A dead player's body sliding into a secret room finds nothing; alive, the same slide finds it.
void testDeadSecret(const std::filesystem::path &) {
    for (const bool dead : {false, true}) {
        Rooms r;
        const int secret = r.level.sectorAt({192, 64});
        r.sector(secret).flags |= sectorflag::kSecret;
        r.sector(r.level.sectorAt({64, 64})).damage = 1000;
        Inventory inv;
        inv.health = 1;
        r.world = std::make_unique<World>(r.level, r.things, r.textures, kStandard, inv, 1234);
        r.world->god = true;
        r.world->placePlayer({20, 64}, kEast);
        TickInput in;
        in.forward = 1;
        in.run = true;
        for (int i = 0; i < kTicRate && r.world->player().pos.x < 80; ++i)
            r.world->tick(in);
        r.world->god = !dead;
        r.run(1);
        CHECK((r.world->player().health <= 0) == dead);
        CHECK(r.world->player().pos.x < 128);
        r.run(2 * kTicRate);
        CHECK(r.world->player().pos.x > 136);
        if ((r.world->playerState().secrets == 1) == dead)
            test::fail(dead ? "the dead player's body found a secret" : "the player didn't find the secret");
    }
}

// With no monster tagged so, at the skill played, a killed wall never goes off; nor for another tag's.
void testKilledNever(const std::filesystem::path &) {
    {
        KillRooms r({});
        r.level.things.push_back(thing("barrel", 400, 64, 1));
        r.level.things.push_back(thing("grunt", 448, 104, 2));
        r.start();
        TickInput in;
        in.fire = true;
        r.run(3 * kTicRate, in);
        r.world->killAll();
        r.run(30);
        CHECK(!r.fired());
        CHECK(r.armed());
    }
    {
        KillRooms r({{448, 64}});
        r.level.things.back().flags = thingflag::kHard;
        r.start();
        CHECK(allDead(*r.world, 1));
        r.world->killAll();
        r.run(30);
        CHECK(!r.fired());
    }
}

// Saved with one of two tagged monsters dead, the game goes off when the other dies after loading; saved after,
// it's used up.
void testKilledSaved(const std::filesystem::path &) {
    KillRooms a({{448, 64}, {300, 100}});
    a.sector(a.beyond).tag = 2;
    a.special().special = {Trigger::kUseOnce, Action::kCrusher};
    a.special().tag = 2;
    KillRooms b({});
    b.level = a.level;
    KillRooms c({});
    c.level = a.level;
    a.start();
    b.start();
    c.start();
    a.setOff(Trigger::kUseOnce);
    for (int i = 0; i < 20 * kTicRate && !(a.world->actors()[1].flags & actorflag::kCorpse); ++i)
        a.run(1);
    CHECK(a.world->actors()[1].flags & actorflag::kCorpse);
    auto copy = [&](KillRooms &to) {
        MemoryWriteStream out;
        Serializer save(nullptr, &out);
        a.world->sync(save);
        MemoryReadStream in(out.data());
        Serializer load(&in, nullptr);
        to.world->sync(load);
        CHECK(!load.err());
    };
    copy(b);
    CHECK(b.armed());
    b.run(30);
    CHECK(!b.fired());
    b.world->killAll();
    b.run(30);
    CHECK(b.fired());

    a.world->killAll();
    copy(c);
    CHECK(!c.armed());
    CHECK(c.sector(c.target).floorZ == a.sector(a.target).floorZ);
}

// A one-room map with `keys` on its first wall.
Error readWall(const std::string &keys, Level &out) {
    return parseMap("strata-map 1\nvertex 0 0\nvertex 64 0\nvertex 64 64\nvertex 0 64\n"
                    "sector floor=0 ceiling=128 floortex=F ceiltex=C light=160\n"
                    "wall 0 1 front=0 " +
                        keys + "\nwall 1 2 front=0\nwall 2 3 front=0\nwall 3 0 front=0\n",
                    kit().textures, out);
}

// What the first wall's special is written as.
std::string writtenAs(const Level &level) {
    const std::string text = writeMap(level, kit().textures);
    const size_t at = text.find("wall 0 1 front=0");
    const size_t end = text.find(" fu=", at);
    return at == std::string::npos || end == std::string::npos ? "" : text.substr(at + 17, end - at - 17);
}

// The names maps gave specials before trigger= and key= read as they always did, and are written the new way.
void testOldNames(const std::filesystem::path &) {
    const std::pair<const char *, const char *> kOld[] = {
        {"door", "special=door"},
        {"door_red", "special=door key=red"},
        {"door_blue", "special=door key=blue"},
        {"door_yellow", "special=door key=yellow"},
        {"door_open_switch", "special=door_open"},
        {"door_open_walk", "special=door_open trigger=walk_once"},
        {"door_close_walk", "special=door_close"},
        {"door_open_shoot", "special=door_open trigger=shoot_once"},
        {"lift", "special=lift"},
        {"lift_walk", "special=lift trigger=walk_repeat"},
        {"floor_raise_switch", "special=floor_raise"},
        {"floor_lower_switch", "special=floor_lower"},
        {"floor_raise_walk", "special=floor_raise trigger=walk_once"},
        {"floor_lower_walk", "special=floor_lower trigger=walk_once"},
        {"crusher_walk", "special=crusher"},
        {"lights_on_switch", "special=lights_on"},
        {"lights_off_switch", "special=lights_off"},
        {"lights_off_walk", "special=lights_off trigger=walk_once"},
        {"teleport", "special=teleport"},
        {"exit", "special=exit"},
        {"exit_walk", "special=exit trigger=walk_once"},
        {"exit_secret", "special=exit_secret"},
        {"message", "special=message"},
        {"message_walk", "special=message trigger=walk_once"},
        {"scroll", "special=scroll"},
        {"door_open_red_switch", "special=door_open key=red"},
        {"door_open_blue_switch", "special=door_open key=blue"},
        {"door_open_yellow_switch", "special=door_open key=yellow"},
    };
    CHECK(std::size(kOld) == lineSpecials().size());
    for (size_t i = 0; i < std::size(kOld) && i < lineSpecials().size(); ++i) {
        const auto &[name, now] = kOld[i];
        Level old;
        Level back;
        CHECK(!readWall(std::string("special=") + name, old));
        CHECK(writtenAs(old) == now);
        CHECK(!readWall(now, back));
        CHECK(back.walls[0].special == old.walls[0].special);
        CHECK(old.walls[0].special == lineSpecials()[i].special());
    }
    // As the old table had them: the use, walk and shoot of each, and its key.
    Level level;
    CHECK(!readWall("special=door_red", level));
    CHECK(level.walls[0].special == made(Trigger::kUseRepeat, Action::kDoor, KeyColor::kRed));
    CHECK(!readWall("special=lift_walk", level));
    CHECK(level.walls[0].special == made(Trigger::kWalkRepeat, Action::kLift));
    CHECK(!readWall("special=door_open_shoot", level));
    CHECK(level.walls[0].special == made(Trigger::kShoot, Action::kDoorOpen));
    CHECK(!readWall("special=exit", level));
    CHECK(level.walls[0].special == made(Trigger::kUseOnce, Action::kExit));
    CHECK(!readWall("special=scroll", level));
    CHECK(level.walls[0].special == made(Trigger::kNone, Action::kScroll));
}

// The new form: any trigger and key with any action, wherever written on the line, and read back as written.
void testNewForm(const std::filesystem::path &) {
    Level level;
    CHECK(!readWall("special=lift trigger=shoot_repeat key=blue", level));
    CHECK(level.walls[0].special == made(Trigger::kShootRepeat, Action::kLift, KeyColor::kBlue));
    CHECK(writtenAs(level) == "special=lift trigger=shoot_repeat key=blue");
    CHECK(!readWall("key=red trigger=use_once special=crusher", level));
    CHECK(level.walls[0].special == made(Trigger::kUseOnce, Action::kCrusher, KeyColor::kRed));
    // An old name's trigger and key changed by the keys beside it.
    CHECK(!readWall("special=door_red trigger=walk_once key=none", level));
    CHECK(level.walls[0].special == made(Trigger::kWalkOnce, Action::kDoor));
    CHECK(!readWall("special=none", level));
    CHECK(!level.walls[0].special);
    CHECK(!readWall("special=lights_off trigger=killed", level));
    CHECK(level.walls[0].special == made(Trigger::kKilled, Action::kLightsOff));
    CHECK(writtenAs(level) == "special=lights_off trigger=killed");
    // Its own speed and wait, to their least and most.
    CHECK(!readWall("special=door speed=240 wait=1.5", level));
    CHECK(level.walls[0].special == made(Trigger::kUseRepeat, Action::kDoor, KeyColor::kNone, 240, 1.5f));
    CHECK(writtenAs(level) == "special=door speed=240 wait=1.5");
    CHECK(!readWall("special=lift speed=1 wait=0.01", level));
    CHECK(writtenAs(level) == "special=lift speed=1 wait=0.01");
    CHECK(!readWall("special=lift speed=4096 wait=3600", level));
    CHECK(writtenAs(level) == "special=lift speed=4096 wait=3600");
    // Where a floor or ceiling goes, and monsters.
    CHECK(!readWall("special=floor_raise to=highest monsters=1", level));
    Special highest = made(Trigger::kUseOnce, Action::kFloorRaise);
    highest.to = MoveTo::kHighest;
    highest.monsters = true;
    CHECK(level.walls[0].special == highest);
    CHECK(writtenAs(level) == "special=floor_raise to=highest monsters=1");
    CHECK(!readWall("by=32.5 special=ceiling_lower", level));
    CHECK(level.walls[0].special.to == MoveTo::kBy && level.walls[0].special.by == 32.5f);
    CHECK(writtenAs(level) == "special=ceiling_lower by=32.5");
    CHECK(!readWall("special=floor_raise to=ceiling", level));
    CHECK(writtenAs(level) == "special=floor_raise to=ceiling");
    CHECK(!readWall("special=ceiling_raise to=next monsters=0", level));
    CHECK(writtenAs(level) == "special=ceiling_raise to=next");
    CHECK(!readWall("special=stairs by=8", level));
    CHECK(writtenAs(level) == "special=stairs by=8");
    CHECK(!readWall("special=elevator to=lowest", level));
    CHECK(writtenAs(level) == "special=elevator to=lowest");
    // Every action by its own name, at its own trigger.
    for (int a = 0; a < int(Action::kCount); ++a) {
        CHECK(!readWall(std::string("special=") + actionName(Action(a)), level));
        CHECK(level.walls[0].special == made(defaultTrigger(Action(a)), Action(a)));
    }
}

// Where a floor or ceiling goes, by `to`: the target sector from 0 to 128 at first, with the player's second room
// beside it from 24 to 96, the room beyond from 64 to 160, set off with Use.
float movedTo(Action action, MoveTo to, float by = 0, float floor = 0, float ceiling = 128) {
    Rooms r;
    r.sector(r.level.sectorAt({192, 64})).floorZ = 24;
    r.sector(r.level.sectorAt({192, 64})).ceilZ = 96;
    r.sector(r.beyond).floorZ = 64;
    r.sector(r.beyond).ceilZ = 160;
    r.sector(r.target).floorZ = floor;
    r.sector(r.target).ceilZ = ceiling;
    r.special().special = {Trigger::kUseOnce, action};
    r.special().special.to = to;
    r.special().special.by = by;
    r.special().tag = 1;
    r.start();
    r.setOff(Trigger::kUseOnce);
    r.run(kTicRate * 10);
    const Sector &s = r.sector(r.target);
    return movesCeiling(action) ? s.ceilZ : s.floorZ;
}

// Each place a floor or ceiling can go, and their own, never through the other plane.
void testMoveTo(const std::filesystem::path &) {
    using A = Action;
    using M = MoveTo;
    CHECK(movedTo(A::kFloorRaise, M::kOwn) == 24);
    CHECK(movedTo(A::kFloorRaise, M::kNext) == 24);
    CHECK(movedTo(A::kFloorRaise, M::kHighest) == 64);
    CHECK(movedTo(A::kFloorRaise, M::kBy, 10) == 10);
    CHECK(movedTo(A::kFloorRaise, M::kCeiling) == 128);
    CHECK(movedTo(A::kFloorRaise, M::kBy, 500) == 128);
    CHECK(movedTo(A::kFloorLower, M::kOwn, 0, 100) == 24);
    CHECK(movedTo(A::kFloorLower, M::kNext, 0, 100) == 64);
    CHECK(movedTo(A::kFloorLower, M::kBy, 30, 100) == 70);
    CHECK(movedTo(A::kFloorLower, M::kHighest, 0, 100) == 64);
    CHECK(movedTo(A::kFloorLower, M::kHighest, 0, 50) == 50); // the highest is above: a lower goes nowhere
    CHECK(movedTo(A::kCeilingRaise, M::kOwn) == 160);
    CHECK(movedTo(A::kCeilingRaise, M::kBy, 16) == 144);
    CHECK(movedTo(A::kCeilingRaise, M::kNext, 0, 0, 80) == 96);
    CHECK(movedTo(A::kCeilingLower, M::kOwn, 0, 20) == 20);
    CHECK(movedTo(A::kCeilingLower, M::kFloor, 0, 20) == 20);
    CHECK(movedTo(A::kCeilingLower, M::kNext) == 96);
    CHECK(movedTo(A::kCeilingLower, M::kLowest) == 96);
    CHECK(movedTo(A::kCeilingLower, M::kBy, 200, 20) == 20);
}

// A grunt chasing the player across the opening at x 128 lowers the target's floor only if the special is for
// monsters too; as are a key, an exit and a shot never.
void testMonstersSetOff(const std::filesystem::path &) {
    for (const bool monsters : {false, true}) {
        Rooms r;
        r.level.things = {thing("player1", 448, 64), thing("grunt", 40, 64)};
        r.level.things[1].angle = 0;
        r.special().special = {Trigger::kWalkOnce, Action::kFloorLower};
        r.special().special.monsters = monsters;
        r.special().tag = 1;
        r.sector(r.target).floorZ = 16;
        r.start();
        r.world->god = true;
        r.run(kTicRate * 10);
        bool crossed = false;
        for (const Actor &a : r.world->actors())
            if (r.things[a.def].name == "grunt")
                crossed = a.pos.x > 136;
        CHECK(crossed);
        CHECK((r.sector(r.target).floorZ == 0) == monsters);
    }
    Special s{Trigger::kWalkOnce, Action::kFloorLower};
    CHECK(!monstersCan(s, Trigger::kWalkOnce));
    s.monsters = true;
    CHECK(monstersCan(s, Trigger::kWalkOnce) && monstersCan(s, Trigger::kUseOnce));
    CHECK(!monstersCan(s, Trigger::kShoot) && !monstersCan(s, Trigger::kKilled));
    s.key = KeyColor::kRed;
    CHECK(!monstersCan(s, Trigger::kWalkOnce));
    for (const Action a : {Action::kExit, Action::kSecretExit, Action::kMessage, Action::kTravel})
        CHECK(!monstersCan({Trigger::kWalkOnce, a, KeyColor::kNone, 0, 0, MoveTo::kOwn, 0, true}, Trigger::kWalkOnce));
    CHECK(monstersCan({Trigger::kUseRepeat, Action::kDoor}, Trigger::kUseRepeat));
    CHECK(monstersCan({Trigger::kWalkRepeat, Action::kTeleport}, Trigger::kWalkRepeat));
}

// Stairs from the target: it and the room beyond, with another floor texture than the player's rooms, a step up
// each; the room before it, with the player's texture, not at all.
void testStairs(const std::filesystem::path &) {
    for (const float step : {0.0f, 24.0f}) {
        Rooms r;
        const int marble = r.textures.find("CEIL_TILE");
        r.sector(r.target).floorTex = marble;
        r.sector(r.beyond).floorTex = marble;
        r.special().special = {Trigger::kUseOnce, Action::kStairs};
        if (step > 0) {
            r.special().special.to = MoveTo::kBy;
            r.special().special.by = step;
        }
        r.special().tag = 1;
        r.start();
        r.setOff(Trigger::kUseOnce);
        r.run(kTicRate * 5);
        const float each = step > 0 ? step : kStairStep;
        CHECK(r.sector(r.target).floorZ == each);
        CHECK(r.sector(r.beyond).floorZ == each * 2);
        CHECK(r.sector(r.level.sectorAt({192, 64})).floorZ == 0);
    }
}

// The height of the target's floor, or its ceiling, over `ticks`: the lowest and highest it was, and where it is.
struct Span {
    float low = 1e9f;
    float high = -1e9f;
    float now = 0;
};
Span watch(Rooms &r, int ticks, bool ceiling = false) {
    Span s;
    for (int i = 0; i < ticks; ++i) {
        r.run(1);
        s.now = ceiling ? r.sector(r.target).ceilZ : r.sector(r.target).floorZ;
        s.low = std::min(s.low, s.now);
        s.high = std::max(s.high, s.now);
    }
    return s;
}

// An endless lift goes between the lowest and highest floor beside it again and again; stopped, it stays where
// it is, in a save too; set off again, it goes on. A crusher stopped and started again likewise.
void testEndlessAndStops(const std::filesystem::path &) {
    Rooms r;
    r.sector(r.beyond).floorZ = 64;
    r.special().special = {Trigger::kUseRepeat, Action::kLiftEndless};
    r.special().tag = 1;
    r.start();
    r.setOff(Trigger::kUseRepeat);
    for (int round = 0; round < 3; ++round) {
        const Span s = watch(r, kTicRate * 4);
        CHECK(s.low == 0 && s.high == 64);
    }
    r.run(kTicRate / 2);
    r.special().special = {Trigger::kUseRepeat, Action::kLiftStop};
    r.setOff(Trigger::kUseRepeat);
    const float stopped = r.sector(r.target).floorZ;
    const Span still = watch(r, kTicRate * 5);
    CHECK(still.low == stopped && still.high == stopped);

    Rooms b;
    b.level = r.level;
    b.start();
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    r.world->sync(save);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    CHECK(watch(b, kTicRate * 5).high == stopped);

    r.special().special = {Trigger::kUseRepeat, Action::kLiftEndless};
    r.setOff(Trigger::kUseRepeat);
    const Span again = watch(r, kTicRate * 8);
    CHECK(again.low == 0 && again.high == 64);

    Rooms c;
    c.special().special = {Trigger::kUseRepeat, Action::kCrusher};
    c.special().tag = 1;
    c.start();
    c.setOff(Trigger::kUseRepeat);
    c.run(kTicRate / 2);
    c.special().special = {Trigger::kUseRepeat, Action::kCrusherStop};
    c.setOff(Trigger::kUseRepeat);
    const float held = c.sector(c.target).ceilZ;
    CHECK(held < 128);
    const Span crusherStill = watch(c, kTicRate * 3, true);
    CHECK(crusherStill.low == held && crusherStill.high == held);
    c.special().special = {Trigger::kUseRepeat, Action::kCrusher};
    c.setOff(Trigger::kUseRepeat);
    const Span crushing = watch(c, kTicRate * 6, true);
    CHECK(crushing.low == 8 && crushing.high == 128);
}

// An elevator's floor and ceiling go together: with no tag, the room across to the floor of the room it's
// called from; tagged, to the highest floor beside it.
void testElevator(const std::filesystem::path &) {
    Rooms r;
    const int car = r.level.sectorAt({192, 64});
    r.sector(r.level.sectorAt({64, 64})).floorZ = 32;
    r.sector(r.level.sectorAt({64, 64})).ceilZ = 160;
    r.special().special = {Trigger::kUseRepeat, Action::kElevator};
    r.start();
    r.setOff(Trigger::kUseRepeat);
    r.run(kTicRate * 3);
    CHECK(r.sector(car).floorZ == 32 && r.sector(car).ceilZ == 160);

    Rooms t;
    t.sector(t.beyond).floorZ = 64;
    t.sector(t.beyond).ceilZ = 256;
    t.special().special = {Trigger::kUseRepeat, Action::kElevator};
    t.special().special.to = MoveTo::kHighest;
    t.special().tag = 1;
    t.start();
    t.setOff(Trigger::kUseRepeat);
    t.run(kTicRate * 3);
    CHECK(t.sector(t.target).floorZ == 64 && t.sector(t.target).ceilZ == 192);
}

// Names it doesn't have, and a trigger or key with no special, are refused saying where.
void testBadSpecials(const std::filesystem::path &) {
    Level level;
    for (const char *bad : {"special=lift_shoot",
                            "special=lift trigger=fly",
                            "special=door key=green",
                            "trigger=use_once",
                            "special=none key=red",
                            "special=",
                            "special=lift trigger=",
                            "special=door speed=0",
                            "special=door speed=-5",
                            "special=door speed=0.5",
                            "special=door speed=5000",
                            "special=door speed=fast",
                            "special=door wait=0",
                            "special=door wait=0.001",
                            "special=door wait=4000",
                            "speed=100",
                            "special=none wait=2",
                            "special=floor_raise to=floor",
                            "special=ceiling_raise to=ceiling",
                            "special=door to=lowest",
                            "special=floor_raise to=own",
                            "special=floor_raise to=by",
                            "special=floor_raise to=up",
                            "special=floor_raise by=0",
                            "special=floor_raise by=5000",
                            "special=floor_raise to=next by=8",
                            "special=lift by=8",
                            "special=lift monsters=2",
                            "monsters=1",
                            "special=none to=next",
                            "special=stairs to=next",
                            "special=elevator by=8",
                            "special=elevator to=next",
                            "special=lift_stop by=8"}) {
        const Error e = readWall(bad, level);
        CHECK(e);
        if (e && e.message.find("line 7") == std::string::npos)
            test::fail(std::string(bad) + ": " + e.message);
    }
}

// A special used up stays so in a save, and the others stay as they were; numbers out of range are refused.
void testSaved(const std::filesystem::path &) {
    Rooms a;
    a.special().special = {Trigger::kWalkOnce, Action::kLift};
    a.special().tag = 1;
    a.sector(a.target).floorZ = 64;
    a.level.walls[0].special = {Trigger::kShootRepeat, Action::kFloorRaise, KeyColor::kBlue};
    a.level.walls[0].special.to = MoveTo::kBy;
    a.level.walls[0].special.by = 12;
    a.level.walls[0].special.monsters = true;
    Rooms b;
    b.level = a.level;
    b.start();
    a.start();
    a.setOff(Trigger::kWalkOnce);
    CHECK(!a.special().special);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    CHECK(!b.special().special);
    CHECK(b.level.walls[0].special == a.level.walls[0].special);
    a.run(100);
    b.run(100);
    CHECK(a.sector(a.target).floorZ == b.sector(b.target).floorZ);

    for (int part = 0; part < 3; ++part) {
        Rooms c;
        c.start();
        Special &sp = c.level.walls[0].special;
        if (part == 0)
            sp.trigger = Trigger::kCount;
        else if (part == 1)
            sp.action = Action::kCount;
        else
            sp.key = KeyColor::kCount;
        MemoryWriteStream bad;
        Serializer saveBad(nullptr, &bad);
        c.world->sync(saveBad);
        Rooms d;
        d.start();
        MemoryReadStream badIn(bad.data());
        Serializer loadBad(&badIn, nullptr);
        d.world->sync(loadBad);
        CHECK(loadBad.err());
    }
}

bool has(const std::vector<Problem> &problems, int wall, const char *text) {
    return std::any_of(problems.begin(), problems.end(), [&](const Problem &p) {
        return p.where == Problem::Where::kWall && p.index == wall && p.text.find(text) != std::string::npos;
    });
}

// The editor's checks warn of a trigger and action that can't work together.
void testChecks(const std::filesystem::path &) {
    Rooms r;
    const int solid = r.level.sectors[0].walls[0] == r.wall ? r.level.sectors[0].walls[1] : r.level.sectors[0].walls[0];
    CHECK(!r.level.walls[size_t(solid)].twoSided());
    r.special().special = {Trigger::kUseOnce, Action::kScroll, KeyColor::kRed};
    r.level.walls[size_t(solid)].special = {Trigger::kNone, Action::kDoorOpen};
    r.level.walls[size_t(solid)].tag = 1;
    auto problems = checkMap(r.level, r.textures, r.things);
    CHECK(has(problems, r.wall, "scrolls from the start"));
    CHECK(has(problems, solid, "nothing sets it off"));
    r.level.walls[size_t(solid)].special = {Trigger::kWalkOnce, Action::kDoorOpen};
    r.special().special = {Trigger::kWalkRepeat, Action::kLightsOn};
    r.special().tag = 1;
    problems = checkMap(r.level, r.textures, r.things);
    CHECK(has(problems, solid, "nothing can cross it"));
    CHECK(!has(problems, r.wall, "Wall"));
    r.special().flags |= wallflag::kImpassable;
    CHECK(has(checkMap(r.level, r.textures, r.things), r.wall, "nothing can cross it"));

    // A speed or wait its action doesn't use.
    r.special().flags = 0;
    r.special().special = {Trigger::kUseOnce, Action::kMessage, KeyColor::kNone, 100};
    r.level.walls[size_t(solid)].special = {Trigger::kUseOnce, Action::kFloorRaise, KeyColor::kNone, 100, 2};
    problems = checkMap(r.level, r.textures, r.things);
    CHECK(has(problems, r.wall, "its action moves nothing"));
    CHECK(has(problems, solid, "only a door or a lift waits"));
    CHECK(!has(problems, solid, "moves nothing"));
}

// Whether a problem about `wall` has `text`, and is an error.
bool hasError(const std::vector<Problem> &problems, int wall, const char *text) {
    return std::any_of(problems.begin(), problems.end(), [&](const Problem &p) {
        return p.where == Problem::Where::kWall && p.index == wall && p.text.find(text) != std::string::npos &&
               p.severity == Problem::Severity::kError;
    });
}

// The editor's checks of walls set off by killing: an error where they never can be, a warning for a skill
// they can't be on, and for a key, which does nothing.
void testKilledChecks(const std::filesystem::path &) {
    KillRooms r({});
    const int k = r.killed;
    r.level.walls[size_t(k)].tag = 0;
    CHECK(hasError(checkMap(r.level, r.textures, r.things), k, "has tag 0"));
    r.level.walls[size_t(k)].tag = 1;
    r.level.things.push_back(thing("barrel", 400, 64, 1));
    r.level.things.push_back(thing("grunt", 448, 64, 2));
    r.level.things.push_back(thing("grunt", 448, 100));
    CHECK(hasError(checkMap(r.level, r.textures, r.things), k, "none has it"));
    r.level.things.push_back(thing("grunt", 300, 100, 1));
    r.level.things.back().flags = thingflag::kEasy;
    auto problems = checkMap(r.level, r.textures, r.things);
    CHECK(!has(problems, k, "none has it"));
    CHECK(!has(problems, k, "the easy skills"));
    CHECK(has(problems, k, "never goes off on Standard issue"));
    CHECK(has(problems, k, "never goes off on the hard skills"));
    CHECK(!hasError(problems, k, "Wall"));
    r.level.things.push_back(thing("grunt", 300, 64, 1));
    r.level.things.back().flags = thingflag::kMedium | thingflag::kHard;
    problems = checkMap(r.level, r.textures, r.things);
    CHECK(!has(problems, k, "Wall"));
    r.level.walls[size_t(k)].special.key = KeyColor::kBlue;
    CHECK(has(checkMap(r.level, r.textures, r.things), k, "has a key"));
}

// A thing counts for a killed wall by its kind, whatever heading the editor lists it under: a guard under
// Guards is a monster, checked for and waited for; a statue made from a grunt as a decoration, under
// Monsters, is neither, and its death sets nothing off.
void testKilledByKind(const std::filesystem::path &tmp) {
    std::ofstream(tmp / "things.ini") << "[guard]\nbase=grunt\ncategory=Guards\n"
                                         "[statue]\nbase=grunt\nkind=decoration\n";
    ThingCatalog mine;
    CHECK(mine.applyOverrides(tmp / "things.ini").empty());
    CHECK(mine[mine.find("guard")].category == "Guards");
    CHECK(mine[mine.find("statue")].category == "Monsters");

    KillRooms r({});
    r.level.things.push_back(thing("statue", 448, 64, 1));
    CHECK(hasError(checkMap(r.level, r.textures, mine), r.killed, "none has it"));
    r.level.things.push_back(thing("guard", 448, 100, 1));
    CHECK(!has(checkMap(r.level, r.textures, mine), r.killed, "none has it"));
    r.world = std::make_unique<World>(r.level, mine, r.textures, kStandard, Inventory(), 1234);
    r.world->deafMonsters = true;
    r.world->god = true;
    r.world->killAll();
    r.run(30);
    CHECK(r.fired());
    CHECK(r.world->actors()[1].def == mine.find("statue") && r.world->actors()[1].health > 0);

    // The statue alone, shot down from the player's room.
    KillRooms s({});
    s.level.things.push_back(thing("statue", 448, 64, 1));
    s.world = std::make_unique<World>(s.level, mine, s.textures, kStandard, Inventory(), 1234);
    s.world->god = true;
    CHECK(s.world->actors()[1].def == mine.find("statue"));
    TickInput in;
    in.fire = true;
    for (int i = 0; i < 20 * kTicRate && s.world->actors()[1].health > 0; ++i)
        s.world->tick(in);
    CHECK(s.world->actors()[1].health <= 0);
    s.run(30);
    CHECK(!s.fired());
}

// The editor's new action keeps the trigger and key it can, and gives one where there was none.
void testSetAction(const std::filesystem::path &) {
    Special s{Trigger::kShoot, Action::kDoor, KeyColor::kRed, 200, 2};
    edit::setAction(s, Action::kLift);
    CHECK(s == made(Trigger::kShoot, Action::kLift, KeyColor::kRed, 200, 2));
    edit::setAction(s, Action::kFloorRaise);
    CHECK(s == made(Trigger::kShoot, Action::kFloorRaise, KeyColor::kRed, 200));
    edit::setAction(s, Action::kScroll);
    CHECK(s == made(Trigger::kNone, Action::kScroll, KeyColor::kNone, 200));
    edit::setAction(s, Action::kExit);
    CHECK(s == made(defaultTrigger(Action::kExit), Action::kExit));
    edit::setAction(s, Action::kScroll);
    edit::setAction(s, Action::kCrusher);
    CHECK(s == made(defaultTrigger(Action::kCrusher), Action::kCrusher));
    edit::setAction(s, Action::kNone);
    CHECK(s == Special());
}

// A corridor 128 wide from x 0 to `end`, with a block in it from x 136 to 200 that the editor made a pillar,
// 1 unit clear of each side, its west face a push wall; the player at x 100 facing it.
struct Corridor {
    TextureSet &textures = kit().textures;
    const ThingCatalog &things = kit().things;
    Level level;
    std::unique_ptr<World> world;
    int face = kNone;

    explicit Corridor(float end = 512, std::vector<Thing> more = {}) {
        edit::SectorStyle s;
        s.sector.floorTex = textures.find("FLOOR_TILE");
        s.sector.ceilTex = textures.find("CEIL_TILE");
        s.wall = textures.find("TECH");
        std::string error;
        CHECK(edit::drawRectangle(level, {0, 0}, {end, 128}, s, error) != kNone);
        const int block = edit::drawRectangle(level, {136, 1}, {200, 127}, s, error);
        CHECK(block != kNone);
        level.rebuild();
        edit::deleteSector(level, block, s.wall);
        level.rebuild();
        for (size_t i = 0; i < level.walls.size(); ++i)
            if (level.start(level.walls[i]).x == 136 && level.end(level.walls[i]).x == 136)
                face = int(i);
        CHECK(face != kNone);
        level.walls[size_t(face)].special = {Trigger::kUseOnce, Action::kPush};
        level.things = {thing("player1", 100, 64)};
        level.things.insert(level.things.end(), more.begin(), more.end());
        level.rebuild();
    }
    void start() {
        world = std::make_unique<World>(level, things, textures, kStandard, Inventory(), 99);
        world->deafMonsters = true;
    }
    void run(int ticks) const {
        for (int i = 0; i < ticks; ++i)
            world->tick(TickInput());
    }
    void push() const {
        TickInput use;
        use.use = true;
        world->tick(use);
        world->tick(TickInput());
    }
    // Where the block's west face is.
    float west() const { return level.start(level.walls[size_t(face)]).x; }
};

// A push wall: used, the block slides back 128 at 60 units a second, and the corridor it stood in is open; a block
// nearer the corridor's end stops 1 short of it, and one used again or from behind goes nowhere.
void testPushWall(const std::filesystem::path &) {
    Corridor c;
    std::vector<int> corners;
    CHECK(c.level.freeBlock(c.face, corners) && corners.size() == 4);
    CHECK(!c.level.freeBlock(c.level.sectors[0].walls[0], corners) && corners.empty());
    c.start();
    // From behind (its east face, not the special's), or walked into, nothing.
    TickInput walk;
    walk.forward = 1;
    for (int i = 0; i < 30; ++i)
        c.world->tick(walk);
    CHECK(c.west() == 136 && c.world->player().pos.x < 120);
    c.world->placePlayer({100, 64}, kEast);
    c.push();
    c.run(60);
    CHECK(c.west() > 190 && c.west() < 200);
    c.run(90);
    CHECK(c.west() == 264 && !c.level.walls[size_t(c.face)].special);
    c.push();
    c.run(60);
    CHECK(c.west() == 264);
    // The way it went is open.
    for (int i = 0; i < 60; ++i)
        c.world->tick(walk);
    CHECK(c.world->player().pos.x > 200 && c.world->player().pos.x < 264 - 15);

    Corridor shorter(300);
    shorter.start();
    shorter.push();
    shorter.run(200);
    CHECK(shorter.west() == 136 + 99);
}

// Something solid in its way holds a push wall where it is until it's gone; a block mid-slide goes on from a save.
void testPushHeldAndSaved(const std::filesystem::path &) {
    Corridor c(512, {thing("barrel", 230, 64)});
    c.start();
    c.push();
    c.run(120);
    // Its east face 1 unit short of the barrel's 10-unit radius, or so: held, not through it.
    const float held = c.west();
    CHECK(held > 136 && held < 230 - 64 - 9);
    c.run(30);
    CHECK(c.west() == held);

    Corridor a;
    Corridor b;
    a.start();
    b.start();
    a.push();
    a.run(40);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err() && b.west() == a.west() && b.world->checksum() == a.world->checksum());
    a.run(120);
    b.run(120);
    CHECK(a.west() == 264 && b.west() == 264 && b.world->checksum() == a.world->checksum());
}

// The editor's checks of push walls: one not on a free block, one that can't move, and one cut short.
void testPushChecks(const std::filesystem::path &) {
    Corridor c(300);
    auto problems = checkMap(c.level, c.textures, c.things);
    CHECK(has(problems, c.face, "meets a wall 100 units back"));
    c.level.walls[size_t(c.face)].special = {Trigger::kWalkOnce, Action::kPush};
    CHECK(has(checkMap(c.level, c.textures, c.things), c.face, "pushed by using it"));
    Corridor tight(201);
    CHECK(has(checkMap(tight.level, tight.textures, tight.things), tight.face, "can't move"));
    Corridor ok;
    CHECK(!has(checkMap(ok.level, ok.textures, ok.things), ok.face, "Wall"));
    const int room = ok.level.sectors[0].walls[0];
    ok.level.walls[size_t(room)].special = {Trigger::kUseOnce, Action::kPush};
    CHECK(has(checkMap(ok.level, ok.textures, ok.things), room, "nothing to push"));
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.specials",
           {
               {"every pairing", [](const std::filesystem::path &tmp) { testEveryPairing(tmp); }},
               {"shot through", [](const std::filesystem::path &tmp) { testShotThrough(tmp); }},
               {"repeats", [](const std::filesystem::path &tmp) { testRepeats(tmp); }},
               {"keys", [](const std::filesystem::path &tmp) { testKeys(tmp); }},
               {"old names", [](const std::filesystem::path &tmp) { testOldNames(tmp); }},
               {"new form", [](const std::filesystem::path &tmp) { testNewForm(tmp); }},
               {"bad specials", [](const std::filesystem::path &tmp) { testBadSpecials(tmp); }},
               {"saved", [](const std::filesystem::path &tmp) { testSaved(tmp); }},
               {"speed", [](const std::filesystem::path &tmp) { testSpeed(tmp); }},
               {"wait", [](const std::filesystem::path &tmp) { testWait(tmp); }},
               {"mover saved", [](const std::filesystem::path &tmp) { testMoverSaved(tmp); }},
               {"killed pairing", [](const std::filesystem::path &tmp) { testKilledPairing(tmp); }},
               {"killed causes", [](const std::filesystem::path &tmp) { testKilledCauses(tmp); }},
               {"killed last", [](const std::filesystem::path &tmp) { testKilledLast(tmp); }},
               {"held use", [](const std::filesystem::path &tmp) { testHeldUse(tmp); }},
               {"killed player dead", [](const std::filesystem::path &tmp) { testKilledPlayerDead(tmp); }},
               {"exit as dying", [](const std::filesystem::path &tmp) { testExitAsDying(tmp); }},
               {"dead secret", [](const std::filesystem::path &tmp) { testDeadSecret(tmp); }},
               {"dead player", [](const std::filesystem::path &tmp) { testDeadPlayer(tmp); }},
               {"killed never", [](const std::filesystem::path &tmp) { testKilledNever(tmp); }},
               {"killed saved", [](const std::filesystem::path &tmp) { testKilledSaved(tmp); }},
               {"bad saved pace", [](const std::filesystem::path &tmp) { testBadSavedPace(tmp); }},
               {"checks", [](const std::filesystem::path &tmp) { testChecks(tmp); }},
               {"killed checks", [](const std::filesystem::path &tmp) { testKilledChecks(tmp); }},
               {"killed by kind", [](const std::filesystem::path &tmp) { testKilledByKind(tmp); }},
               {"set action", [](const std::filesystem::path &tmp) { testSetAction(tmp); }},
               {"move to", [](const std::filesystem::path &tmp) { testMoveTo(tmp); }},
               {"monsters set off", [](const std::filesystem::path &tmp) { testMonstersSetOff(tmp); }},
               {"stairs", [](const std::filesystem::path &tmp) { testStairs(tmp); }},
               {"endless and stops", [](const std::filesystem::path &tmp) { testEndlessAndStops(tmp); }},
               {"elevator", [](const std::filesystem::path &tmp) { testElevator(tmp); }},
               {"push wall", [](const std::filesystem::path &tmp) { testPushWall(tmp); }},
               {"push held and saved", [](const std::filesystem::path &tmp) { testPushHeldAndSaved(tmp); }},
               {"push checks", [](const std::filesystem::path &tmp) { testPushChecks(tmp); }},
           });
