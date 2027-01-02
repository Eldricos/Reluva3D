// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The native game's world: a map's objects made from their definitions,
// as the program's map loader makes them (0x486a90, 0x4c78c0, 0x4c7d00),
// and those the missions spawn (0x40bf60); found again by their id and
// their label as the missions ask (0x485eb0, 0x48bb10), and gone once
// removed (0x48c600). See docs/engines/stlegacy/systems/native-game.md.

#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game/ai.h"
#include "engines/stlegacy/game/combat.h"
#include "engines/stlegacy/game/flight.h"
#include "engines/stlegacy/game_files.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/**
 * The runtime classes the install's definitions name by `classLabel`
 * (0x62bd53), those the native game tells apart so far; any other is
 * kOther, its name kept.
 */
enum class ObjectClass {
    kCraft,
    kStarbase,
    kPlanet,
    kScrap,
    kNebula,
    kBackground, // background_obj: lights, markers, suns
    kOther,
};

/** A class by its `classLabel`, in any case, as the program's factories match it (_stricmp, 0x62bd84). */
ObjectClass objectClassNamed(std::string_view label);
/** The `classLabel` kOther stands for none of; "craft" and the like for the others. */
const char *objectClassName(ObjectClass c);

/**
 * An order a craft follows (0x48d570 gives it, the AI's process carries it
 * out from 0x43b030), as far as Reluva follows one.
 */
struct CraftOrder {
    enum class Kind {
        kNone,
        kPath,   // along a path's points (0x4048b0, from +0x2b8)
        kObject, // towards an object (0x404730, from +0x2b4; or the player's default command, 0x4cf2c3)
        kPoint,  // to a point (0x404840; the warp key's, 0x540541)
    };
    /**
     * The player's default command on a planet (the type the player's
     * craft gives it from 0x4013d0, traced): to orbit it (0x43fd57, the
     * AI's mode 0x34, 0x440e20).
     */
    static constexpr int32_t kOrbitOrder = 0x16;
    /**
     * The warp key's order to a point (0x540530 gives it as 0x2e), which
     * the AI carries out as a path's 0x2d (0x447f1c, 0x448071).
     */
    static constexpr int32_t kWarpOrder = 0x2d;
    /**
     * The order to attack its target (0x404730's 0xa): +0x26c's, or the
     * player's default command on an enemy's craft (0x5b7cd4); the AI's
     * mode 0xa (0x445b40).
     */
    static constexpr int32_t kAttackOrder = 0xa;
    Kind kind = Kind::kNone;
    /**
     * 5, or 0x2d with the mission's flag (0x408646): 0x2d lets the craft
     * warp to a path's end further than its warp limit (0x4489f1); or the
     * player's, above.
     */
    int32_t type = 0;
    size_t path = 0;  // in SolMap::paths
    size_t point = 0; // the path's point it is making for (the AI's +0x168)
    int32_t target = 0;
    /** A point order's point (the order's +0x18), its path's one point. */
    std::array<float, 3> to = {0, 0, 0};
    /** The way to that point the AI planned (+0x16c), when `planned`. */
    PathLeg leg;
    bool planned = false;
    /** Whether it has had its first pass. */
    bool begun = false;
    /** An attack's manoeuvre (the AI's +0x17c), chosen at its first pass, and its flyby's state. */
    Manoeuvre manoeuvre = Manoeuvre::kNone;
    FlyBy flyBy;
};

/**
 * The rules of RTS_CFG.h the world goes by, as the program's parser
 * reads them into its own (0x47d930); without the file, or a name, the
 * program's own.
 */
struct RuleSettings {
    float pursuitAngle = 0.785398185f; // ANCHOR_PURSUIT_POINT_ANGLE (0x736c0c): (3.14159/6) in each release's file
    float pursuitForce = 10;           // ANCHOR_PURSUIT_FORCE (0x736c14)
    float mapEdgeBuffer = 100;         // MAP_EDGE_BUFFER (0x736c30)
    float reverseSpin = 0.1f;          // cfgPLANET_REVERSE_ROT_CHANCE (0x73a950): 0.5 in each release's file
};

