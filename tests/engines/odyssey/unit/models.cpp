// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: binary models (MDL and MDX), built here as
// docs/engines/odyssey/games/kotor/formats/mdl.md lays them out.

#include "common/bytes.h"
#include "engines/odyssey/formats/mdl.h"

#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

using Bytes = std::vector<uint8_t>;

// An MDL's bytes after its file header, where every offset counts from.
struct Builder {
    Bytes d;
    size_t add(size_t n) {
        const size_t at = d.size();
        d.resize(at + n, 0);
        return at;
    }
    void u16(size_t at, uint16_t v) { writeLE16(d.data() + at, v); }
    void u32(size_t at, uint32_t v) { writeLE32(d.data() + at, v); }
    void f32(size_t at, float v) {
        uint32_t bits = 0;
        std::memcpy(&bits, &v, 4);
        u32(at, bits);
    }
    void name(size_t at, std::string_view s) { std::memcpy(d.data() + at, s.data(), s.size()); }
    void array(size_t at, size_t offset, size_t count) {
        u32(at, uint32_t(offset));
        u32(at + 4, uint32_t(count));
        u32(at + 8, uint32_t(count));
    }
    // A table of floats, its offset.
    size_t floats(std::initializer_list<float> values) {
        const size_t at = add(4 * values.size());
        size_t i = 0;
        for (const float v : values)
            f32(at + 4 * i++, v);
        return at;
    }
    // A controller's 16 bytes at `at`.
    void controller(size_t at, uint32_t type, uint16_t rows, uint16_t time, uint16_t value, uint8_t columns) {
        u32(at, type);
        u16(at + 4, 0xffff);
        u16(at + 6, rows);
        u16(at + 8, time);
        u16(at + 10, value);
        d[at + 12] = columns;
    }
};

struct Files {
    Bytes mdl;
    Bytes mdx;
};

// Where the parts a test damages lie, as offsets after the file header.
struct Places {
    size_t root = 0;
    size_t meshNode = 0;
    size_t children = 0; // the root's table of children
    size_t faces = 0;
};

