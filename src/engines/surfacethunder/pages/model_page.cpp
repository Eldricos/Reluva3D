// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of models: the .npf files drawn textured, by the
// shared software rasteriser, turned and zoomed by keys.

#include "engines/surfacethunder/formats/model.h"
#include "engines/surfacethunder/pages/pages.h"
#include "graphics/soft3d/rasterizer.h"
#include "graphics/soft3d/view3d.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr Color kBackground{40, 48, 64};
constexpr Color kUntextured{170, 170, 170};
constexpr float kTurn = 0.2f;
constexpr uint32_t kKeyed = 0x1000;  // index 0 see-through: the propellers', the bubbles'
constexpr uint32_t kAdded = 0x10000; // added to what's behind: AdditiveSky's

/** The game's y-up point in the viewer's z-up world: y and z swapped, which also turns its left hand right. */
soft3d::Vec toWorld(const Model::Vec3 &p) {
    return {p[0], p[2], p[1]};
}

/** The .npf models: a, d, w, s turn, + and - zoom. */
class ModelPage : public Page {
public:
    explicit ModelPage(const ViewerData &data) : _files(data.filesEnding({".npf"})) {}

    const char *name() const override { return "Models"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, a/d/w/s: turn, +/-: zoom"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            _loaded = false;
            return true;
        }
        if (pressed == 'a')
            _yaw -= kTurn;
        else if (pressed == 'd')
            _yaw += kTurn;
        else if (pressed == 'w')
            _pitch = std::min(1.5f, _pitch + kTurn);
        else if (pressed == 's')
            _pitch = std::max(-1.5f, _pitch - kTurn);
        else if (pressed == '+' || pressed == '=')
            _zoom = std::max(0.2f, _zoom * 0.8f);
        else if (pressed == '-')
            _zoom = std::min(5.0f, _zoom * 1.25f);
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const FileRef &file = _files[_index];
        std::string line = itemLine(_index, _files.size(), file);
        load(file);
        if (!_error.empty()) {
            drawStatus(screen, line + "  " + _error);
            return;
        }
        const soft3d::Vec lo = toWorld(_model.boundsMin);
        const soft3d::Vec hi = toWorld(_model.boundsMax);
        const soft3d::Vec centre = (lo + hi) * 0.5f;
        const float radius = std::max(0.01f, std::sqrt(soft3d::dot(hi - lo, hi - lo)) / 2);
        const soft3d::OrbitCamera camera(centre, _yaw, _pitch, radius * 2.6f * _zoom, kViewerW, kViewerH - 16);
        _raster.begin(screen);
        size_t faces = 0;
        for (const Model::Object &obj : _model.objects) {
            faces += obj.faces.size();
            drawObject(camera, obj);
        }
        char info[160];
        std::snprintf(info, sizeof(info), "  %zu objects, %zu faces, %zu materials", _model.objects.size(), faces,
                      _model.materials.size());
        line += info;
        if (!_model.materials.empty() && _model.materials[0].textured)
            line += ", textures " + std::to_string(_model.materials[0].texture.w) + " x " +
                    std::to_string(_model.materials[0].texture.h);
        drawStatus(screen, line);
    }

private:
    void load(const FileRef &file) {
        if (_loaded)
            return;
        _loaded = true;
        std::vector<uint8_t> bytes;
        Error err = file.read(bytes);
        if (!err)
            err = parseModel(bytes, _model);
        _error = err ? err.message : "";
        _textures.clear();
        for (const Model::Material &m : _model.materials) {
            image::Image img = m.textured ? pictureToImage(m.texture) : image::Image{};
            if (m.textured && (m.flags & kKeyed))
                for (size_t i = 0; i < m.texture.pixels.size(); ++i)
                    if (m.texture.pixels[i] == 0)
                        img.rgba[i * 4 + 3] = 0;
            _textures.push_back(std::move(img));
        }
    }

    void drawObject(const soft3d::OrbitCamera &camera, const Model::Object &obj) {
        // A light from over the viewer's shoulder, so faces turned away are darker.
        const soft3d::Vec light = soft3d::normalize(camera.up * 0.6f - camera.forward + camera.right * 0.3f);
        for (const Model::Face &face : obj.faces) {
            const image::Image &tex = _textures[face.material];
            const bool added = _model.materials[face.material].flags & kAdded;
            const bool textured = !tex.rgba.empty() && !obj.uvs.empty();
            const float shine = std::max(0.0f, soft3d::dot(soft3d::normalize(toWorld(face.normal)), light));
            std::vector<soft3d::ViewVertex> poly;
            for (size_t k = 0; k < 3; ++k) {
                const Model::Vec3 &p = obj.vertices[face.corners[k]].position;
                // Texture corners are in texels times 65536 of the face's own texture.
                float u = 0;
                float v = 0;
                if (textured) {
                    u = obj.uvs[face.uvs[k]][0] / (65536.0f * float(tex.w));
                    v = obj.uvs[face.uvs[k]][1] / (65536.0f * float(tex.h));
                }
                const Model::Vec3 at = {p[0] + obj.position[0], p[1] + obj.position[1], p[2] + obj.position[2]};
                soft3d::ViewVertex vv = camera.toView(toWorld(at), u, v);
                vv.s = 0.35f + 0.65f * shine;
                poly.push_back(vv);
            }
            const std::vector<soft3d::ViewVertex> clipped = soft3d::clipNear(poly, camera.nearZ);
            if (clipped.size() < 3)
                continue;
            std::vector<soft3d::ScreenVertex> screen;
            for (const soft3d::ViewVertex &vv : clipped)
                screen.push_back(camera.project(vv));
            auto shade = [&](float u, float v, float lit, uint8_t *rgba) {
                Color c = kUntextured;
                uint8_t alpha = 255;
                if (textured) {
                    // Repeated past its edges.
                    const int x = (int(std::floor(u * float(tex.w))) % tex.w + tex.w) % tex.w;
                    const int y = (int(std::floor(v * float(tex.h))) % tex.h + tex.h) % tex.h;
                    const uint8_t *t = tex.pixel(x, y);
                    c = {t[0], t[1], t[2]};
                    alpha = t[3];
                }
                if (alpha == 0)
                    return false;
                if (added) {
                    // Unlit, and leaving the depth as it was, so what's behind shows through.
                    rgba[0] = uint8_t(std::min(255, rgba[0] + c.r));
                    rgba[1] = uint8_t(std::min(255, rgba[1] + c.g));
                    rgba[2] = uint8_t(std::min(255, rgba[2] + c.b));
                    return false;
                }
                rgba[0] = uint8_t(float(c.r) * lit);
                rgba[1] = uint8_t(float(c.g) * lit);
                rgba[2] = uint8_t(float(c.b) * lit);
                rgba[3] = 255;
                return true;
            };
            for (size_t i = 1; i + 1 < screen.size(); ++i)
                _raster.drawTriangle(screen[0], screen[i], screen[i + 1], shade);
        }
    }

    std::vector<FileRef> _files;
    size_t _index = 0;
    bool _loaded = false;
    Model _model;
    std::vector<image::Image> _textures;
    std::string _error;
    soft3d::Rasterizer _raster;
    float _yaw = 0.7f;
    float _pitch = 0.35f;
    float _zoom = 1;
};

} // namespace

std::unique_ptr<Page> makeModelPage(const ViewerData &data) {
    return std::make_unique<ModelPage>(data);
}

} // namespace reluva::surfacethunder
