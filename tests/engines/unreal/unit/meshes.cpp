// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Meshes: vertex and skeletal ones, the shared animation sets, imported-
// model blocks, class defaults for placed meshes, poses and rotations.
//
//   reluva-tests unreal.unit.meshes

#include "engines/unreal/render/level_view.h"
#include "tests/engines/unreal/support.h"

#include <algorithm>
#include <map>
#include <utility>

using namespace reluva;
using namespace reluva::unreal;
using namespace reluva::unreal::test_data;

namespace {

using test_data::PackageWriter; // not the engine's

std::vector<uint8_t> meshData(PackageWriter &w, bool lod, int32_t textureRef, int importBlock = 0) {
    const size_t base = 64;
    Bytes o;
    endProps(o, w);
    for (int i = 0; i < 6; ++i)
        o.f32(0);
    o.u8(1);
    o.f32(0), o.f32(0), o.f32(0), o.f32(10);
    auto packed = [](int x, int y, int z) {
        return uint32_t(x & 0x7ff) | uint32_t(y & 0x7ff) << 11 | uint32_t(z & 0x3ff) << 22;
    };
    // A lazy array: the file offset just past it, the count, the elements.
    auto lazy = [&](int count, const std::vector<uint8_t> &elements) {
        Bytes c;
        c.index(count);
        o.u32(uint32_t(base + o.b.size() + 4 + c.b.size() + elements.size()));
        o.bytes(c.b);
        o.bytes(elements);
    };
    Bytes verts;
    const int32_t frames = importBlock == 6 ? 3 : 2;
    for (int f = 0; f < frames; ++f) {
        verts.u32(packed(-3, 0, 5 * f));
        verts.u32(packed(10, 0, 5 * f));
        verts.u32(packed(0, 10, 5 * f));
    }
    if (importBlock)
        lazy(0, {});
    else
        lazy(6, verts.b);
    Bytes tris;
    if (!lod) {
        tris.u16(0), tris.u16(1), tris.u16(2);
        tris.u8(0), tris.u8(0), tris.u8(128), tris.u8(0), tris.u8(0), tris.u8(128);
        tris.u32(0), tris.i32(0);
    }
    lazy(lod ? 0 : 1, tris.b);
    o.index(1); // animations
    o.index(w.name("Wave")), o.index(w.name("None"));
    o.i32(importBlock == 6 ? 1 : 0), o.i32(importBlock == 6 ? 1 : 2); // from frame, how many
    o.index(0), o.f32(10);
    lazy(0, {}); // connects
    for (int i = 0; i < 6; ++i)
        o.f32(0);
    o.u8(1);
    o.f32(0), o.f32(0), o.f32(0), o.f32(10);
    lazy(0, {}); // vertex links
    o.index(1), o.index(textureRef);
    if (importBlock) {
        // Some of the block's other contents (names, counts), then the
        // vertex arrays: (count, count, 1) and the packed vertices.
        o.u32(1), o.u16(4), o.u8('n'), o.u8('a'), o.u8('m'), o.u8('e'), o.u32(3), o.f32(0.5f);
        if (importBlock == 4 || importBlock == 5 || importBlock == 7) {
            // A skeleton: "root", no vertices, placed 10 up, and its one
            // child "b", placed 10 up from it, with the first frame's
            // vertices (by Scale 2) 20 below it, their weights and indices.
            auto bone = [&](const char *name, bool verts, bool child) {
                o.u16(uint16_t(std::strlen(name)));
                for (const char *c = name; *c; ++c)
                    o.u8(uint8_t(*c));
                o.u32(1), o.u32(1), o.u32(8), o.u32(0);
                const uint32_t k = verts ? 3 : 0;
                o.u32(k), o.u32(k), o.u32(128);
                if (verts)
                    o.vec(-6, 0, -20), o.vec(20, 0, -20), o.vec(0, 20, -20);
                o.u32(k), o.u32(k), o.u32(128);
                if (verts)
                    o.f32(1), o.f32(1), o.f32(1);
                o.u32(k), o.u32(k), o.u32(128);
                if (verts)
                    o.u32(0), o.u32(1), o.u32(2);
                for (int m = 0; m < 2; ++m) {
                    o.vec(1, 0, 0), o.vec(0, 1, 0), o.vec(0, 0, 1), o.vec(0, 0, m ? 10.0f : 0.0f);
                    o.u32(m ? 4 : 7);
                }
                // A clip, without keys (5: the child's clips not understood;
                // 7: many, each with a position key at an absurd time).
                const uint32_t clips = importBlock == 7 ? 400 : 1;
                o.u32(clips), o.u32(importBlock == 5 && !child ? 2 : clips), o.u32(1);
                for (uint32_t c = 0; c < clips; ++c) {
                    const uint32_t keys = importBlock == 7 ? 1 : 0;
                    o.u32(keys), o.u32(keys), o.u32(32);
                    if (keys)
                        o.f32(1e9f), o.vec(0, 0, 0);
                    o.u32(0), o.u32(0), o.u32(32), o.u32(0), o.u32(0);
                }
                o.u32(child ? 1 : 0), o.u32(child ? 1 : 0), o.u32(4); // children
            };
            // After a bone's children: a matrix, 7, 10 floats and two
            // arrays of i32s.
            auto last = [&](int links) {
                o.vec(1, 0, 0), o.vec(0, 1, 0), o.vec(0, 0, 1), o.vec(0, 0, 0);
                o.u32(7);
                for (int k = 0; k < 10; ++k)
                    o.f32(0);
                for (int a = 0; a < 2; ++a) {
                    o.u32(uint32_t(links)), o.u32(uint32_t(links)), o.u32(1);
                    for (int k = 0; k < links; ++k)
                        o.u32(3);
                }
            };
            bone("root", false, true);
            bone("b", true, false);
            last(1);
            last(0);
            // What follows the bones: body parts' names.
            o.u32(1), o.u32(1), o.u32(10), o.u16(8);
            for (char c : std::string("FullBody"))
                o.u8(uint8_t(c));
        } else if (importBlock == 1) {
            o.u32(6), o.u32(6), o.u32(1);
            o.bytes(verts.b);
        } else {
            // 2: one array per frame; 3: only the first frame's (a keyframed
            // mesh); 6: one per frame, and a table of named clips.
            for (int f = 0; f < (importBlock == 3 ? 1 : frames); ++f) {
                o.u32(3), o.u32(3), o.u32(1);
                o.bytes(std::vector<uint8_t>(verts.b.begin() + f * 12, verts.b.begin() + f * 12 + 12));
                o.u32(0), o.u32(64);
            }
            if (importBlock == 6) {
                // One clip, "Wave": its length, body part, one key (its
                // time and vertices, each a unit from the last in x and y)
                // and no boxes.
                auto text = [&](std::string_view t) {
                    o.u16(int(t.size()));
                    for (char c : t)
                        o.u8(uint8_t(c));
                };
                o.u32(1), o.u32(1), o.u32(4), text("Wave"), o.f32(0.1f), o.u32(2), text("FullBody");
                o.u32(1), o.u32(1), o.u32(4), o.u32(1), o.u32(1), o.u32(5), o.f32(0);
                o.u32(3), o.u32(3), o.u32(1);
                for (int k = 0; k < 3; ++k)
                    o.u32(packed(k, k, 7));
                o.u32(0), o.u32(0), o.u32(64);
                for (int k = 0; k < 6; ++k)
                    o.f32(0);
            }
        }
        o.u32(14), o.u32(14), o.u32(256);
    }
    o.index(0), o.index(0);
    o.i32(3), o.i32(frames);
    o.u32(0), o.u32(0);
    o.vec(2, 2, 2), o.vec(0, 0, 0), o.i32(0), o.i32(0), o.i32(0);
    o.i32(0), o.i32(0);
    o.index(0); // texture levels of detail
    if (lod) {
        o.index(0), o.index(0);
        o.index(1), o.u16(0), o.u16(1), o.u16(2), o.u16(0); // a face: wedges, material
        o.index(0);
        o.index(3); // wedges: vertex, u, v
        o.u16(0), o.u8(0), o.u8(0), o.u16(1), o.u8(128), o.u8(0), o.u16(2), o.u8(0), o.u8(128);
        o.index(1), o.u32(polyflag::kMasked), o.i32(0); // a material
        o.index(0);
        o.i32(3), o.i32(0);
        for (int i = 0; i < 6; ++i)
            o.f32(0);
        o.index(0);
        o.i32(3);
    }
    return o.b;
}

void testMeshes() {
    for (bool lod : {false, true}) {
        PackageWriter w;
        const int32_t meshClass = w.addImport("Engine", "Class", 0, lod ? "LodMesh" : "Mesh");
        const int32_t texClass = w.addImport("Engine", "Class", 0, "Texture");
        w.addExport(meshClass, 0, "Triangle", meshData(w, lod, 2));
        w.addExport(texClass, 0, "Skin", {});
        Package p;
        CHECK(!p.openMemory(w.build(), "Meshes"));
        Mesh m;
        const Error err = readMesh(p, 0, m);
        CHECK(!err);
        if (err) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            continue;
        }
        CHECK(m.lod == lod && m.frameVerts == 3 && m.animFrames == 2 && m.verts.size() == 6 && m.vertexBytes == 4);
        CHECK((m.verts[0] == Vec3f{-3, 0, 0}) && (m.verts[5] == Vec3f{0, 10, 5}));
        CHECK(m.tris.size() == 1 && m.tris[0].vertex[2] == 2 && m.tris[0].uv[1][0] == 0.5f);
        CHECK(m.tris[0].polyFlags == (lod ? polyflag::kMasked : 0u));
        CHECK(m.textures.size() == 1 && m.textures[0] == 2 && (m.scale == Vec3f{2, 2, 2}) && m.trailingBytes == 0);
        const MeshAnimSeq *wave = m.findAnim("wave");
        CHECK(wave && wave->numFrames == 2 && wave->rate == 10);
    }
}

