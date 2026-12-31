// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/model.h"

#include "engines/gamepp/formats/fields.h"

#include <algorithm>
#include <cmath>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kNewestModel = 7;
constexpr uint32_t kMostUvSets = 8;

Error damaged(const char *what) {
    return Error::fail(std::string("its ") + what + " don't fit it");
}

Model::VertexList readVertexList(Fields &f, uint32_t version) {
    Model::VertexList list;
    const uint32_t n = f.u32();
    const bool hasPlaces = f.flag();
    list.hasNormals = f.flag();
    list.hasColours = f.flag();
    const bool hasColours2 = f.flag();
    list.uvSets = f.fits(f.u32(), 1);
    list.hasWeights = f.flag();
    const size_t size = (hasPlaces ? 12 : 0) + (list.hasNormals ? 12 : 0) + (list.hasColours ? 4 : 0) +
                        (hasColours2 ? 4 : 0) + size_t(8) * list.uvSets + (list.hasWeights ? 4 : 0);
    // A list of vertices with nothing in them has no size to check.
    if (!size || list.uvSets > kMostUvSets) {
        if (n)
            f.fits(1, f.left() + 1);
        return list;
    }
    list.vertices.resize(f.fits(n, size));
    for (Model::Vertex &v : list.vertices) {
        if (hasPlaces)
            v.place = f.floats<3>();
        if (list.hasNormals)
            v.normal = f.floats<3>();
        if (list.hasColours)
            for (uint8_t &c : v.colour)
                c = f.u8();
        if (hasColours2)
            for (uint8_t &c : v.colour2)
                c = f.u8();
        for (uint32_t set = 0; set < list.uvSets; ++set) {
            const std::array<float, 2> uv = f.floats<2>();
            if (set == 0)
                v.uv = uv;
        }
        if (!list.hasWeights)
            continue;
        if (version < 4) {
            v.weights.push_back({f.u32(), 1.0f});
            continue;
        }
        v.weights.resize(f.count(8));
        for (Model::Weight &w : v.weights) {
            w.joint = f.u32();
            w.weight = f.f32();
        }
    }
    return list;
}

Model::PrimitiveList readPrimitiveList(Fields &f) {
    Model::PrimitiveList list;
    std::array<std::vector<uint16_t> *, 4> kinds = {&list.points, &list.lines, &list.triangles, &list.quads};
    std::array<uint32_t, 4> counts{};
    for (uint32_t &n : counts)
        n = f.u32();
    for (size_t k = 0; k < kinds.size(); ++k) {
        kinds[k]->resize(f.fits(counts[k], 2 * (k + 1)) * (k + 1));
        for (uint16_t &index : *kinds[k])
            index = f.u16();
    }
    return list;
}

Model::Material readMaterial(Fields &f, uint32_t version) {
    Model::Material m;
    m.name = f.string();
    m.present = f.flag();
    if (!m.present)
        return m;
    if (version >= 2)
        m.name = f.string();
    for (uint32_t &mode : m.modes)
        mode = f.u32();
    for (bool &flag : m.flags)
        flag = f.flag();
    for (auto &colour : m.colours)
        for (uint8_t &c : colour)
            c = f.u8();
    m.numbers = f.floats<6>();
    for (Model::Layer &layer : m.layers) {
        layer.texture = f.string();
        layer.unknown[0] = f.u32();
        layer.unknown[1] = f.u32();
        layer.flags = {f.flag(), f.flag()};
        layer.unknown[2] = f.u32();
    }
    return m;
}

// Whether every number that says which part of the model goes with which is of one that's there.
bool fitsTogether(const Model &m) {
    for (const Model::Part &p : m.parts) {
        if (p.node >= m.nodes.size() || p.vertices >= m.vertexLists.size() || p.primitives >= m.primitiveLists.size() ||
            p.material >= m.materials.size() || p.joint >= m.joints.size())
            return false;
        const size_t n = m.vertexLists[p.vertices].vertices.size();
        const Model::PrimitiveList &list = m.primitiveLists[p.primitives];
        for (const auto *indices : {&list.points, &list.lines, &list.triangles, &list.quads})
            if (std::any_of(indices->begin(), indices->end(), [n](uint16_t i) { return i >= n; }))
                return false;
    }
    // A parent comes before what hangs on it, so a pose takes them in
    // order; a joint that's its own parent hangs on nothing.
    for (size_t j = 0; j < m.joints.size(); ++j)
        if (m.joints[j].parent > j)
            return false;
    for (const Model::VertexList &list : m.vertexLists)
        for (const Model::Vertex &v : list.vertices)
            for (const Model::Weight &w : v.weights)
                if (w.joint >= m.joints.size())
                    return false;
    for (const Model::DetailParts &d : m.detailParts)
        if (d.first > d.end || d.end > m.parts.size() || d.piece >= m.details.size() || d.beside >= m.details.size())
            return false;
    return std::all_of(m.mounts.begin(), m.mounts.end(),
                       [&](const Model::Mount &mount) { return mount.joint < m.joints.size(); });
}

