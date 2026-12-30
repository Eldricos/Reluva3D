// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The native game's world: a map's objects made from their definitions,
// as the program's map loader makes them (0x486a90, 0x4c78c0, 0x4c7d00),
// and found again by their id and their label as the missions ask
// (0x485eb0, 0x48bb10). See docs/engines/stlegacy/systems/native-game.md.

#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game/flight.h"
#include "engines/stlegacy/game_files.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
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
        kObject, // towards an object (0x404730, from +0x2b4)
    };
    Kind kind = Kind::kNone;
    /**
     * 5, or 0x2d with the mission's flag (0x408646): 0x2d lets the craft
     * warp to a path's end further than its warp limit (0x4489f1).
     */
    int32_t type = 0;
    size_t path = 0;  // in SolMap::paths
    size_t point = 0; // the path's point it is making for (the AI's +0x168)
    int32_t target = 0;
    /** The way to that point the AI planned (+0x16c), when `planned`. */
    PathLeg leg;
    bool planned = false;
};

/** An object of the world. */
struct GameObject {
    /** Its id, as the missions are given it: the map's EntityID, negative (0x485ec7). */
    int32_t id = 0;
    std::string label;
    /** Its definition's name, as the map spells it. */
    std::string odf;
    std::string classLabel;
    ObjectClass type = ObjectClass::kOther;
    int32_t team = 0;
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
    /** Its index in SolMap::objects. */
    size_t mapIndex = 0;

    // Its state that the missions ask of and set, where the program keeps
    // it in the object; each starts as the constructors leave it (0x48617e,
    // 0x48cc43, 0x4ae7c5).
    bool removed = false;   // +0x2b: no longer found by its id (0x485ee0), once removed (0x48646e)
    bool dead = false;      // +0x14f: a craft removed (0x4a642c), or destroyed; skipped by the counts
    bool uncounted = false; // +0x340, a craft's: left out of the counts (0x40dacb); what sets it isn't traced
    bool scripted = false;  // +0x33c, a craft's: taking the mission's orders (+0x21c sets it)
    bool noShadow = false;  // +0x2a: casts no shadow (0x5801c5); +0x0b8 sets it
    bool shown = true;      // +0x28, which the shadow test also reads (0x5801f2); +0x490 sets it
    bool flag1b6 = false;   // +0x1b6, a craft's: +0x3f4 sets it; what reads it isn't traced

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
    // A craft's flight (World::step), from its definitions.
    FlightDefinition flightDefinition;
    FlightState flight;
    CraftOrder order;
    /**
     * Flown by the player's keys rather than its AI (+0x43c, which has
     * the smooth control take the craft's own place, +0x2a8: 0x4bfdc2).
     */
    bool direct = false;
    DirectControl control;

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
        size_t idsTaken = 0;     // an id the map gave another object, given a new one (not traced)
    };

    /**
     * Makes every object of `map` whose definition and class are found, in
     * the map's order, from its id, team, label and transform.
     * @param planetsInTeams Whether planets join their team's list of
     *        crafts, as in 1.0 (0x481030); 1.1's and 1.2's leave out those
     *        their class's method +0x18 picks (0x48118d in 1.1), which in the
     *        hosted trace are the planets.
     */
    void spawn(const GameFiles &files, const SolMap &map, bool planetsInTeams = true);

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
     * world, removed or not, but the dead and the crafts left out of counts.
     */
    size_t count(const ObjectCount &what) const;
    /**
     * Removes an object, as its class's removal does (vtable +0x10:
     * 0x486450, and Craft's 0x4a6420, which also makes it dead).
     */
    void remove(int32_t id);
    /** The first object of a label, compared exactly (0x48bb30); null when there's none. */
    const GameObject *findLabel(std::string_view label) const;

    /**
     * The crafts' part of the world's cycle (0x474880): each with an order
     * and a physics definition flies `dt` game seconds along it, as
     * World::stepCraft says, or by the player's keys when flown directly
     * (flyDirect()); then each with a physics definition looks
     * whether it may warp (World::checkWarp), and its warp drive engages.
     */
    void step(float dt, const std::vector<SolPath> &paths);
    /**
     * One craft's step: the AI's steering for its order (0x441400), then
     * its flight (0x4bfd80). Along a path it steers for a point a look
     * ahead beyond where it is on the way to the path's next point, which
     * it takes once within the look ahead of it, and stops at the path's
     * last; to an object it steers for and stops at its position. See
     * docs/engines/stlegacy/systems/native-game.md (Flight).
     */
    void stepCraft(GameObject &o, float dt, const std::vector<SolPath> &paths) const;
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
    /** The engines' settings config.cfg gave, read by spawn(). */
    const EngineSettings &engineSettings() const { return _engineSettings; }

private:
    std::vector<GameObject> _objects;
    std::map<int32_t, size_t> _byId;
    std::map<int32_t, std::vector<int32_t>> _teams;
    Skipped _skipped;
    EngineSettings _engineSettings;
};

} // namespace reluva::stlegacy