/** RTS_CFG.h's rules, by its name and the files it includes by theirs (GameFiles::findByName). */
RuleSettings readRuleSettings(const GameFiles &files);

/**
 * Where a craft orbiting makes for while it is further from the middle
 * than the orbit's radius and 100 (0x440ed1, 0x6afcd0): the orbit's
 * radius from the middle, towards the craft's node `at`; the middle
 * itself when the two are at one place (0x4083c0 gives no direction).
 */
std::array<float, 3> orbitApproach(const Orbit &orbit, const std::array<float, 3> &at);

/**
 * The way a craft at `at` (+0xe8) on its orbit steers, the rules'
 * pursuitForce long (0x4431d0): to the orbit's point at the middle's
 * height the rules' pursuitAngle on from the craft about the middle, the
 * way from +x to +z, or from +z to +x when `back`; that point kept the
 * rules' mapEdgeBuffer within the map's extent, `low` to `high`
 * (0x482700); and not climbing above the extent's top, nor falling below
 * its bottom, once the craft is past it (0x43c300).
 */
std::array<float, 3> orbitHeading(const Orbit &orbit, const std::array<float, 3> &at, const std::array<float, 3> &low,
                                  const std::array<float, 3> &high, const RuleSettings &rules);

/**
 * The point the warp key sends a craft to (0x5404d0, 0x41cf90): 80000
 * (0x540469) along its node's forward from its node's position.
 */
std::array<float, 3> warpKeyPoint(const std::array<float, 12> &transform);

/**
 * The program's table of ids (0x767038): an entry a slot, the slot an
 * id's low 15 bits, and above them a count of the times the slot was
 * given back. Free entries are in two lists, the low slots' and from
 * 0x2000 the high ones' (0x4855a0); an object made takes the head of one
 * (0x485710, 0x4858a0), one of the map's gives that back and takes the
 * slot of the map's id (0x485e70), and one deleted gives its own back to
 * the head of its list, the slot's count one more (0x485b30, 0x4854d0).
 * Reluva's objects take the low list's only, as every one STL12 makes does.
 */
class IdTable {
public:
    /** The entries made (0x4855a0), and where the high slots' list begins (+0x20024). */
    static constexpr uint32_t kSlots = 0x4000;
    static constexpr uint32_t kHigh = 0x2000;

    IdTable();
    /** Every slot free, each counted once, the lists in their slots' order (0x4855a0). */
    void reset();
    /** The id of the low list's head, taken (0x485710); 0 once that list reaches the high slots. */
    int32_t take();
    /**
     * The slot of `id` taken out of its list (0x4859c0): the id, negative
     * whatever its sign was; 0 when that slot is in use, or isn't one.
     */
    int32_t claim(int32_t id);
    /** An id in use given back (0x485b30): nothing for one that isn't. */
    void give(int32_t id);
    /** How many ids are in use (+0x20034, the low list's). */
    uint32_t used() const { return _used; }

private:
    static constexpr int32_t kNone = -1;
    std::vector<uint32_t> _value; // its id while in use (bit 31 set), else its slot and count
    std::vector<int32_t> _next;   // the next free entry in its list, while free
    int32_t _low = 0;
    int32_t _high = 0;
    uint32_t _used = 0;

    static uint32_t slotOf(int32_t id);
};

