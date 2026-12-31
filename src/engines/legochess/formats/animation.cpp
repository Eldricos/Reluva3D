// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The models' animations: docs/engines/legochess/formats/ani.md and mod.md.

#include "engines/legochess/formats/animation.h"

#include <map>
#include <string>

namespace reluva::legochess {

namespace {

constexpr size_t kFrameSize = 20;
constexpr uint32_t kAnimationKind = 1;
constexpr uint32_t kChangesKind = 2;

} // namespace

Error Animation::parse(const std::vector<uint8_t> &data, size_t parts) {
    _frames.clear();
    _poses.clear();
    Fields f(data);
    const uint32_t kind = f.u32(0);
    const uint32_t count = f.u32(4);
    const uint32_t tableAt = f.u32(8);
    if (f.failed() || kind != kAnimationKind)
        return Error::fail("not an .ani");
    if (!f.holds(tableAt, count, kFrameSize))
        return Error::fail("the .ani's frames aren't in the file");
    std::map<uint32_t, size_t> poses;
    std::vector<gfx::Mat4> places;
    for (size_t i = 0; i < count; i++) {
        const size_t at = tableAt + i * kFrameSize;
        const uint32_t nodesAt = f.u32(at);
        const auto [found, isNew] = poses.emplace(nodesAt, _poses.size());
        if (isNew) {
            if (!f.holds(nodesAt, parts, Node::kSize))
                return Error::fail("frame " + std::to_string(i) + "'s nodes aren't in the .ani");
            std::vector<Node> &nodes = _poses.emplace_back();
            nodes.reserve(parts);
            for (size_t n = 0; n < parts; n++)
                nodes.push_back(Node::read(f, nodesAt + n * Node::kSize));
            if (Error e = placeParts(nodes, parts, places))
                return Error::fail("frame " + std::to_string(i) + ": " + e.message);
        }
        _frames.push_back({found->second, {f.vec3(at + 4), f.f32(at + 16)}});
    }
    return {};
}

Error SurfaceChanges::parse(const std::vector<uint8_t> &data, const Mesh &mesh) {
    constexpr size_t kChangeSize = 8 + FaceSurface::kSize;
    frames.clear();
    Fields f(data);
    const uint32_t kind = f.u32(0);
    const uint32_t count = f.u32(4);
    if (f.failed() || kind != kChangesKind)
        return Error::fail("not a .mod");
    if (!f.holds(8, count, 4))
        return Error::fail("the .mod's frames aren't in the file");
    frames.resize(count);
    for (size_t i = 0; i < frames.size(); i++) {
        const uint32_t at = f.u32(8 + i * 4);
        if (!at)
            continue;
        const uint32_t changes = f.u32(at);
        if (f.failed() || !f.holds(uint64_t(at) + 4, changes, kChangeSize))
            return Error::fail("frame " + std::to_string(i) + "'s changes aren't in the .mod");
        for (size_t c = 0; c < changes; c++) {
            const size_t from = size_t(at) + 4 + c * kChangeSize;
            const SurfaceChange change = {f.u32(from), f.u32(from + 4), FaceSurface::read(f, from + 8)};
            if (change.part >= mesh.parts.size() || change.face >= mesh.parts[change.part].faceCount)
                return Error::fail("frame " + std::to_string(i) + " changes a face that isn't there");
            frames[i].push_back(change);
        }
    }
    return {};
}

} // namespace reluva::legochess
