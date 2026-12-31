// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/formats/model.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace reluva::lithtech {

namespace {

constexpr std::string_view kVersion = "MonolithExport Model File v6";
constexpr int kMaxSections = 32; // ours, against sections in a ring
constexpr int kMaxDepth = 64;    // ours, against a damaged file

// The parts of the file, each after its name and the next one's position
// (-1 after the last).
class Sections {
public:
    explicit Sections(const std::vector<uint8_t> &data) : _data(data) {
        size_t at = 0;
        for (int i = 0; i < kMaxSections; ++i) {
            Reader in(data, at);
            Section section;
            section.name = in.text();
            const int32_t next = in.i32();
            section.at = in.at();
            section.end = next < 0 ? data.size() : size_t(next);
            if (!in.ok() || section.end < section.at || section.end > data.size())
                return;
            _sections.push_back(section);
            if (next < 0) {
                _whole = true;
                return;
            }
            at = section.end;
        }
    }

    bool whole() const { return _whole; }

    // Reads the section with `read`; false if there's none of the name, or
    // it doesn't end where the reading did.
    template<typename Read>
    bool read(std::string_view name, const Read &read) const {
        for (const Section &section : _sections)
            if (section.name == name) {
                Reader in(_data, section.at);
                read(in);
                return in.ok() && in.at() == section.end;
            }
        return false;
    }

private:
    struct Section {
        std::string name;
        size_t at = 0;
        size_t end = 0;
    };

    const std::vector<uint8_t> &_data;
    std::vector<Section> _sections;
    bool _whole = false;
};

Vec3 smallNormal(Reader &in) {
    Vec3 v;
    for (float &x : v)
        x = float(int8_t(in.u8())) / 127.0f;
    return v;
}

void readGeometry(Reader &in, Model &out) {
    in.take(24); // a box, which the game works out again
    const size_t simpler = in.count(2);
    in.u16(); // the whole shape's own count: 0
    for (size_t i = 0; i < simpler; ++i)
        out.simpler.push_back(in.u16());
    out.triangles.resize(in.count(33));
    for (ModelTriangle &triangle : out.triangles) {
        for (auto &uv : triangle.uv)
            for (float &x : uv)
                x = in.f32();
        for (uint16_t &corner : triangle.corners)
            corner = in.u16();
        in.take(3); // which way it faces
    }
    const size_t vertices = in.u32();
    out.wholeVertices = in.u32();
    if (vertices > in.left() / 20 || out.wholeVertices > vertices) {
        in.fail();
        return;
    }
    out.vertices.resize(vertices);
    for (ModelVertex &vertex : out.vertices) {
        vertex.at = in.vec3();
        vertex.normal = smallNormal(in);
        vertex.node = in.u8();
        for (uint16_t &join : vertex.joins)
            join = in.u16();
    }
}

void readNode(Reader &in, int parent, int depth, std::vector<ModelNode> &out) {
    if (depth > kMaxDepth)
        in.fail();
    in.take(24); // a box
    ModelNode node;
    node.name = in.text();
    node.parent = parent;
    if (in.u16() != out.size()) // its own number
        in.fail();
    node.flags = in.u8();
    node.moved.resize(in.count(2));
    for (uint16_t &vertex : node.moved)
        vertex = in.u16();
    const size_t children = in.count(37);
    const int self = int(out.size());
    out.push_back(std::move(node));
    for (size_t i = 0; i < children && in.ok(); ++i)
        readNode(in, self, depth + 1, out);
}

void readAnimation(Reader &in, const std::vector<ModelNode> &nodes, ModelAnimation &out) {
    out.name = in.text();
    out.length = in.u32();
    in.take(24); // a box, as the geometry's
    out.keys.resize(in.count(30));
    for (uint32_t &key : out.keys) {
        key = in.u32();
        in.take(24); // a box: nothing in it
        in.text();   // empty in every model
    }
    if (out.keys.empty() || !std::is_sorted(out.keys.begin(), out.keys.end()))
        in.fail();
    for (const ModelNode &node : nodes) {
        if (!in.ok())
            return;
        NodeTrack &track = out.nodes.emplace_back();
        if (out.keys.size() > in.left() / 28) {
            in.fail();
            return;
        }
        track.poses.resize(out.keys.size());
        for (NodePose &pose : track.poses) {
            pose.at = in.vec3();
            for (float &x : pose.turn)
                x = in.f32();
        }
        const size_t moved = out.keys.size() * node.moved.size() * 3;
        if (const uint8_t *p = in.take(moved))
            track.moved.assign(p, p + moved);
        track.scale = in.vec3();
        track.offset = in.vec3();
    }
}

bool pointsInside(const Model &model) {
    const size_t vertices = model.vertices.size();
    for (const ModelTriangle &triangle : model.triangles)
        for (const uint16_t corner : triangle.corners)
            if (corner >= vertices)
                return false;
    for (const ModelNode &node : model.nodes)
        for (const uint16_t vertex : node.moved)
            if (vertex >= vertices)
                return false;
    return std::all_of(model.vertices.begin(), model.vertices.end(),
                       [&](const ModelVertex &v) { return v.node < model.nodes.size(); });
}

// A turn and a move: a point times the turn's rows, plus the move.
struct Placement {
    std::array<Vec3, 3> rows{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Vec3 at{};

    Vec3 turned(const Vec3 &p) const {
        Vec3 out;
        for (size_t i = 0; i < 3; ++i)
            out[i] = rows[i][0] * p[0] + rows[i][1] * p[1] + rows[i][2] * p[2];
        return out;
    }
    Vec3 placed(const Vec3 &p) const {
        Vec3 out = turned(p);
        for (size_t i = 0; i < 3; ++i)
            out[i] += at[i];
        return out;
    }
};

Placement placement(const NodePose &pose) {
    auto [x, y, z, w] = pose.turn;
    const float length = std::sqrt(x * x + y * y + z * z + w * w);
    const float scale = length > 0 ? 1 / length : 0;
    x *= scale, y *= scale, z *= scale, w *= scale;
    Placement out;
    out.at = pose.at;
    out.rows = {{{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)},
                 {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)},
                 {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)}}};
    return out;
}

