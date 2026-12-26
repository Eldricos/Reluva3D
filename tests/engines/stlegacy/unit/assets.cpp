// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's sprite tables, maps and models
// (docs/engines/stlegacy/formats/), and where the program finds a texture
// or a model. Every input is written here.
//
//   reluva-tests stlegacy.unit.assets

#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/formats/sprite_table.h"
#include "engines/stlegacy/game_files.h"

#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;

namespace {

// Little-endian bytes, as the game's files hold them.
struct Bytes {
    std::vector<uint8_t> data;

    Bytes &u8(uint8_t v) {
        data.push_back(v);
        return *this;
    }
    Bytes &u16(uint16_t v) { return u8(uint8_t(v)).u8(uint8_t(v >> 8)); }
    Bytes &u32(uint32_t v) { return u16(uint16_t(v)).u16(uint16_t(v >> 16)); }
    Bytes &f32(float v) {
        uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        return u32(bits);
    }
    Bytes &floats(std::initializer_list<float> list) {
        for (const float f : list)
            f32(f);
        return *this;
    }
    Bytes &raw(const std::string &s) {
        data.insert(data.end(), s.begin(), s.end());
        return *this;
    }
    // A model's string: a u16 length, then its bytes.
    Bytes &str(const std::string &s) { return u16(uint16_t(s.size())).raw(s); }
};

// Sprite tables

void testSpriteTable() {
    const char *const text = "# made up\r\n"
                             "Sprite_Table\r\n"
                             "@include other.spr\n"
                             "@reference 128\n"
                             "@referenceHeight 64\n"
                             "@tmaterial additive\n"
                             "  # a comment, after blanks\n"
                             "glow tex1 0 32 16 8 @anim pulse @origin (0.5,0.25) @tile_u @unknown\n"
                             "half tex2 4\n"
                             "@animation pulse\n"
                             "intensity 2 1.5 exponential .5\n"
                             "@noloop\n"
                             "@keyframes\n"
                             "0 0.25\n"
                             "\n"
                             "@animation tint\n"
                             "color 2 0 linear\n"
                             "@keyframes\n"
                             "(1,0.5,0)\n"
                             "(0,0,1)\n"
                             "@animation flip\n"
                             "texture 4 2 step\n"
                             "@auto square\n"
                             "@keyframes\n"
                             "@animation one\n"
                             "draw 1 1 step\n"
                             "@animation odd\n"
                             "spin 2 1 step\n"
                             "@sprite_node light glow pulse (2,3) (255,128,0) billboard\n"
                             "@emitter sparks\n"
                             "type spray\n"
                             "sprite light\n"
                             "colour red\n"
                             "@end_emitter\n"
                             "@decalmaterial burn\n"
                             "basetexture scorch\n"
                             "BaseTexture scorch2\n"
                             "@end\n";
    SpriteTable t;
    CHECK(!parseSpriteTable(text, t));
    CHECK(t.includes == std::vector<std::string>({"other.spr"}));
    CHECK(t.sprites.size() == 2);
    const Sprite &s = t.sprites[0];
    CHECK(s.name == "glow" && s.texture == "tex1" && s.u == 0 && s.v == 32 && s.width == 16 && s.height == 8);
    CHECK(s.referenceWidth == 128 && s.referenceHeight == 64 && s.material == "additive" && s.line == 8);
    CHECK(s.animations == std::vector<std::string>({"pulse"}) && s.originX == 0.5f && s.originY == 0.25f);
    CHECK(s.flags == (Sprite::kOrigin | Sprite::kTileU));
    // A sprite line short of its six fields is kept, the missing ones 0.
    CHECK(t.sprites[1].fields == 3 && t.sprites[1].u == 4 && t.sprites[1].height == 0);

    // The one with fewer than two keys and the one of no channel are dropped.
    CHECK(t.animations.size() == 3);
    const SpriteAnimation &pulse = t.animations[0];
    CHECK(pulse.channel == SpriteChannel::kIntensity && pulse.keyCount == 2 && pulse.length == 1.5f);
    CHECK(pulse.interpolation == "exponential" && pulse.rate == 0.5f && pulse.noLoop);
    // A blank line is read as a key, all 0.
    CHECK(pulse.keys.size() == 2 && pulse.keys[0].value == std::vector<float>({0.25f}) && pulse.blankKeys == 1);
    CHECK(pulse.keys[1].time == 0 && pulse.keys[1].value == std::vector<float>({0}));
    // With no length, a key is its value alone.
    const SpriteAnimation &tint = t.animations[1];
    CHECK(tint.keys.size() == 2 && tint.keys[0].value == std::vector<float>({1, 0.5f, 0}) &&
          tint.keys[1].value == std::vector<float>({0, 0, 1}));
    CHECK(t.animations[2].autoKeys == "square" && t.animations[2].keys.empty());

    CHECK(t.nodes.size() == 1 && t.nodes[0].sprite == "glow" && t.nodes[0].animation == "pulse");
    CHECK(t.nodes[0].size[1] == 3 && t.nodes[0].color[1] == 128 && t.nodes[0].kind == "billboard");
    CHECK(t.emitters.size() == 1 && t.emitters[0].settings.size() == 3 && t.emitters[0].ended);
    CHECK(t.decals.size() == 1 && t.decals[0].settings.size() == 2 && t.decals[0].ended);
    CHECK(t.order.size() == 9 && t.order[0].kind == SpriteItem::Kind::kInclude &&
          t.order[8].kind == SpriteItem::Kind::kDecal);

    // What the program warns of: the short sprite, the two animations, the setting and the second texture.
    CHECK(t.problems.size() == 5);
    CHECK(t.problems[0].line == 9 && t.problems[1].line == 26 && t.problems[2].line == 28);

    CHECK(parseSpriteTable("table\n", t));
    CHECK(!parseSpriteTable("", t) && t.sprites.empty());
    CHECK(!parseSpriteTable("sprite_table\n@emitter e\ntype dust\n", t) && t.problems.size() == 1 &&
          !t.emitters[0].ended);
}

// Maps

// A map's binary records, a string written as the program writes one.
struct Map {
    Bytes out;
    int version;

