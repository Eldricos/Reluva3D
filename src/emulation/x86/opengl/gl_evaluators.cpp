// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Evaluators: Bézier curves and surfaces, by the OpenGL 1.1
// specification's section 5.1.

#include "emulation/x86/opengl/context.h"
#include "emulation/x86/opengl/gl_words.h"

#include <cmath>

namespace reluva::x86::gl {

namespace {

constexpr int kMaps = 9; // from GL_MAP1_COLOR_4 (and GL_MAP2_COLOR_4) on
constexpr int kComponents[kMaps] = {4, 1, 3, 1, 2, 3, 4, 3, 4};

// The Bernstein polynomials of an order at t, and their slopes.
void weights(int order, float t, std::vector<float> &value, std::vector<float> &slope) {
    const auto n = size_t(order);
    value.assign(n, 0);
    slope.assign(n, 0);
    value[0] = 1;
    for (size_t degree = 1; degree < n; ++degree) {
        if (degree == n - 1) // each slope is a difference of two of the degree before
            for (size_t i = 0; i < n; ++i)
                slope[i] = float(degree) * ((i ? value[i - 1] : 0) - (i < n - 1 ? value[i] : 0));
        for (size_t i = degree + 1; i-- > 0;)
            value[i] = value[i] * (1 - t) + (i ? value[i - 1] * t : 0);
    }
}

} // namespace

int mapComponents(uint32_t target) {
    if (target - kMap1Color4 < uint32_t(kMaps))
        return kComponents[target - kMap1Color4];
    if (target - kMap2Color4 < uint32_t(kMaps))
        return kComponents[target - kMap2Color4];
    return 0;
}

// target, u1, u2, order in u, v1, v2, order in v, the points: v's run together
void Context::setMap(std::span<const uint32_t> w) {
    EvaluatorMap m;
    m.components = mapComponents(w[0]);
    m.u1 = asFloat(w[1]), m.u2 = asFloat(w[2]), m.orderU = int(w[3]);
    m.v1 = asFloat(w[4]), m.v2 = asFloat(w[5]), m.orderV = int(w[6]);
    for (const uint32_t v : w.subspan(7))
        m.points.push_back(asFloat(v));
    maps[w[0]] = std::move(m);
}

std::optional<Vector> Context::evaluate(uint32_t target, float u, float v, Vector *alongU, Vector *alongV) const {
    Vector out{0, 0, 0, 1};
    const auto found = maps.find(target);
    if (found == maps.end()) { // as it's set to begin with
        const int kind = int(target - (target >= kMap2Color4 ? kMap2Color4 : kMap1Color4));
        if (kind == 0 || kind == 1)
            return Vector{1, 1, 1, 1};
        return kind == 2 ? Vector{0, 0, 1, 0} : out;
    }
    const EvaluatorMap &m = found->second;
    std::vector<float> bu;
    std::vector<float> du;
    std::vector<float> bv;
    std::vector<float> dv;
    weights(m.orderU, (u - m.u1) / (m.u2 - m.u1), bu, du);
    weights(m.orderV, (v - m.v1) / (m.v2 - m.v1), bv, dv);
    Vector slopeU{};
    Vector slopeV{};
    for (size_t c = 0; c < size_t(m.components); ++c)
        out[c] = 0;
    for (size_t i = 0; i < bu.size(); ++i)
        for (size_t j = 0; j < bv.size(); ++j)
            for (size_t c = 0; c < size_t(m.components); ++c) {
                const float p = m.points[(i * bv.size() + j) * size_t(m.components) + c];
                out[c] += bu[i] * bv[j] * p;
                slopeU[c] += du[i] * bv[j] * p;
                slopeV[c] += bu[i] * dv[j] * p;
            }
    if (alongU)
        *alongU = slopeU;
    if (alongV)
        *alongV = slopeV;
    return out;
}

// What the maps enabled make of a point of the domain: a vertex, with its
// attributes. The current ones are as they were after it.
void Context::evalCoord(float u, std::optional<float> second) {
    const bool two = second.has_value();
    const float v = second.value_or(0);
    const uint32_t first = two ? kMap2Color4 : kMap1Color4;
    const auto wanted = [&](uint32_t map) {
        return state.enabled[size_t(two ? Cap::kMap2 : Cap::kMap1) + (map - kMap1Color4)];
    };
    const auto value = [&](uint32_t map, Vector *du = nullptr, Vector *dv = nullptr) {
        return *evaluate(first + (map - kMap1Color4), u, v, du, dv);
    };
    const Attributes::Current before = state.current;
    if (wanted(kMap1Color4)) {
        const Vector c = value(kMap1Color4);
        setColor({c[0], c[1], c[2], c[3]});
    }
    if (wanted(gl::kMap1Index))
        state.current.index = value(gl::kMap1Index)[0];
    for (const uint32_t map : {kMap1TextureCoord4, kMap1TextureCoord3, kMap1TextureCoord2, kMap1TextureCoord1})
        if (wanted(map)) {
            state.current.tex[0] = value(map);
            break;
        }
    const bool homogeneous = wanted(kMap1Vertex4);
    if (homogeneous || wanted(kMap1Vertex3)) {
        Vector du;
        Vector dv;
        const Vector p = value(homogeneous ? kMap1Vertex4 : kMap1Vertex3, &du, &dv);
        if (two && on(Cap::kAutoNormal)) {
            if (homogeneous)
                for (size_t i = 0; i < 3; ++i) {
                    du[i] = du[i] * p[3] - p[i] * du[3];
                    dv[i] = dv[i] * p[3] - p[i] * dv[3];
                }
            Vector n{du[1] * dv[2] - du[2] * dv[1], du[2] * dv[0] - du[0] * dv[2], du[0] * dv[1] - du[1] * dv[0], 0};
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (float &c : n)
                c = length > 0 ? c / length : c;
            state.current.normal = n;
        } else if (wanted(kMap1Normal)) {
            state.current.normal = value(kMap1Normal);
        }
        if (_inside)
            _vertices.push_back(makeVertex(p));
    }
    state.current = before;
}

// mode, from and to in u; and in v for a surface's
void Context::evalMesh(std::span<const uint32_t> w) {
    const uint32_t mode = w[0];
    if (mode < kPoint || mode > (w.size() > 3 ? kFill : kLine))
        return error(kInvalidEnum);
    const auto at = [&](int i, int j) {
        const std::array<uint32_t, 2> p{uint32_t(i), uint32_t(j)};
        run(Op::kEvalPoint2, p);
    };
    const auto shape = [&](uint32_t primitive, const auto &points) {
        run(Op::kBegin, std::array<uint32_t, 1>{primitive});
        points();
        run(Op::kEnd, {});
    };
    const int i1 = int(w[1]);
    const int i2 = int(w[2]);
    if (w.size() == 3) {
        shape(mode == kPoint ? kPoints : kLineStrip, [&] {
            for (int i = i1; i <= i2; ++i)
                run(Op::kEvalPoint1, std::array<uint32_t, 1>{uint32_t(i)});
        });
        return;
    }
    const int j1 = int(w[3]);
    const int j2 = int(w[4]);
    if (mode == kFill) {
        for (int j = j1; j < j2; ++j)
            shape(kQuadStrip, [&] {
                for (int i = i1; i <= i2; ++i)
                    at(i, j), at(i, j + 1);
            });
        return;
    }
    const uint32_t rows = mode == kPoint ? kPoints : kLineStrip;
    for (int j = j1; j <= j2; ++j)
        shape(rows, [&] {
            for (int i = i1; i <= i2; ++i)
                at(i, j);
        });
    if (mode == kPoint)
        return;
    for (int i = i1; i <= i2; ++i)
        shape(rows, [&] {
            for (int j = j1; j <= j2; ++j)
                at(i, j);
        });
}

} // namespace reluva::x86::gl