void testAnimationSet() {
    // A shared animation set: a Mesh with a skeleton ("root" and its child
    // "b", no vertices) and one clip, whose only key turns "b" a quarter
    // turn about Z. A character built on bones of the same names borrows it.
    PackageWriter w;
    const int32_t meshClass = w.addImport("Engine", "Class", 0, "Mesh");
    const int32_t lodClass = w.addImport("Engine", "Class", 0, "LodMesh");
    Bytes s;
    endProps(s, w);
    auto bone = [&](const char *name, bool key, bool child) {
        s.u16(uint16_t(std::strlen(name)));
        for (const char *c = name; *c; ++c)
            s.u8(uint8_t(*c));
        s.u32(1), s.u32(1), s.u32(8), s.u32(0);
        for (int a = 0; a < 3; ++a)
            s.u32(0), s.u32(0), s.u32(128);
        for (int m = 0; m < 2; ++m) {
            s.vec(1, 0, 0), s.vec(0, 1, 0), s.vec(0, 0, 1), s.vec(0, 0, m ? 10.0f : 0.0f);
            s.u32(m ? 4 : 7);
        }
        s.u32(1), s.u32(1), s.u32(1);  // a clip
        s.u32(0), s.u32(0), s.u32(32); // no position keys
        s.u32(key ? 1 : 0), s.u32(key ? 1 : 0), s.u32(32);
        if (key) {
            // A quarter turn about Z: x, y 0 (1023.5 of 2047), z sin 45
            // degrees, w - 1 = cos 45 degrees - 1.
            const uint32_t z = uint32_t(std::lround((0.70710678 + 1) / 2 * 1023));
            s.f32(0), s.u32(1023u | 1023u << 11 | z << 22),
                s.u16(uint16_t(int16_t(std::lround((0.70710678 - 1) * 32767))));
        }
        s.u32(0), s.u32(0);
        s.u32(child ? 1 : 0), s.u32(child ? 1 : 0), s.u32(4);
    };
    auto last = [&] {
        s.vec(1, 0, 0), s.vec(0, 1, 0), s.vec(0, 0, 1), s.vec(0, 0, 0);
        s.u32(7);
        for (int k = 0; k < 10; ++k)
            s.f32(0);
        for (int a = 0; a < 2; ++a)
            s.u32(0), s.u32(0), s.u32(1);
    };
    bone("root", false, true);
    bone("b", true, false);
    last();
    last();
    // The character first: its data holds file offsets for the first export.
    w.addExport(lodClass, 0, "Character", meshData(w, true, 2, 4));
    w.addExport(meshClass, 0, "Male", s.b);
    Package p;
    CHECK(!p.openMemory(w.build(), "Shared"));
    AnimationSet set;
    const Error err = readAnimationSet(p, 1, set);
    CHECK(!err && set.frames() == 1 && set.clipFor(0, 1) == 0 && set.clipFor(0, 2) == -1);
    Mesh m;
    CHECK(!readMesh(p, 0, m) && m.bones == 2);
    MeshAnimSeq seq;
    seq.name = "Turned";
    CHECK(!borrowAnimation(set, 0, seq, m));
    CHECK(m.animFrames == 3 && m.verts.size() == 9 && m.findAnim("Turned") && m.findAnim("Turned")->startFrame == 2);
    if (m.verts.size() == 9) {
        // (-3, 0, 0) turned a quarter about Z: (0, +-3, 0).
        const Vec3f &v = m.verts[6];
        CHECK(std::fabs(v[0]) < 0.05f && std::fabs(std::fabs(v[1]) - 3) < 0.05f && std::fabs(v[2]) < 0.05f);
    }
    // Its frames as they're asked for: the same, each worked out once.
    Mesh asked;
    CHECK(!readMesh(p, 0, asked, MeshVertices::kAsNeeded) && !borrowAnimation(set, 0, seq, asked));
    CHECK(asked.verts.empty() && asked.posed.empty() && asked.animFrames == 3);
    const Vec3f *borrowed = asked.frame(2);
    CHECK(asked.posed.size() == 1 && asked.frame(2) == borrowed && asked.frame(99) == borrowed);
    CHECK(asked.frame(0) == asked.frame(1)); // it doesn't move of its own
    for (int32_t f = 0; f < 3 && m.verts.size() == 9; ++f)
        CHECK(std::equal(asked.frame(f), asked.frame(f) + 3, m.frame(f)));
    CHECK(bool(borrowAnimation(set, 1, seq, asked)));
}