    explicit Map(int v) : version(v) {
        out.raw("version [1] =\r\n" + std::to_string(v) + "\r\nBinaryMode [1] =\r\ntrue\r\n");
    }
    Map &record(uint32_t type, const Bytes &data) {
        out.u32(type).u32(uint32_t(data.data.size()));
        out.data.insert(out.data.end(), data.data.begin(), data.data.end());
        return *this;
    }
    Map &i(int32_t v) { return record(kSolInt, Bytes().u32(uint32_t(v))); }
    Map &f(float v) { return record(kSolFloat, Bytes().f32(v)); }
    Map &b(bool v) { return record(kSolBool, Bytes().u8(v)); }
    Map &vec(float x, float y, float z) { return record(kSolVector, Bytes().floats({x, y, z})); }
    Map &s(const std::string &v) {
        i(int32_t(v.size()));
        return v.empty() ? *this : record(version < 3003 ? kSolRaw : kSolBytes, Bytes().raw(v));
    }
    // A fixed buffer, NUL-padded.
    Map &buf(const std::string &v, size_t size) {
        Bytes b;
        b.raw(v);
        b.data.resize(size);
        return record(kSolBytes, b);
    }
    Map &matrix() {
        Bytes b;
        for (int k = 0; k < 12; ++k)
            b.f32(k == 0 || k == 4 || k == 8 ? 1.0f : 0.0f);
        return record(kSolMatrix, b);
    }
    Map &object(const std::string &odf, int32_t id, int32_t team, const std::string &label) {
        Bytes name;
        name.raw(odf).u8(0);
        record(kSolShort, Bytes().u16(uint16_t(name.data.size())));
        record(kSolBytes, name);
        i(id).vec(1, 2, 3).i(team).buf(label, 40);
        record(kSolPointer, Bytes().u32(0x1234));
        return matrix();
    }
};

Map makeMap(int version, bool withMission) {
    Map m(version);
    m.s("").i(0);
    if (version >= 3001)
        m.i(1160000000);
    m.i(5).s("mp-regular").s("{guid}").s("Made Up").s("C:\\maps\\made.sol").s("made.sol").s("someone");
    m.vec(0, -10, 0).vec(20, 20, 20).f(1234.5f).s("").s("").b(true).b(false).b(true).f(60).f(2.5f).i(3).i(2);
    for (int slot = 0; slot < 9; ++slot)
        m.vec(float(slot), 0, 0)
            .s(slot < 2 ? "player" : "empty")
            .i(-1)
            .s("")
            .f(100)
            .f(200)
            .f(300)
            .f(400)
            .s("")
            .s("empty");
    if (version >= 3004)
        m.i(6).i(4);
    if (version >= 3011)
        m.i(11);
    m.i(1).s("LoadBarGameObject").i(2);
    m.i(77);
    for (int k = 0; k < 6; ++k)
        m.f(float(k));
    m.b(true).buf("nebula", 100).f(0.5f).buf("stars", 100).matrix().f(1).f(0.25f).buf("fed", 128);
    m.i(2);
    m.object("ship.odf", 0x101, 1, "first");
    m.i(7).f(8).i(9);
    m.object("base.odf", 0x102, 2, "second");
    m.f(3);
    if (withMission) {
        m.buf("EmptyMission", 40);
        m.record(kSolPointer, Bytes().u32(0));
        m.buf("madeS.dsl", 64).buf("madeR.drl", 64);
    }
    return m;
}

void testSol() {
    SolMap m;
    const Map map = makeMap(3021, true);
    CHECK(!readSol(map.out.data, m));
    CHECK(m.version == 3021 && m.timeStamp == 1160000000 && m.descriptionVersion == 5);
    CHECK(m.type == "mp-regular" && m.name == "Made Up" && m.fileName == "made.sol" && m.size[2] == 20);
    CHECK(m.mapUnits && !m.lockedTeams && m.lockedResources && m.offLimit == 3 && m.startLocations == 2);
    CHECK(m.slots.size() == 9 && m.slots[1].type == "player" && m.slots[8].position[0] == 8 &&
          m.slots[3].dilithium == 400 && m.slots[0].color == "empty");
    CHECK(m.gameType == 6 && m.players == 4 && m.mapId == 11);
    CHECK(m.loadBar.size() == 1 && m.loadBar[0].second == 2 && m.entitySequence == 77 && m.extent[5] == 5);
    CHECK(m.backgroundArt == "nebula" && m.starfieldOdf == "stars" && m.raceName == "fed" && m.starfieldColor == 0.25f);
    CHECK(m.objectCount == 2 && m.objects.size() == 2);
    CHECK(m.objects[0].odf == "ship.odf" && m.objects[0].entityId == 0x101 && m.objects[0].label == "first");
    // The first object's class part, three records, is its; the last's runs on unread.
    CHECK(m.objects[0].recordCount == 11 && m.objects[1].team == 2 && m.objects[1].position[2] == 3);
    CHECK(m.missionClass == std::optional<std::string>("EmptyMission") && m.missionScript == "madeS.dsl" &&
          m.missionRules == "madeR.drl");

    // Before 3004 the game type and players are the reader's own, before 3011 the map's identity.
    CHECK(!readSol(makeMap(3005, false).out.data, m) && m.gameType == 6 && m.mapId == 0 && !m.missionClass);
    CHECK(!readSol(makeMap(3002, false).out.data, m) && m.gameType == 1 && m.players == 2);
    // Before 3003 a string's bytes are typed 0; and before 3001 there's no time stamp.
    CHECK(!readSol(makeMap(3000, false).out.data, m) && m.timeStamp == 0 && m.name == "Made Up");

    // Refused: older than the program reads, text mode, a record of the wrong type, too few objects.
    CHECK(readSol(Map(2100).out.data, m));
    std::vector<uint8_t> text = map.out.data;
    std::memcpy(&text[34], "fals", 4);
    CHECK(readSol(text, m));
    Map wrong(3021);
    wrong.s("").f(0);
    CHECK(readSol(wrong.out.data, m));
    std::vector<uint8_t> cut = makeMap(3021, false).out.data;
    cut.resize(cut.size() - 3);
    CHECK(readSol(cut, m));
}

// Models

// A 2.06 model: a root and a mesh with one triangle, its five textures.
Bytes makeModel(float version, uint32_t meshFlags) {
    Bytes b;
    b.raw(std::string("Mad3D_SW\0\0", 10)).f32(version);
    b.u16(1).str("1 - Default").floats({0.5f, 0.5f, 0.5f, 1, 1, 1, 0, 0, 0, 10}).u32(2).u32(0x21);
    b.u16(3);
    b.str("scene root").u32(1).u16(kM3dNode).u32(0).floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
    b.str("hull").u32(2).u16(kM3dMeshNode).u32(1).floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 4, 5, 6});
    b.u32(meshFlags).u16(0).u16(3).u16(3).u16(3).u16(1);
    b.floats({0, 0, 0, 1, 0, 0, 0, 1, 0});
    if (meshFlags & M3dMesh::kNormals)
        b.floats({0, 0, 1, 0, 0, 1, 0, 0, 1});
    b.floats({0, 0, 1, 0, 0, 1});
    b.u16(1).str("1 - Default");
    b.str("hulltex").u32(0).str("hulltex_bump").u32(0).str("").u32(0).str("").u32(0).str("hulltex_glow").u32(0);
    b.str("default").str("");
    b.u32(0).u32(1).u32(2).u32(3);
    for (uint32_t v = 0; v < 3; ++v)
        b.u32(v).u32(v).u32(v);
    if (meshFlags & M3dMesh::kTangents)
        for (int k = 0; k < 18; ++k)
            b.f32(0);
    b.floats({0, 0, 0, 1, 1, 0}).u32(1).u32(0).u32(0).u32(1).u16(0).u16(0);
    b.u8(1);
    b.str("whitestrobe_2").u32(3).u16(kM3dSprite).u32(1).floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
    b.str("lintensity_.5;");
    b.u16(1).str("spin").u32(9).u16(2).f32(1).u8(5).u8(1).floats({0, 1}).floats({0, 1});
    b.u32(4);
    b.u16(1).u8(4).str("hull").str("tex4x4").u32(0);
    return b;
}

