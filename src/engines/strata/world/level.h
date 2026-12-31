// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/world/geometry.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::strata {

/** No sector, texture, special or thing: the index used where there's none. */
constexpr int kNone = -1;

/** How far from 0 a map's corners may be, either way: 512 grid cells across at most. */
constexpr float kMaxCoordinate = 32768;
/** The most damage a wall that breaks can take before it does. */
constexpr int kMaxWallStrength = 10000;
/** The most a floor's or ceiling's texture is moved, in texels, and a floor's scroll, in texels a second. */
///@{
constexpr float kMaxFlatOffset = 4096;
constexpr int kMaxFlatScroll = 1024;
///@}

/** `p` moved, if it must be, to within kMaxCoordinate of 0. */
inline Vec2 clampToMap(Vec2 p) {
    return {std::clamp(p.x, -kMaxCoordinate, kMaxCoordinate), std::clamp(p.y, -kMaxCoordinate, kMaxCoordinate)};
}

/**
 * `delta` cut short, if it must be, so that `box` moved by it stays within
 * kMaxCoordinate of 0: what's moved together stops at the edge together,
 * where each point clamped on its own would squash against it.
 */
inline Vec2 clampMove(const Box &box, Vec2 delta) {
    if (box.empty())
        return delta;
    return {std::max(-kMaxCoordinate - box.min.x, std::min(delta.x, kMaxCoordinate - box.max.x)),
            std::max(-kMaxCoordinate - box.min.y, std::min(delta.y, kMaxCoordinate - box.max.y))};
}

/** Bits of Wall::flags. */
namespace wallflag {
constexpr uint32_t kImpassable = 1 << 0;    // nothing passes, even through an opening
constexpr uint32_t kBlockMonsters = 1 << 1; // monsters don't pass; the player does
constexpr uint32_t kBlockSound = 1 << 2;    // a shot heard beyond it doesn't wake monsters there
constexpr uint32_t kUpperUnpegged = 1 << 3; // the upper texture hangs from the higher ceiling, not the lower
constexpr uint32_t kLowerUnpegged = 1 << 4; // the lower texture starts at this side's ceiling, not the step
constexpr uint32_t kSecret = 1 << 5;        // drawn on the automap as a plain wall, hiding a door
constexpr uint32_t kHidden = 1 << 6;        // never drawn on the automap
constexpr uint32_t kMapped = 1 << 7;        // seen by the player: on the automap (kept in saves, not in maps)
constexpr uint32_t kTranslucent = 1 << 8;   // its middle texture drawn half see-through
constexpr uint32_t kLadder = 1 << 9;        // players climb it, from its lower floor's side (or its front)
constexpr uint32_t kSaved = kImpassable | kBlockMonsters | kBlockSound | kUpperUnpegged | kLowerUnpegged | kSecret |
                            kHidden | kTranslucent | kLadder; // the flags a map file keeps
} // namespace wallflag

/** Bits of Sector::flags. */
namespace sectorflag {
constexpr uint32_t kSecret = 1 << 0;      // entering it counts as finding a secret
constexpr uint32_t kSecretFound = 1 << 1; // found already (kept in saves, not in maps)
constexpr uint32_t kCarry = 1 << 2;       // its floor's scroll carries what stands on it
constexpr uint32_t kWater = 1 << 3;       // water fills it up to its waterZ
} // namespace sectorflag

/** Bits of Thing::flags: which skills it's there at, and how it waits. */
namespace thingflag {
constexpr uint32_t kEasy = 1 << 0;   // the two easiest skills
constexpr uint32_t kMedium = 1 << 1; // the middle one
constexpr uint32_t kHard = 1 << 2;   // the two hardest
constexpr uint32_t kAmbush = 1 << 3; // a monster waits until it sees the player, deaf to shots
constexpr uint32_t kAllSkills = kEasy | kMedium | kHard;
} // namespace thingflag

/** How a sector's light changes by itself. */
enum class LightFx { kNone, kFlicker, kStrobe, kStrobeSlow, kGlow, kCount };

