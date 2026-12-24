// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Objects page: ships, planets and other objects as their scenes put
// them together, and their single models.
//   Left/Right: turn   -/=: further, nearer   ,/.: the frame before, after   W: only its edges

#include "common/events.h"
#include "engines/stacademy/game/object_model.h"
#include "engines/stacademy/pages/pages.h"
#include "graphics/soft3d/view3d.h"

#include <algorithm>
#include <cmath>

namespace reluva::stacademy {

namespace {

using soft3d::Vec;

// soft3d has Z up and Y away.
Vec toWorld(const std::array<float, 3> &p) {
    return {p[0], p[2], p[1]};
}

class ObjectPage : public Page {
public:
    ObjectPage(Surface &screen, const GameFiles &files) : Page(screen, files, files.namesOf({".lws", ".lwb", ".lwo"})) {
        _view.create(kViewW, kViewH, PixelFormat::kRGBA32);
    }

    const char *name() const override { return "Objects"; }

protected:
    Error load(const std::vector<uint8_t> &data, uint64_t nowMs) override {
        (void)data;
        (void)nowMs;
        _frame = 1;
        return loadObjectModel(files(), file(), _frame, _model);
    }

    bool pageKey(uint32_t key, uint64_t nowMs) override {
        (void)nowMs;
        switch (key) {
        case key::kLeft:
            _yaw -= 0.2f;
            return true;
        case key::kRight:
            _yaw += 0.2f;
            return true;
        case '-':
            _distance *= 1.2f;
            return true;
        case '=':
            _distance /= 1.2f;
            return true;
        case 'w':
            _edges = !_edges;
            return true;
        case ',':
        case '.':
            _frame = std::max(0, _frame + (key == '.' ? 1 : -1));
            return !loadObjectModel(files(), file(), _frame, _model);
        default:
            return false;
        }
    }

    void drawView() override {
        fillRect(_view, 0, 0, kViewW, kViewH, {20, 20, 36});
        if (_model.radius > 0.0f) {
            const soft3d::OrbitCamera camera({0, 0, 0}, _yaw, 0.35f, _model.radius * _distance, kViewW, kViewH);
            soft3d::Rasterizer raster;
            raster.begin(_view);
            for (const ObjectTriangle &t : _model.triangles)
                drawTriangle(camera, raster, t);
        }
        for (int y = 0; y < kViewH; ++y)
            std::copy_n(_view.row(y), kViewW * 4, screen().row(y) + kListW * 4);
    }

    std::vector<std::string> info() const override {
        std::string pictures = std::to_string(_model.pictures.size()) + " pictures";
        if (!_model.missing.empty())
            pictures +=
                ", without " + _model.missing.front() +
                (_model.missing.size() > 1 ? " and " + std::to_string(_model.missing.size() - 1) + " more" : "");
        return {_model.triangles.empty() ? "Points only, such as where a ship's phasers are"
                                         : std::to_string(_model.triangles.size()) + " triangles, " + pictures,
                "Frame " + std::to_string(_frame) + "   Left/Right: turn   -/=: distance   ,/.: frame   W: edges"};
    }

private:
    void drawTriangle(const soft3d::OrbitCamera &camera, soft3d::Rasterizer &raster, const ObjectTriangle &t) {
        const Vec normal = toWorld(t.normal);
        const float facing = soft3d::dot(normal, camera.eye - toWorld(t.corners[0].position));
        if (facing <= 0.0f && !t.twoSided)
            return;
        std::vector<soft3d::ViewVertex> corners;
        for (const ObjectTriangle::Corner &c : t.corners)
            corners.push_back(camera.toView(toWorld(c.position), c.texture[0], c.texture[1]));
        const std::vector<soft3d::ViewVertex> seen = soft3d::clipNear(corners, camera.nearZ);
        // Lit from over the viewer's shoulder.
        const float toLight = std::abs(soft3d::dot(normal, soft3d::normalize(camera.forward * -1.0f + camera.up)));
        const float light = std::min(1.0f, t.luminosity + t.diffuse * (0.3f + 0.7f * toLight));
        const image::Image *picture = t.picture >= 0 ? &_model.pictures[size_t(t.picture)] : nullptr;
        const auto shade = [&](float u, float v, uint8_t *to) {
            Color c = t.color;
            if (picture) {
                const auto wrap = [](float at, int size) {
                    return std::clamp(int((at - std::floor(at)) * float(size)), 0, size - 1);
                };
                const uint8_t *p = picture->pixel(wrap(u, picture->w), wrap(v, picture->h));
                c = {p[0], p[1], p[2]};
            }
            to[0] = uint8_t(float(c.r) * light);
            to[1] = uint8_t(float(c.g) * light);
            to[2] = uint8_t(float(c.b) * light);
            to[3] = 255;
            return true;
        };
        for (size_t i = 2; i < seen.size(); ++i) {
            const soft3d::ScreenVertex a = camera.project(seen[0]);
            const soft3d::ScreenVertex b = camera.project(seen[i - 1]);
            const soft3d::ScreenVertex c = camera.project(seen[i]);
            if (_edges) {
                drawLine(a, b);
                drawLine(b, c);
                drawLine(c, a);
            } else {
                raster.drawTriangle(a, b, c, shade);
            }
        }
    }

    void drawLine(const soft3d::ScreenVertex &a, const soft3d::ScreenVertex &b) {
        const float length = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y));
        const int steps = int(std::min(length, 4096.0f)) + 1;
        for (int i = 0; i <= steps; ++i) {
            const float t = float(i) / float(steps);
            fillRect(_view, int(a.x + (b.x - a.x) * t), int(a.y + (b.y - a.y) * t), 1, 1, {140, 220, 140});
        }
    }

    Surface _view;
    ObjectModel _model;
    int _frame = 1;
    float _yaw = 2.5f; // from ahead of a ship, to one side
    float _distance = 2.6f;
    bool _edges = false;
};

} // namespace

std::unique_ptr<Page> makeObjectPage(Surface &screen, const GameFiles &files) {
    return std::make_unique<ObjectPage>(screen, files);
}

} // namespace reluva::stacademy