void testSharedClips() {
    // Damaged: each bone's first clip says it has position keys right up
    // to the same run of zeros, which reads as all its other clips.
    PackageWriter w;
    const int32_t meshClass = w.addImport("Engine", "Class", 0, "Mesh");
    Bytes s;
    endProps(s, w);
    constexpr uint32_t kBones = 8;
    constexpr uint32_t kClips = 100;
    constexpr uint32_t kBoneKeys = 12; // a bone's bytes below, as so many 16-byte keys
    for (uint32_t b = 0; b < kBones; ++b) {
        s.u16(10);
        for (int i = 0; i < 10; ++i)
            s.u8(uint8_t('a' + b));
        s.u32(1), s.u32(1), s.u32(8), s.u32(0);
        for (int a = 0; a < 3; ++a)
            s.u32(0), s.u32(0), s.u32(128);
        for (int m = 0; m < 2; ++m) {
            s.vec(1, 0, 0), s.vec(0, 1, 0), s.vec(0, 0, 1), s.vec(0, 0, 0);
            s.u32(m ? 4 : 7);
        }
        s.u32(kClips), s.u32(kClips), s.u32(1);
        const uint32_t keys = kBoneKeys * (kBones - 1 - b);
        s.u32(keys), s.u32(keys), s.u32(32);
    }
    s.bytes(std::vector<uint8_t>(32 * kClips));
    w.addExport(meshClass, 0, "Male", s.b);
    Package p;
    CHECK(!p.openMemory(w.build(), "Shared"));
    AnimationSet set;
    CHECK(bool(readAnimationSet(p, 0, set)));
    const auto lines = describeBones(p, 0);
    CHECK(!lines.empty() && lines.back().find("0 bones; at +") == 0);
}