// A 1.4 model: names for parents, faces of their own vertices, the old texture list.
Bytes makeOldModel() {
    Bytes b;
    b.raw("StarTrekDB").f32(1.4f);
    b.u16(1).str("old").str("old.bmp").u32(7).u8(1).u8(2).u8(3);
    b.u16(1).str("m").floats({0, 0, 0, 1, 1, 1, 0, 0, 0, 1}).u8(3);
    b.u16(2);
    b.u16(kM3dNode).str("root").str("").floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
    b.u16(kM3dMeshNode).str("part").str("ROOT").floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
    b.str("oldtex").u16(3).u16(1).u16(1);
    b.floats({0, 0, 0, 1, 0, 0, 0, 1, 0}).floats({0, 0});
    b.u16(1).str("m");
    for (uint16_t v = 0; v < 3; ++v)
        b.u16(v).u16(0);
    b.u8(1).u16(2).u16(5).u16(6);
    b.u16(0);
    return b;
}

void testM3d() {
    M3dModel m;
    CHECK(!readM3d(makeModel(2.06f, M3dMesh::kNormals).data, m));
    CHECK(m.magic == M3dMagic::kMad3d && m.version == 2.06f && m.materials.size() == 1);
    CHECK(m.materials[0].model == 2 && m.materials[0].flags == 0x21 && m.materials[0].power == 10);
    CHECK(m.nodes.size() == 3 && m.nodes[1].parent == 0 && m.nodes[0].parent == -1 && m.nodes[1].transform[9] == 4);
    CHECK(m.meshes.size() == 1 && m.nodes[1].mesh == 0 && m3dTriangles(m.meshes[0]) == 1);
    const M3dMesh &mesh = m.meshes[0];
    CHECK(mesh.positions.size() == 9 && mesh.normals.size() == 9 && mesh.texcoords.size() == 6 && mesh.cull == 1);
    const M3dFaceGroup &g = mesh.groups[0];
    CHECK(g.material == "1 - Default" && g.textures.size() == 5 && g.textures[kM3dGlow].name == "hulltex_glow");
    CHECK(g.effect == "default" && g.indices == std::vector<uint32_t>({0, 1, 2}) && g.vertices[2].texcoord == 2);
    CHECK(g.hasTree && g.treeMax[1] == 1 && g.treeNodes == 1 && g.treeFaces == 1);
    CHECK(m.nodes[2].type == kM3dSprite && m.nodes[2].text == "lintensity_.5;");
    CHECK(m.channels.size() == 1 && m.channels[0].kind == 5 && m.channels[0].values.size() == 2 &&
          m.channels[0].times.size() == 2);
    CHECK(m.nextNodeId == 4 && m.animationRefs.size() == 1 && m.animationRefs[0].channel == "tex4x4");
    CHECK(m.opaqueBytes == 2 + 4 + 8 + 4 + 2 + 2 && m.badIndices == 0);
    CHECK(m3dFindNode(m, "HULL") == 1 && m3dChildren(m, 0) == std::vector<int>({1, 2}));

    // Tangents and no normals.
    CHECK(!readM3d(makeModel(2.06f, M3dMesh::kTangents).data, m) && m.meshes[0].normals.empty() &&
          m.meshes[0].groups[0].tangents.size() == 18);

    CHECK(!readM3d(makeOldModel().data, m));
    CHECK(m.magic == M3dMagic::kStarTrekDb && m.oldTextures.size() == 1 && m.oldTextures[0].bytes[2] == 3);
    // To 1.4 the lighting model is stored one more.
    CHECK(m.materials[0].model == 2 && m.nodes[1].parent == 0 && m.meshes[0].oldTextures[0].name == "oldtex");
    CHECK(m.meshes[0].groups[0].vertices.size() == 3 && m.meshes[0].groups[0].vertices[1].position == 1 &&
          !m.meshes[0].groups[0].hasTree);
    CHECK(m.badIndices == 0 && m.opaqueBytes == 6);

    // An index past the coordinates is counted.
    Bytes bad = makeOldModel();
    bad.data[bad.data.size() - 15] = 9;
    CHECK(!readM3d(bad.data, m) && m.badIndices == 1);

    // Refused: versions the program refuses, a magic that isn't one, a file cut short, bytes left over.
    CHECK(readM3d(makeModel(2.07f, 0).data, m) && m.version == 2.07f);
    Bytes old;
    old.raw("StarTrekDB").f32(1.2f).u16(0);
    CHECK(readM3d(old.data, m) && !m.cutShort);
    Bytes magic = makeModel(2.06f, 0);
    magic.data[0] = 'X';
    CHECK(readM3d(magic.data, m) && m.version == 0);
    Bytes cut = makeModel(2.06f, 0);
    cut.data.resize(cut.data.size() - 1);
    CHECK(readM3d(cut.data, m) && m.cutShort);
    Bytes more = makeModel(2.06f, 0);
    more.u8(0);
    CHECK(readM3d(more.data, m) && !m.cutShort);
}

