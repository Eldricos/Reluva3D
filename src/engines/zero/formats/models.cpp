// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/models.h"

#include "common/text.h"

#include <algorithm>

namespace reluva::zero {

namespace {

// What a vertex holds, by its buffer's flags. In each buffer's packed twin
// (kPacked) the numbers are 16 or 8 bits; this reads the plain one.
constexpr uint32_t kHasBones = 0x4;
constexpr uint32_t kHasWeights = 0x8;
constexpr uint32_t kHasNormal = 0x20;
constexpr uint32_t kHasTangents = 0x40;
constexpr uint32_t kHasTint = 0x80;
constexpr uint32_t kHasLight = 0x100;
constexpr uint32_t kHasUv = 0x200;
constexpr uint32_t kPacked = 0xf000;

constexpr uint32_t kTriangleStrip = 5; // D3DPT_TRIANGLESTRIP
constexpr size_t kMostParents = 256;
constexpr size_t kTransformSize = 48;

gfx::Vec3 vec3(const UcfbChunk &c, size_t at) {
    return {c.f32(at), c.f32(at + 4), c.f32(at + 8)};
}

// Texts one after another, each ending in 0.
std::vector<std::string> texts(const UcfbChunk &chunk) {
    std::vector<std::string> out;
    for (size_t at = 0; at < chunk.size; at += out.back().size() + 1)
        out.push_back(chunk.text(at));
    return out;
}

Error readVertices(const UcfbChunk &c, std::vector<ModelVertex> &out) {
    const size_t count = c.u32(0);
    const size_t stride = c.u32(4);
    const uint32_t flags = c.u32(8);
    const size_t expected = 12 + (flags & kHasWeights ? 8 : 0) + (flags & kHasBones ? 4 : 0) +
                            (flags & kHasNormal ? 12 : 0) + (flags & kHasTangents ? 24 : 0) +
                            (flags & (kHasTint | kHasLight) ? 4 : 0) + (flags & kHasUv ? 8 : 0);
    if (c.size < 12 || stride != expected || (c.size - 12) / stride < count)
        return Error::fail("a vertex buffer that isn't as it says");
    out.resize(count);
    size_t at = 12;
    for (ModelVertex &v : out) {
        v.position = vec3(c, at);
        at += 12;
        if (flags & kHasWeights) {
            v.weights = {c.f32(at), c.f32(at + 4), 1 - c.f32(at) - c.f32(at + 4)};
            at += 8;
        }
        if (flags & kHasBones) {
            // In a colour's order: red, green and blue are the first three.
            v.bones = {c.data[at + 2], c.data[at + 1], c.data[at]};
            at += 4;
        }
        if (flags & kHasNormal) {
            v.normal = vec3(c, at);
            at += 12;
        }
        if (flags & kHasTangents)
            at += 24;
        if (flags & (kHasTint | kHasLight)) {
            v.color = {c.data[at + 2], c.data[at + 1], c.data[at], c.data[at + 3]};
            at += 4;
        }
        if (flags & kHasUv) {
            v.uv = {c.f32(at), c.f32(at + 4)};
            at += 8;
        }
    }
    return Error::success();
}

Error readSegment(const UcfbChunk &chunk, ModelSegment &out) {
    UcfbReader reader(chunk);
    UcfbChunk c;
    UcfbChunk strip;
    while (reader.next(c)) {
        if (c.tag == tag("INFO") && c.u32(0) != kTriangleStrip)
            return Error::fail("a segment that isn't a triangle strip");
        if (c.tag == tag("MTRL"))
            out.flags = c.u32(0), out.settings = {c.u32(4), c.u32(8)};
        else if (c.tag == tag("RTYP"))
            out.material = c.text();
        else if (c.tag == tag("TNAM") && c.u32(0) < out.textures.size())
            out.textures[c.u32(0)] = c.text(4);
        else if (c.tag == tag("BNAM"))
            out.bone = c.text();
        else if (c.tag == tag("BMAP") && c.size >= 4)
            out.boneMap.assign(c.data + 4, c.data + c.size);
        else if (c.tag == tag("IBUF"))
            strip = c;
        else if (c.tag == tag("VBUF") && !(c.u32(8) & (kPacked | kHasTangents))) {
            if (Error err = readVertices(c, out.vertices))
                return err;
            out.weighted = (c.u32(8) & kHasWeights) != 0;
            out.lightBaked = (c.u32(8) & kHasLight) != 0;
            out.tinted = (c.u32(8) & kHasTint) != 0;
        }
    }
    if (reader.err() || strip.size < 4 || (strip.size - 4) / 2 < strip.u32(0) ||
        !unpackStrip(strip.data + 4, strip.u32(0), out.vertices.size(), out.indices))
        return Error::fail("a segment whose triangles aren't whole");
    for (const ModelVertex &v : out.vertices)
        for (size_t i = 0; i < 3; ++i)
            if (!out.boneMap.empty() && v.weights[i] > 0 && v.bones[i] >= out.boneMap.size())
                return Error::fail("a vertex of a bone its segment hasn't");
    return Error::success();
}

} // namespace

gfx::Mat4 readTransform(const UcfbChunk &chunk, size_t at) {
    gfx::Mat4 m = gfx::identity();
    for (size_t row = 0; row < 4; ++row)
        for (size_t i = 0; i < 3; ++i)
            m[row * 4 + i] = chunk.f32(at + (row * 3 + i) * 4);
    return m;
}

int Skeleton::find(const std::string &bone) const {
    const auto it = std::find_if(bones.begin(), bones.end(),
                                 [&](const auto &each) { return text::equalsIgnoreCase(each.name, bone); });
    return it == bones.end() ? -1 : int(it - bones.begin());
}

std::vector<gfx::Mat4> Skeleton::pose(const std::vector<gfx::Mat4> &locals) const {
    std::vector<gfx::Mat4> out = locals;
    for (size_t i = 0; i < bones.size() && i < out.size(); ++i) {
        int parent = bones[i].parent;
        for (size_t n = 0; parent >= 0 && n < kMostParents; ++n) {
            out[i] = gfx::multiply(locals[size_t(parent)], out[i]);
            parent = bones[size_t(parent)].parent;
        }
    }
    return out;
}

std::vector<gfx::Mat4> Skeleton::restPose() const {
    std::vector<gfx::Mat4> locals;
    for (const Bone &bone : bones)
        locals.push_back(bone.local);
    return pose(locals);
}

Error readSkeleton(const UcfbChunk &chunk, Skeleton &out) {
    out = {};
    UcfbChunk info;
    UcfbChunk names;
    UcfbChunk parents;
    UcfbChunk places;
    if (!findChunk(chunk, tag("INFO"), info) || !findChunk(chunk, tag("NAME"), names) ||
        !findChunk(chunk, tag("PRNT"), parents) || !findChunk(chunk, tag("XFRM"), places))
        return Error::fail("a skeleton without its bones");
    out.name = info.text();
    const std::vector<std::string> bones = texts(names);
    const std::vector<std::string> above = texts(parents);
    if (above.size() != bones.size() || places.size < bones.size() * kTransformSize)
        return Error::fail(out.name + ": its bones aren't all there");
    for (size_t i = 0; i < bones.size(); ++i)
        out.bones.push_back({bones[i], -1, readTransform(places, i * kTransformSize)});
    for (size_t i = 0; i < bones.size(); ++i) {
        if (above[i].empty())
            continue;
        out.bones[i].parent = out.find(above[i]);
        if (out.bones[i].parent < 0)
            return Error::fail(out.name + ": " + bones[i] + " hangs from no bone of its");
    }
    return Error::success();
}

bool unpackStrip(const uint8_t *data, size_t count, size_t vertices, std::vector<uint32_t> &out) {
    for (size_t i = 0; i < count; ++i)
        if (readLE16(data + i * 2) >= vertices)
            return false;
    for (size_t i = 0; i + 2 < count; ++i) {
        const uint32_t a = readLE16(data + i * 2);
        const uint32_t b = readLE16(data + i * 2 + 2);
        const uint32_t c = readLE16(data + i * 2 + 4);
        if (a == b || b == c || a == c)
            continue;
        if (i % 2)
            out.insert(out.end(), {b, a, c});
        else
            out.insert(out.end(), {a, b, c});
    }
    return true;
}

Error readModel(const UcfbChunk &chunk, Model &out) {
    out = {};
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("NAME"))
            out.name = c.text();
        if (c.tag != tag("segm"))
            continue;
        ModelSegment segment;
        if (Error err = readSegment(c, segment))
            return Error::fail(out.name + ": " + err.message);
        out.segments.push_back(std::move(segment));
    }
    return reader.err() ? Error::fail(out.name + ": it's cut short") : Error::success();
}

} // namespace reluva::zero