// A renderer that keeps the vertices it's given, and nothing else.
struct MeshKeeper : gfx::Renderer3D {
    std::map<gfx::MeshId, std::vector<gfx::Vertex>> meshes;
    int made = 0;
    int replaced = 0;
    bool canReplace = true;

    Error createTexture(int, int, const uint8_t *, const gfx::TextureParams &, gfx::TextureId &) override {
        return Error::fail("no textures");
    }
    void destroyTexture(gfx::TextureId) override {}
    Error createMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &,
                     gfx::MeshId &out) override {
        out = gfx::MeshId(++made);
        meshes[out] = vertices;
        return Error::success();
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &) override {
        return Error::fail("no indexed meshes");
    }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return Error::fail("no indices"); }
    Error setMeshVertices(gfx::MeshId id, const std::vector<gfx::Vertex> &vertices) override {
        if (!canReplace || !meshes.count(id))
            return Error::fail("can't");
        ++replaced;
        meshes[id] = vertices;
        return Error::success();
    }
    void destroyMesh(gfx::MeshId id) override { CHECK(meshes.erase(id) == 1); }
    int width() const override { return 64; }
    int height() const override { return 48; }
    std::string deviceName() const override { return "mesh keeper"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override {}
    void draw(const gfx::DrawCall &) override {}
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *) override {}
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }
};