// Child, placed from its parent, placed in the model.
Placement within(const Placement &parent, const Placement &child) {
    Placement out;
    out.at = parent.placed(child.at);
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = 0; j < 3; ++j)
            out.rows[i][j] = parent.rows[i][0] * child.rows[0][j] + parent.rows[i][1] * child.rows[1][j] +
                             parent.rows[i][2] * child.rows[2][j];
    return out;
}

NodePose blend(const NodePose &a, const NodePose &b, float share) {
    NodePose out;
    for (size_t i = 0; i < 3; ++i)
        out.at[i] = a.at[i] + (b.at[i] - a.at[i]) * share;
    // A rotation and its negative are the same turn: the nearer one.
    float dot = 0;
    for (size_t i = 0; i < 4; ++i)
        dot += a.turn[i] * b.turn[i];
    const float sign = dot < 0 ? -1.0f : 1.0f;
    for (size_t i = 0; i < 4; ++i)
        out.turn[i] = a.turn[i] + (sign * b.turn[i] - a.turn[i]) * share;
    return out;
}

} // namespace

Error readModel(const std::vector<uint8_t> &data, Model &out) {
    out = Model{};
    Model model;
    const Sections sections(data);
    std::string version;
    if (!sections.whole() ||
        !sections.read("Header",
                       [&](Reader &in) {
                           version = in.text();
                           model.command = in.text();
                       }) ||
        version != kVersion)
        return Error::fail("Not a model of the version that's read");
    const auto damaged = [](std::string_view section) {
        return Error::fail("A damaged model: its section " + std::string(section));
    };
    if (!sections.read("Geometry", [&](Reader &in) { readGeometry(in, model); }))
        return damaged("Geometry");
    if (!sections.read("Nodes", [&](Reader &in) { readNode(in, -1, 0, model.nodes); }))
        return damaged("Nodes");
    if (!sections.read("Animation", [&](Reader &in) {
            model.animations.resize(in.count(62));
            for (ModelAnimation &animation : model.animations)
                readAnimation(in, model.nodes, animation);
        }))
        return damaged("Animation");
    if (!sections.read("AnimDims", [&](Reader &in) {
            for (ModelAnimation &animation : model.animations)
                animation.size = in.vec3();
        }))
        return damaged("AnimDims");
    if (!sections.read("TransformInfo", [](Reader &in) { in.take(8); }))
        return damaged("TransformInfo");
    if (model.animations.empty() || !pointsInside(model))
        return Error::fail("A damaged model: it points outside itself");
    out = std::move(model);
    return Error::success();
}

std::vector<PosedVertex> poseModel(const Model &model, size_t animation, uint32_t milliseconds) {
    const ModelAnimation &anim = model.animations[animation];
    const uint32_t time = anim.length > 0 ? milliseconds % anim.length : 0;
    const auto after = std::upper_bound(anim.keys.begin(), anim.keys.end(), time);
    const size_t to = std::min(size_t(after - anim.keys.begin()), anim.keys.size() - 1);
    const size_t from = to > 0 ? to - 1 : 0;
    const uint32_t between = anim.keys[to] - anim.keys[from];
    const float share = between > 0 && time >= anim.keys[from] ? float(time - anim.keys[from]) / float(between) : 0.0f;

    std::vector<Vec3> own(model.vertices.size());
    for (size_t i = 0; i < own.size(); ++i)
        own[i] = model.vertices[i].at;
    std::vector<Placement> places(model.nodes.size());
    for (size_t n = 0; n < model.nodes.size(); ++n) {
        const ModelNode &node = model.nodes[n];
        const NodeTrack &track = anim.nodes[n];
        const Placement place = placement(blend(track.poses[from], track.poses[to], share));
        places[n] = node.parent < 0 ? place : within(places[size_t(node.parent)], place);
        const size_t stride = node.moved.size() * 3;
        for (size_t i = 0; i < node.moved.size(); ++i)
            for (size_t c = 0; c < 3; ++c) {
                const float a = float(track.moved[from * stride + i * 3 + c]);
                const float b = float(track.moved[to * stride + i * 3 + c]);
                own[node.moved[i]][c] = (a + (b - a) * share) * track.scale[c] + track.offset[c];
            }
    }
    std::vector<PosedVertex> out(own.size());
    for (size_t i = 0; i < own.size(); ++i) {
        const Placement &place = places[model.vertices[i].node];
        out[i] = {place.placed(own[i]), place.turned(model.vertices[i].normal)};
    }
    return out;
}

} // namespace reluva::lithtech