// A model `box` (classification 4, fog, scale 1.5, supermodel `s_male02`):
// a root dummy with a position key, and a mesh `plane` of two faces over
// four vertices whose MDX rows hold a position, a normal and texture
// coordinates. One animation, `walk`, turns the mesh with packed keys and
// has a footstep.
Files makeModel(Places *places = nullptr) {
    Builder b;
    b.add(80 + 88 + 28);
    b.name(8, "box");
    b.d[76] = 2;
    b.d[80] = 4;
    b.d[83] = 1;
    b.f32(80 + 52, 1.5f);
    b.name(80 + 56, "s_male02");
    // The names.
    const size_t names = b.add(8);
    const size_t box = b.add(4);
    b.name(box, "box");
    const size_t plane = b.add(6);
    b.name(plane, "plane");
    b.u32(names, uint32_t(box));
    b.u32(names + 4, uint32_t(plane));
    b.array(168 + 16, names, 2);
    // The root, with one controller: position (1, 2, 3) at 0.
    const size_t root = b.add(80);
    b.u16(root, kMDLHeader);
    b.f32(root + 28, 1);
    const size_t rootCtrl = b.add(16);
    b.controller(rootCtrl, kMDLPosition, 1, 0, 1, 3);
    b.array(root + 56, rootCtrl, 1);
    b.array(root + 68, b.floats({0, 1, 2, 3}), 4);
    b.u32(40, uint32_t(root));
    b.u32(44, 2);
    // The mesh, the root's child.
    const size_t mesh = b.add(80 + 332);
    const size_t children = b.add(4);
    b.u32(children, uint32_t(mesh));
    b.array(root + 44, children, 1);
    b.u16(mesh, kMDLHeader | kMDLMesh);
    b.u16(mesh + 4, 1);
    b.u32(mesh + 12, uint32_t(root));
    b.f32(mesh + 28, 1);
    const size_t h = mesh + 80;
    b.name(h + 88, "plane_tex");
    b.name(h + 120, "NULL");
    b.d[h + 311] = 1;
    b.d[h + 313] = 1;
    b.u32(h + 252, 32);
    b.u32(h + 256, 0x23);
    const int32_t parts[11] = {0, 12, -1, 24, -1, -1, -1, -1, -1, -1, -1};
    for (size_t i = 0; i < 11; ++i)
        b.u32(h + 260 + 4 * i, uint32_t(parts[i]));
    b.u16(h + 304, 4);
    b.u32(h + 324, 0);
    const float corners[4][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    const size_t vertices = b.add(48);
    for (size_t v = 0; v < 4; ++v)
        for (size_t k = 0; k < 3; ++k)
            b.f32(vertices + 12 * v + 4 * k, corners[v][k]);
    b.u32(h + 328, uint32_t(vertices));
    const size_t faces = b.add(64);
    const uint16_t corner[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (size_t f = 0; f < 2; ++f) {
        b.f32(faces + 32 * f + 8, 1);
        b.u32(faces + 32 * f + 16, 1);
        for (size_t k = 0; k < 3; ++k) {
            b.u16(faces + 32 * f + 20 + 2 * k, f == 0 && k == 2 ? 1 : 0xffff);
            b.u16(faces + 32 * f + 26 + 2 * k, corner[f][k]);
        }
    }
    b.array(h + 8, faces, 2);
    // The animation: the mesh turns, an identity key then x at its
    // greatest; a footstep halfway.
    const size_t anim = b.add(80 + 56);
    b.name(anim + 8, "walk");
    b.d[anim + 76] = 5;
    b.f32(anim + 80, 1);
    b.f32(anim + 84, 0.25f);
    b.name(anim + 88, "box");
    const size_t event = b.add(36);
    b.f32(event, 0.5f);
    b.name(event + 4, "snd_footstep");
    b.array(anim + 120, event, 1);
    const size_t animRoot = b.add(80);
    const size_t animNode = b.add(80);
    const size_t animChildren = b.add(4);
    b.u32(animChildren, uint32_t(animNode));
    b.array(animRoot + 44, animChildren, 1);
    b.u16(animRoot, kMDLHeader);
    b.u16(animNode, kMDLHeader);
    b.u16(animNode + 4, 1);
    b.u32(animNode + 12, uint32_t(animRoot));
    const size_t animCtrl = b.add(16);
    b.controller(animCtrl, kMDLOrientation, 2, 0, 2, 2);
    b.array(animNode + 56, animCtrl, 1);
    const size_t keys = b.floats({0, 0.5f, 0, 0});
    b.u32(keys + 8, 0x7fdffbff);
    b.u32(keys + 12, 0x7fdffffe);
    b.array(animNode + 68, keys, 4);
    b.u32(anim + 40, uint32_t(animRoot));
    const size_t anims = b.add(4);
    b.u32(anims, uint32_t(anim));
    b.array(80 + 8, anims, 1);

    Files out;
    Bytes mdx(32 * 5, 0);
    for (size_t v = 0; v < 4; ++v) {
        for (size_t k = 0; k < 3; ++k) {
            float f = corners[v][k];
            std::memcpy(mdx.data() + 32 * v + 4 * k, &f, 4);
        }
        const float normal = 1;
        std::memcpy(mdx.data() + 32 * v + 20, &normal, 4);
        const float uv[2] = {corners[v][0], corners[v][1]};
        std::memcpy(mdx.data() + 32 * v + 24, uv, 8);
    }
    out.mdx = mdx;
    out.mdl.resize(12, 0);
    writeLE32(out.mdl.data() + 4, uint32_t(b.d.size()));
    writeLE32(out.mdl.data() + 8, uint32_t(mdx.size()));
    out.mdl.insert(out.mdl.end(), b.d.begin(), b.d.end());
    if (places) {
        places->root = root;
        places->meshNode = mesh;
        places->children = children;
        places->faces = faces;
    }
    return out;
}

// A model `rig`: a root with three children, a skin `body`, a dummy `a`
// holding `c`, and a dummy `b`. Kept breadth first, the nodes go rig,
// body, a, b, c; walked depth first, as the skin's bone map counts them,
// rig, body, a, c, b. The skin's map sends walk place 3 (c) to slot 0 and
// 4 (b) to slot 1, each with its bind.
Files makeSkinned() {
    Builder b;
    b.add(80 + 88 + 28);
    b.name(8, "rig");
    b.d[76] = 2;
    b.name(80 + 56, "NULL");
    const char *labels[5] = {"rig", "body", "a", "b", "c"};
    const size_t names = b.add(4 * 5);
    for (size_t i = 0; i < 5; ++i) {
        const size_t at = b.add(std::strlen(labels[i]) + 1);
        b.name(at, labels[i]);
        b.u32(names + 4 * i, uint32_t(at));
    }
    b.array(168 + 16, names, 5);
    const auto node = [&](uint16_t flags, uint16_t number, size_t extra) {
        const size_t at = b.add(80 + extra);
        b.u16(at, flags);
        b.u16(at + 4, number);
        b.f32(at + 28, 1);
        return at;
    };
    const size_t root = node(kMDLHeader, 0, 0);
    const size_t body = node(kMDLHeader | kMDLMesh | kMDLSkin, 1, 332 + 100);
    const size_t a = node(kMDLHeader, 2, 0);
    const size_t c = node(kMDLHeader, 4, 0);
    const size_t bee = node(kMDLHeader, 3, 0);
    const size_t rootChildren = b.add(12);
    b.u32(rootChildren, uint32_t(body));
    b.u32(rootChildren + 4, uint32_t(a));
    b.u32(rootChildren + 8, uint32_t(bee));
    b.array(root + 44, rootChildren, 3);
    const size_t aChildren = b.add(4);
    b.u32(aChildren, uint32_t(c));
    b.array(a + 44, aChildren, 1);
    b.u32(40, uint32_t(root));
    // The skin: one vertex, its row a position, then bones' weights at 0
    // and slots at 16.
    const size_t h = body + 80;
    b.d[h + 313] = 1;
    b.u32(h + 252, 32);
    b.u32(h + 256, 0x1);
    for (size_t i = 0; i < 11; ++i)
        b.u32(h + 260 + 4 * i, i == 0 ? 0 : 0xffffffff);
    b.u16(h + 304, 1);
    b.u32(h + 324, 0);
    const size_t skin = h + 332;
    b.u32(skin + 12, 0);
    b.u32(skin + 16, 16);
    // By walk place: rig, body, a and b no slot, c slot 0, b slot 1.
    b.u32(skin + 20, uint32_t(b.floats({-1, -1, -1, 0, 1})));
    b.u32(skin + 24, 5);
    const size_t turns = b.floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0.5f, 0.5f, 0.5f, 0.5f, 0, 1, 0, 0});
    b.array(skin + 28, turns, 5);
    const size_t moves = b.floats({0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 8, 9, -1, -2, -3});
    b.array(skin + 40, moves, 5);

    Files out;
    out.mdx.assign(32, 0);
    out.mdl.resize(12, 0);
    writeLE32(out.mdl.data() + 4, uint32_t(b.d.size()));
    writeLE32(out.mdl.data() + 8, uint32_t(out.mdx.size()));
    out.mdl.insert(out.mdl.end(), b.d.begin(), b.d.end());
    return out;
}

