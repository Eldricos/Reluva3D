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
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

constexpr float kEast = 0;

// A special, for CHECK, which takes braces' commas for its own.
Special made(Trigger t, Action a, KeyColor k = KeyColor::kNone) {
    return {t, a, k};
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
    // Every action by its own name, at its own trigger.
    for (int a = 0; a < int(Action::kCount); ++a) {
        CHECK(!readWall(std::string("special=") + actionName(Action(a)), level));
        CHECK(level.walls[0].special == made(defaultTrigger(Action(a)), Action(a)));
    }
}

// Names it doesn't have, and a trigger or key with no special, are refused saying where.
void testBadSpecials(const std::filesystem::path &) {
    Level level;
    for (const char *bad : {"special=lift_shoot", "special=lift trigger=fly", "special=door key=green",
                            "trigger=use_once", "special=none key=red", "special=", "special=lift trigger="}) {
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
    a.level.walls[0].special = {Trigger::kShootRepeat, Action::kLightsOn, KeyColor::kBlue};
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
}

// The editor's new action keeps the trigger and key it can, and gives one where there was none.
void testSetAction(const std::filesystem::path &) {
    Special s{Trigger::kShoot, Action::kDoor, KeyColor::kRed};
    edit::setAction(s, Action::kLift);
    CHECK(s == made(Trigger::kShoot, Action::kLift, KeyColor::kRed));
    edit::setAction(s, Action::kScroll);
    CHECK(s == made(Trigger::kNone, Action::kScroll));
    edit::setAction(s, Action::kCrusher);
    CHECK(s == made(defaultTrigger(Action::kCrusher), Action::kCrusher));
    edit::setAction(s, Action::kNone);
    CHECK(s == Special());
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.specials",
           {
               {"every pairing", [](const std::filesystem::path &tmp) { testEveryPairing(tmp); }},
               {"repeats", [](const std::filesystem::path &tmp) { testRepeats(tmp); }},
               {"keys", [](const std::filesystem::path &tmp) { testKeys(tmp); }},
               {"old names", [](const std::filesystem::path &tmp) { testOldNames(tmp); }},
               {"new form", [](const std::filesystem::path &tmp) { testNewForm(tmp); }},
               {"bad specials", [](const std::filesystem::path &tmp) { testBadSpecials(tmp); }},
               {"saved", [](const std::filesystem::path &tmp) { testSaved(tmp); }},
               {"checks", [](const std::filesystem::path &tmp) { testChecks(tmp); }},
               {"set action", [](const std::filesystem::path &tmp) { testSetAction(tmp); }},
           });
