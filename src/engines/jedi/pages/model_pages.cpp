// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the .3do models, turned about.

#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/formats/model.h"
#include "engines/jedi/pages/pages.h"
#include "graphics/soft3d/view3d.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace reluva::jedi {

namespace {

constexpr float kTurn = 3.14159265f / 12;

/** The models in the first level's palette, unlit. */
class ModelPage : public FilePage {
public:
    explicit ModelPage(const ViewerData &data) : FilePage(data, data.filesOf({"3do"})) {}

    const char *name() const override { return "Models"; }
    const char *keys() const override { return "Left/Right, A/D W/S: turn, +/-: nearer"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        _textures.clear();
        if (Error err = parseModel(bytes, _model))
            return err;
        for (const std::string &texture : _model.textures) {
            std::vector<uint8_t> file;
            Bitmap bitmap;
            // One that isn't there is drawn in the polygon's colour.
            const bool read = !data().files.read(texture, file) && !parseBitmap(file, bitmap);
            _textures.push_back(read ? std::move(bitmap.parts.front().picture) : Picture());
        }
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        if (pressed == 'a')
            _yaw -= kTurn;
        else if (pressed == 'd')
            _yaw += kTurn;
        else if (pressed == 'w')
            _pitch = std::min(1.5f, _pitch + kTurn);
        else if (pressed == 's')
            _pitch = std::max(-1.5f, _pitch - kTurn);
        else if (pressed == '+' || pressed == '=')
            _distance = std::max(1.0f, _distance / 1.2f);
        else if (pressed == '-')
            _distance = std::min(8.0f, _distance * 1.2f);
        else
            return false;
        return true;
    }

    void drawFile(Surface &screen) override {
        soft3d::Vec low{1e9f, 1e9f, 1e9f};
        soft3d::Vec high{-1e9f, -1e9f, -1e9f};
        for (const Model::Part &part : _model.parts)
            for (const Model::Vertex &v : part.vertices) {
                const soft3d::Vec p = toWorld(v);
                low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
            }
        const soft3d::Vec size = high - low;
        const float radius = std::max(0.01f, std::sqrt(dot(size, size)) / 2);
        const soft3d::OrbitCamera camera((low + high) * 0.5f, _yaw, _pitch, radius * _distance, screen.w,
                                         screen.h - 14);
        soft3d::Rasterizer raster;
        raster.begin(screen);
        for (const Model::Part &part : _model.parts)
            for (const Model::Polygon &polygon : part.polygons)
                drawPolygon(screen, raster, camera, part, polygon);
    }

private:
    // The game's y goes down, and its z ahead.
    static soft3d::Vec toWorld(const Model::Vertex &v) {
        return {float(toDouble(v.x)), float(toDouble(v.z)), -float(toDouble(v.y))};
    }

    void drawPolygon(Surface &screen, soft3d::Rasterizer &raster, const soft3d::OrbitCamera &camera,
                     const Model::Part &part, const Model::Polygon &polygon) const {
        const Palette &palette = data().palettes[data().paletteFor("")].second;
        const bool textured = polygon.textured && part.texture >= 0 &&
                              (polygon.shading == Shading::kTexture || polygon.shading == Shading::kGouraudTexture) &&
                              _textures[size_t(part.texture)].w > 0;
        std::vector<soft3d::ViewVertex> corners;
        for (size_t i = 0; i < size_t(polygon.corners); ++i) {
            Model::TexturePoint at;
            if (polygon.textured)
                at = part.texturePoints[size_t(polygon.texturePoints[i])];
            corners.push_back(camera.toView(toWorld(part.vertices[size_t(polygon.vertices[i])]), float(toDouble(at.u)),
                                            float(toDouble(at.v))));
        }
        corners = soft3d::clipNear(corners, camera.nearZ);
        if (polygon.shading == Shading::kVertices) {
            for (const soft3d::ViewVertex &corner : corners) {
                const soft3d::ScreenVertex p = camera.project(corner);
                fillRect(screen, int(p.x), int(p.y), 2, 2, colorOf(palette, polygon.color));
            }
            return;
        }
        const Picture *picture = textured ? &_textures[size_t(part.texture)] : nullptr;
        for (size_t i = 2; i < corners.size(); ++i)
            raster.drawTriangle(camera.project(corners[0]), camera.project(corners[i - 1]), camera.project(corners[i]),
                                [&](float u, float v, uint8_t *rgba) {
                                    int index = polygon.color;
                                    if (picture)
                                        index = picture->at(
                                            std::clamp(int(u * float(picture->w)), 0, picture->w - 1),
                                            std::clamp(int((1 - v) * float(picture->h)), 0, picture->h - 1));
                                    const Color c = colorOf(palette, index);
                                    rgba[0] = c.r;
                                    rgba[1] = c.g;
                                    rgba[2] = c.b;
                                    rgba[3] = 255;
                                    return true;
                                });
    }

    Model _model;
    std::vector<Picture> _textures; // for each of _model's
    float _yaw = 0.6f;
    float _pitch = 0.4f;
    float _distance = 2.4f; // in the model's radius
};

} // namespace

std::unique_ptr<Page> makeModelPage(const ViewerData &data) {
    return std::make_unique<ModelPage>(data);
}

} // namespace reluva::jedi
