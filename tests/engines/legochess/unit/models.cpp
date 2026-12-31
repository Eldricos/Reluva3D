// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The models, their looks and their animations, on files built here.

#include "engines/legochess/formats/animation.h"
#include "engines/legochess/formats/model.h"
#include "tests/engines/legochess/unit/bytes.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cstdint>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::legochess;
using legochess_test::Bytes;

constexpr uint32_t kNone = 0xffffffff;

// A node of no turn but a quarter one about z if `turned`, at (x, 0, 0).
void node(Bytes &b, uint32_t part, uint32_t child, uint32_t next, float x, bool turned = false) {
    b.u32({part, child, next});
    if (turned)
        b.f32({0, 1, 0, -1, 0, 0, 0, 0, 1});
    else
        b.f32({1, 0, 0, 0, 1, 0, 0, 0, 1});
    b.f32({x, 0, 0});
}

// Two parts of a triangle each, the second placed after the first.
std::vector<uint8_t> twoParts() {
    constexpr uint32_t kFaces = 72;
    constexpr uint32_t kVertices = kFaces + 2 * 16;
    constexpr uint32_t kMasks = kVertices + 6 * 12;
    constexpr uint32_t kParts = kMasks + 2 * 4;
    constexpr uint32_t kFrame = kParts + 2 * 36;
    Bytes b;
    b.u32({1, 0, 0, 0, 0, 6, 2, 0, kVertices, kFaces, 0, 0, kMasks, 0, 0, kParts, kFrame, 0});
    b.u32({0, 1, 2, 0}).u32({2, 1, 0, 1});
    for (int i = 0; i < 6; i++)
        b.f32({float(i), 1, 2});
    b.u32({1, 6});
    b.u32({0, 3, 0, 1, 0, 0, 0, 0, 0}).u32({3, 3, 1, 1, 0, 0, 0, 0, 0});
    b.u32({kFrame + 20}).f32({1, 2, 3, 4});
    node(b, 0, 1, kNone, 10, true);
    node(b, 1, kNone, kNone, 5);
    return b.data;
}

void surface(Bytes &b, uint32_t texture, uint32_t flags) {
    b.u32({texture, flags}).f32({0, 0, 1, 0, 1, 1});
}

void testMesh() {
    Mesh mesh;
    CHECK(!mesh.parse(twoParts()));
    CHECK(mesh.jointed && mesh.vertices.size() == 6 && mesh.faces.size() == 2 && mesh.parts.size() == 2);
    CHECK(mesh.vertices[4][0] == 4 && mesh.faces[1].vertices[0] == 2 && mesh.faces[1].smoothing == 6);
    CHECK(mesh.parts[1].firstVertex == 3 && mesh.bounds.radius == 4 && mesh.bounds.center[2] == 3);

    // The second is turned with the first, and moved along its turned axis.
    std::vector<gfx::Mat4> places;
    CHECK(!placeParts(mesh.nodes, 2, places) && places.size() == 2);
    const gfx::Vec3 at = gfx::transformPoint(places[1], {1, 0, 0});
    CHECK(at[0] == 10 && at[1] == 6 && at[2] == 0);

    // One body, without parts or nodes in the file.
    Bytes body;
    body.u32({0}).f32({0, 0, 0, 9}).u32({3, 1, 0, 88, 72, 0, 0, 124, 0, 0, 0, 0, 0});
    body.u32({0, 1, 2, 0}).f32({0, 0, 0, 1, 0, 0, 0, 1, 0}).u32({0});
    CHECK(!mesh.parse(body.data));
    CHECK(!mesh.jointed && mesh.parts.size() == 1 && mesh.nodes.size() == 1 && mesh.bounds.radius == 9);
}

void testMeshErrors() {
    Mesh mesh;
    CHECK(mesh.parse({}));
    std::vector<uint8_t> file = twoParts();
    file[0] = 2; // a kind the game has none of
    CHECK(mesh.parse(file));
    file = twoParts();
    file[72] = 3; // the part has vertices 0 to 2
    CHECK(mesh.parse(file));
    file = twoParts();
    file[file.size() - 60 + 4] = 0; // the second node's child is the first
    file[file.size() - 60 + 5] = file[file.size() - 60 + 6] = file[file.size() - 60 + 7] = 0;
    CHECK(mesh.parse(file));
    test::eachDamaged(twoParts(), 400, [&](const std::vector<uint8_t> &damaged) {
        if (!mesh.parse(damaged))
            CHECK(mesh.parts.size() == mesh.nodes.size());
    });
}