void testMeshFrames() {
    // A triangle of 40 frames, its first corner at its frame's number.
    Mesh mesh;
    mesh.frameVerts = 3;
    auto grow = [&](int32_t frames) {
        for (; mesh.animFrames < frames; ++mesh.animFrames)
            for (const float y : {0.0f, 1.0f, 2.0f})
                mesh.verts.push_back({float(mesh.animFrames), y, y * y});
    };
    grow(40);
    MeshTri tri;
    tri.vertex = {0, 1, 2};
    mesh.tris.push_back(tri);
    MeshKeeper r;
    MeshFrames frames;
    std::vector<GpuMesh> spent;
    CHECK(!frames.open(mesh));
    // The frames the pose got, as uploaded.
    auto shown = [&](int32_t frame, int32_t next) {
        MeshPose pose{frame, next, 0.5f};
        GpuMesh gpu;
        CHECK(!frames.at(r, mesh, pose, spent, gpu, MeshTurn::kNone, 0) && pose.lerp == 0.5f);
        auto at = [&](int32_t f) { return int(std::lround(r.meshes.at(gpu.mesh).at(size_t(f) * 3).pos[0])); };
        return std::make_pair(at(pose.frame), at(pose.next));
    };
    // Sixteen frames and the next one's first go up together, once.
    CHECK((shown(3, 4) == std::pair{3, 4}) && r.made == 1 && r.meshes[1].size() == 17 * 3);
    CHECK((shown(15, 16) == std::pair{15, 16}) && r.made == 1);
    CHECK((shown(16, 17) == std::pair{16, 17}) && r.made == 2 && spent.empty());
    // A loop's last frame and first, too far apart: for this draw alone.
    CHECK((shown(30, 2) == std::pair{30, 2}) && r.made == 3 && spent.size() == 1 && r.meshes[3].size() == 2 * 3);
    // More frames, as an animation is borrowed: the last lot is made again.
    CHECK((shown(39, 39) == std::pair{39, 39}) && r.made == 4 && r.meshes[4].size() == 8 * 3);
    grow(44);
    CHECK((shown(39, 40) == std::pair{39, 40}) && r.made == 5 && spent.size() == 2 && spent[1].mesh == 4);

    // Frames posed elsewhere: two at once, then the same two meshes again.
    const std::vector<Vec3f> pose{{70, 0, 0}, {70, 1, 1}, {70, 2, 4}};
    GpuMesh a;
    GpuMesh b;
    auto both = [&] {
        frames.nextFrame();
        CHECK(!frames.posed(r, mesh, pose.data(), a, MeshTurn::kNone, 0));
        CHECK(!frames.posed(r, mesh, mesh.frame(7), b, MeshTurn::kNone, 0));
        CHECK(a.mesh != b.mesh && r.meshes[a.mesh][0].pos[0] == 70 && r.meshes[b.mesh][0].pos[0] == 7);
    };
    both();
    CHECK(r.made == 7 && r.replaced == 0);
    both();
    CHECK(r.made == 7 && r.replaced == 2);
    r.canReplace = false; // made anew then
    both();
    CHECK(r.made == 9 && r.meshes.size() == 7);
    // The same through what the Maps page draws with.
    r.canReplace = true;
    r.replaced = 0;
    TextureUseRecorder recorder(r);
    frames.nextFrame();
    CHECK(!frames.posed(recorder, mesh, pose.data(), a, MeshTurn::kNone, 0) && r.made == 9 && r.replaced == 1);
    // All freed but those handed over as spent.
    frames.clear(r);
    CHECK(r.meshes.size() == 2 && r.meshes.count(spent[0].mesh) && r.meshes.count(spent[1].mesh));
}