using Axes = std::array<float, 9>;

Axes multiply(const Axes &a, const Axes &b) {
    Axes out;
    for (size_t row = 0; row < 3; ++row)
        for (size_t col = 0; col < 3; ++col)
            out[row * 3 + col] = a[row * 3] * b[col] + a[row * 3 + 1] * b[3 + col] + a[row * 3 + 2] * b[6 + col];
    return out;
}

Model::Vec3 turned(const Axes &a, const Model::Vec3 &v) {
    return {a[0] * v[0] + a[1] * v[1] + a[2] * v[2], a[3] * v[0] + a[4] * v[1] + a[5] * v[2],
            a[6] * v[0] + a[7] * v[1] + a[8] * v[2]};
}

// The game's turn the other way from the quaternions most write.
Axes axesOf(const std::array<float, 4> &q) {
    const float x = -q[0];
    const float y = -q[1];
    const float z = -q[2];
    const float w = q[3];
    return {1 - 2 * (y * y + z * z), 2 * (x * y - w * z),     2 * (x * z + w * y),
            2 * (x * y + w * z),     1 - 2 * (x * x + z * z), 2 * (y * z - w * x),
            2 * (x * z - w * y),     2 * (y * z + w * x),     1 - 2 * (x * x + y * y)};
}

} // namespace

Error readModel(std::span<const uint8_t> data, Model &out) {
    out = Model();
    Fields f(data);
    out.id = f.u32();
    out.version = f.u32();
    if (f.failed() || out.version == 0 || out.version > kNewestModel)
        return Error::fail("isn't a model of a version that's known");
    const uint32_t parts = f.u32();
    const uint32_t nodes = f.u32();
    const uint32_t vertexLists = f.u32();
    const uint32_t primitiveLists = f.u32();
    const uint32_t materials = f.u32();
    const uint32_t joints = f.u32();
    const uint32_t mounts = f.u32();
    out.centre = f.floats<3>();
    out.radius = f.f32();
    for (bool &flag : out.flags)
        flag = f.flag();

    out.parts.resize(f.fits(parts, 21));
    for (Model::Part &p : out.parts) {
        p.visible = f.flag();
        for (uint32_t *n : {&p.node, &p.vertices, &p.primitives, &p.material, &p.joint})
            *n = f.u32();
    }
    out.mounts.resize(f.fits(mounts, 60));
    for (Model::Mount &m : out.mounts) {
        m.name = f.string();
        m.joint = f.u32();
        m.number = f.u32();
        m.axes = f.floats<9>();
        m.place = f.floats<3>();
    }
    out.nodes.resize(f.fits(nodes, 24));
    for (Model::Node &n : out.nodes) {
        n.parent = f.u32();
        n.joint = f.u32();
        n.centre = f.floats<3>();
        n.radius = f.f32();
        n.beneath = out.version >= 5 ? f.u32() : 0;
        n.unknown = out.version >= 6 ? f.u32() : 0;
    }
    if (f.failed())
        return damaged("parts");
    for (uint32_t i = f.fits(vertexLists, 13); i > 0 && !f.failed(); --i)
        out.vertexLists.push_back(readVertexList(f, out.version));
    for (uint32_t i = f.fits(primitiveLists, 16); i > 0 && !f.failed(); --i)
        out.primitiveLists.push_back(readPrimitiveList(f));
    if (f.failed())
        return damaged("vertices or triangles");
    for (uint32_t i = f.fits(materials, 5); i > 0 && !f.failed(); --i)
        out.materials.push_back(readMaterial(f, out.version));
    if (f.failed())
        return damaged("materials");
    out.joints.resize(f.fits(joints, 20));
    for (Model::Joint &j : out.joints) {
        j.name = f.string();
        j.parent = f.u32();
        j.place = f.floats<3>();
    }
    if (out.version >= 3) {
        out.details.resize(f.count(20));
        for (Model::Detail &d : out.details) {
            d.joint = f.u32();
            d.centre = f.floats<3>();
            d.distances.resize(f.count(4));
            for (float &distance : d.distances)
                distance = f.f32();
        }
        out.detailParts.resize(f.count(24));
        for (Model::DetailParts &d : out.detailParts) {
            for (uint32_t *n : {&d.first, &d.end, &d.piece, &d.level, &d.beside, &d.besideLevel})
                *n = f.u32();
        }
    }
    if (!f.whole())
        return damaged("joints");
    return fitsTogether(out) ? Error::success() : damaged("numbers");
}

