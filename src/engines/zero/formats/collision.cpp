// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/collision.h"

#include "engines/zero/formats/models.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr size_t kPointSize = 12;
constexpr size_t kBoxSize = 6; // a tree node's: a byte a side

bool readFaces(const UcfbChunk &tree, size_t points, std::vector<std::vector<uint16_t>> &out) {
    UcfbReader reader(tree);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag != tag("LEAF"))
            continue;
        const size_t corners = c.size ? c.data[0] : 0;
        if (c.size < 1 + kBoxSize + corners * 2)
            return false;
        std::vector<uint16_t> &face = out.emplace_back();
        for (size_t i = 0; i < corners; ++i) {
            face.push_back(readLE16(c.data + 1 + kBoxSize + i * 2));
            if (face.back() >= points)
                return false;
        }
    }
    return !reader.err();
}

bool readShape(const UcfbChunk &data, CollisionShape &out) {
    constexpr size_t kDataSize = 16;
    if (data.size < kDataSize)
        return false;
    out.size = {data.f32(4), data.f32(8), data.f32(12)};
    // By the program's jump table (0x401cb8).
    switch (data.u32(0)) {
    case 0:
    case 1:
    case 3:
        out.kind = CollisionShape::Kind::kSphere;
        return true;
    case 2:
        out.kind = CollisionShape::Kind::kCylinder;
        out.size[1] /= 2; // kept whole, unlike a box's
        return true;
    case 4:
        out.kind = CollisionShape::Kind::kBox;
        return true;
    default:
        return false;
    }
}

} // namespace

Error readCollisionMesh(const UcfbChunk &chunk, CollisionMesh &out) {
    out = {};
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("NAME")) {
            out.name = c.text();
        } else if (c.tag == tag("NODE")) {
            out.bone = c.text();
        } else if (c.tag == tag("POSI")) {
            for (size_t at = 0; at + kPointSize <= c.size; at += kPointSize)
                out.points.push_back({c.f32(at), c.f32(at + 4), c.f32(at + 8)});
        } else if (c.tag == tag("TREE") && !readFaces(c, out.points.size(), out.faces)) {
            return Error::fail(out.name + ": a collision mesh whose faces can't be read");
        }
    }
    return reader.err() ? Error::fail(out.name + ": a collision mesh cut short") : Error::success();
}

Error readCollisionShapes(const UcfbChunk &chunk, std::string &model, std::vector<CollisionShape> &out) {
    constexpr size_t kTransformSize = 48;
    model.clear();
    out.clear();
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("INFO")) {
            model = c.text();
        } else if (c.tag == tag("NAME")) {
            out.emplace_back().name = c.text();
            out.back().place = gfx::identity();
        } else if (out.empty()) {
            continue;
        } else if (c.tag == tag("PRNT")) {
            out.back().bone = c.text();
        } else if (c.tag == tag("XFRM") && c.size >= kTransformSize) {
            out.back().place = readTransform(c, 0);
        } else if (c.tag == tag("DATA") && !readShape(c, out.back())) {
            return Error::fail(model + ": a collision shape of a kind that isn't known");
        }
    }
    return reader.err() ? Error::fail(model + ": collision shapes cut short") : Error::success();
}

} // namespace reluva::zero