void testImportedMeshBlock() {
    // The Fallen's layout, both ways of keeping the vertices.
    for (int block : {1, 2}) {
        PackageWriter w;
        const int32_t meshClass = w.addImport("Engine", "Class", 0, "LodMesh");
        const int32_t texClass = w.addImport("Engine", "Class", 0, "Texture");
        w.addExport(meshClass, 0, "Triangle", meshData(w, true, 2, block));
        w.addExport(texClass, 0, "Skin", {});
        Package p;
        CHECK(!p.openMemory(w.build(), "Meshes"));
        Mesh m;
        const Error err = readMesh(p, 0, m);
        CHECK(!err);
        if (err) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            continue;
        }
        CHECK(m.importBlock > 0 && m.frameVerts == 3 && m.animFrames == 2 && m.verts.size() == 6);
        CHECK((m.verts[0] == Vec3f{-3, 0, 0}) && (m.verts[5] == Vec3f{0, 10, 5}) && m.tris.size() == 1);
        CHECK((m.scale == Vec3f{2, 2, 2}) && m.trailingBytes == 0 && m.findAnim("Wave"));
        CHECK(m.keyFrames == 0 && m.importAxes);
    }
    {
        // Only the first frame's vertices: used for both frames.
        PackageWriter w;
        const int32_t meshClass = w.addImport("Engine", "Class", 0, "LodMesh");
        w.addExport(meshClass, 0, "Triangle", meshData(w, true, 2, 3));
        Package p;
        CHECK(!p.openMemory(w.build(), "Meshes"));
        Mesh m;
        CHECK(!readMesh(p, 0, m) && m.keyFrames == 1 && m.verts.size() == 6 && m.verts[3] == m.verts[0]);
    }
    {
        // No packed vertices, a bone: its pose, for both frames.
        PackageWriter w;
        const int32_t meshClass = w.addImport("Engine", "Class", 0, "LodMesh");
        w.addExport(meshClass, 0, "Triangle", meshData(w, true, 2, 4));
        Package p;
        CHECK(!p.openMemory(w.build(), "Meshes"));
        Mesh m;
        const Error err = readMesh(p, 0, m);
        CHECK(!err && m.bones == 2 && m.verts.size() == 6);
        if (!err && m.verts.size() == 6)
            CHECK((m.verts[0] == Vec3f{-3, 0, 0}) && (m.verts[2] == Vec3f{0, 10, 0}) && m.verts[5] == m.verts[2] &&
                  m.importAxes);
        const auto lines = describeBones(p, 0);
        CHECK(!lines.empty() && lines.back().find("all in one tree") != std::string::npos);
    }
    {
        // A bone whose clips aren't understood is still found, and placed
        // under its parent.
        PackageWriter w;
        const int32_t meshClass = w.addImport("Engine", "Class", 0, "LodMesh");
        w.addExport(meshClass, 0, "Triangle", meshData(w, true, 2, 5));
        Package p;
        CHECK(!p.openMemory(w.build(), "Meshes"));
        Mesh m;
        const Error err = readMesh(p, 0, m);
        CHECK(!err && m.bones == 2 && m.verts.size() == 6 && (m.verts[0] == Vec3f{-3, 0, 0}));
        const auto lines = describeBones(p, 0);
        CHECK(!lines.empty() && lines.back().find("not understood") != std::string::npos);
    }
    {
        // An animation of the second of three frames alone: the others, the
        // last too, are as the file has them, read whole or as needed.
        PackageWriter w;
        const int32_t meshClass = w.addImport("Engine", "Class", 0, "LodMesh");
        w.addExport(meshClass, 0, "Triangle", meshData(w, true, 2, 6));
        Package p;
        CHECK(!p.openMemory(w.build(), "Meshes"));
        Mesh whole;
        Mesh asked;
        const Error err = readMesh(p, 0, whole);
        CHECK(!err && !readMesh(p, 0, asked, MeshVertices::kAsNeeded));
        CHECK(whole.animFrames == 3 && whole.framesFromClips == 1 && asked.animFrames == 3);
        const float heights[] = {0, 7, 10};
        for (int32_t f = 0; f < 3 && !err; ++f)
            CHECK(whole.frame(f)[0][2] == heights[f] && asked.frame(f)[0][2] == heights[f]);
    }
    {
        // Keys at absurd times, as in a damaged file: read at once, as a
        // mesh whose clips don't add up to its frames.
        PackageWriter w;
        const int32_t meshClass = w.addImport("Engine", "Class", 0, "LodMesh");
        w.addExport(meshClass, 0, "Triangle", meshData(w, true, 2, 7));
        Package p;
        CHECK(!p.openMemory(w.build(), "Meshes"));
        Mesh m;
        CHECK(!readMesh(p, 0, m) && m.bones == 2 && m.animFrames == 2 && m.verts.size() == 6);
        AnimationSet set;
        CHECK(!readAnimationSet(p, 0, set) && set.frames() > 400'000'000);
        // Nor can a mesh borrow them without end.
        MeshAnimSeq seq;
        seq.name = "Endless";
        CHECK(!readMesh(p, 0, m, MeshVertices::kAsNeeded));
        int borrowed = 0;
        while (borrowed < 10 && !borrowAnimation(set, borrowed, seq, m))
            ++borrowed;
        CHECK(borrowed == 3);
    }
    PackageWriter w;
    const int32_t meshClass = w.addImport("Engine", "Class", 0, "Mesh");
    w.addExport(meshClass, 0, "Triangle", meshData(w, false, 0, 1));
    Package p;
    CHECK(!p.openMemory(w.build(), "Meshes"));
    // A Mesh with the block and its triangles where they usually are reads
    // too (The Fallen's own have none there, and are refused).
    Mesh m;
    CHECK(!readMesh(p, 0, m) && m.importBlock > 0 && m.tris.size() == 1 && m.verts.size() == 6);
}

