// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/collision_world.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/routes.h"
#include "engines/zero/formats/worlds.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::zero {

/** Where on a map a soldier can be put. */
struct StartPlace {
    gfx::Vec3 place{};
    float yaw = 0;
};

/** A command post as a map has it: its own settings over its class's. */
struct PostSetup {
    std::string name;
    size_t file = 0;
    int object = -1; ///< Its number among what's placed.
    gfx::Mat4 place{};
    Properties properties;

    /** A setting; empty without it. */
    std::string value(std::string_view setting) const { return valueOf(properties, setting); }
};

/** A map as a battle needs it: what stops things on it, its water, and what's for the computer's soldiers. */
class Battlefield {
public:
    /** Loads the map of a file, in place of the last one. */
    Error load(const Catalog &catalog, size_t file);
    /** Takes one made of these, in place of the last one. Of the map, its objects aren't bumped into. */
    void take(CollisionWorld world, World map, std::vector<MapPath> paths, std::vector<PostSetup> posts);

    const CollisionWorld &world() const { return _world; }
    std::optional<float> water() const { return _water; }
    /** Whether a place is outside all the shapes a battle has to stay in; never without any. */
    bool isOutside(const gfx::Vec3 &place) const;
    /** Adds a path as one of those: it goes round open ground, and bulges everywhere. */
    void addBounds(const MapPath &path);
    /** What's placed on it, by the numbers the world has them under. */
    const std::vector<WorldObject> &objects() const { return _map.objects; }
    /** What kind of thing one of those is in the program, in lower case: "vehiclespawn"; empty if it isn't known. */
    std::string baseOf(size_t object) const { return object < _bases.size() ? _bases[object] : std::string(); }
    const std::vector<PostSetup> &posts() const { return _posts; }
    const std::vector<WorldBarrier> &barriers() const { return _map.barriers; }
    const std::vector<WorldHint> &hints() const { return _map.hints; }
    const RoutePlan &plan() const { return _plan; }
    /** A region or a path by name, any case; null without one. */
    ///@{
    const WorldRegion *region(const std::string &name) const;
    const MapPath *path(const std::string &name) const;
    ///@}
    /**
     * Open, nearly level ground near a place, with nothing between it and
     * another such place `ahead` metres on, which its yaw faces.
     */
    std::optional<StartPlace> openGround(const gfx::Vec3 &near, float ahead) const;
    /** The same near the first of its command posts. */
    std::optional<StartPlace> start(float ahead) const;

private:
    std::optional<gfx::Vec3> groundAt(const gfx::Vec3 &place) const;

    CollisionWorld _world;
    std::optional<float> _water;
    std::vector<std::vector<gfx::Vec3>> _bounds;
    World _map;
    std::vector<MapPath> _paths;
    RoutePlan _plan;
    std::vector<PostSetup> _posts;
    std::vector<std::string> _bases; // of each object
};

} // namespace reluva::zero