/** An object of the world. */
struct GameObject {
    /** Its id, as the missions are given it: the map's EntityID, negative (0x485ec7). */
    int32_t id = 0;
    std::string label;
    /** Its definition's name, as the map or the mission spells it. */
    std::string odf;
    std::string classLabel;
    ObjectClass type = ObjectClass::kOther;
    int32_t team = 0;
    /**
     * Its second team (+0x130): its team as it was made (0x4c7e10), then
     * as +0x38c sets it; +0x0cc reads it, and some counts (0x40da31).
     */
    int32_t secondTeam = 0;
    /**
     * Its model's place (the node's matrix, [+4]+0x54): three axis rows,
     * right, up and forward, then the position, in the game's axes (y up).
     */
    std::array<float, 12> transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    /**
     * Its model's centre in its own axes, at its model's scale: the middle
     * of the box about the model's points (0x57bb5e, 0x4c8425), which
     * +0xe8 is moved by from the transform's position (0x5704c0).
     */
    std::array<float, 3> centre = {0, 0, 0};
    /**
     * Its model's scale (0x4c7b80): its definition's realLength over the
     * model's length, times 112.3167 / 305 (0x56f63d); its scaleM3D, 1
     * unless given, without a realLength.
     */
    float modelScale = 1;
    /** Its index in SolMap::objects; SIZE_MAX for one the mission spawned. */
    size_t mapIndex = 0;

    // Its state that the missions ask of and set, where the program keeps
    // it in the object; each starts as the constructors leave it (0x48617e,
    // 0x48cc43, 0x4ae7c5).
    bool removed = false;   // +0x2b: no longer found by its id (0x485ee0), once removed (0x48646e)
    bool gone = false;      // deleted, out of the object list, its id given back: the cycle it's removed (0x48c62e)
    bool dead = false;      // +0x14f: a craft removed (0x4a642c), or destroyed; skipped by the counts
    bool uncounted = false; // +0x340, a craft's: left out of the counts (0x40dacb); what sets it isn't traced
    bool scripted = false;  // +0x33c, a craft's: taking the mission's orders (+0x21c sets it)
    bool noShadow = false;  // +0x2a: casts no shadow (0x5801c5); +0x0b8 sets it
    bool shown = true;      // +0x28, which the shadow test also reads (0x5801f2); +0x490 sets it
    bool flag1b6 = false;   // +0x1b6, a craft's: +0x3f4 sets it; what reads it isn't traced
    uint32_t flags = 0;     // +0x10: +0x658 sets and clears its bits; what reads them isn't traced

    /** A use of it by the player's craft, as the program records it (+0x1e8, 20 bytes a type). */
    struct Use {
        bool made = false; // set by the use (0x48a270), cleared by the mission's +0x60c (0x40d1b0)
        int32_t by = 0;    // +0x1f0: the craft that made it
    };
    /** The kinds of use, by the program's table of their names (0x72fa84): Hail, Scan, Board and three more. */
    static constexpr size_t kUses = 6;
    std::array<Use, kUses> uses = {};

    /**
     * Its model's bounding radius (the node's sphere, +0x44's +0xc): the
     * biggest half-axis of the smallest ellipsoid of its box's shape about
     * the box's middle that holds every point (0x4c83b0, 0x4c7ee0), at its
     * model's scale, with its definition's `shieldPad` added (0.5 unless
     * given, 0x4c943c); a planet's is its definition's (World::spawn).
     */
    float radius = 0;
    /**
     * How many times its radius, with a craft's own added, keeps another
     * from warping (+0x288, 0x4acf60): its definition's
     * `warpSuppressionRadiusMultiplier` (0x4b17fe), 0 unless given.
     */
    float warpSuppression = 0;
    /**
     * The game camera's distance from its pivot and the pivot's from it,
     * in its spheres, scaled by its definition's `cameraRadiusScale` and
     * `pivotRadiusScale` (+0x17c, +0x180 of the definition; 0x4c8f3a), 1
     * unless given (0x4c9448).
     */
    float cameraRadiusScale = 1;
    float pivotRadiusScale = 1;
    /**
     * A planet's turning (+0xf8): its definition's `rotationSpeed` times
     * 0.7 to 1.3, and backwards one time in ten, as the program draws
     * them at its making (0x4b8c90). The program's numbers aren't
     * Reluva's: a compare takes the hosted run's (Game::setSpins).
     */
    float spin = 0;
    // A craft's flight (World::step), from its definitions.
    FlightDefinition flightDefinition;
    FlightState flight;
    CraftOrder order;
    /**
     * The way its AI last planned and the goal at its end (the AI's
     * +0x16c and +0x9c's last point), held from one order to the next
     * until the craft arrives: a path's or a point's first pass follows
     * it still (0x448d81).
     */
    struct Way {
        bool held = false;
        PathLeg leg;
        std::array<float, 3> goal = {0, 0, 0};
    };
    Way way;
    /**
     * Flown by the player's keys rather than its AI (+0x43c, which has
     * the smooth control take the craft's own place, +0x2a8: 0x4bfdc2).
     */
    bool direct = false;
    DirectControl control;
    /** Whether its AI gave its control a way this cycle, for the control to fly it (World::step). */
    bool flies = false;
    /** A craft's systems, how it takes damage and its weapons, from its definition (combat.h). */
    CombatDefinition combatDefinition;
    CraftCombat combat;
    /** What its definition gives its attacks, and its weapons' reaches as its AI reckons them (ai.h). */
    AttackDefinition attackDefinition;
    WeaponReaches reaches;