// A class's data up to its defaults (script.md): no fields or script,
// within Object (import -1), config "System".

void classRecord(Bytes &b, PackageWriter &w, const char *name) {
    b.index(0), b.index(0);         // super, next
    b.index(0), b.index(0);         // script text, children
    b.index(w.name(name));          // friendly name
    b.i32(-1), b.i32(-1), b.i32(0); // line, text position, script size
    b.u64(0), b.u64(~0ull);         // probe and ignore masks
    b.u16(0xffff), b.i32(0);        // label table, state flags
    b.i32(0);                       // class flags
    for (int i = 0; i < 16; ++i)    // GUID
        b.u8(0);
    b.index(0), b.index(0);    // dependencies, package imports
    b.index(-1);               // within
    b.index(w.name("System")); // config name
}

void testClassDefaultsAndMeshActors() {
    // A class "Lamp" without script whose defaults draw it as a mesh,
    // twice the size. A placed Lamp sets only its location.
    PackageWriter w;
    const int32_t meshClass = w.addImport("Engine", "Class", 0, "LodMesh");
    const int32_t texClass = w.addImport("Engine", "Class", 0, "Texture");
    const int32_t meshRef = w.addExport(meshClass, 0, "Triangle", meshData(w, true, 2));
    w.addExport(texClass, 0, "Skin", {});
    Bytes cls;
    classRecord(cls, w, "Lamp");
    tag(cls, w, "DrawType", PropertyType::kByte, 1);
    cls.u8(2);
    tag(cls, w, "Mesh", PropertyType::kObject, 1);
    cls.index(meshRef);
    tag(cls, w, "DrawScale", PropertyType::kFloat, 4);
    cls.f32(2);
    endProps(cls, w);
    const int32_t lampClass = w.addExport(0, 0, "Lamp", cls.b);
    Bytes actor;
    tag(actor, w, "Location", PropertyType::kStruct, 12, 0, "Vector");
    actor.vec(1, 2, 3);
    endProps(actor, w);
    w.addExport(lampClass, 0, "Lamp0", actor.b);

    PackageSet set;
    set.addMemory("Level", ".unr", w.build());
    const Package *p = set.get("Level");
    CHECK(p != nullptr);
    if (!p)
        return;
    ClassDefaults defaults(set);
    const PropertyList *d = defaults.defaults(*p, int(lampClass) - 1);
    CHECK(d && d->items.size() == 3 && d->byte("DrawType") == 2 && d->number("DrawScale") == 2);
    MeshActorStats stats;
    const std::vector<MeshActor> actors = findMeshActors(set, *p, defaults, &stats);
    CHECK(actors.size() == 1 && stats.meshes == 1 && stats.fromDefaults == 1);
    if (actors.size() == 1) {
        CHECK(actors[0].mesh.package == p && actors[0].mesh.exportIndex == int(meshRef) - 1);
        CHECK(actors[0].drawScale == 2 && (actors[0].location == Vec3f{1, 2, 3}));
    }
}