void testSkin() {
    const Files files = makeSkinned();
    Model model;
    CHECK(!model.load(files.mdl, files.mdx));
    CHECK(model.nodes().size() == 5 && model.nodes()[3].name == "b" && model.nodes()[4].name == "c");
    const MDLMesh &m = *model.nodes()[1].mesh;
    // Each slot the node its walk place names, by index in nodes().
    CHECK(m.slotNodes.size() == 2 && m.slotNodes[0] == 4 && m.slotNodes[1] == 3);
    CHECK(m.slotTurns[0][0] == 0.5f && m.slotMoves[0][0] == 7 && m.slotMoves[0][2] == 9);
    CHECK(m.slotTurns[1][1] == 1 && m.slotMoves[1][1] == -2);
    CHECK(m.weights.size() == 1 && m.bones.size() == 1);
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-5f;
}

void testModel() {
    const Files files = makeModel();
    Model model;
    CHECK(!model.load(files.mdl, files.mdx));
    CHECK(model.name() == "box" && model.classification() == 4 && model.fog() && model.animationScale() == 1.5f);
    CHECK(model.supermodel() == "s_male02" && model.names().size() == 2 && model.nodes().size() == 2);
    const MDLNode &root = model.nodes()[0];
    CHECK(root.name == "box" && root.parent == -1 && root.children.size() == 1 && root.children[0] == 1);
    CHECK(root.controllers.size() == 1 && root.controllers[0].type == kMDLPosition && root.controllers[0].width == 3);
    CHECK(root.controllers[0].rows() == 1 && root.controllers[0].values[2] == 3 && !root.mesh);
    CHECK(model.find("PLANE") == 1 && model.find("none") == -1);
    const MDLNode &node = model.nodes()[1];
    CHECK(node.parent == 0 && node.name == "plane" && node.mesh);
    const MDLMesh &mesh = *node.mesh;
    CHECK(mesh.texture == "plane_tex" && mesh.lightmap.empty() && mesh.shadow && mesh.render);
    CHECK(mesh.faces.size() == 2 && mesh.faces[1].vertices[2] == 3 && mesh.faces[0].adjacent[2] == 1 &&
          mesh.faces[0].adjacent[0] == -1 && mesh.faces[0].normal[2] == 1 && mesh.faces[0].material == 1);
    CHECK(mesh.positions.size() == 4 && mesh.positions[2][1] == 1 && mesh.normals.size() == 4 &&
          mesh.normals[3][2] == 1 && mesh.uv.size() == 4 && mesh.uv[1][0] == 1 && mesh.uv2.empty());
    // The animation, its packed keys unpacked to x, y, z, w.
    CHECK(model.animations().size() == 1);
    const MDLAnimation &anim = model.animations()[0];
    CHECK(anim.name == "walk" && anim.length == 1 && anim.transition == 0.25f && anim.root == "box");
    CHECK(anim.events.size() == 1 && anim.events[0].name == "snd_footstep" && anim.events[0].time == 0.5f);
    CHECK(anim.nodes.size() == 2 && anim.nodes[1].name == "plane" && !anim.nodes[1].mesh);
    const MDLController &turn = anim.nodes[1].controllers.at(0);
    CHECK(turn.packed && turn.width == 4 && turn.rows() == 2 && turn.raw.size() == 2 && turn.times[1] == 0.5f);
    CHECK(near(turn.values[0], 0) && near(turn.values[1], 0) && near(turn.values[2], 0) && near(turn.values[3], 1));
    CHECK(near(turn.values[4], 1) && near(turn.values[7], 0));
}