/** The textures on one side of a wall: kNone where there's none. */
struct Side {
    int upper = kNone;  // above an opening, where the other side's ceiling is lower
    int middle = kNone; // a solid wall's; on an opening, a see-through grate or window
    int lower = kNone;  // below an opening, where the other side's floor is higher
    float offsetX = 0;  // texels
    float offsetY = 0;  // texels
};

/**
 * A wall from `v1` to `v2`. Its front sector is on the left, looking from
 * v1 to v2 (so a sector drawn counter-clockwise has its walls' fronts
 * inside); a wall with a back sector too is an opening between the two.
 */
struct Wall {
    int v1 = 0;
    int v2 = 0;
    int front = kNone;
    int back = kNone;
    Side frontSide;
    Side backSide;
    uint32_t flags = 0; // wallflag bits
    Special special;
    int tag = 0; // the sectors (or, for some specials, things) it acts on; the monsters that set off a killed one
    // An opening that breaks: the damage it takes first (0: it doesn't), and what its middles become then.
    int strength = 0;
    int brokenTex = kNone;
    // In play, the damage it can take still; 0 once broken, or for one that doesn't break.
    int health = 0;

    /** Whether it's an opening between two sectors rather than a solid wall. */
    bool twoSided() const { return back != kNone; }
    /** The side facing `sector` (the front's if it faces neither). */
    ///@{
    Side &sideFacing(int sector) { return sector == back && back != front ? backSide : frontSide; }
    const Side &sideFacing(int sector) const { return sector == back && back != front ? backSide : frontSide; }
    ///@}
    /** The sector on the other side from `sector`, kNone for a solid wall. */
    int other(int sector) const { return sector == front ? back : front; }
};

/**
 * A mark left on a wall, a bullet's hole or a blast's scorch: only drawn,
 * it changes nothing in play. It moves with the edge of the part it's on,
 * so one on a door goes up with it.
 */
struct WallMark {
    enum Kind : uint8_t { kHole, kScorch };
    enum Part : uint8_t { kUpper, kMiddle, kLower };
    int wall = kNone;
    bool back = false; // on the side facing the wall's back sector
    Part part = kMiddle;
    Kind kind = kHole;
    float along = 0; // its middle's distance from the wall's start, in map units
    // Its middle's height over the edge its part moves with: an upper's bottom (the lower ceiling), a lower's
    // top (the higher floor), a solid wall's floor. Under it is below that edge.
    float height = 0;
    float radius = 1;  // in map units
    uint32_t seed = 0; // what tells one mark's pattern from another's
};

/** An area of the map with one floor and one ceiling. */
struct Sector {
    float floorZ = 0;
    float ceilZ = 128;
    int floorTex = kNone;
    int ceilTex = kNone; // the sky texture makes it open to the sky
    int light = 192;     // 0 (black) to 255 (as bright as the texture)
    LightFx lightFx = LightFx::kNone;
    int damage = 0;     // health a second lost standing on its floor (without a suit)
    uint32_t flags = 0; // sectorflag bits
    int tag = 0;
    // How far the floor's and ceiling's textures are moved east and north, in texels (map units), and how fast the
    // floor's moves, in whole texels a second, so that it's back where it began after 4096 seconds. Only with
    // sectorflag::kCarry does what stands on the floor move with it.
    Vec2 floorOffset;
    Vec2 ceilOffset;
    Vec2 floorScroll;
    int tint = 0; // its light's colour, 0 white (content/palette.h's tintName())
    int fog = 0;  // its fog's colour, 0 none (fogName()), hiding more with distance from the view
    // With sectorflag::kWater, its surface's height, and the texture it's drawn with, from above and from below.
    float waterZ = 0;
    int waterTex = kNone;

    /** Whether it has water now: a floor raised to the surface or over it dries it. */
    bool water() const { return (flags & sectorflag::kWater) && waterZ > floorZ; }

    // Worked out by Level::rebuild().
    std::vector<int> walls; // every wall with it on either side
    Box bounds;
};

/** Something placed on the map: where the player starts, a monster, an item. */
struct Thing {
    std::string type; // a ThingDef's name (things.h)
    Vec2 pos;
    float angle = 0;                        // degrees, 0 east, counter-clockwise
    uint32_t flags = thingflag::kAllSkills; // thingflag bits
    int tag = 0; // a teleport destination's, a terminal's message, or a monster's for walls set off when killed
};

