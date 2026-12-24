// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of 3D models.

#include "common/stream.h"
#include "engines/xwing/formats/model.h"
#include "engines/xwing/pages/pages.h"
#include "graphics/soft3d/rasterizer.h"
#include "graphics/soft3d/view3d.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>

namespace reluva::xwing {

namespace {

constexpr float kTurn = 3.14159265f / 12;
constexpr int kPlainShade = 8;

soft3d::Vec vec(const Model::Vec3 &v) {
    return {v.x, v.y, v.z};
}

/** The models, turned about with A/D and W/S, nearer or further with +/-; M steps through markings, L through shapes. */
class ModelPage : public FilePage {
public:
    explicit ModelPage(const ViewerData &data) : FilePage(data, {".opt"}) {}
    const char *name() const override { return "Models"; }
    const char *keys() const override { return "A/D W/S: turn, +/-: nearer, M: markings, L: less detail"; }

protected:
    Error load(const GameFile &file) override {
        _marking = 0;
        _detail = 0;
        std::vector<uint8_t> data;
        if (!readFile(file.path, data))
            return Error::fail("can't be read");
        if (Error err = parseModel(data, _model))
            return err;
        measure();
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
            _zoom = std::max(0.2f, _zoom * 0.8f);
        else if (pressed == '-')
            _zoom = std::min(5.0f, _zoom * 1.25f);
        else if (pressed == 'm')
            _marking = (_marking + 1) % _markings;
        else if (pressed == 'l')
            _detail = (_detail + 1) % _details;
        else
            return false;
        return true;
    }

    std::string drawFile(Surface &screen) override {
        const soft3d::OrbitCamera camera(_centre, _yaw, _pitch, _radius * 3.0f * _zoom, kViewerW, kViewerH - 16);
        soft3d::Rasterizer raster;
        raster.begin(screen);
        size_t faces = 0;
        // What's see-through goes over the rest.
        for (bool clear : {false, true})
            for (const Model::Mesh &mesh : _model.meshes) {
                if (mesh.details.empty())
                    continue;
                for (const Model::FaceGroup &group : mesh.details[std::min(_detail, mesh.details.size() - 1)].groups) {
                    const Model::Texture *texture = nullptr;
                    if (!group.textures.empty())
                        texture = &_model.textures[group.textures[std::min(_marking, group.textures.size() - 1)]];
                    if ((texture && !texture->alpha.empty()) != clear)
                        continue;
                    faces += group.faces.size();
                    for (const Model::Face &face : group.faces)
                        drawFace(raster, camera, mesh, face, texture);
                }
            }
        std::string line = std::to_string(_model.meshes.size()) + " meshes, " + std::to_string(faces) + " faces, " +
                           std::to_string(_model.textures.size()) + " textures";
        if (_details > 1)
            line += ", shape " + std::to_string(_detail + 1) + "/" + std::to_string(_details);
        if (_markings > 1)
            line += ", markings " + std::to_string(_marking + 1) + "/" + std::to_string(_markings);
        return line;
    }

private:
    void measure() {
        soft3d::Vec lo{1e30f, 1e30f, 1e30f};
        soft3d::Vec hi{-1e30f, -1e30f, -1e30f};
        _markings = 1;
        _details = 1;
        for (const Model::Mesh &mesh : _model.meshes) {
            _details = std::max(_details, mesh.details.size());
            for (const Model::Detail &detail : mesh.details)
                for (const Model::FaceGroup &group : detail.groups)
                    _markings = std::max(_markings, group.textures.size());
            for (const Model::Vec3 &v : mesh.vertices) {
                lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
                hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
            }
        }
        _centre = lo.x > hi.x ? soft3d::Vec{0, 0, 0} : (lo + hi) * 0.5f;
        const soft3d::Vec size = hi - lo;
        _radius = lo.x > hi.x ? 1.0f : std::max(1.0f, std::sqrt(dot(size, size)) / 2);
    }

    // Lit from beside the camera, through the texture's own shades.
    void drawFace(soft3d::Rasterizer &raster, const soft3d::OrbitCamera &camera, const Model::Mesh &mesh,
                  const Model::Face &face, const Model::Texture *texture) const {
        const soft3d::Vec light = normalize(camera.forward * -1.0f + camera.up * 0.6f + camera.right * -0.4f);
        std::vector<soft3d::ViewVertex> corners;
        for (size_t c = 0; c < size_t(face.corners); ++c) {
            const Model::Vec2 &uv = mesh.texVertices[size_t(face.texVertices[c])];
            soft3d::ViewVertex v = camera.toView(vec(mesh.vertices[size_t(face.vertices[c])]), uv.u, uv.v);
            const float facing = dot(normalize(vec(mesh.normals[size_t(face.normals[c])])), light);
            v.s = float(kPlainShade) * (0.35f + 0.65f * std::max(0.0f, facing));
            corners.push_back(v);
        }
        corners = soft3d::clipNear(corners, camera.nearZ);
        auto shade = [&](float u, float v, float s, uint8_t *rgba) {
            const int level = std::clamp(int(s + 0.5f), 0, 15);
            if (!texture || texture->pixels.empty()) {
                rgba[0] = rgba[1] = rgba[2] = uint8_t(level * 16);
                return true;
            }
            // Textures repeat, and their first row is at v = 0.
            const int x = int(std::floor(u * float(texture->w))) & (texture->w - 1);
            const int y = int(std::floor(v * float(texture->h))) & (texture->h - 1);
            const size_t at = size_t(y) * size_t(texture->w) + size_t(x);
            const unsigned c = _model.palettes[texture->palette][size_t(level) * 256 + texture->pixels[at]];
            const int alpha = texture->alpha.empty() ? 255 : texture->alpha[at];
            const std::array<int, 3> colour = {int(c >> 11) * 255 / 31, int(c >> 5 & 63) * 255 / 63,
                                               int(c & 31) * 255 / 31};
            for (size_t i = 0; i < 3; ++i)
                rgba[i] = uint8_t((rgba[i] * (255 - alpha) + colour[i] * alpha) / 255);
            return alpha == 255;
        };
        for (size_t c = 2; c < corners.size(); ++c)
            raster.drawTriangle(camera.project(corners[0]), camera.project(corners[c - 1]), camera.project(corners[c]),
                                shade);
    }

    Model _model;
    soft3d::Vec _centre{0, 0, 0};
    float _radius = 1;
    size_t _markings = 1;
    size_t _details = 1;
    size_t _marking = 0;
    size_t _detail = 0;
    float _yaw = 0.6f;
    float _pitch = 0.35f;
    float _zoom = 1;
};

} // namespace

std::unique_ptr<Page> makeModelPage(const ViewerData &data) {
    return std::make_unique<ModelPage>(data);
}

} // namespace reluva::xwing
