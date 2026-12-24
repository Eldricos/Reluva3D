// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: a 3D model, made here.
//
//   reluva-tests xwing.unit.models

#include "engines/xwing/formats/model.h"

#include "tests/engines/xwing/bytes.h"
#include "tests/support/test.h"

#include <initializer_list>

using namespace reluva;
using namespace reluva::xwing;
using namespace reluva::xwing::testing;

namespace {

// Builds a model from its leaves up: each piece is added before what
// points to it.
class ModelFile {
public:
    // Pointers count from where the model was built in memory.
    static constexpr uint32_t kBase = 0x400000;

    ModelFile() { _file.u32({0xfffffffb, 0, kBase}).u16({0}).u32({0, 0}); }

    uint32_t add(const Bytes &piece) {
        const auto at = uint32_t(kBase + _file.size() - 8);
        _file.add(piece);
        return at;
    }
    uint32_t node(uint32_t type, std::initializer_list<uint32_t> children, uint32_t count = 0, uint32_t data = 0,
                  uint32_t name = 0) {
        const uint32_t list = children.size() ? add(Bytes().u32(children)) : 0;
        return add(Bytes().u32({name, type, uint32_t(children.size()), list, count, data}));
    }
    // A 2 by 2 texture, and the smaller one that follows it.
    uint32_t texture(const char *name, uint32_t palette, std::initializer_list<uint32_t> children = {}) {
        const uint32_t text = add(Bytes().field(name, 9));
        const uint32_t data = add(Bytes().u32({palette, 0, 4, 5, 2, 2}).u8({1, 2, 3, 4, 9}));
        return node(20, children, 0, data, text);
    }
    std::vector<uint8_t> finish(std::initializer_list<uint32_t> roots) {
        const uint32_t list = add(Bytes().u32(roots));
        _file.put(4, Bytes().u32({uint32_t(_file.size() - 8)}));
        _file.put(14, Bytes().u32({uint32_t(roots.size()), list}));
        return _file.data;
    }

private:
    Bytes _file;
};

void testModel() {
    ModelFile f;
    const uint32_t palette = f.add(Bytes().u16({0x1234}).zeros(16 * 512 - 2));
    const uint32_t alpha = f.node(26, {}, 0, f.add(Bytes().u8({255, 0, 128, 255})));
    const uint32_t solid = f.texture("Tex00000", palette);
    const uint32_t clear = f.texture("Tex00001", palette, {alpha});
    const uint32_t byName = f.node(7, {}, 1, f.add(Bytes().field("Tex00000", 9)));
    const uint32_t missing = f.node(7, {}, 1, f.add(Bytes().field("Uex00000", 9)));

    // A triangle and a quad; then a face naming a vertex the mesh hasn't.
    const uint32_t none = 0xffffffff;
    Bytes two;
    two.u32({7, 0, 1, 2, none, 0, 1, 2, none, 0, 1, 0, none, 0, 0, 0, none});
    two.u32({0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 0, 1, 0, 0, 0, 0});
    two.floats({0, 0, 1, 0, 1, 0});
    const uint32_t faces = f.node(1, {}, 2, f.add(two));
    const uint32_t bad = f.node(1, {}, 1, f.add(Bytes().u32({3, 0, 1, 9, none}).zeros(48).floats({0, 0, 1})));

    const uint32_t near = f.node(0, {f.node(24, {solid, clear}), faces, byName, bad});
    const uint32_t far = f.node(0, {missing, faces});
    const uint32_t details = f.node(21, {near, far}, 2, f.add(Bytes().floats({0.5f, 0})));
    const uint32_t vertices = f.node(3, {}, 4, f.add(Bytes().floats({0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0})));
    const uint32_t texVertices = f.node(13, {}, 2, f.add(Bytes().floats({0, 0, 1, 0.5f})));
    const uint32_t normals = f.node(11, {}, 1, f.add(Bytes().floats({0, 0, 1})));
    const uint32_t part = f.node(25, {}, 1, f.add(Bytes().u32({3}).zeros(68)));
    const uint32_t gun = f.node(22, {}, 1, f.add(Bytes().u32({1}).floats({4, 5, 6})));
    // The shapes are in a group of their own, after some that aren't there.
    const uint32_t mesh = f.node(0, {vertices, texVertices, normals, part, gun, f.node(0, {0, 0, details})});
    const std::vector<uint8_t> file = f.finish({mesh, clear});

    Model m;
    CHECK(!parseModel(file, m));
    CHECK(m.palettes.size() == 1 && m.palettes[0][0] == 0x1234 && m.textures.size() == 2);
    CHECK(m.meshes.size() == 1 && m.badFaces == 1 && m.missingTextures == 1);
    if (m.meshes.size() != 1 || m.meshes[0].details.size() != 2 || m.textures.size() != 2)
        return;
    CHECK(m.textures[0].name == "Tex00000" && m.textures[0].pixels == (std::vector<uint8_t>{1, 2, 3, 4}));
    CHECK(m.textures[0].alpha.empty() && m.textures[1].alpha == (std::vector<uint8_t>{255, 0, 128, 255}));
    const Model::Mesh &shape = m.meshes[0];
    CHECK(shape.vertices.size() == 4 && shape.vertices[2].y == 1 && shape.texVertices[1].v == 0.5f);
    CHECK(shape.type == 3 && shape.hardpoints.size() == 1 && shape.hardpoints[0].at.z == 6);
    const Model::Detail &first = shape.details[0];
    CHECK(first.limit == 0.5f && first.groups.size() == 2 && shape.details[1].limit == 0);
    CHECK(first.groups[0].textures == (std::vector<size_t>{0, 1}) && first.groups[0].faces.size() == 2);
    CHECK(first.groups[1].textures == std::vector<size_t>{0} && first.groups[1].faces.empty());
    CHECK(shape.details[1].groups[0].textures.empty());
    if (first.groups[0].faces.size() != 2)
        return;
    const Model::Face &triangle = first.groups[0].faces[0];
    CHECK(triangle.corners == 3 && triangle.vertices[2] == 2 && triangle.vertices[3] == -1 && triangle.normal.z == 1);
    CHECK(first.groups[0].faces[1].corners == 4 && first.groups[0].faces[1].texVertices[3] == 1);

    CHECK(parseModel({file.begin(), file.end() - 1}, m) && m.meshes.empty());
    CHECK(parseModel({}, m));
}

void testLoop() {
    ModelFile f;
    // A group that holds itself.
    const uint32_t list = f.add(Bytes().u32({0}));
    const uint32_t node = f.add(Bytes().u32({0, 0, 1, list, 0, 0}));
    std::vector<uint8_t> file = f.finish({node});
    for (size_t i = 0; i < 4; ++i)
        file[list - ModelFile::kBase + 8 + i] = uint8_t(node >> (i * 8));
    Model m;
    CHECK(parseModel(file, m) && m.meshes.empty());
}

} // namespace

static const test::Suite kTests("xwing.unit.models",
                                {
                                    {"model", [](const std::filesystem::path &) { testModel(); }},
                                    {"a group in itself", [](const std::filesystem::path &) { testLoop(); }},
                                });
