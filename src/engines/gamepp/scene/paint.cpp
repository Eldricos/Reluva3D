// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/scene/paint.h"

#include "graphics/soft3d/rasterizer.h"
#include "graphics/soft3d/view3d.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::gamepp {

namespace {

// Far enough behind a flat stage that its depths keep their order and its
// textures stay straight.
constexpr float kFlatDistance = 100000;

int wrapped(int i, int size) {
    i %= size;
    return i < 0 ? i + size : i;
}

// Between the four texels nearest, the edges going round.
std::array<float, 4> texelAt(const image::Image &texture, float u, float v) {
    const float x = u * float(texture.w) - 0.5f;
    const float y = v * float(texture.h) - 0.5f;
    const float left = std::floor(x);
    const float top = std::floor(y);
    std::array<float, 4> out{};
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const float across = i ? x - left : 1 - (x - left);
            const float down = j ? y - top : 1 - (y - top);
            const uint8_t *p = texture.pixel(wrapped(int(left) + i, texture.w), wrapped(int(top) + j, texture.h));
            for (size_t k = 0; k < 4; ++k)
                out[k] += float(p[k]) * across * down;
        }
    return out;
}

bool isKey(const image::Image &texture, float u, float v) {
    const uint8_t *p = texture.pixel(wrapped(int(std::floor(u * float(texture.w))), texture.w),
                                     wrapped(int(std::floor(v * float(texture.h))), texture.h));
    return p[0] == 255 && p[1] == 0 && p[2] == 255;
}

} // namespace

void paint(Surface &screen, const std::vector<SceneView> &views, TextureStore &textures) {
    const float halfW = float(screen.w) / 2;
    const float halfH = float(screen.h) / 2;
    soft3d::Rasterizer raster;
    for (const SceneView &view : views) {
        raster.begin(screen, true);
        const float across = halfW * 2 / view.width;
        const float down = halfH * 2 * Scene::kAspect / view.width;
        const auto project = [&](const soft3d::ViewVertex &p) {
            const float near = 1 / (view.flat ? p.z + kFlatDistance : p.z);
            const float by = view.flat ? 1 : near;
            return soft3d::ScreenVertex{
                halfW + p.x * across * by, halfH - p.y * down * by, near, p.u, p.v, p.s, p.r, p.g, p.b};
        };
        for (const SceneBatch &batch : view.batches) {
            const image::Image *texture = batch.picture           ? batch.picture.get()
                                          : batch.texture.empty() ? nullptr
                                                                  : textures.find(batch.texture);
            for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3) {
                std::vector<soft3d::ViewVertex> shape;
                // The rasterizer has no room for both an alpha and the fog. What's
                // added has black fog, which its colours can have themselves, and
                // the rest that's seen through has one amount of it all over.
                float clear = 1;
                if (batch.blended && !batch.adds)
                    clear = (batch.vertices[i].clear + batch.vertices[i + 1].clear + batch.vertices[i + 2].clear) / 3;
                for (size_t k = i; k < i + 3; ++k) {
                    const SceneVertex &v = batch.vertices[k];
                    const float own = batch.adds ? v.clear : 1;
                    shape.push_back({v.place[0], v.place[1], v.place[2], v.uv[0], v.uv[1],
                                     batch.blended ? v.colour[3] : v.clear, v.colour[0] * own, v.colour[1] * own,
                                     v.colour[2] * own});
                }
                const auto shade = [&](int, int, float u, float v, float alpha, float r, float g, float b,
                                       uint8_t *out) {
                    std::array<float, 4> c{255, 255, 255, 255};
                    if (texture) {
                        if (batch.keyed && isKey(*texture, u, v))
                            return false;
                        c = texelAt(*texture, u, v);
                        if (batch.brightAsAlpha)
                            c = {255, 255, 255, std::max({c[0], c[1], c[2]})};
                        else if (batch.darkAsAlpha)
                            c = {0, 0, 0, 255 - std::max({c[0], c[1], c[2]})};
                    }
                    const float see = batch.blended ? c[3] * alpha / 255 : 1;
                    if (see <= 0)
                        return false;
                    const std::array<float, 3> light{r, g, b};
                    const float behind = batch.adds ? 1 : 1 - see;
                    const float isClear = batch.blended ? clear : alpha;
                    for (size_t k = 0; k < 3; ++k) {
                        const float fog = batch.adds ? 0 : view.fog[k] * 255 * (1 - isClear);
                        const float own = c[k] * light[k] * isClear + fog;
                        out[k] = uint8_t(std::clamp(own * see + float(out[k]) * behind + 0.5f, 0.0f, 255.0f));
                    }
                    out[3] = 255;
                    return !batch.blended;
                };
                const std::vector<soft3d::ViewVertex> seen = view.flat ? shape : soft3d::clipNear(shape, view.nearZ);
                for (size_t k = 2; k < seen.size(); ++k)
                    raster.drawTriangle(project(seen[0]), project(seen[k - 1]), project(seen[k]), shade);
            }
        }
    }
}

} // namespace reluva::gamepp
