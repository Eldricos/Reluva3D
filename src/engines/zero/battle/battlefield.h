// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/collision_world.h"
#include "engines/zero/formats/catalog.h"

#include <optional>
#include <string>
#include <vector>

namespace reluva::zero {

/** Where on a map a soldier can be put. */
struct StartPlace {
    gfx::Vec3 place{};
    float yaw = 0;
};

/** A map as a battle needs it: what stops things on it, and its water. */
class Battlefield {
public:
    /** Loads the map of a file, in place of the last one. */
    Error load(const Catalog &catalog, size_t file);

    const CollisionWorld &world() const { return _world; }
    std::optional<float> water() const { return _water; }
    /** What's placed on it, by the numbers the world has them under. */
    const std::vector<WorldObject> &objects() const { return _objects; }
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
    std::vector<WorldObject> _objects;
    std::vector<gfx::Vec3> _posts;
};

/** What a model is bumped into as; empty where it has nothing for it. */
CollisionModel loadCollision(const Catalog &catalog, const std::string &model, size_t file);

} // namespace reluva::zero
