// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/scene.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace reluva::jedi {

/** A wall's part of a third flags word that says who may pass its opening. */
struct Passage {
    static constexpr int kMask = 3;
    static constexpr int kAlways = 1; // however high the step
    static constexpr int kNever = 2;
    static constexpr int kNotEnemies = 4;
    static constexpr int kShared = 0xf; // the bits that both sides of an opening have

    /** Whether a wall opens on a sector that one could walk into. */
    static bool isOpen(const SceneWall &wall) { return wall.next >= 0 && (wall.flags[2] & kMask) != kNever; }
};

/** A sector's wall. */
struct WallPlace {
    int sector = -1;
    int wall = -1;

    bool operator==(const WallPlace &) const = default;
};

/**
 * A straight path seen from above, and the walls it crosses in turn
 * (0x5ba5c, 0x5baa4).
 */
class LinePath {
public:
    LinePath(const Scene &scene, const Level::Vertex &from, const Level::Vertex &to)
        : _scene(scene), _from(from), _to(to) {}

    /** The nearest of a sector's walls that it crosses and hasn't yet; -1 when it ends in the sector. */
    int next(int sector);
    /** Where, and about how far along. */
    ///@{
    const Level::Vertex &place() const { return _place; }
    Fixed distance() const { return _distance; }
    ///@}

private:
    /** Where it crosses a wall, if it does (0x56e80, 0x57130). */
    std::optional<Level::Vertex> crossing(const Level::Vertex &left, const Level::Vertex &right) const;

    const Scene &_scene;
    Level::Vertex _from;
    Level::Vertex _to;
    std::vector<WallPlace> _crossed;
    Level::Vertex _place;
    Fixed _distance = 0;
};

/** Where something as wide and high as itself wants to be, and what it can get over. */
struct Stand {
    static constexpr Fixed kFar = 9999 * kOne;

    Vector3 from;
    Level::Vertex to;
    Fixed y = 0;
    Fixed radius = 0;
    Fixed height = 0;
    Fixed top = 0;        // no ceiling may be under it
    Fixed step = 0;       // no floor may be over it
    Fixed deepest = kFar; // nor any under this
    Fixed room = 0;       // the least from floor to ceiling
    bool passesObjects = false;
};

/** What stops something, as a line to slide along. */
struct Obstacle {
    Fixed directionX = 0;
    Fixed directionZ = 0;
    Level::Vertex place;
    int angle = 0;
    WallPlace wall;  // none for an object
    int object = -1; // set too when it's in the sector behind the wall
};

/** What Collision finds about a Stand. */
struct Footing {
    bool fits = false;
    std::optional<Obstacle> obstacle; // when it doesn't, unless its own sector is what doesn't
    /** The highest floor and lowest ceiling about it, a pit's and a sky's where they're solid, and whose they are. */
    ///@{
    Fixed floor = Stand::kFar;
    Fixed ceiling = -Stand::kFar;
    int floorSector = -1;
    int ceilingSector = -1;
    ///@}
    /** The same, with walkways and water's bottoms left out. */
    ///@{
    Fixed plainFloor = Stand::kFar;
    Fixed plainCeiling = -Stand::kFar;
    ///@}
};

/** Whether one can be at a place, against the walls, floors, ceilings and objects about it (0x5b3a4). */
class Collision {
public:
    explicit Collision(const Scene &scene) : _scene(scene), _seen(scene.sectors.size()) {}

    Footing stand(int sector, const Stand &where);
    /** Calls for each sector a stand reaches, by openings of any height (0x5b85c). */
    void eachSector(int sector, const Stand &where, const std::function<void(int)> &visit);

private:
    bool enter(int sector, bool always);
    void spread(int sector, const std::function<void(int)> &visit);
    /** The object a stand's in the way of; -1 for none (0x5b028). */
    int objectInWay(const SceneSector &sector);
    bool reaches(const SceneSector &sector, const SceneWall &wall) const;

    const Scene &_scene;
    std::vector<bool> _seen;
    Stand _where;
    Footing _found;
};

} // namespace reluva::jedi
