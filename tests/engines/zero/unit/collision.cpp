// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: what things bump into, on data made here.

#include "engines/zero/battle/collision_world.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <cmath>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

void near(float a, float b, float by = 0.01f) {
    CHECK(std::abs(a - b) <= by);
}

void testMesh() {
    // A square of four corners, in the tree's leaf: its corners' count, its box, and their numbers.
    const Data leaf = join({{4}, Data(6, 0), u16s({0, 1, 2, 3})});
    const Data points = floats({0, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1});
    const Data mesh = join(
        {chunk(tag("NAME"), text("floor")), chunk(tag("POSI"), points), chunk(tag("TREE"), chunk(tag("LEAF"), leaf))});
    CollisionMesh read;
    CHECK(!readCollisionMesh(as(tag("coll"), mesh), read));
    CHECK(read.points.size() == size_t(4) && read.faces.size() == size_t(1));
    CHECK(read.faces[0] == std::vector<uint16_t>({0, 1, 2, 3}));
    const Data wrong = join({{3}, Data(6, 0), u16s({0, 1, 9})});
    const Data beyond = join({chunk(tag("POSI"), points), chunk(tag("TREE"), chunk(tag("LEAF"), wrong))});
    CHECK(bool(readCollisionMesh(as(tag("coll"), beyond), read)));

    const Data place = floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 0, 0});
    const Data shape = join({u32s({2}), floats({0.5f, 3, 0})});
    const Data shapes = join({chunk(tag("INFO"), text("post")), chunk(tag("NAME"), text("p_pole")),
                              chunk(tag("PRNT"), text("root")), chunk(tag("XFRM"), place), chunk(tag("DATA"), shape)});
    std::string model;
    std::vector<CollisionShape> list;
    CHECK(!readCollisionShapes(as(tag("prim"), shapes), model, list));
    CHECK(model == "post" && list.size() == size_t(1));
    CHECK(list[0].kind == CollisionShape::Kind::kCylinder);
    near(list[0].size[0], 0.5f);
    near(list[0].size[1], 1.5f); // half of it
    near(list[0].place[12], 5);
}

// A floor 200 metres wide, a wall across it at z = 20, and a ball standing on it at x = 10.
CollisionWorld makeWorld() {
    CollisionWorld world;
    world.addFace({{-100, 0, -100}, {-100, 0, 100}, {100, 0, 100}, {100, 0, -100}}, Stops::kAll, -1);
    world.addFace({{-100, 0, 20}, {-100, 10, 20}, {100, 10, 20}, {100, 0, 20}}, Stops::kAll, 1);
    CollisionModel model;
    model.shapes.push_back({"ball", "", CollisionShape::Kind::kSphere, gfx::identity(), {1, 0, 0}});
    ObjectClass type;
    type.properties.emplace_back(hashName("SoldierCollision"), "ball");
    type.properties.emplace_back(hashName("OrdnanceCollision"), "NONE");
    gfx::Mat4 place = gfx::identity();
    place[12] = 10;
    place[13] = 1;
    world.addObject(model, type, place, 2);
    world.finish();
    return world;
}

void testWorld() {
    const CollisionWorld world = makeWorld();
    const auto down = world.ray({0, 5, 0}, {0, -5, 0}, Stops::kSoldiers);
    CHECK(down.has_value());
    near(down->fraction, 0.5f);
    near(down->normal[1], 1);
    CHECK(down->object == -1);
    const auto wall = world.ray({0, 1, 0}, {0, 1, 40}, Stops::kShots);
    CHECK(wall.has_value() && wall->object == 1);
    near(wall->point[2], 20);
    near(wall->normal[2], -1);
    CHECK(!world.ray({0, 1, 0}, {0, 1, 19}, Stops::kShots));

    // The ball stops soldiers, and shots go through it.
    const auto met = world.ray({5, 1, 0}, {15, 1, 0}, Stops::kSoldiers);
    CHECK(met.has_value() && met->object == 2);
    near(met->point[0], 9);
    CHECK(!world.ray({5, 1, 0}, {15, 1, 0}, Stops::kShots));

    const auto on = world.ball({0, 0.4f, 0}, 0.5f, Stops::kSoldiers);
    CHECK(on.size() == size_t(1));
    near(on[0].depth, 0.1f);
    near(on[0].normal[1], 1);
    CHECK(world.ball({0, 2, 0}, 0.5f, Stops::kSoldiers).empty());
}

void testStops() {
    const std::vector<CollisionShape> shapes{{"p_a", "", CollisionShape::Kind::kSphere, gfx::identity(), {1, 0, 0}},
                                             {"p_b", "", CollisionShape::Kind::kSphere, gfx::identity(), {1, 0, 0}}};
    ObjectClass type;
    CHECK(shapeStops(type, shapes) == std::vector<uint8_t>({7, 7})); // nothing said, they stop everything
    type.properties.emplace_back(hashName("SoldierCollision"), "p_a");
    type.properties.emplace_back(hashName("OrdnanceCollision"), "CLEAR");
    CHECK(shapeStops(type, shapes) == std::vector<uint8_t>({5, 4}));
}

const test::Suite kSuite("zero.unit.collision", {
                                                    {"mesh", [](const auto &) { testMesh(); }},
                                                    {"world", [](const auto &) { testWorld(); }},
                                                    {"stops", [](const auto &) { testStops(); }},
                                                });

} // namespace
