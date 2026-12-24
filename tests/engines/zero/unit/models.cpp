// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: models, skeletons and animations, on data made here.

#include "engines/zero/formats/animations.h"
#include "engines/zero/formats/models.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

// A place turned a quarter round y (x to -z), then moved.
Data turnedPlace(float x, float y, float z) {
    return floats({0, 0, -1, 0, 1, 0, 1, 0, 0, x, y, z});
}

Data plainPlace(float x, float y, float z) {
    return floats({1, 0, 0, 0, 1, 0, 0, 0, 1, x, y, z});
}

// A bone after its parent's place in the list, as some skeletons have it.
Data skeletonData(const std::string &parent) {
    return join({chunk(tag("INFO"), join({text("man"), u32s({2})})),
                 chunk(tag("NAME"), join({text("hand"), text("root")})),
                 chunk(tag("PRNT"), join({text(parent), text("")})),
                 chunk(tag("XFRM"), join({plainPlace(2, 0, 0), turnedPlace(0, 1, 0)}))});
}

void testSkeleton() {
    Skeleton read;
    const Data good = skeletonData("Root");
    CHECK(!readSkeleton(as(tag("skel"), good), read));
    CHECK(read.name == std::string("man"));
    CHECK(read.bones.size() == 2);
    if (!(read.bones.size() == 2))
        return;
    CHECK(read.bones[0].parent == 1);
    CHECK(read.bones[1].parent == -1);
    CHECK(read.find("HAND") == 0);
    // The hand's 2 along x goes along -z once the root has turned it.
    const gfx::Vec3 at = gfx::transformPoint(read.restPose()[0], {0, 0, 0});
    CHECK(at[0] == 0.0f);
    CHECK(at[1] == 1.0f);
    CHECK(at[2] == -2.0f);
    const Data bad = skeletonData("nobody");
    CHECK(bool(readSkeleton(as(tag("skel"), bad), read)));
}

void testStrip() {
    std::vector<uint32_t> out;
    const Data strip = u16s({0, 1, 2, 3, 3, 2});
    CHECK(unpackStrip(strip.data(), 6, 4, out));
    CHECK(out == std::vector<uint32_t>({0, 1, 2, 2, 1, 3}));
    CHECK(!unpackStrip(strip.data(), 6, 3, out));
}

// Position, normal and texture coordinates.
Data vertex(float x, float u) {
    return floats({x, 0, 0, 0, 1, 0, u, 0.5f});
}

Data segment(const Data &vertices, uint32_t stride, uint32_t flags, const Data &more) {
    return chunk(tag("segm"),
                 join({chunk(tag("INFO"), u32s({5, 3, 1})), chunk(tag("MTRL"), u32s({5})),
                       chunk(tag("RTYP"), text("Normal")), chunk(tag("TNAM"), join({u32s({0}), text("skin")})),
                       chunk(tag("IBUF"), join({u32s({3}), u16s({0, 1, 2})})),
                       // The packed copy, to be passed over.
                       chunk(tag("VBUF"), join({u32s({3, 2, 0xd222}), {1, 2, 3, 4, 5, 6}})),
                       chunk(tag("VBUF"), join({u32s({3, stride, flags}), vertices})), more}));
}

void testRigidModel() {
    const Data vertices = join({vertex(1, 0), vertex(2, 0.25f), vertex(3, 1)});
    const Data good =
        join({chunk(tag("NAME"), text("crate")), segment(vertices, 32, 0x222, chunk(tag("BNAM"), text("root")))});
    Model read;
    CHECK(!readModel(as(tag("modl"), good), read));
    CHECK(read.segments.size() == 1);
    if (!(read.segments.size() == 1))
        return;
    const ModelSegment &part = read.segments[0];
    CHECK(part.flags == (kMaterialLit | kMaterialTranslucent));
    CHECK(part.textures[0] == std::string("skin"));
    CHECK(part.bone == std::string("root"));
    CHECK(!part.lightBaked && !part.weighted);
    CHECK(part.vertices.size() == 3);
    if (!(part.vertices.size() == 3))
        return;
    CHECK(part.vertices[1].position[0] == 2.0f);
    CHECK(part.vertices[1].normal[1] == 1.0f);
    CHECK(part.vertices[1].uv[0] == 0.25f);
    const Data wrong = join({chunk(tag("NAME"), text("crate")), segment(vertices, 28, 0x222, {})});
    CHECK(bool(readModel(as(tag("modl"), wrong), read)));
}