void testM3dChunks() {
    Bytes materials;
    materials.raw(std::string("Mad3D_SW\0\0", 10)).f32(2.05f).u32(1);
    materials.str("plate").str("plate").u32(0).str("").u32(0).str("").u32(0).str("").u32(0).str("").u32(0);
    materials.str("damageburn").str("").u32(2);
    M3dChunkFile f;
    CHECK(!readM3dChunkFile(materials.data, false, f));
    CHECK(!f.geometry && f.materials.size() == 1 && f.materials[0].textures[0].name == "plate" &&
          f.materials[0].effect == "damageburn" && f.tail == 2);

    Bytes geometry;
    geometry.raw(std::string("Mad3D_SW\0\0", 10)).f32(2.06f).floats({1, 2, 3, 4, 5, 6, 7, 8}).u32(1);
    geometry.u32(1).u32(0x11).u16(0).u16(3).u16(3).u16(3).u16(2);
    geometry.floats({0, 0, 0, 1, 0, 0, 0, 1, 0}).floats({0, 0, 1, 0, 0, 1, 0, 0, 1}).floats({0, 0, 1, 0, 0, 1});
    for (int group = 0; group < 2; ++group) {
        geometry.u16(1).u32(0).u32(1).u32(2).u32(3);
        for (uint32_t v = 0; v < 3; ++v)
            geometry.u32(v).u32(v).u32(v);
        geometry.floats({0, 0, 0, 1, 1, 0}).u32(0).u32(0).u16(0);
    }
    geometry.u8(1).u32(0xffffffff).u32(4);
    CHECK(!readM3dChunkFile(geometry.data, true, f));
    CHECK(f.geometry && f.valueA == 4 && f.vectorB[2] == 7 && f.chunks.size() == 1 && f.chunks[0].inherit == 1);
    CHECK(f.chunks[0].mesh.groups.size() == 2 && f.chunks[0].mesh.groups[0].material.empty() &&
          f.chunks[0].mesh.groups[0].chunkMaterial == -1 && f.chunks[0].mesh.groups[1].chunkMaterial == 4);
    // Read as the other kind, neither fits.
    CHECK(readM3dChunkFile(geometry.data, false, f) && readM3dChunkFile(materials.data, true, f));
}

