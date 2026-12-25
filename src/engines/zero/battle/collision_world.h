// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/collision.h"
#include "engines/zero/formats/terrain.h"
#include "engines/zero/formats/worlds.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::zero {

class Catalog;
struct Skeleton;

/** The kinds of things a class can stop, a bit each. All but cables, which only hold on to what says so. */
enum class Stops : uint8_t { kSoldiers = 1, kShots = 2, kVehicles = 4, kCables = 8, kAll = 7 };

/** What a model is bumped into as. */
struct CollisionModel {
    std::vector<CollisionMesh> meshes;
    std::vector<CollisionShape> shapes; ///< In the model's space, once placed; until then in their bones'.
};

/** Where something moving first meets what's fixed. */
struct RayHit {
    float fraction = 1; ///< Of the way from start to end.
    gfx::Vec3 point{};
    gfx::Vec3 normal{0, 1, 0}; ///< Towards where it came from.
    int object = -1;           ///< The number it was added with; -1 for the ground.
};

/** Where a ball is into something fixed. */
struct Contact {
    gfx::Vec3 normal{0, 1, 0}; ///< The way out.
    float depth = 0;
    int object = -1;
};

/** What stops things moving. */
class Obstacles {
public:
    virtual ~Obstacles() = default;
    /** The first thing in the way that stops `what`. */
    virtual std::optional<RayHit> ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what) const = 0;
    /** Everything that stops `what` a ball is in. */
    virtual std::vector<Contact> ball(const gfx::Vec3 &centre, float radius, Stops what) const = 0;
};

/**
 * What of a map stands still and stops things: its ground, and what's
 * placed on it (docs/engines/zero/games/swbf/systems/collision.md).
 */
class CollisionWorld : public Obstacles {
public:
    /** Adds the ground's faces; there are none where it has holes. */
    void addGround(const Terrain &terrain);
    /**
     * Adds something placed. Its class's settings say which of its shapes
     * stop what; its meshes stop everything.
     * @param object What to know it by in what's found.
     */
    void addObject(const CollisionModel &model, const ObjectClass &type, const gfx::Mat4 &place, int object);
    /** Adds a shape stopping `stops`, a mask of Stops. */
    void addShape(const CollisionShape &shape, const gfx::Mat4 &place, uint8_t stops, int object);
    /** Adds a face stopping `stops`, flat and convex, its corners in order. */
    void addFace(const std::vector<gfx::Vec3> &corners, Stops stops, int object);
    /** Must follow the last thing added, before anything is looked for. */
    void finish();
    /** Lets it all go. */
    void clear();

    std::optional<RayHit> ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what) const override;
    std::vector<Contact> ball(const gfx::Vec3 &centre, float radius, Stops what) const override;
    size_t size() const { return _items.size(); }

private:
    struct Item {
        // A face's corners, from `first`, or without any, a shape.
        uint32_t first = 0;
        uint32_t corners = 0;
        uint8_t stops = 0;
        int object = -1;
        gfx::Vec3 normal{};
        gfx::Mat4 place{}; // a shape's
        CollisionShape::Kind kind = CollisionShape::Kind::kSphere;
        gfx::Vec3 size{};
        gfx::Vec3 low{};
        gfx::Vec3 high{};
    };

    bool rayFace(const Item &item, const gfx::Vec3 &from, const gfx::Vec3 &way, RayHit &best) const;
    // Whether a ray goes through the box round something, before it's looked at closely.
    static bool isNear(const Item &item, const gfx::Vec3 &from, const gfx::Vec3 &way, float most);
    static bool rayShape(const Item &item, const gfx::Vec3 &from, const gfx::Vec3 &way, RayHit &best);
    bool ballFace(const Item &item, const gfx::Vec3 &centre, float radius, Contact &out) const;
    static bool ballShape(const Item &item, const gfx::Vec3 &centre, float radius, Contact &out);
    int cellOf(float at, size_t axis) const;

    std::vector<gfx::Vec3> _points;
    std::vector<Item> _items;
    // The items in each square of the map, x first.
    std::array<float, 2> _low{};
    std::array<int, 2> _across{};
    std::vector<uint32_t> _starts; // in _inCells, by square, and the end
    std::vector<uint32_t> _inCells;
};

/** What a class's settings say its shapes stop, by name: a mask of Stops for each of `shapes`. */
std::vector<uint8_t> shapeStops(const ObjectClass &type, const std::vector<CollisionShape> &shapes);

/** Puts shapes given in their bones' spaces in the model's. */
void placeShapes(std::vector<CollisionShape> &shapes, const Skeleton &skeleton);
/** What a model is bumped into as, its shapes by their bones; empty where it has nothing for it. */
CollisionModel loadCollision(const Catalog &catalog, const std::string &model, size_t file);
/** Puts those where the model's skeleton at rest has them. */
void placeShapes(const Catalog &catalog, const std::string &model, size_t file, CollisionModel &out);

} // namespace reluva::zero
