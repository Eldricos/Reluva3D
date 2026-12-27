// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/gfx3d.h"

#include "common/maths.h"
#include "graphics/bc_decode.h"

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

} // namespace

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
