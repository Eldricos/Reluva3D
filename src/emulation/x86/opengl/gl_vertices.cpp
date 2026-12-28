// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Vertices: transformed, lit, and given their texture coordinates, by the
// equations of the OpenGL 1.1 specification's chapter 2.

#include "common/maths.h"
#include "emulation/x86/opengl/context.h"
#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/gl_words.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::x86::gl {

namespace {

float dot3(const Vector &a, const Vector &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
float dot4(const Vector &a, const Vector &b) {
    return dot3(a, b) + a[3] * b[3];
}
Vector unit(const Vector &v) {
    const float length = std::sqrt(dot3(v, v));
    return length > 0 ? Vector{v[0] / length, v[1] / length, v[2] / length, 0} : Vector{};
}
Color clamped(const Color &c) {
    const auto one = [](float v) { return std::clamp(v, 0.0f, 1.0f); };
    return {one(c.r), one(c.g), one(c.b), one(c.a)};
}
void add(Color &to, const Color &a, const Color &b, float times) {
    to.r += a.r * b.r * times;
    to.g += a.g * b.g * times;
    to.b += a.b * b.b * times;
}

} // namespace

Vector Context::transformNormal(const Vector &normal) const {
    if (_normalsStale) {
        _normalMatrix = modelview().inverse();
        const std::array<float, 16> &m = _normalMatrix.m;
        const float length = std::sqrt(m[2] * m[2] + m[6] * m[6] + m[10] * m[10]);
        _normalScale = length > 0 ? 1 / length : 1;
        _normalsStale = false;
    }
    Vector n = _normalMatrix.row({normal[0], normal[1], normal[2], 0});
    n[3] = 0;
    if (on(Cap::kNormalize))
        return unit(n);
    if (on(Cap::kRescaleNormal))
        for (float &v : n)
            v *= _normalScale;
    return n;
}

void Context::light(const Vector &eye, const Vector &normal, int face, Color &color, Color &secondary) const {
    const Attributes::Lighting &l = state.lighting;
    const Material &m = l.materials[size_t(face)];
    Color sum = m.emission;
    Color shine{};
    add(sum, m.ambient, l.ambient, 1);
    const Vector position{eye[0] / eye[3], eye[1] / eye[3], eye[2] / eye[3], 1};
    for (int i = 0; i < kLights; ++i) {
        if (!state.enabled[size_t(Cap::kLight0) + size_t(i)])
            continue;
        const Light &s = l.lights[size_t(i)];
        Vector to = s.position;
        float strength = 1;
        if (s.position[3] != 0) {
            for (size_t k = 0; k < 3; ++k)
                to[k] = s.position[k] / s.position[3] - position[k];
            const float distance = std::sqrt(dot3(to, to));
            const float weaker = s.constant + s.linear * distance + s.quadratic * distance * distance;
            strength = weaker != 0 ? 1 / weaker : 1;
        }
        to = unit(to);
        if (s.cutoff != 180) {
            const float along = -dot3(to, unit(s.direction));
            if (along < maths::cos(s.cutoff * std::numbers::pi_v<float> / 180))
                continue;
            strength *= maths::pow(std::max(along, 0.0f), s.exponent);
        }
        add(sum, m.ambient, s.ambient, strength);
        const float facing = dot3(normal, to);
        if (facing <= 0)
            continue;
        add(sum, m.diffuse, s.diffuse, strength * facing);
        const Vector viewer = l.localViewer ? unit({-position[0], -position[1], -position[2], 0}) : Vector{0, 0, 1, 0};
        const Vector half = unit({to[0] + viewer[0], to[1] + viewer[1], to[2] + viewer[2], 0});
        const float glint = std::max(dot3(normal, half), 0.0f);
        const float amount = m.shininess == 0 ? 1 : maths::pow(glint, m.shininess);
        add(l.separateSpecular ? shine : sum, m.specular, s.specular, strength * amount);
    }
    sum.a = m.diffuse.a;
    color = clamped(sum);
    secondary = clamped(shine);
}

Vertex Context::makeVertex(const Vector &object) const {
    Vertex v;
    const Vector eye = modelview() * object;
    v.clip = projection() * eye;
    v.eyeZ = eye[3] != 0 ? eye[2] / eye[3] : eye[2];
    v.edge = state.current.edge;
    bool generates = false;
    bool sphere = false;
    for (int u = 0; u < kUnits; ++u)
        for (int c = 0; c < 4; ++c)
            if (onUnit(u, 2 + c)) {
                generates = true;
                sphere = sphere || state.texture.units[size_t(u)].generate[size_t(c)].mode == kSphereMap;
            }
    const bool lit = on(Cap::kLighting);
    Vector normal{};
    if (lit || sphere)
        normal = transformNormal(state.current.normal);
    if (lit) {
        light(eye, normal, 0, v.color, v.secondary);
        if (state.lighting.twoSided)
            light(eye, {-normal[0], -normal[1], -normal[2], 0}, 1, v.backColor, v.backSecondary);
        else
            v.backColor = v.color, v.backSecondary = v.secondary;
    } else {
        v.color = v.backColor = clamped(state.current.color);
    }
    Vector reflected{};
    float spread = 1;
    if (sphere) {
        const Vector view = unit({eye[0], eye[1], eye[2], 0});
        const float along = 2 * dot3(normal, view);
        for (size_t i = 0; i < 3; ++i)
            reflected[i] = view[i] - normal[i] * along;
        spread = 2 * std::sqrt(reflected[0] * reflected[0] + reflected[1] * reflected[1] +
                               (reflected[2] + 1) * (reflected[2] + 1));
    }
    for (int u = 0; u < kUnits; ++u) {
        Vector t = state.current.tex[size_t(u)];
        if (generates)
            for (int c = 0; c < 4; ++c) {
                if (!onUnit(u, 2 + c))
                    continue;
                const TexGen &g = state.texture.units[size_t(u)].generate[size_t(c)];
                if (g.mode == kObjectLinear)
                    t[size_t(c)] = dot4(g.object, object);
                else if (g.mode == kEyeLinear)
                    t[size_t(c)] = dot4(g.eye, eye);
                else
                    t[size_t(c)] = spread != 0 ? reflected[size_t(c)] / spread + 0.5f : 0.5f;
            }
        v.tex[size_t(u)] = _textureMatrix[size_t(u)].back() * t;
    }
    const Attributes::Point &p = state.point;
    v.pointSize = p.size;
    if (p.attenuation != std::array<float, 3>{1, 0, 0}) { // GL_EXT_point_parameters
        const float d = std::sqrt(dot3(eye, eye));
        const float by = p.attenuation[0] + p.attenuation[1] * d + p.attenuation[2] * d * d;
        v.pointSize = by > 0 ? std::clamp(p.size / std::sqrt(by), p.least, p.most) : p.most;
    }
    return v;
}

void Context::setColor(const Color &color) {
    state.current.color = color;
    if (!on(Cap::kColorMaterial))
        return;
    const uint32_t mode = state.lighting.colorMode;
    for (size_t face = 0; face < 2; ++face) {
        if (state.lighting.colorFace == (face ? kFront : kBack))
            continue;
        Material &m = state.lighting.materials[face];
        if (mode == kAmbient || mode == kAmbientAndDiffuse)
            m.ambient = color;
        if (mode == kDiffuse || mode == kAmbientAndDiffuse)
            m.diffuse = color;
        if (mode == kSpecular)
            m.specular = color;
        if (mode == kEmission)
            m.emission = color;
    }
}

void Context::setMaterial(uint32_t face, uint32_t name, std::span<const uint32_t> values) {
    if (face != kFront && face != kBack && face != kFrontAndBack)
        return error(kInvalidEnum);
    const auto f = [&](size_t i) { return i < values.size() ? asFloat(values[i]) : 0.0f; };
    const Color color{f(0), f(1), f(2), f(3)};
    // What follows the current colour isn't set.
    const auto follows = [&](size_t side, uint32_t what) {
        const Attributes::Lighting &l = state.lighting;
        return on(Cap::kColorMaterial) && l.colorFace != (side ? kFront : kBack) &&
               (l.colorMode == what || (l.colorMode == kAmbientAndDiffuse && (what == kAmbient || what == kDiffuse)));
    };
    for (size_t side = 0; side < 2; ++side) {
        if (face == (side ? kFront : kBack))
            continue;
        Material &m = state.lighting.materials[side];
        switch (name) {
        case kAmbient:
        case kDiffuse:
        case kAmbientAndDiffuse:
            if (name != kDiffuse && !follows(side, kAmbient))
                m.ambient = color;
            if (name != kAmbient && !follows(side, kDiffuse))
                m.diffuse = color;
            break;
        case kSpecular:
            if (!follows(side, kSpecular))
                m.specular = color;
            break;
        case kEmission:
            if (!follows(side, kEmission))
                m.emission = color;
            break;
        case kShininess:
            if (f(0) < 0 || f(0) > 128)
                return error(kInvalidValue);
            m.shininess = f(0);
            break;
        case kColorIndexes:
            m.indexes = {f(0), f(1), f(2)};
            break;
        default:
            return error(kInvalidEnum);
        }
    }
}

void Context::setLight(int light, uint32_t name, std::span<const uint32_t> values) {
    Light &l = state.lighting.lights[size_t(light)];
    const auto f = [&](size_t i) { return i < values.size() ? asFloat(values[i]) : 0.0f; };
    const Color color{f(0), f(1), f(2), f(3)};
    switch (name) {
    case kAmbient:
        l.ambient = color;
        break;
    case kDiffuse:
        l.diffuse = color;
        break;
    case kSpecular:
        l.specular = color;
        break;
    case kPosition:
        l.position = modelview() * Vector{f(0), f(1), f(2), f(3)};
        break;
    case kSpotDirection:
        l.direction = modelview() * Vector{f(0), f(1), f(2), 0};
        break;
    case kSpotExponent:
        if (f(0) < 0 || f(0) > 128)
            return error(kInvalidValue);
        l.exponent = f(0);
        break;
    case kSpotCutoff:
        if ((f(0) < 0 || f(0) > 90) && f(0) != 180)
            return error(kInvalidValue);
        l.cutoff = f(0);
        break;
    case kConstantAttenuation:
    case kLinearAttenuation:
    case kQuadraticAttenuation:
        if (f(0) < 0)
            return error(kInvalidValue);
        (name == kConstantAttenuation ? l.constant : name == kLinearAttenuation ? l.linear : l.quadratic) = f(0);
        break;
    default:
        return error(kInvalidEnum);
    }
}

// Vertex arrays.

void Context::fetch(uint32_t index, Attributes::Current &into, Vector &position) const {
    const auto read = [&](const Array &a, bool fraction, Vector &out) {
        const uint32_t bytes = typeSize(a.type);
        const uint32_t stride = a.stride ? uint32_t(a.stride) : bytes * uint32_t(a.size);
        const uint32_t at = a.pointer + index * stride;
        for (uint32_t i = 0; i < uint32_t(a.size); ++i)
            out[i] = float(fraction ? readFraction(_s.cpu, a.type, at + i * bytes)
                                    : readNumber(_s.cpu, a.type, at + i * bytes));
    };
    if (client.edge.enabled)
        into.edge = _s.cpu.read8(client.edge.pointer + index * uint32_t(std::max(client.edge.stride, 1))) != 0;
    for (size_t u = 0; u < size_t(kUnits); ++u)
        if (client.tex[u].enabled) {
            into.tex[u] = {0, 0, 0, 1};
            read(client.tex[u], false, into.tex[u]);
        }
    if (client.color.enabled) {
        Vector c{0, 0, 0, 1};
        read(client.color, true, c);
        into.color = {c[0], c[1], c[2], c[3]};
    }
    if (client.normal.enabled)
        read(client.normal, true, into.normal);
    position = {0, 0, 0, 1};
    if (client.vertex.enabled)
        read(client.vertex, false, position);
}

void Context::arrayElement(uint32_t index) {
    Attributes::Current now = state.current;
    Vector position;
    fetch(index, now, position);
    const auto words = [](const Vector &v) {
        return std::array<uint32_t, 4>{wordOf(v[0]), wordOf(v[1]), wordOf(v[2]), wordOf(v[3])};
    };
    if (client.edge.enabled)
        issue(Op::kEdgeFlag, {uint32_t(now.edge)});
    for (size_t u = 0; u < size_t(kUnits); ++u)
        if (client.tex[u].enabled) {
            const auto t = words(now.tex[u]);
            issue(Op::kTexCoord, {uint32_t(u), t[0], t[1], t[2], t[3]});
        }
    if (client.color.enabled)
        issue(Op::kColor, words({now.color.r, now.color.g, now.color.b, now.color.a}));
    if (client.normal.enabled)
        issue(Op::kNormal, words(now.normal));
    if (client.vertex.enabled)
        issue(Op::kVertex, words(position));
}

void Context::drawArrays(uint32_t mode, const std::vector<uint32_t> &order) {
    if (mode > kPolygon)
        return error(kInvalidEnum);
    if (refusedInside() || !client.vertex.enabled || order.empty())
        return;
    if (_list) { // kept as the program would have said it a vertex at a time
        issue(Op::kBegin, {mode});
        for (const uint32_t i : order)
            arrayElement(i);
        issue(Op::kEnd, {});
        return;
    }
    // Each vertex is transformed once, however often it's used.
    const auto [least, most] = std::minmax_element(order.begin(), order.end());
    const uint32_t first = *least;
    const size_t reach = size_t(*most - first) + 1;
    constexpr uint32_t kNone = 0xffffffff;
    std::vector<uint32_t> placed(reach <= 4 * order.size() + 1024 ? reach : 0, kNone);
    std::vector<Vertex> vertices;
    std::vector<uint32_t> compact;
    vertices.reserve(order.size());
    compact.reserve(order.size());
    const Attributes::Current before = state.current;
    for (const uint32_t i : order) {
        uint32_t *known = placed.empty() ? nullptr : &placed[i - first];
        if (known && *known != kNone) {
            compact.push_back(*known);
            continue;
        }
        Vector position;
        fetch(i, state.current, position);
        if (client.color.enabled)
            setColor(state.current.color);
        if (known)
            *known = uint32_t(vertices.size());
        compact.push_back(uint32_t(vertices.size()));
        vertices.push_back(makeVertex(position));
    }
    state.current = before;
    assemble(mode, vertices, compact);
}

void Context::rasterPosition(const Vector &object) {
    const Vertex v = makeVertex(object);
    Attributes::Current &now = state.current;
    const float w = v.clip[3];
    now.rasterValid = w > 0;
    for (size_t i = 0; i < 3; ++i)
        now.rasterValid = now.rasterValid && v.clip[i] >= -w && v.clip[i] <= w;
    const Vector eye = modelview() * object;
    for (int i = 0; i < kClipPlanes; ++i)
        if (state.enabled[size_t(Cap::kClipPlane0) + size_t(i)] && dot4(state.transform.planes[size_t(i)], eye) < 0)
            now.rasterValid = false;
    if (!now.rasterValid)
        return;
    const Attributes::Viewport &p = state.viewport;
    now.raster = {float(p.x) + (v.clip[0] / w + 1) * float(p.width) / 2,
                  float(p.y) + (v.clip[1] / w + 1) * float(p.height) / 2,
                  p.near + (v.clip[2] / w + 1) / 2 * (p.far - p.near), w};
    now.rasterDistance = std::fabs(v.eyeZ);
    now.rasterColor = v.color;
    now.rasterIndex = now.index;
    now.rasterTex = v.tex;
    if (_renderMode == kSelect)
        hit(now.raster[2]);
}

} // namespace reluva::x86::gl