void testBendingModel() {
    // Position, two weights, the bones, last first, and a baked light.
    const Data one = join({floats({1, 2, 3, 0.5f, 0.25f}), {9, 1, 0, 0}, {30, 20, 10, 255}});
    const auto model = [&](const Data &map) {
        return join({chunk(tag("NAME"), text("man")),
                     segment(join({one, one, one}), 28, 0x10e, chunk(tag("BMAP"), join({u32s({10}), map})))});
    };
    Model read;
    const Data good = model({4, 5, 0, 0, 0, 0, 0, 0, 0, 7});
    CHECK(!readModel(as(tag("modl"), good), read));
    CHECK(read.segments.size() == 1);
    if (!(read.segments.size() == 1))
        return;
    const ModelSegment &part = read.segments[0];
    CHECK(part.lightBaked && !part.tinted && part.weighted && part.bone.empty());
    CHECK(part.boneMap.size() == size_t(10));
    const ModelVertex &v = part.vertices[0];
    CHECK(int(v.bones[0]) == 0);
    CHECK(int(v.bones[1]) == 1);
    CHECK(int(v.bones[2]) == 9);
    CHECK(v.weights[2] == 0.25f);
    CHECK(int(v.color[0]) == 10);
    const Data bad = model({4, 5}); // no bone 9
    CHECK(bool(readModel(as(tag("modl"), bad), read)));
}

// Four frames of one bone: it turns from none to half round y, and moves
// along x.
Data animationData(const Data &moves, uint32_t dataSize) {
    // At 0: 0 throughout. At 4: 2047, held, then 0. At 12: 0, held, then 2047.
    const Data still = join({u16s({0}), {0x80, 3}});
    const Data w = join({u16s({2047}), {0x80, 2, 0x81}, u16s({0}), {0}});
    const Data y = join({u16s({0}), {0x80, 2, 0x81}, u16s({2047}), {0}});
    const Data tracks = join({still, w, y, moves});
    const Data list = join({u32s({0, 0, 0x1234}), u16s({4, 1})});
    const Data bones = join({u32s({hashAnimationName("root"), 0, 12, 0, 4, 20, 0, 0}), floats({10, 0, 5, 0.5f})});
    return join({chunk(tag("NAME"), text("walks")),
                 chunk(tag("BIN_"), join({u32s({tag("SMNA"), 0, 8, 1, uint32_t(tracks.size()), 1}),
                                          u32s({tag("MINA"), uint32_t(list.size())}),
                                          list,
                                          u32s({tag("TNJA"), uint32_t(bones.size())}),
                                          bones,
                                          u32s({tag("TADA"), dataSize ? dataSize : uint32_t(tracks.size())}),
                                          tracks,
                                          {0, 0}}))});
}

void testAnimations() {
    AnimationSet read;
    const Data good = animationData(join({u16s({2}), {2, 0xfe, 1}}), 0);
    CHECK(!readAnimations(as(tag("zaa_"), good), read));
    CHECK(read.name == std::string("walks"));
    CHECK(read.animations.size() == 1);
    if (!(read.animations.size() == 1))
        return;
    const Animation &walk = read.animations[0];
    CHECK(walk.name == 0x1234u);
    CHECK(walk.frames == 4 && walk.tracks.size() == 1);
    if (!(walk.frames == 4 && walk.tracks.size() == 1))
        return;
    const BoneTrack &track = walk.tracks[0];
    CHECK(track.turns[2][3] == 1.0f);
    CHECK(track.turns[3][1] == 1.0f);
    // 2, 4, 2, 3 halves, on from 10.
    CHECK(track.moves[0][0] == 11.0f);
    CHECK(track.moves[1][0] == 12.0f);
    CHECK(track.moves[2][0] == 11.0f);
    CHECK(track.moves[3][0] == 11.5f);
    CHECK(track.moves[3][2] == 5.0f);

    Skeleton skeleton;
    const Data bones = skeletonData("root");
    CHECK(!readSkeleton(as(tag("skel"), bones), skeleton));
    CHECK(walk.bonesIn(skeleton) == size_t(1));
    const std::vector<gfx::Mat4> locals = walk.locals(skeleton, 3);
    CHECK(locals[0][12] == 2.0f); // the hand, which it doesn't move
    CHECK(locals[1][0] == -1.0f); // half round y
    CHECK(locals[1][12] == 11.5f);
    CHECK(walk.locals(skeleton, 0.5f)[1][12] == 11.5f);

    const Data cut = animationData(u16s({2}), 0);
    CHECK(bool(readAnimations(as(tag("zaa_"), cut), read)));
}

void testHashes() {
    CHECK(hashAnimationName("Bone_Root") == hashAnimationName("bone_root"));
    CHECK(hashAnimationName("123456789") == 0xfc891918u); // the usual check of this CRC (CRC-32/BZIP2)
}

const test::Suite kSuite("zero.unit.models", {
                                                 {"skeleton", [](const auto &) { testSkeleton(); }},
                                                 {"strip", [](const auto &) { testStrip(); }},
                                                 {"rigid model", [](const auto &) { testRigidModel(); }},
                                                 {"bending model", [](const auto &) { testBendingModel(); }},
                                                 {"animations", [](const auto &) { testAnimations(); }},
                                                 {"hashes", [](const auto &) { testHashes(); }},
                                             });

} // namespace
