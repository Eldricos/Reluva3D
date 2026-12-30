// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: .npf models, made up as
// docs/engines/surfacethunder/formats/npf.md lays them out.

#include "engines/surfacethunder/formats/model.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <cstring>
#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

void putFloat(std::vector<uint8_t> &b, size_t at, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    writeLE32(b.data() + at, v);
}

// One object of one triangle, and one material with a 1 x 1 texture.
std::vector<uint8_t> makeModel() {
    std::vector<uint8_t> b(0x300, 0);
    writeLE32(b.data(), 4);
    writeLE32(b.data() + 4, 0x3c0);
    writeLE32(b.data() + 0x10c, 1);
    writeLE32(b.data() + 0x110, 1);
    putFloat(b, 0x124, 1); // the box's top
    const size_t r = 0x200;
    std::memcpy(b.data() + r + 2, "hull", 4);
    writeLE32(b.data() + r + 0x30, 1); // faces
    writeLE32(b.data() + r + 0x34, 3); // vertices
    writeLE32(b.data() + r + 0x38, 3); // texture corners
    const size_t faceAt = 0x300;
    const size_t vertexAt = faceAt + 0x40;
    const size_t cornerAt = vertexAt + 3 * 0x40;
    const size_t uvAt = cornerAt + 12;
    const size_t uvCornerAt = uvAt + 3 * 8;
    writeLE32(b.data() + r + 0x44, faceAt);
    writeLE32(b.data() + r + 0x48, vertexAt);
    writeLE32(b.data() + r + 0x4c, cornerAt);
    writeLE32(b.data() + r + 0x50, uvAt);
    writeLE32(b.data() + r + 0x54, uvCornerAt);
    writeLE32(b.data() + r + 0xa4, 0x820);
    writeLE32(b.data() + r + 0xc8, 0xffffffff);
    putFloat(b, r + 0xd0, 2);
    b.resize(uvCornerAt + 12 + 0x10000, 0);

    writeLE32(b.data() + faceAt, 3);
    writeLE32(b.data() + faceAt + 4, 0x200);
    putFloat(b, faceAt + 0x18, 1); // normal: y up
    for (int i = 0; i < 3; ++i) {
        putFloat(b, vertexAt + 0x40 * i, float(i));
        putFloat(b, vertexAt + 0x40 * i + 0x34, 1);
        writeLE32(b.data() + cornerAt + 4 * i, 2 - i);
        putFloat(b, uvAt + 8 * i, 65536.0f * i);
        writeLE32(b.data() + uvCornerAt + 4 * i, i);
    }

    // The material, then its texture: header, palette, one literal of index 0.
    const size_t matAt = b.size();
    b.resize(matAt + 0x10 + 0x40 + 0x408 + 2, 0);
    writeLE32(b.data() + matAt, 0x400);
    uint8_t *tex = b.data() + matAt + 0x10;
    std::memcpy(tex, "lz77", 4);
    writeLE32(tex + 0x04, 1);
    writeLE32(tex + 0x08, 1);
    writeLE32(tex + 0x0c, 1);
    writeLE32(tex + 0x10, 1);
    writeLE32(tex + 0x18, 0x1c);
    uint8_t *palette = tex + 0x40;
    palette[0] = 2;
    writeLE16(palette + 2, 1);
    palette[8] = 200;
    palette[0x408] = 0xc1;
    return b;
}

void testModel() {
    Model model;
    CHECK(!parseModel(makeModel(), model));
    CHECK(model.boundsMax[1] == 1 && model.objects.size() == 1 && model.materials.size() == 1);
    const Model::Object &obj = model.objects[0];
    CHECK(obj.name == "hull" && obj.flags == 0x820 && obj.links[2] == -1 && obj.position[0] == 2);
    CHECK(obj.vertices.size() == 3 && obj.vertices[2].position[0] == 2 && obj.vertices[1].normal[1] == 1);
    CHECK(obj.faces.size() == 1 && obj.faces[0].flags == 0x200 && obj.faces[0].normal[1] == 1);
    CHECK(obj.faces[0].corners == (std::array<uint32_t, 3>{2, 1, 0}));
    CHECK(obj.faces[0].uvs == (std::array<uint32_t, 3>{0, 1, 2}) && obj.uvs[2][0] == 2 * 65536.0f);
    const Model::Material &mat = model.materials[0];
    CHECK(mat.textured && mat.texture.depth == 1 && mat.texture.palette[0].r == 200);
}

// Another version, a corner past the vertices, a material past the list,
// or cut short in its texture: refused.
void testDamaged() {
    Model model;
    const std::vector<uint8_t> good = makeModel();
    std::vector<uint8_t> version = good;
    writeLE32(version.data(), 3);
    CHECK(parseModel(version, model));
    std::vector<uint8_t> corner = good;
    writeLE32(corner.data() + 0x300 + 0x40 + 3 * 0x40, 3);
    CHECK(parseModel(corner, model));
    std::vector<uint8_t> material = good;
    writeLE32(material.data() + 0x300 + 8, 1);
    CHECK(parseModel(material, model));
    CHECK(parseModel(std::vector<uint8_t>(good.begin(), good.end() - 2), model));
}

} // namespace

static const reluva::test::Suite kSuite("surfacethunder.unit.model",
                                        {
                                            {"model", [](const std::filesystem::path &) { testModel(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                        });