void testAnimationPose() {
    // A sequence of 4 frames starting at frame 2, posed by how far through it.
    Mesh mesh;
    mesh.animFrames = 10;
    MeshAnimSeq seq;
    seq.startFrame = 2;
    seq.numFrames = 4;
    seq.rate = 10;
    MeshPose p = poseAtFraction(mesh, &seq, 0.6f, false); // 2.4 frames in
    CHECK(p.frame == 4 && p.next == 5 && std::abs(p.lerp - 0.4f) < 1e-4f);
    p = poseAtFraction(mesh, &seq, 0.9f, true); // the last frame, on round to the first
    CHECK(p.frame == 5 && p.next == 2 && std::abs(p.lerp - 0.6f) < 1e-4f);
    p = poseAtFraction(mesh, &seq, 0.9f, false); // played once: held there
    CHECK(p.frame == 5 && p.next == 5 && p.lerp == 0);
    p = poseAtFraction(mesh, &seq, -0.1f, false); // tweening in: the first frame
    CHECK(p.frame == 2 && p.next == 3 && p.lerp == 0);
}

// A dialogue table's rows: the header and spacer rows left out, quoted
// fields unquoted, Windows-1252 dashes plain; keys matched with '?'.

void testRotatorFromAxes() {
    // Back from a rotation's axes to the rotation, all three turns at once.
    for (const Rotator &r :
         {Rotator{0, 0, 0}, Rotator{2000, 16384, 0}, Rotator{-3000, -12000, 5000}, Rotator{8000, 30000, -9000}}) {
        const Rotator back = rotatorFromAxes(rotationAxes(r));
        CHECK(std::abs(back.pitch - r.pitch) <= 2 && std::abs(back.yaw - r.yaw) <= 2 &&
              std::abs(back.roll - r.roll) <= 2);
    }
    // Slerped: the ends, halfway round a quarter turn, and the shorter way
    // across the 0/65536 seam.
    const Rotator a{1000, 2000, 3000};
    const Rotator b{-2000, 12000, 0};
    const Rotator s0 = slerpRotators(a, b, 0);
    const Rotator s1 = slerpRotators(a, b, 1);
    CHECK(std::abs(s0.pitch - a.pitch) <= 2 && std::abs(s0.yaw - a.yaw) <= 2 && std::abs(s0.roll - a.roll) <= 2);
    CHECK(std::abs(s1.pitch - b.pitch) <= 2 && std::abs(s1.yaw - b.yaw) <= 2 && std::abs(s1.roll - b.roll) <= 2);
    const Rotator half = slerpRotators({0, 0, 0}, {0, 16384, 0}, 0.5f);
    CHECK(half.pitch == 0 && std::abs(half.yaw - 8192) <= 2 && half.roll == 0);
    const Rotator seam = slerpRotators({0, 64536, 0}, {0, 1000, 0}, 0.5f);
    CHECK(std::abs(seam.yaw) <= 2 || std::abs(seam.yaw - 65536) <= 2);
}

} // namespace

static const reluva::test::Suite kSuite(
    "unreal.unit.meshes",
    {
        {"meshes", [](const std::filesystem::path &) { testMeshes(); }},
        {"animation set", [](const std::filesystem::path &) { testAnimationSet(); }},
        {"shared clips", [](const std::filesystem::path &) { testSharedClips(); }},
        {"mesh frames", [](const std::filesystem::path &) { testMeshFrames(); }},
        {"imported mesh block", [](const std::filesystem::path &) { testImportedMeshBlock(); }},
        {"class defaults and mesh actors", [](const std::filesystem::path &) { testClassDefaultsAndMeshActors(); }},
        {"animation pose", [](const std::filesystem::path &) { testAnimationPose(); }},
        {"rotator from axes", [](const std::filesystem::path &) { testRotatorFromAxes(); }},
    });
