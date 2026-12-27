// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/gfx3d.h"

#include "common/maths.h"
#include "graphics/bc_decode.h"
#include "graphics/spirv.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <string>

namespace reluva::gfx {

namespace {

Vec3 normalize(const Vec3 &v) {
    const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return len > 0 ? Vec3{v[0] / len, v[1] / len, v[2] / len} : v;
}
Vec3 cross(const Vec3 &a, const Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
float dot(const Vec3 &a, const Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
Vec3 add(const Vec3 &a, const Vec3 &b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
Vec3 sub(const Vec3 &a, const Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Vec3 scale(const Vec3 &a, float s) {
    return {a[0] * s, a[1] * s, a[2] * s};
}
Vec3 of(const float *v) {
    return {v[0], v[1], v[2]};
}

// Whether a shader's resources are what a program's description says:
// `samplers` at bindings 0 on of `samplerSet`, and uniform blocks at
// `uniformSet` no bigger than `blocks` say (by binding; 0: none there).
Error checkResources(const char *stage, const spirv::Module &m, const std::vector<TextureType> &samplers,
                     uint32_t samplerSet, uint32_t uniformSet, const std::vector<uint32_t> &blocks) {
    const std::string in = std::string(" in the ") + stage + " shader";
    std::vector<int> seen(samplers.size(), 0);
    std::vector<int> blocksSeen(blocks.size(), 0);
    for (const spirv::Resource &r : m.resources) {
        const std::string at = " at set " + std::to_string(r.set) + ", binding " + std::to_string(r.binding) + in;
        const bool sampler = r.kind == spirv::ResourceKind::kSampler2D || r.kind == spirv::ResourceKind::kSamplerCube ||
                             r.kind == spirv::ResourceKind::kSampler3D;
        if (r.array)
            return Error::fail("An array" + at);
        if (sampler && r.set == samplerSet && r.binding < samplers.size() && r.plain) {
            const TextureType t = r.kind == spirv::ResourceKind::kSamplerCube ? TextureType::kCube
                                  : r.kind == spirv::ResourceKind::kSampler3D ? TextureType::kVolume
                                                                              : TextureType::k2D;
            if (t != samplers[r.binding])
                return Error::fail("A sampler of another type" + at);
            ++seen[r.binding];
            continue;
        }
        if (r.kind == spirv::ResourceKind::kUniformBlock && r.set == uniformSet && r.binding < blocks.size() &&
            blocks[r.binding] > 0) {
            if (r.bytes > blocks[r.binding])
                return Error::fail("A uniform block of " + std::to_string(r.bytes) + " bytes" + at + ", not " +
                                   std::to_string(blocks[r.binding]) + " or fewer");
            ++blocksSeen[r.binding];
            continue;
        }
        return Error::fail(std::string(sampler                                        ? "A sampler"
                                       : r.kind == spirv::ResourceKind::kUniformBlock ? "A uniform block"
                                                                                      : "A resource") +
                           " not in the description" + at);
    }
    for (size_t i = 0; i < seen.size(); ++i)
        if (seen[i] != 1)
            return Error::fail(std::to_string(samplers.size()) + " samplers described, binding " + std::to_string(i) +
                               " declared " + std::to_string(seen[i]) + " times" + in);
    for (int n : blocksSeen)
        if (n > 1)
            return Error::fail("A uniform block declared twice" + in);
    return Error::success();
}

} // namespace

std::vector<Tangent> computeTangents(const std::vector<Vertex> &vertices, const std::vector<uint32_t> &indices) {
    // Each triangle's edges are its texture coordinates' changes along the
    // tangent T and binormal B: e1 = du1 T + dv1 B, e2 = du2 T + dv2 B.
    // That pair of equations solved for T and B (the published derivation
    // in Lengyel's Mathematics for 3D Game Programming and Computer
    // Graphics, tangent space) is summed into each of its vertices.
    std::vector<Vec3> ts(vertices.size(), Vec3{});
    std::vector<Vec3> bs(vertices.size(), Vec3{});
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t a = indices[i];
        const uint32_t b = indices[i + 1];
        const uint32_t c = indices[i + 2];
        if (a >= vertices.size() || b >= vertices.size() || c >= vertices.size())
            continue;
        const Vertex &va = vertices[a];
        const Vertex &vb = vertices[b];
        const Vertex &vc = vertices[c];
        const Vec3 e1 = sub(of(vb.pos), of(va.pos));
        const Vec3 e2 = sub(of(vc.pos), of(va.pos));
        const float du1 = vb.uv[0] - va.uv[0];
        const float dv1 = vb.uv[1] - va.uv[1];
        const float du2 = vc.uv[0] - va.uv[0];
        const float dv2 = vc.uv[1] - va.uv[1];
        const float det = du1 * dv2 - du2 * dv1;
        if (det == 0 || !std::isfinite(det))
            continue; // no area in texture space: no direction to give
        const float r = 1 / det;
        const Vec3 t = scale(sub(scale(e1, dv2), scale(e2, dv1)), r);
        const Vec3 bn = scale(sub(scale(e2, du1), scale(e1, du2)), r);
        for (uint32_t v : {a, b, c}) {
            ts[v] = add(ts[v], t);
            bs[v] = add(bs[v], bn);
        }
    }
    std::vector<Tangent> out(vertices.size());
    for (size_t v = 0; v < vertices.size(); ++v) {
        Vec3 n = normalize(of(vertices[v].normal));
        if (dot(n, n) == 0)
            n = {0, 0, 1};
        // Made perpendicular to the normal (Gram-Schmidt), then the
        // binormal the normal across the tangent, the way round the
        // texture's v runs.
        Vec3 t = normalize(sub(ts[v], scale(n, dot(n, ts[v]))));
        if (dot(t, t) < 0.5f)
            t = normalize(cross(std::fabs(n[0]) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}, n));
        t = normalize(sub(t, scale(n, dot(n, t))));
        Vec3 b = cross(n, t);
        if (dot(b, bs[v]) < 0)
            b = scale(b, -1);
        for (size_t k = 0; k < 3; ++k) {
            out[v].tangent[k] = t[k];
            out[v].binormal[k] = b[k];
        }
    }
    return out;
}

Error Renderer3D::createMesh(const std::vector<Vertex> &vertices, const std::vector<uint32_t> &indices,
                             const std::vector<Tangent> &tangents, MeshId &out) {
    out = 0;
    if (tangents.size() != vertices.size())
        return Error::fail("A mesh of " + std::to_string(vertices.size()) + " vertices given " +
                           std::to_string(tangents.size()) + " tangents");
    return createMesh(vertices, indices, out);
}

Error Renderer3D::setMeshVertices(MeshId id, const std::vector<Vertex> &vertices,
                                  const std::vector<Tangent> &tangents) {
    if (tangents.size() != vertices.size())
        return Error::fail("Vertices given " + std::to_string(tangents.size()) + " tangents, not " +
                           std::to_string(vertices.size()));
    return setMeshVertices(id, vertices);
}

Error checkProgram(const ProgramDesc &desc) {
    if (!desc.vertex.spirv || !desc.vertex.msl || !desc.fragment.spirv || !desc.fragment.msl)
        return Error::fail("A program's shader missing");
    if (desc.samplers.size() > size_t(kMaxTextures))
        return Error::fail("A program of " + std::to_string(desc.samplers.size()) + " samplers, not " +
                           std::to_string(kMaxTextures) + " or fewer");
    if (desc.vertexUniformBytes > kMaxProgramUniformBytes || desc.fragmentUniformBytes > kMaxProgramUniformBytes)
        return Error::fail("A program's uniforms over " + std::to_string(kMaxProgramUniformBytes) + " bytes");
    spirv::Module vertex;
    spirv::Module fragment;
    if (Error err = spirv::read(desc.vertex.spirv, desc.vertex.spirvSize, vertex))
        return Error::fail("The vertex shader: " + err.message);
    if (Error err = spirv::read(desc.fragment.spirv, desc.fragment.spirvSize, fragment))
        return Error::fail("The fragment shader: " + err.message);
    if (vertex.stage != spirv::Stage::kVertex || vertex.entryPoints != 1)
        return Error::fail("The vertex shader isn't one vertex shader");
    if (fragment.stage != spirv::Stage::kFragment || fragment.entryPoints != 1)
        return Error::fail("The fragment shader isn't one fragment shader");
    // Sets as SDL's GPU API has them: a vertex shader's samplers 0 and
    // uniforms 1, a fragment shader's 2 and 3.
    if (Error err = checkResources("vertex", vertex, {}, 0, 1, {sizeof(ProgramView), desc.vertexUniformBytes}))
        return err;
    if (Error err = checkResources("fragment", fragment, desc.samplers, 2, 3, {desc.fragmentUniformBytes}))
        return err;
    for (uint32_t location : vertex.inputs)
        if (location > (desc.tangents ? 6u : 4u))
            return Error::fail("A vertex input at location " + std::to_string(location) +
                               (desc.tangents ? "" : ", without tangents"));
    return Error::success();
}

Mat4 identity() {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

Mat4 multiply(const Mat4 &a, const Mat4 &b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k)
                s += a[size_t(k * 4 + row)] * b[size_t(col * 4 + k)];
            r[size_t(col * 4 + row)] = s;
        }
    return r;
}

Mat4 perspective(float fovY, float aspect, float zNear, float zFar) {
    // Camera looks down -Z; z_clip/w_clip runs 0 at zNear to 1 at zFar.
    const float f = 1.0f / maths::tan(fovY / 2);
    Mat4 m{};
    m[0] = f / aspect;
    m[5] = f;
    m[10] = zFar / (zNear - zFar);
    m[11] = -1;
    m[14] = zNear * zFar / (zNear - zFar);
    return m;
}

Mat4 lookAlong(const Vec3 &eye, const Vec3 &forward, const Vec3 &up) {
    const Vec3 f = normalize(forward);
    const Vec3 s = normalize(cross(f, up));
    const Vec3 u = cross(s, f);
    Mat4 m = identity();
    for (int i = 0; i < 3; ++i) {
        m[size_t(i * 4 + 0)] = s[size_t(i)];
        m[size_t(i * 4 + 1)] = u[size_t(i)];
        m[size_t(i * 4 + 2)] = -f[size_t(i)];
    }
    m[12] = -dot(s, eye);
    m[13] = -dot(u, eye);
    m[14] = dot(f, eye);
    return m;
}

Vec3 transformPoint(const Mat4 &m, const Vec3 &p) {
    float out[4];
    for (int row = 0; row < 4; ++row)
        out[row] = m[size_t(row)] * p[0] + m[size_t(4 + row)] * p[1] + m[size_t(8 + row)] * p[2] + m[size_t(12 + row)];
    const float w = out[3] != 0 ? out[3] : 1;
    return {out[0] / w, out[1] / w, out[2] / w};
}

std::array<float, 4> combine(const TextureStage &stage, const std::array<float, 4> &current,
                             const std::array<float, 4> &texel) {
    // Must match combine() in the backend's fragment shader.
    auto one = [](StageOp op, float c, float t, float ca, float ta) {
        switch (op) {
        case StageOp::kCurrent:
            return c;
        case StageOp::kTexture:
            return t;
        case StageOp::kModulate:
            return c * t;
        case StageOp::kModulate2x:
            return c * t * 2;
        case StageOp::kModulate4x:
            return c * t * 4;
        case StageOp::kAdd:
            return c + t;
        case StageOp::kAddSigned:
            return c + t - 0.5f;
        case StageOp::kBlendTextureAlpha:
            return t * ta + c * (1 - ta);
        case StageOp::kBlendCurrentAlpha:
            return t * ca + c * (1 - ca);
        }
        return c;
    };
    std::array<float, 4> out{};
    for (size_t i = 0; i < 4; ++i)
        out[i] =
            std::clamp(one(i < 3 ? stage.color : stage.alpha, current[i], texel[i], current[3], texel[3]), 0.0f, 1.0f);
    return out;
}

size_t textureBytes(TextureFormat format, int w, int h, int d) {
    const size_t texels = size_t(std::max(w, 0)) * size_t(std::max(h, 0)) * size_t(std::max(d, 0));
    switch (format) {
    case TextureFormat::kBc1:
    case TextureFormat::kBc2:
    case TextureFormat::kBc3:
        return size_t(std::max(1, (w + 3) / 4)) * size_t(std::max(1, (h + 3) / 4)) * size_t(std::max(d, 0)) *
               (format == TextureFormat::kBc1 ? 8 : 16);
    case TextureFormat::kR32Float:
        return texels * 4;
    case TextureFormat::kRgba16Float:
        return texels * 8;
    case TextureFormat::kRgba8:
        break;
    }
    return texels * 4;
}

Error checkTexture(const TextureDesc &desc, const std::vector<const uint8_t *> &levels) {
    // As the DDS reader's largest (docs/common/graphics/dds.md).
    constexpr int kLargest = 16384;
    const bool volume = desc.type == TextureType::kVolume;
    if (desc.width < 1 || desc.height < 1 || desc.width > kLargest || desc.height > kLargest)
        return Error::fail("A texture of " + std::to_string(desc.width) + " x " + std::to_string(desc.height));
    if (volume ? desc.depth < 1 || desc.depth > kLargest : desc.depth != 1)
        return Error::fail("A texture of depth " + std::to_string(desc.depth));
    if (desc.type == TextureType::kCube && desc.width != desc.height)
        return Error::fail("A cube's faces must be square");
    const auto largest = unsigned(std::max({desc.width, desc.height, desc.depth}));
    if (desc.levels < 1 || desc.levels > std::bit_width(largest))
        return Error::fail("A texture of " + std::to_string(desc.levels) + " levels");
    const size_t faces = desc.type == TextureType::kCube ? 6 : 1;
    if (levels.size() != faces * size_t(desc.levels))
        return Error::fail("A texture given " + std::to_string(levels.size()) + " levels, not " +
                           std::to_string(faces * size_t(desc.levels)));
    if (std::find(levels.begin(), levels.end(), nullptr) != levels.end())
        return Error::fail("A texture's level missing");
    return Error::success();
}

Error Renderer3D::createTexture(const TextureDesc &desc, const std::vector<const uint8_t *> &levels, TextureId &out) {
    out = 0;
    if (Error err = checkTexture(desc, levels))
        return err;
    if (desc.type != TextureType::k2D || (desc.format != TextureFormat::kRgba8 && !isCompressed(desc.format)))
        return Error::fail("Only 2D textures of RGBA8 or blocks here");
    std::vector<uint8_t> rgba(size_t(desc.width) * size_t(desc.height) * 4);
    decodeLevel(desc.format, desc.width, desc.height, 1, levels[0], rgba.data());
    TextureParams params = desc.sampling;
    params.clamp = desc.u == Address::kClamp || desc.v == Address::kClamp;
    params.mipmaps = desc.levels > 1;
    return createTexture(desc.width, desc.height, rgba.data(), params, out);
}

void fullScreenQuad(std::vector<Vertex> &vertices, std::vector<uint32_t> &indices) {
    // Clip space has +Y up, so the top row (v 0) is at y 1.
    const float corners[4][4] = {{-1, 1, 0, 0}, {-1, -1, 0, 1}, {1, -1, 1, 1}, {1, 1, 1, 0}};
    vertices.assign(4, Vertex{});
    for (size_t i = 0; i < 4; ++i) {
        Vertex &v = vertices[i];
        v.pos[0] = corners[i][0];
        v.pos[1] = corners[i][1];
        v.uv[0] = v.uv2[0] = corners[i][2];
        v.uv[1] = v.uv2[1] = corners[i][3];
        v.normal[2] = 1;
        std::fill(std::begin(v.color), std::end(v.color), uint8_t(255));
    }
    indices = {0, 1, 2, 0, 2, 3};
}

float evaluate(const Wave &wave, float time) {
    // Must match wave() in the backend's vertex shader.
    constexpr float kTau = 6.28318530718f;
    const float x = wave.phase + time * wave.frequency;
    const float f = x - std::floor(x);
    float v = 0;
    switch (wave.func) {
    case WaveFunc::kSin:
        v = maths::sin(f * kTau);
        break;
    case WaveFunc::kTriangle:
        v = f < 0.25f ? 4 * f : f < 0.75f ? 2 - 4 * f : 4 * f - 4;
        break;
    case WaveFunc::kSquare:
        v = f < 0.5f ? 1.0f : -1.0f;
        break;
    case WaveFunc::kSawtooth:
        v = f;
        break;
    case WaveFunc::kInverseSawtooth:
        v = 1 - f;
        break;
    case WaveFunc::kNoise: {
        // Smoothly interpolated values in -1..1 at whole numbers.
        auto hash = [](float n) {
            const float h = maths::sin(n * 12.9898f) * 43758.5453f;
            return (h - std::floor(h)) * 2 - 1;
        };
        const float i = std::floor(x);
        v = hash(i) + (hash(i + 1) - hash(i)) * (f * f * (3 - 2 * f));
        break;
    }
    }
    return wave.base + wave.amplitude * v;
}

} // namespace reluva::gfx
