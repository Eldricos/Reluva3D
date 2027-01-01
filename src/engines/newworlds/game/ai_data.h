// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/savestate.h"
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// The game's script second (docs/engines/newworlds/systems/game-tick.md#the-simulation-clock): 16 of its 50 ms
// ticks, so 0.8 s. Script timers, fail delays and AI orders' delays count
// in these.
constexpr double kScriptSecond = 0.8;

// What the game's executable says about every side in a mission, not
// only the player's (docs/engines/newworlds/systems/combat.md#sides-and-combat): the
// seven side slots (0 Federation, 1 Klingon, 2 Romulan, 3-5 the planet's
// natives and rivals), their stances towards each other, what each places
// and the orders its AI carries out, and the object types' combat figures.

// A side's race: 'F', 'K', 'R'; the natives 'T' Taubat, 'M' Metar,
// 'H' Hubrin, 'O' Orion, 'E' rebel Taubat (K2), 'V' rival Romulans (R1).
const char *raceName(char race); // "federation", ..., "enemy-taubat", "rival"

enum class WeaponKind : uint8_t {
    kNone,
    kBurst,     // a magazine of shots (Federation, Romulan, most natives)
    kSingle,    // one heavy shot (Klingon disruptors, Hubrin)
    kArtillery, // a lobbed shell
};

struct Weapon {
    WeaponKind kind = WeaponKind::kNone;
    int damage = 0;       // a shot's, at the crew's lowest skill
    float range = 0;      // world units
    int reload = 0;       // ticks (20 a second) between bursts or shots
    int magazine = 0;     // shots a burst
    int guns = 0;         // weapons the type carries
    float arc = 3.14159f; // radians its turret turns each way from straight ahead (pi: all round)
    // Radians its gun lifts and dips (a target's pitch outside them is
    // never fired on; artillery lobs its shells, so isn't held by them).
    float up = 1.5708f;
    float down = 1.5708f;
    friend void syncState(save::Serializer &s, Weapon &v) {
        s(v.kind)(v.damage)(v.range)(v.reload)(v.magazine)(v.guns)(v.arc)(v.up)(v.down);
    }
};

struct CombatType {
    int id;
    const char *name;  // as the scripts count it: "taubat-hangar", "phaser-tank", "colony-hub"
    const char *model; // "geo/bad/tw.geo"; empty if none is known
    char race;
    bool building; // a building or turret: it doesn't move
    int hp;
    float scale; // the game's model scale
    float pace;  // path steps a tick (0: it doesn't move)
    Weapon weapon;
    float scan; // scan range (0: none)
    int fog;    // fog class: the mask it reveals round itself (0: none)
    // How it's repaired (docs/engines/newworlds/systems/construction.md#repairs): 0 a point at a time, with no
    // power; 1-3 from its side's repair pool, in that priority class; 4 a
    // construction yard, which fills the pool instead.
    int repair;
    bool shielded; // a shield field and security officers lessen its damage
    bool cloaks;   // has a cloaking device
    // Its class (docs/engines/newworlds/systems/ai.md#group-counts): 0x2 a small building, 0x4 a large
    // one, 0x8 a mine, 0x10 a turret, 0x100 an armed vehicle, 0x40000 an
    // armed APC, 0x400000 a science vehicle, 0x4000000 a scout, ...
    int mask;
};
const CombatType *combatType(int id);
/** Every combat type, in the table's order. */
std::span<const CombatType> combatTypes();
// Whether the type's body stands raised over the ground, its origin at
// 0.9 x (its model's depth below its origin + its radius) up, not its depth
// x its scale: the vehicles whose model component takes 0.9 for these
// heights (0x5d63f0, jump tables 0x5d67a4..), whose path points stand
// there whether the mover is a ground one or not (0x5f5a0f: node + depth
// + radius; the unarmed transports included).
bool raisedBody(int type);
// A type whose weapons are several guns each turning and lifting within
// its own limits (STNW.exe's weapons made one a gun, 0x5c1ca0 and kin,
// each its yaw lo/hi and pitch lo/hi): radians each way from straight
// ahead, left (anticlockwise from above) and right, and how far each lifts
// and dips. Empty for a type with one set (its weapon's arc, up, down).
struct GunArc {
    float left;
    float right;
    float lift;
    float dip;
};
const std::vector<GunArc> &gunArcs(int type);
// Its flight and dock speed (docs/engines/newworlds/systems/bees.md#docking), world units a tick, as the
// game sets it at start-up: the legs through a building's dock (a
// vehicle a yard or factory rolls out, a bee docking) take their length
// over it. Bees 400-1000, most vehicles 100, the quick ones 150-200.
float dockSpeed(int type);
// An object's model scale (CombatType::scale, 1 where it's 0): the Taubat
// houses (114, 142) each their own, 0.8 + 2.4 x a random number as their
// factory draws it (0x59ff46: the game's generator, seeded from the clock,
// so a new size each session); Reluva's, fixed by where it stands.
float objectScale(int type, float x, float y);