// Where the program finds them

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

void write(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void testFinding(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "Textures" / "DDS" / "Hull.dds", "x");
    write(game / "Textures" / "RGB" / "hull.tga", "x");
    write(game / "Textures" / "RGB" / "cursor.tga", "x");
    write(game / "Textures" / "pic.png", "x");
    write(game / "M3D" / "F_Ship.M3D", "x");
    write(game / "M3D" / "chunks" / "f_ship_root.m3d", "x");
    GameFiles files;
    CHECK(!files.open(game));
    // .dds before .tga; a name with its extension isn't one.
    CHECK(files.findTexture("hull") == std::optional<std::string>("Textures/DDS/Hull.dds"));
    CHECK(files.findTexture("CURSOR") == std::optional<std::string>("Textures/RGB/cursor.tga"));
    CHECK(files.findTexture("pic") && !files.findTexture("pic.png") && !files.findTexture("gone"));
    CHECK(files.findModel("f_ship") == std::optional<std::string>("M3D/F_Ship.M3D"));
    // By its bare name, from any folder, its case as it comes.
    CHECK(files.findModel("f_ship_root") == std::optional<std::string>("M3D/chunks/f_ship_root.m3d"));
    CHECK(!files.findModel("F_Ship.x") && !files.findModel("gone"));
}

const test::Suite kSuite("stlegacy.unit.assets", {
                                                     plain("sprite table", testSpriteTable),
                                                     plain("sol", testSol),
                                                     plain("m3d", testM3d),
                                                     plain("m3d chunks", testM3dChunks),
                                                     {"finding", testFinding},
                                                 });

} // namespace
