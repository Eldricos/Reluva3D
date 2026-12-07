// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/render/facing_quads.h"

#include <cmath>

namespace reluva::idtech3 {

namespace {

using V = gfx::Vec3;

V at(const gfx::Vertex &v) {
    return {v.pos[0], v.pos[1], v.pos[2]};
}

void put(gfx::Vertex &v, const V &p) {
    for (size_t k = 0; k < 3; ++k)
        v.pos[k] = p[k];
}

V cross(const V &a, const V &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

void faceSprite(const gfx::Vertex *in, const FacingCamera &camera, gfx::Vertex *out) {
    V mid{};
    for (int i = 0; i < 4; ++i)
        for (size_t k = 0; k < 3; ++k)
            mid[k] += in[i].pos[k] / 4;
    const V d{in[0].pos[0] - mid[0], in[0].pos[1] - mid[1], in[0].pos[2] - mid[2]};
    const float radius = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) * 0.707f;
    const float corners[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}}; // left, up
    const float st[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) {
        gfx::Vertex v = in[0];
        V p{};
        for (size_t k = 0; k < 3; ++k)
            p[k] = mid[k] + (camera.left[k] * corners[i][0] + camera.up[k] * corners[i][1]) * radius;
        put(v, p);
        v.uv[0] = st[i][0];
        v.uv[1] = st[i][1];
        out[i] = v;
    }
}

void faceSprite2(const gfx::Vertex *in, const uint32_t *indices, const FacingCamera &camera, gfx::Vertex *out) {
    for (int i = 0; i < 4; ++i)
        out[i] = in[i];
    // The two shortest edges: the long axis runs between their middles.
    static const int kEdge[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
    int nums[2] = {0, 0};
    float lengths[2] = {1e30f, 1e30f};
    for (int j = 0; j < 6; ++j) {
        const V a = at(in[kEdge[j][0]]);
        const V b = at(in[kEdge[j][1]]);
        const float l = (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]);
        if (l < lengths[0]) {
            nums[1] = nums[0];
            lengths[1] = lengths[0];
            nums[0] = j;
            lengths[0] = l;
        } else if (l < lengths[1]) {
            nums[1] = j;
            lengths[1] = l;
        }
    }
    V mid[2];
    for (int j = 0; j < 2; ++j) {
        const V a = at(in[kEdge[nums[j]][0]]);
        const V b = at(in[kEdge[nums[j]][1]]);
        mid[j] = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2};
    }
    const V major{mid[1][0] - mid[0][0], mid[1][1] - mid[0][1], mid[1][2] - mid[0][2]};
    V minor = cross(major, camera.forward);
    const float ml = std::sqrt(minor[0] * minor[0] + minor[1] * minor[1] + minor[2] * minor[2]);
    if (ml > 1e-6f)
        for (float &c : minor)
            c /= ml;
    for (int j = 0; j < 2; ++j) {
        const int e0 = kEdge[nums[j]][0];
        const int e1 = kEdge[nums[j]][1];
        const float l = 0.5f * std::sqrt(lengths[j]);
        // Which way round the edge runs in the triangles says which way to
        // spread it.
        int k = 0;
        for (; k < 5; ++k)
            if (indices[k] == uint32_t(e0) && indices[k + 1] == uint32_t(e1))
                break;
        const float s = k == 5 ? 1.0f : -1.0f;
        put(out[e0], {mid[j][0] + minor[0] * l * s, mid[j][1] + minor[1] * l * s, mid[j][2] + minor[2] * l * s});
        put(out[e1], {mid[j][0] - minor[0] * l * s, mid[j][1] - minor[1] * l * s, mid[j][2] - minor[2] * l * s});
    }
}

} // namespace

void faceCamera(int kind, const gfx::Vertex *in, const uint32_t *indices, const FacingCamera &camera,
                gfx::Vertex *out) {
    if (kind == 1)
        faceSprite(in, camera, out);
    else
        faceSprite2(in, indices, camera, out);
}

void textQuads(const gfx::Vertex *in, const std::string &text, const gfx::Vec3 &facing,
               std::vector<gfx::Vertex> &vertices, std::vector<uint32_t> &indices) {
    // Across: the first normal crossed with down; the middle and height
    // from the first four corners.
    const V normal{in[0].normal[0], in[0].normal[1], in[0].normal[2]};
    V width = cross(normal, {0, 0, -1});
    V origin{};
    float bottom = 999999;
    float top = -999999;
    for (int i = 0; i < 4; ++i) {
        for (size_t k = 0; k < 3; ++k)
            origin[k] += in[i].pos[k] * 0.25f;
        bottom = std::min(bottom, in[i].pos[2]);
        top = std::max(top, in[i].pos[2]);
    }
    // Each letter as high as half the quad, three quarters of that wide
    // either side of its middle, starting from the far end.
    const V height{0, 0, (top - bottom) * 0.5f};
    for (float &c : width)
        c *= height[2] * -0.75f;
    const float len = float(text.size());
    for (size_t k = 0; k < 3; ++k)
        origin[k] += (len - 1) * width[k];
    for (const char c : text) {
        const auto ch = uint8_t(c);
        if (ch != ' ') {
            const float s1 = float(ch & 15) * 0.0625f;
            const float t1 = float(ch >> 4) * 0.0625f;
            const float s2 = s1 + 0.0625f;
            const float t2 = t1 + 0.0625f;
            const float corners[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}}; // width, height
            const float st[4][2] = {{s1, t1}, {s2, t1}, {s2, t2}, {s1, t2}};
            const auto base = uint32_t(vertices.size());
            for (int i = 0; i < 4; ++i) {
                gfx::Vertex v{};
                for (size_t k = 0; k < 3; ++k) {
                    v.pos[k] = origin[k] + width[k] * corners[i][0] + height[k] * corners[i][1];
                    v.normal[k] = facing[k];
                }
                v.uv[0] = v.uv2[0] = st[i][0];
                v.uv[1] = v.uv2[1] = st[i][1];
                v.color[0] = v.color[1] = v.color[2] = v.color[3] = 255;
                vertices.push_back(v);
            }
            for (const uint32_t i : {0u, 1u, 3u, 3u, 1u, 2u})
                indices.push_back(base + i);
        }
        for (size_t k = 0; k < 3; ++k)
            origin[k] -= 2 * width[k];
    }
}

const DeformTexts &ravenDeformTexts() {
    static const DeformTexts kTexts = [] {
        DeformTexts t;
        t.fill("Raven Software");
        return t;
    }();
    return kTexts;
}

} // namespace reluva::idtech3