void testFaceMap() {
    // Two surfaces for three faces, and a material.
    Bytes b;
    b.u32({12, 24 + 2 * 32 + 3 * 4, 0, 24, 24 + 2 * 32, 2});
    surface(b, 7, 0);
    surface(b, FaceSurface::kNoTexture, FaceSurface::kMaterial);
    b.u32({1, 0, 1}).f32({0.5f, 0.25f, 1}).u32({0xff8040ff, 0, 0, 0, 0, 0, 0, 0, 0});
    FaceMap map;
    CHECK(!map.parse(b.data, 3));
    CHECK(map.faces.size() == 3 && map.faces[1].texture == 7 && map.faces[1].uv[2][1] == 1);
    CHECK(map.faces[0].texture == FaceSurface::kNoTexture && map.materials.size() == 1 && map.materials[0][1] == 0.25f);
    CHECK(map.parse(b.data, 1000)); // not its model's
    CHECK(map.parse({}, 0));
    test::eachDamaged(b.data, 400, [&](const std::vector<uint8_t> &damaged) {
        if (!map.parse(damaged, 3))
            CHECK(map.faces.size() == 3);
    });
}

void testAnimation() {
    // Three frames; the first and the last share their nodes.
    constexpr uint32_t kFirst = 12 + 3 * 20;
    constexpr uint32_t kSecond = kFirst + 60;
    Bytes b;
    b.u32({1, 3, 12});
    b.u32({kFirst}).f32({0, 0, 0, 1}).u32({kSecond}).f32({0, 0, 0, 2}).u32({kFirst}).f32({0, 0, 0, 3});
    node(b, 0, kNone, kNone, 1);
    node(b, 0, kNone, kNone, 2);
    Animation animation;
    CHECK(!animation.parse(b.data, 1) && animation.frames() == 3);
    CHECK(animation.nodes(0)[0].position[0] == 1 && animation.nodes(1)[0].position[0] == 2);
    CHECK(&animation.nodes(0) == &animation.nodes(2) && animation.bounds(2).radius == 3);
    CHECK(animation.parse(b.data, 3)); // a model of more parts than its nodes
    CHECK(animation.parse({}, 1));
    test::eachDamaged(b.data, 400, [&](const std::vector<uint8_t> &damaged) {
        if (!animation.parse(damaged, 1))
            for (size_t i = 0; i < animation.frames(); i++)
                CHECK(animation.nodes(i).size() == 1);
    });
}

void testSurfaceChanges() {
    Mesh mesh;
    CHECK(!mesh.parse(twoParts()));
    // Nothing in the first frame, a face of the second part in the second.
    Bytes b;
    b.u32({2, 2, 0, 16, 1, 1, 0});
    surface(b, 9, 0);
    SurfaceChanges changes;
    CHECK(!changes.parse(b.data, mesh) && changes.frames.size() == 2 && changes.frames[0].empty());
    CHECK(changes.frames[1].size() == 1 && changes.frames[1][0].part == 1 && changes.frames[1][0].surface.texture == 9);
    b.data[24] = 1; // the part has one face
    CHECK(changes.parse(b.data, mesh));
    CHECK(changes.parse({}, mesh));
    test::eachDamaged(b.data, 400, [&](const std::vector<uint8_t> &damaged) { (void)changes.parse(damaged, mesh); });
}

} // namespace

static const reluva::test::Suite kSuite("legochess.unit.models",
                                        {
                                            {"mesh", [](const std::filesystem::path &) { testMesh(); }},
                                            {"mesh-errors", [](const std::filesystem::path &) { testMeshErrors(); }},
                                            {"face-map", [](const std::filesystem::path &) { testFaceMap(); }},
                                            {"animation", [](const std::filesystem::path &) { testAnimation(); }},
                                            {"changes", [](const std::filesystem::path &) { testSurfaceChanges(); }},
                                        });