struct SideInfo {
    const char *mission;
    int slot;
    char race;
    std::array<int8_t, 7> stance; // towards each slot: 1 self or ally, 2 neutral, 3 hostile
    // Towards each slot, how many shots from it the side takes while
    // neutral to it before it turns hostile to it (STNW.exe's stance
    // records, 0x582912: 1 mostly, 5 for the Taubat, 0 or 1 meaning the
    // first shot; docs/engines/newworlds/formats/exe-tables.md#levels).
    std::array<int8_t, 7> tolerance;
};
const SideInfo *sideInfo(std::string_view mission, int slot);
std::vector<const SideInfo *> slotsOf(std::string_view mission);

struct SidePlacement {
    const char *mission;
    int slot;
    int type;
    // map position: eighths of a block, row first
    int a;
    int b;
    const char *label; // the game's name for it, as the scripts write it ("taubat-colony")
    int forWhom;       // 3 always; 1 only if the side is a player's, 2 only if not
    const char *model; // in place of the type's (empty: the type's)
};
std::vector<const SidePlacement *> sidePlacements(std::string_view mission, int slot);

// An order a side's AI carries out (docs/engines/newworlds/systems/ai.md#ai-colonies). Task: 1, 2 patrol
// (round the waypoints), 4 guard (the first waypoint), 5-8 assault (along
// the waypoints, fighting what it meets), 3 build (a building of the type
// at the first waypoint, once), 9 build and keep built. Named orders wait
// for the script (ai <side> <name>), but named builds start armed; unnamed
// ones run from the start. None runs before its mission time.
struct NpcOrder {
    const char *mission;
    int slot;
    const char *name; // "initial-assault-one"; empty for none
    int task;
    int type; // the units' type, or the building's
    int count;
    int delay;  // script seconds (kScriptSecond) before it may run (from the start, not its message)
    bool human; // also run when the side is the player's
    int mode;   // how a named group order starts (docs/engines/newworlds/systems/ai.md#ai-colonies)
    int ways;
    int way[4][2]; // map positions (eighths of a block, row first)
    // Where the game beams its units in (an attack group spawner); -1 if
    // it sends the side's own.
    int spawn[2];
};
std::vector<const NpcOrder *> npcOrders(std::string_view mission);

// The game's watches on a named group (its placements' label): held by a
// side, or scanned by it, for a while. Condition: 1 all destroyed (by
// anyone); 2 held (captured); 3 its map cell scanned; 4-6 a weak science,
// medical or engineering scan; 7-9 a strong one. The watch starts after start ticks of the condition (the
// game's, 20 a second), then succeeds after hold ticks more of it.
struct Raid {
    const char *mission;
    const char *label; // "taubat-temple"
    int condition;
    int side; // whose capture or scan it watches
    // ticks
    int start;
    int hold;
    const char *name;      // its own ("kli-hangar-capture-objective")
    const char *futile[2]; // the rivals' raids its success sends the futile message to ("" none)
};
std::vector<const Raid *> raids(std::string_view mission);

// A side's named officers: where each starts (a building type), their
// speciality (1 the yards: engineering; 2 security; 3 the sickbay:
// medical; 4 science; 7 the hub: command) and skill (0.25-1).
struct Officer {
    const char *mission;
    int slot;
    const char *name;
    int building;
    int rank; // its race's title (rankTitle)
    int speciality;
    float skill;
    bool train; // may train (a band up, once a mission)
    int face;   // its portrait in its race's list (GameUi::officerFace)
};
std::vector<const Officer *> officers(std::string_view mission, int slot);

// A mission's research topic for a side: its field (1 medical, 3 science;
// 2 and 4 also occur; it picks the topic's icon), the points it takes, and
// how many times the script must send its name to open it.
// topic: as the scripts name it ("taubat-colony-research", "metar-biodata").
struct ResearchTopic {
    const char *mission;
    int slot;
    const char *topic;
    int field;
    int points;
    int locks;
};
const ResearchTopic *researchTopic(std::string_view mission, int slot, std::string_view topic);
std::vector<const ResearchTopic *> researchTopics(std::string_view mission, int slot);

} // namespace reluva::newworlds