    /**
     * Whether it is a Craft, as the program's +0x18 bit 8 says (set by
     * Craft's constructor, 0x4ae6ee): a ship, a starbase or a planet,
     * whose classes derive from it (0x4baecd, 0x4be345).
     */
    bool craft() const;
    /** Where it is (+0xe8): the transform's position, moved by its centre turned by the transform's axes. */
    std::array<float, 3> position() const;
};

/**
 * Turns a transform to face along `forward`, keeping its position: up as
 * near the game's (0, 1, 0) as can be, right their cross (0x59ec10,
 * 0x4bf710). A forward of no length leaves it as it was; one straight up
 * or down takes (1, 0, 0) for right (a stand-in: that case isn't traced).
 */
void faceAlong(std::array<float, 12> &transform, const std::array<float, 3> &forward);

/** What a count of the world's objects asks (0x40d990). */
struct ObjectCount {
    int32_t team = -1; // of that team (+0x128), when 0 or more
    /** Within `radius` of `at`, when the radius is 0 or more. */
    std::array<float, 3> at = {0, 0, 0};
    float radius = -1;
    /** Of that definition, when not empty: compared in lower case, ".odf" added without an extension (0x6286c0). */
    std::string odf;
};

/** The world's objects, made from a map. */
class World {
public:
    /** The teams there are: the table of them at 0x766ca4 has nine. */
    static constexpr int32_t kTeams = 9;

    /** What spawning a map left out, and why. */
    struct Skipped {
        size_t noDefinition = 0; // no definition of that name, which the program logs and makes nothing for
        size_t noClass = 0;      // a definition without a quoted classLabel: no class to build
        size_t idsTaken = 0;     // an id whose slot another object holds: made with none (0x485aa9)
    };

    /**
     * Makes every object of `map` whose definition and class are found, in
     * the map's order, from its id, team, label and transform; each takes
     * an id from the table and gives it back for the map's (0x485e70).
     * @param planetsInTeams Whether planets join their team's list of
     *        crafts, as in 1.0 (0x481030); 1.1's and 1.2's leave out those
     *        their class's method +0x18 picks (0x48118d in 1.1), which in the
     *        hosted trace are the planets.
     */
    void spawn(const GameFiles &files, const SolMap &map, bool planetsInTeams = true);

    /**
     * The objects made, in the order they were made, gone ones too: the
     * program's object list ([[0x787084]+4]) has those not gone, the
     * newest first.
     */
    const std::vector<GameObject> &objects() const { return _objects; }
    const Skipped &skipped() const { return _skipped; }
    /** How many objects are of each class, by its classLabel as the definitions spell it, lowercased. */
    std::map<std::string, size_t> classCounts() const;

