// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Files made up for Star Trek: Legacy's tests, laid out as the game's are:
// none of the game's data.

#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/formats/sol.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>

namespace reluva::stlegacy::testing {

/** Writes `bytes` to `path`, making its folders. */
inline void writeBytes(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

/** Little-endian bytes, as the game's files hold them. */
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

/** A map's binary records, a string written as the program writes one. */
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

/**
 * A map of `version`, two objects in it, and with `withMission` the
 * mission's class, script and rules after them.
 */
inline Map makeMap(int version, bool withMission) {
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

/** A 2.06 model: a root and a mesh with one triangle, its five textures. */
inline Bytes makeModel(float version, uint32_t meshFlags) {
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

/** A chunk material file of one material, its diffuse texture "plate". */
inline Bytes makeChunkMaterials() {
    Bytes materials;
    materials.raw(std::string("Mad3D_SW\0\0", 10)).f32(2.05f).u32(1);
    materials.str("plate").str("plate").u32(0).str("").u32(0).str("").u32(0).str("").u32(0).str("").u32(0);
    materials.str("damageburn").str("").u32(2);
    return materials;
}

/**
 * A chunk geometry file: one chunk of a triangle in two groups, of the
 * program's default material and of one past the material file's.
 */
inline Bytes makeChunkGeometry() {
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
    return geometry;
}

/**
 * A Bink movie of `frames` frames at 25 a second, 20 x 10, its video data
 * zeros, with one track of a silent audio block on the first frame.
 */
inline std::vector<uint8_t> makeMovie(uint32_t frames) {
    std::vector<uint8_t> f = {'B', 'I', 'K', 'i'};
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; i++)
            f.push_back(uint8_t(v >> (8 * i)));
    };
    auto u16 = [&](uint16_t v) { f.push_back(uint8_t(v)), f.push_back(uint8_t(v >> 8)); };
    u32(0), u32(frames), u32(512), u32(frames), u32(20), u32(10), u32(25), u32(1), u32(0), u32(1);
    u16(0), u16(2);            // the track's largest decoded size
    u16(22050), u16(1u << 12); // rate; DCT, mono
    u32(1);                    // its ID
    const size_t index = f.size();
    for (uint32_t i = 0; i <= frames; ++i)
        u32(0);
    // An audio packet: the 1,920 bytes it decodes to, then a block of
    // zeros, which is silence.
    std::vector<uint8_t> block(4 + 32, 0);
    block[0] = uint8_t(1920 & 0xff), block[1] = uint8_t(1920 >> 8);
    for (uint32_t i = 0; i < frames; ++i) {
        const uint32_t at = uint32_t(f.size());
        for (int b = 0; b < 4; b++)
            f[index + 4 * i + size_t(b)] = uint8_t((at | (i == 0 ? 1 : 0)) >> (8 * b));
        const std::vector<uint8_t> packet = i == 0 ? block : std::vector<uint8_t>{};
        u32(uint32_t(packet.size()));
        f.insert(f.end(), packet.begin(), packet.end());
        f.insert(f.end(), 64, 0);
    }
    const uint32_t end = uint32_t(f.size());
    for (int b = 0; b < 4; b++)
        f[index + 4 * frames + size_t(b)] = uint8_t(end >> (8 * b));
    return f;
}

} // namespace reluva::stlegacy::testing