Error readAnimation(std::span<const uint8_t> data, Animation &out) {
    out = Animation();
    Fields f(data);
    out.id = f.u32();
    out.version = f.u32();
    const uint32_t frames = f.u32();
    f.flag();
    if (f.failed() || out.version != 1)
        return Error::fail("isn't an animation of a version that's known");
    out.frames.resize(f.fits(frames, 7));
    for (auto &frame : out.frames) {
        const uint32_t joints = f.u32();
        const bool scaled = f.flag();
        const bool turned = f.flag();
        const bool moved = f.flag();
        // With none of them there's no size to check a count by.
        const size_t size = (scaled ? 4 : 0) + (turned ? 16 : 0) + (moved ? 12 : 0);
        frame.resize(size ? f.fits(joints, size) : 0);
        if (scaled)
            for (Animation::Turn &t : frame)
                t.scale = f.f32();
        if (turned)
            for (Animation::Turn &t : frame)
                t.rotation = f.floats<4>();
        if (moved)
            for (Animation::Turn &t : frame)
                t.offset = f.floats<3>();
    }
    return f.whole() ? Error::success() : damaged("frames");
}

Error readModelId(std::span<const uint8_t> data, int32_t &out) {
    Fields f(data);
    out = f.i32();
    return f.whole() ? Error::success() : Error::fail("isn't an id's 4 bytes");
}

// By 0x71f656.
bool Model::drawnAt(const DetailParts &parts, std::span<const uint32_t> levels) {
    const uint32_t beside = levels[parts.beside];
    return levels[parts.piece] == parts.level &&
           (beside == parts.besideLevel || (parts.level == parts.besideLevel && beside < parts.besideLevel));
}

// By 0x71e880.
std::vector<JointPose> poseOf(const Model &model, std::span<const Animation::Turn> turns,
                              const std::map<uint32_t, JointPose> &first) {
    std::vector<JointPose> out(model.joints.size());
    for (size_t j = 0; j < out.size(); ++j) {
        const Animation::Turn turn = j < turns.size() ? turns[j] : Animation::Turn();
        const Model::Joint &joint = model.joints[j];
        Axes axes = axesOf(turn.rotation);
        for (float &a : axes)
            a *= turn.scale;
        Model::Vec3 from = joint.place;
        const bool hangs = joint.parent != j;
        if (hangs)
            for (size_t k = 0; k < 3; ++k)
                from[k] -= model.joints[joint.parent].place[k];
        for (size_t k = 0; k < 3; ++k)
            from[k] += turn.offset[k];
        // 0x7651d0
        if (const auto by = first.find(uint32_t(j)); by != first.end()) {
            const Model::Vec3 more = turned(axes, by->second.place);
            for (size_t k = 0; k < 3; ++k)
                from[k] += more[k];
            axes = multiply(axes, by->second.axes);
        }
        // By the posing's own rule for a second root (0x71eb82).
        if (!hangs && j > 0 && model.flags[2] && !turns.empty())
            for (size_t k = 0; k < 3; ++k)
                from[k] += turns[0].offset[k];
        if (hangs) {
            const JointPose &parent = out[joint.parent];
            axes = multiply(parent.axes, axes);
            from = turned(parent.axes, from);
            for (size_t k = 0; k < 3; ++k)
                from[k] += parent.place[k];
        }
        out[j] = {axes, from};
    }
    return out;
}

std::vector<PlacedVertex> placeVertices(const Model &model, const Model::Part &part, std::span<const JointPose> pose) {
    const Model::VertexList &list = model.vertexLists[part.vertices];
    const Model::Vec3 &rest = model.joints[part.joint].place;
    std::vector<PlacedVertex> out(list.vertices.size());
    for (size_t i = 0; i < out.size(); ++i) {
        const Model::Vertex &v = list.vertices[i];
        PlacedVertex &placed = out[i];
        const auto add = [&](const JointPose &joint, const Model::Vec3 &place, float weight) {
            const Model::Vec3 p = turned(joint.axes, place);
            const Model::Vec3 n = turned(joint.axes, v.normal);
            for (size_t k = 0; k < 3; ++k) {
                placed.place[k] += weight * (p[k] + joint.place[k]);
                placed.normal[k] += weight * n[k];
            }
        };
        if (!list.hasWeights) {
            add(pose[part.joint], v.place, 1);
            continue;
        }
        for (const Model::Weight &w : v.weights) {
            Model::Vec3 place = v.place;
            for (size_t k = 0; k < 3; ++k)
                place[k] += rest[k] - model.joints[w.joint].place[k];
            add(pose[w.joint], place, w.weight);
        }
        const Model::Vec3 &n = placed.normal;
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length > 0)
            for (float &component : placed.normal)
                component /= length;
    }
    return out;
}

} // namespace reluva::gamepp