    /**
     * The object of an id, as the id table finds it (0x485eb0): null when
     * there's none, for a positive id and once it's removed.
     */
    ///@{
    const GameObject *find(int32_t id) const;
    GameObject *find(int32_t id);
    ///@}
    /**
     * The object of an id the missions' queries mostly ask for: found, made
     * (+0x18's bit 4, which every object's start sets, 0x48be3a, 0x48cdd7)
     * and not dead; else null.
     */
    const GameObject *live(int32_t id) const;
    /** The same of a craft (0x4107a0). */
    const GameObject *liveCraft(int32_t id) const;
    /**
     * A team's crafts, in the order they joined it: as the map makes them
     * (0x4866c0 adds each to its team's list, 0x481030). Teams are 0 to 8
     * (the table at 0x766ca4); empty for another.
     */
    const std::vector<int32_t> &teamCrafts(int32_t team) const;
    /**
     * How many objects a count takes in (0x40d990): every object of the
     * object list, removed or not, but the dead and the crafts left out of
     * counts.
     */
    size_t count(const ObjectCount &what) const;
    /**
     * Removes an object, as its class's removal does (vtable +0x10:
     * 0x486450, and Craft's 0x4a6420, which also makes it dead). It stays
     * in the object list and its team's until the world's part of the
     * cycle (sweep()).
     */
    void remove(int32_t id);
    /**
     * Deletes the objects removed (0x48c600, from 0x474929, after the
     * missions' pass): each leaves the object list and its team's, and its
     * id goes back to the table, the newest first.
     */
    void sweep();
    /**
     * The first object of a label in the object list, compared exactly,
     * removed or not (0x48bb30); null when there's none.
     */
    const GameObject *findLabel(std::string_view label) const;
    /**
     * Makes an object of a definition for the mission (0x40bf60 through
     * 0x4c7d00), as the map's are made but with the table's next id, its
     * definition's `label` or one of its name and a count (`%.8s%d`,
     * 0x6c2778), facing along the game's axes at `at`, of `team`, last in
     * its team's list.
     * @return Null when the definition, or its class, isn't found.
     */
    const GameObject *spawnObject(const GameFiles &files, const std::string &odf, int32_t team,
                                  const std::array<float, 3> &at);
    /**
     * Moves an object to another team (its class's +0x98, 0x48d940): out of
     * its team's list (0x4aabf0) and last in the new one's (0x4866c0), its
     * order given up. The program also gives it an order of type 4
     * (0x404710) and, for a craft with none, a group of the team's
     * (0x4809a0), which aren't made.
     */
    void setTeam(GameObject &o, int32_t team);
    /** The table of ids, as the objects made and deleted have left it. */
    const IdTable &ids() const { return _ids; }

    /**
     * The crafts' part of the world's cycle (0x474880): first each
     * craft's AI, the oldest first (0x404de0), its control given its way
     * (World::steer) and its weapons chosen; then each craft's own step,
     * the newest first (0x48d4b0): its fight, its flight by its control,
     * or by the player's keys when flown directly (flyDirect()), its
     * check of whether it may warp (World::checkWarp), its warp drive and
     * its weapons system; then every craft's weapons and shots.
     */
    void step(float dt, const std::vector<SolPath> &paths);
    /**
     * One craft's step alone, as step() takes it in two: the AI's
     * steering for its order (0x441400), then its flight (0x4bfd80). Along a path it steers for a point a look
     * ahead beyond where it is on the way to the path's next point, which
     * it takes once within the look ahead of it, and stops at the path's
     * last, where the order ends once within a fifth of its sphere; to
     * an object it steers for and stops at its position. See
     * docs/engines/stlegacy/systems/native-game.md (Flight).
     */
    void stepCraft(GameObject &o, float dt, const std::vector<SolPath> &paths);
    /**
     * Where a craft at `at` making for `goal` stops (0x438130): a goal in
     * a planet's sphere moves to before the planet. The program also goes
     * round craft and starbases in the way by their meshes (0x48b5b0),
     * and round moving planets, which Reluva doesn't.
     */
    std::array<float, 3> clearOf(const GameObject &o, const std::array<float, 3> &at, std::array<float, 3> goal) const;
    /**
     * A craft's check of whether it may warp, each cfg_WARP_SUPRESSION_TIMER
     * (0x4ac4b7): not while within its radius and a planet's times
     * cfg_PLANET_WARP_SUPPRESSION_RADIUS_MULTIPLIER of the planet's middle,
     * nor its radius and another craft's times that one's warpSuppression
     * (0x4abfb0). The program also looks through a third list (0x7872ac),
     * empty in STL12, whose objects aren't known.
     */
    void checkWarp(GameObject &o, float dt) const;
    /**
     * A craft's collisions with the planets near it, after its check
     * (0x4a8560, 0x4a80c0): one within the planet's warp suppression and
     * its own radius, node to node, has the check made
     * again the next pass (0x4a84c5). How near a planet has to be for the
     * collisions to find it (0x487ac0), and what they do within its
     * sphere, aren't followed.
     */
    void nearPlanets(GameObject &o) const;
    /** The engines' settings config.cfg gave, read by spawn(). */
    const EngineSettings &engineSettings() const { return _engineSettings; }
    /** The damage's settings config.cfg gave, read by spawn(). */
    const CombatSettings &combatSettings() const { return _combatSettings; }
    /** The game's clock as step() moves it on (the program's 0x62fcc0), for the fights' timings. */
    float clock() const { return _clock; }