/** The facts about a map beside its shapes. */
struct MapInfo {
    std::string title;                 // shown as it starts and in the intermission
    std::string music;                 // a file of the project's music/ folder, or empty for silence
    std::string sky = "SKY1";          // the texture shown wherever a ceiling is the sky
    std::string next;                  // the map after this one's exit; empty: the episode ends
    std::string secretNext;            // where a secret exit goes
    int par = 0;                       // seconds, for the intermission; 0 for none
    std::vector<std::string> messages; // shown by terminals and message walls, by tag from 1
};

/**
 * A map's shapes and contents: vertices, walls, sectors and things, with
 * what's worked out from them for drawing and moving (rebuild()). The
 * editor changes it, and play changes its sectors' heights and lights.
 */
class Level {
public:
    MapInfo info;
    std::vector<Vec2> vertices;
    std::vector<Wall> walls;
    std::vector<Sector> sectors;
    std::vector<Thing> things;
    std::string script; // the text of its .script file, beside its map's: empty for none

    /**
     * Works out each sector's walls and bounds, and the grid of walls used
     * to find what's near a point. Call after changing any shape.
     */
    void rebuild();
    /** Drops what rebuild() works out, to keep a copy small (the editor's undo); rebuild() before using it again. */
    void forgetBuilt();

    /** The vertices of a wall. */
    ///@{
    Vec2 start(const Wall &w) const { return vertices[size_t(w.v1)]; }
    Vec2 end(const Wall &w) const { return vertices[size_t(w.v2)]; }
    ///@}

    /** Whether `p` is inside sector `s` (by every wall it has, so holes in it are outside). */
    bool insideSector(int s, Vec2 p) const;
    /**
     * The sector `p` is in: `hint` first, then its neighbours, then every
     * sector. kNone when it's in none (outside the map, or in a pillar).
     */
    int sectorAt(Vec2 p, int hint = kNone) const;

    /** The walls whose grid cells overlap the box around `p`, `radius` out; each once. */
    void wallsNear(Vec2 p, float radius, std::vector<int> &out) const;

    /** The walls whose grid cells the segment from `a` to `b` passes through; each once. */
    void wallsAlong(Vec2 a, Vec2 b, std::vector<int> &out) const;
    /** The box around every vertex. */
    const Box &bounds() const { return _bounds; }

    /** The lowest and highest floor and ceiling next to sector `s`, through its openings; its own if none. */
    ///@{
    float lowestNeighbourFloor(int s) const;
    float highestNeighbourFloor(int s) const;
    float nextHigherNeighbourFloor(int s) const;
    float lowestNeighbourCeiling(int s) const;
    float highestNeighbourCeiling(int s) const;
    int brightestNeighbourLight(int s) const;
    int darkestNeighbourLight(int s) const;
    ///@}
    /** The nearest floor (or ceiling) next to sector `s` above (or below) its own; its own if none. */
    float nextNeighbourHeight(int s, bool ceiling, bool up) const;

    /**
     * The free-standing block wall `wall` is one of, as a push wall moves:
     * a closed loop of solid walls, all with the same sector in front and
     * none inside, whose corners no other wall shares. Its corners go into
     * `corners`, each once; false, and `corners` empty, if it isn't one.
     */
    bool freeBlock(int wall, std::vector<int> &corners) const;
    /**
     * How far the block with corners `corners` slides along `dir` (of
     * length 1), up to `most`, before it meets another wall: 1 short of it,
     * or 0 if it can't go so far.
     */
    float blockSlide(const std::vector<int> &corners, Vec2 dir, float most) const;

private:
    static constexpr float kCell = 128; // the wall grid's cells, in map units

    Box _bounds;
    Vec2 _gridOrigin;
    int _gridW = 0;
    int _gridH = 0;
    std::vector<std::vector<int>> _grid;
    mutable std::vector<uint32_t> _seen; // for wallsNear's de-duplication
    mutable uint32_t _seenStamp = 0;
};

} // namespace reluva::strata