void testUnpack() {
    // Each field less its middle, over it: 1023 and 511 are 0, 0 is -1,
    // twice the middle 1, and the greatest a little more.
    const auto q = unpackOrientation(0x7fdffbff);
    CHECK(near(q[0], 0) && near(q[1], 0) && near(q[2], 0) && near(q[3], 1));
    const auto low = unpackOrientation(0x7fc00000 | 0x3ff << 11);
    CHECK(near(low[0], -1) && near(low[3], 0));
    const auto z = unpackOrientation(0xff9ffbff);
    CHECK(near(z[2], 1) && near(z[3], 0) && near(unpackOrientation(0xffdffbff)[2], 1023.0f / 511 - 1));
    // Past unit length by the fields' rounding: w is 0, not a NaN.
    const auto over = unpackOrientation(0xffffffff);
    CHECK(over[3] == 0 && !std::isnan(over[3]));
}

void testRejects() {
    Model model;
    const Files good = makeModel();
    Error err = model.load(Bytes(100, 0), {});
    CHECK(err && err.message.find("208") != std::string::npos);
    Bytes text = good.mdl;
    text[0] = 'n';
    err = model.load(text, good.mdx);
    CHECK(err && err.message.find("binary") != std::string::npos);
    // The type of a model's geometry header.
    Bytes typed = good.mdl;
    typed[12 + 76] = 3;
    err = model.load(typed, good.mdx);
    CHECK(err && err.message.find("type is 3") != std::string::npos && model.nodes().empty());
    // A child that's its own parent, and a face past the mesh's vertices.
    Places places;
    Files cycle = makeModel(&places);
    writeLE32(cycle.mdl.data() + 12 + places.children, uint32_t(places.root));
    err = model.load(cycle.mdl, cycle.mdx);
    CHECK(err && err.message.find("reached twice") != std::string::npos);
    Files face = makeModel(&places);
    writeLE16(face.mdl.data() + 12 + places.faces + 26, 9);
    err = model.load(face.mdl, face.mdx);
    CHECK(err && err.message.find("vertex 9 is past the mesh's 4") != std::string::npos);
    // An MDX cut short, and an MDL cut short.
    err = model.load(good.mdl, Bytes(good.mdx.begin(), good.mdx.begin() + 40));
    CHECK(err && err.message.find("MDX") != std::string::npos);
    err = model.load(Bytes(good.mdl.begin(), good.mdl.end() - 100), good.mdx);
    CHECK(err && err.message.find("past the file's end") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("odyssey.unit.models",
                                        {
                                            {"model", [](const std::filesystem::path &) { testModel(); }},
                                            {"packed orientation", [](const std::filesystem::path &) { testUnpack(); }},
                                            {"model rejects", [](const std::filesystem::path &) { testRejects(); }},
                                            {"skin", [](const std::filesystem::path &) { testSkin(); }},
                                        });