    /** A hit a craft took this cycle, for the interface's trace. */
    struct HitTaken {
        Hit hit;
        uint32_t state = 0; // the program's random numbers' as it began
        HitResult result;
    };
    /**
     * A hit on a craft, as the program takes one (Craft's +0xd4, 0x4aaf40;
     * takeHit), its random numbers from `random`: nothing for one not
     * there, not a craft or dead. An enemy's marks it attacked (0x48a320,
     * just before, in the shots' hits: 0x5d9537); its hull at its end kills
     * it (death(), 0x4ae260). Each is kept in hitsTaken().
     */
    HitResult hit(const Hit &h, const HitRules &rules, ProgramRandom &random);
    /**
     * A craft's death (0x4ae260): dead (+0x14f) at once, and its systems
     * stopped (vfunc +0x134, 0x4a5cb0); the next cycle it begins dying
     * (0x4a9400), and is removed once its explosion's three seconds
     * (0x739590) have gone by (0x4a9480, 0x4a97b0).
     */
    void kill(GameObject &o);
    /** The hits given since the last step() began, those on a craft not there or dead too. */
    const std::vector<HitTaken> &hitsTaken() const { return _hitsTaken; }
    /**
     * Whether the crafts' own weapons deal their hits (Reluva's rules,
     * World::fire): not while a comparison gives the hosted program's
     * hits instead, its AI choosing what they fire at (slice 6).
     */
    bool weaponsHit = true;
    /** The rules for the hits the crafts' weapons deal. */
    HitRules hitRules;
    /**
     * Whether a team's crafts take damage ([0x766b50 + team], each of the
     * nine on as the teams are made, 0x48225a): a hit on one of a team's
     * that doesn't is passed over (0x4aaf6a). The missions set it with
     * `+0x5fc`, for one team or, under 0, all nine (0x40aee0).
     */
    void setTeamDamaged(int32_t team, bool on);
    bool teamDamaged(int32_t team) const;

    /** A draw of the hosted program's AI: at its pass, what it was for and the numbers' state before it. */
    struct GivenDraw {
        uint64_t pass = 0;
        AiDraw what = AiDraw::kManoeuvre;
        uint32_t state = 0;
    };
    /**
     * Gives the AI's draws the hosted program's states (a comparison's
     * -hosted-draws): each of the AI's draws first takes the state of the
     * next of its kind in the pass `pass` says, if there is one, the
     * hosted program's other draws not being made.
     */
    void giveDraws(std::vector<GivenDraw> draws);
    /** The missions' pass the world's step is part of, for the draws given. */
    uint64_t pass = 0;

    /** The attacks' settings config.cfg gave, read by spawn(). */
    const AttackSettings &attackSettings() const { return _attackSettings; }
    /**
     * The player's craft, whose attacks always fly by (0x442d24) and
     * whose weapons fire by its keys, not its AI; 0 for none.
     */
    int32_t playerCraft = 0;

    /** The rules RTS_CFG.h gave, read by spawn(). */
    const RuleSettings &ruleSettings() const { return _rules; }
    /** The map's extent, its least corner and its greatest, as spawn() read it. */
    ///@{
    const std::array<float, 3> &low() const { return _low; }
    const std::array<float, 3> &high() const { return _high; }
    ///@}

private:
    std::vector<GameObject> _objects;
    std::map<int32_t, size_t> _byId;
    std::map<int32_t, std::vector<int32_t>> _teams;
    Skipped _skipped;
    EngineSettings _engineSettings;
    RuleSettings _rules;
    CombatSettings _combatSettings;
    AttackSettings _attackSettings;
    std::map<int32_t, bool> _teamDamaged; // a team not here takes damage
    float _clock = 0;
    std::vector<HitTaken> _hitsTaken;
    // The program's numbers for the hits the native weapons deal and its
    // AI's draws; from 1, its seed not traced.
    ProgramRandom _combatRandom;
    IdTable _ids;
    bool _planetsInTeams = true;
    // The map's extent (0x766f08, from SolMap::extent: each axis's least, then its greatest).
    std::array<float, 3> _low = {0, 0, 0};
    std::array<float, 3> _high = {0, 0, 0};
    // Reluva's own random numbers, for what the program draws from its (0x62eaf0).
    std::mt19937 _random;
    // The labels made for objects with none (0x78e6cc): from 0 here, as
    // nothing before the mission is traced to set it.
    uint32_t _labels = 0;

    std::vector<GivenDraw> _givenDraws;
    size_t _nextDraw = 0;
    // The numbers an AI's draw takes (AiRandom).
    ProgramRandom &aiRandom(AiDraw what);
    // The AI's part of a craft's step (0x441970): its control given
    // where to go for its order; whether the control then flies it.
    bool steer(GameObject &o, const std::vector<SolPath> &paths);
    // A craft's attack on its order's target (the AI's mode 0xa, 0x445b40).
    void attack(GameObject &o, const GameObject &target);
    // Its control steered round an orbit, at its engines' top (0x4431d0, 0x4bf450).
    void steerOnOrbit(GameObject &o, const Orbit &orbit) const;
    // The control given nothing by the AI, without an order or at a
    // path's end (0x4be720 resets it each pass): it slows to a stop,
    // stops turning and comes level, as fly() says.
    static void idle(FlightState &f);
    // A craft's part of the fight each cycle: dying, and its shields' recharge.
    void stepFight(GameObject &o, float dt);
    // The AI's choice of weapons, in its step (0x4a6a40).
    void choose(GameObject &o);
    // Its weapons system's step, after its flight (0x4939a0), and the choice's time.
    void stepWeapons(GameObject &o, float dt);
    // Its weapons' steps once every craft has flown: its shots on their way, those made, its beams held.
    void fire(GameObject &o, float dt, std::vector<Hit> &hits);
    // Whether a weapon reaches its craft's target, and whether the target is within its arc.
    bool reaches(const GameObject &o, const WeaponDefinition &w) const;
    bool inArc(const GameObject &o, const WeaponDefinition &w, const std::array<float, 3> &to) const;
    // Its phasers fired (0x493e60), and its pulses (0x4937a0).
    void firePhasers(GameObject &o, bool ai);
    void firePulses(GameObject &o);
    // The weapons system's level's weight on its shots (0x5d78f0).
    float levelWeight(const GameObject &o) const;
    // A craft put last in its team's list (0x4866c0, 0x481030), as the release has it.
    // A planet's turning drawn from its definition's (GameObject::spin).
    void drawSpin(GameObject &g);
    void joinTeam(const GameObject &o);
    void leaveTeam(const GameObject &o);
};

} // namespace reluva::stlegacy
