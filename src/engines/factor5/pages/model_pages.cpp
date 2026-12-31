// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of 3D: the models, and the levels' landscapes.

#include "engines/factor5/formats/landscape.h"
#include "engines/factor5/formats/level.h"
#include "engines/factor5/formats/materials.h"
#include "engines/factor5/formats/model.h"
#include "engines/factor5/pages/pages.h"
#include "graphics/soft3d/view3d.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>

namespace reluva::factor5 {

namespace {

using soft3d::Vec;

constexpr float kTurn = 3.14159265f / 12;

// The game's space is left-handed, its height the second number; the
// view's is right-handed, its height the third.
Vec toView(const Vector &v) {
    return {v[0], v[2], v[1]};
}

/** One corner of what's drawn. */
struct Corner {
    Vec at{};
    float u = 0; // in the texture's pixels
    float v = 0;
    Color color{255, 255, 255};
};

/** Draws polygons, each corner's colour times the texture's. */
class Painter {
public:
    Painter(Surface &screen, const soft3d::OrbitCamera &camera) : _camera(camera) { _raster.begin(screen); }

    void polygon(std::span<const Corner> corners, const image::Image *texture) {
        std::vector<soft3d::ViewVertex> points;
        for (const Corner &corner : corners) {
            soft3d::ViewVertex p = _camera.toView(corner.at, corner.u, corner.v);
            p.r = float(corner.color.r) / 255;
            p.g = float(corner.color.g) / 255;
            p.b = float(corner.color.b) / 255;
            points.push_back(p);
        }
        points = soft3d::clipNear(points, _camera.nearZ);
        for (size_t i = 2; i < points.size(); ++i)
            _raster.drawTriangle(_camera.project(points[0]), _camera.project(points[i - 1]), _camera.project(points[i]),
                                 [texture](int, int, float u, float v, float, float r, float g, float b, uint8_t *out) {
                                     std::array<uint8_t, 4> texel = {255, 255, 255, 255};
                                     if (texture)
                                         std::copy_n(texture->pixel(wrap(u, texture->w), wrap(v, texture->h)), 4,
                                                     texel.begin());
                                     if (texel[3] < 128)
                                         return false;
                                     const std::array<float, 3> light = {r, g, b};
                                     for (size_t c = 0; c < 3; ++c)
                                         out[c] = uint8_t(std::clamp(float(texel[c]) * light[c], 0.0f, 255.0f));
                                     out[3] = 255;
                                     return true;
                                 });
    }

private:
    static int wrap(float at, int size) {
        const int i = int(std::floor(at)) % size;
        return i < 0 ? i + size : i;
    }

    const soft3d::OrbitCamera &_camera;
    soft3d::Rasterizer _raster;
};

/** A dot over what's drawn, wherever it is behind it. */
void drawDot(Surface &screen, const soft3d::OrbitCamera &camera, const Vec &at, int size, Color color) {
    const soft3d::ViewVertex p = camera.toView(at);
    if (p.z < camera.nearZ)
        return;
    const soft3d::ScreenVertex dot = camera.project(p);
    fillRect(screen, int(dot.x) - size / 2, int(dot.y) - size / 2, size, size, color);
}

/** What turns and nears both pages' view. */
struct Orbit {
    float yaw = 0.6f;
    float pitch = 0.35f;
    float zoom = 1;

    bool handleKey(uint32_t pressed) {
        if (pressed == 'a')
            yaw -= kTurn;
        else if (pressed == 'd')
            yaw += kTurn;
        else if (pressed == 'w')
            pitch = std::min(1.5f, pitch + kTurn);
        else if (pressed == 's')
            pitch = std::max(-1.5f, pitch - kTurn);
        else if (pressed == '+' || pressed == '=')
            zoom = std::max(0.1f, zoom * 0.8f);
        else if (pressed == '-')
            zoom = std::min(5.0f, zoom * 1.25f);
        else
            return false;
        return true;
    }
};

/** The models, one at a time of those in each file, with their textures. */
class ModelPage : public Page {
public:
    explicit ModelPage(const ViewerData &data) : _data(data) {
        for (GameFile &file : filesOf(data.files, {FileKind::kModels})) {
            std::vector<Model> models;
            if (read(file, models))
                continue;
            for (size_t i = 0; i < models.size(); ++i)
                _items.push_back({file, i});
        }
    }

    const char *name() const override { return "Models"; }
    size_t count() const override { return _items.size(); }
    const char *keys() const override { return "Left/Right, A/D W/S: turn, +/-: nearer, T: textures, P: points"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _items.size(), _index)) {
            _loaded = false;
            return true;
        }
        if (pressed == 't')
            _textured = !_textured;
        else if (pressed == 'p')
            _points = !_points;
        else
            return _orbit.handleKey(pressed);
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kViewerBackground);
        load();
        const Item &item = _items[_index];
        std::string line = placeText(_index, _items.size(), item.file.name);
        Vec low{};
        Vec high{};
        size_t faces = 0;
        size_t vertices = 0;
        bool first = true;
        for (size_t n = 0; n < _model.nodes.size(); ++n)
            for (const Model::Mesh &mesh : _model.nodes[n].meshes) {
                faces += mesh.faces.size();
                vertices += mesh.vertices.size();
                for (const auto &vertex : mesh.vertices) {
                    const Vec p = place(int(n), vertex);
                    low = first ? p : Vec{std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                    high = first ? p : Vec{std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
                    first = false;
                }
            }
        const Vec size = high - low;
        const float radius = std::max(0.01f, std::sqrt(soft3d::dot(size, size)) / 2);
        const soft3d::OrbitCamera camera((low + high) * 0.5f, _orbit.yaw, _orbit.pitch, radius * 2.4f * _orbit.zoom,
                                         kViewerW, kViewerArea);
        Painter painter(screen, camera);
        for (size_t n = 0; n < _model.nodes.size(); ++n)
            for (const Model::Mesh &mesh : _model.nodes[n].meshes)
                for (const Model::Face &face : mesh.faces)
                    drawFace(painter, int(n), mesh, face);
        if (_points)
            for (const Model::Point &point : _model.points)
                drawDot(screen, camera, toView(point.position), 5, {255, 60, 60});
        line += ": " + _model.name + "  " + std::to_string(_model.nodes.size()) + " nodes, " +
                std::to_string(vertices) + " vertices, " + std::to_string(faces) + " faces, " +
                std::to_string(_set.textures.size()) + " textures, " + std::to_string(_model.points.size()) + " points";
        drawStatus(screen, line);
    }

private:
    struct Item {
        GameFile file;
        size_t model = 0;
    };

    static Error read(const GameFile &file, std::vector<Model> &out) {
        std::vector<uint8_t> bytes;
        if (Error err = file.archive->read(file.name, bytes))
            return err;
        return parseModels(bytes, out);
    }

    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _model = {};
        _set = {};
        const Item &item = _items[_index];
        std::vector<Model> models;
        if (!read(item.file, models) && item.model < models.size())
            _model = std::move(models[item.model]);
        // Each model's materials are in the file of its name.
        std::string materials = item.file.name;
        materials.replace(materials.size() - 3, 3, "HMT");
        std::vector<uint8_t> bytes;
        if (_data.files.read(materials, bytes) || parseMaterials(bytes, _set))
            _set = {};
    }

    Vec place(int node, const std::array<int16_t, 3> &vertex) const {
        return toView(placeInModel(
            _model, node,
            {float(vertex[0]) / kVertexUnits, float(vertex[1]) / kVertexUnits, float(vertex[2]) / kVertexUnits}));
    }

    void drawFace(Painter &painter, int node, const Model::Mesh &mesh, const Model::Face &face) const {
        const image::Image *texture = nullptr;
        if (_textured && face.textured && size_t(face.material) < _set.materials.size()) {
            const int number = _set.materials[size_t(face.material)].texture;
            if (number >= 0)
                texture = &_set.textures[size_t(number)].image;
        }
        const float w = texture ? float(texture->w) : 0;
        const float h = texture ? float(texture->h) : 0;
        std::array<Corner, 4> corners;
        for (size_t c = 0; c < size_t(face.corners); ++c)
            corners[c] = {place(node, mesh.vertices[face.vertices[c]]), float(face.uv[c][0]) / kUvWhole * w,
                          h - float(face.uv[c][1]) / kUvWhole * h,
                          Color{face.colors[c][0], face.colors[c][1], face.colors[c][2]}};
        painter.polygon(std::span(corners).first(size_t(face.corners)), texture);
    }

    const ViewerData &_data;
    std::vector<Item> _items;
    size_t _index = 0;
    bool _loaded = false;
    Model _model;
    MaterialSet _set;
    Orbit _orbit;
    bool _textured = true;
    bool _points = false;
};

/** The levels' landscapes, with their textures. */
class LandscapePage : public Page {
public:
    explicit LandscapePage(const ViewerData &data) : _data(data), _files(filesOf(data.files, {FileKind::kLandscape})) {
        _orbit.pitch = 0.9f;
    }

    const char *name() const override { return "Landscapes"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, A/D W/S: turn, +/-: nearer, T: textures, O: objects"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            _loaded = false;
            return true;
        }
        if (pressed == 't')
            _textured = !_textured;
        else if (pressed == 'o')
            _objects = !_objects;
        else
            return _orbit.handleKey(pressed);
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kViewerBackground);
        load();
        std::string line = placeText(_index, _files.size(), _files[_index].name);
        if (!_error.empty()) {
            drawStatus(screen, line + "  " + _error);
            return;
        }
        const float across = float(_land.w * (kTilePoints - 1)) * _land.scale[0];
        const float down = float(_land.h * (kTilePoints - 1)) * _land.scale[2];
        const Vec middle = toView({across / 2, 0, down / 2});
        const soft3d::OrbitCamera camera(middle, _orbit.yaw, _orbit.pitch, std::max(across, down) * 1.2f * _orbit.zoom,
                                         kViewerW, kViewerArea);
        Painter painter(screen, camera);
        for (int y = 0; y < _land.h; ++y)
            for (int x = 0; x < _land.w; ++x)
                drawTile(painter, x, y);
        if (_objects)
            drawLevel(screen, camera);
        line += "  " + std::to_string(_land.w) + "x" + std::to_string(_land.h) + " tiles, " +
                std::to_string(_land.tiles.size()) + " different, " + std::to_string(_textures.size()) + " textures, " +
                std::to_string(_land.lights.size()) + " lights, " +
                std::to_string(_level.of(Level::List::kObjects).size()) + " objects";
        drawStatus(screen, line);
    }

private:
    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _textures.clear();
        _list.clear();
        std::vector<uint8_t> bytes;
        const GameFile &file = _files[_index];
        Error err = file.archive->read(file.name, bytes);
        if (!err)
            err = parseLandscape(bytes, _land);
        _error = err ? err.message : "";
        // "data/level/lv_0/hmp" has "data/level/lv_0_TEX" and "_TEXT".
        const std::string level = file.name.substr(0, file.name.rfind('/'));
        if (_data.files.read(level + "_TEX", bytes) || parseTextureList(bytes, _list))
            _list.clear();
        if (_data.files.read(level + "_TEXT", bytes) || parseLandscapeTextures(bytes, _textures))
            _textures.clear();
        if (_data.files.read(level + "/dat", bytes) || parseLevel(bytes, _level))
            _level = {};
    }

    // Its objects, and the points of its paths.
    void drawLevel(Surface &screen, const soft3d::OrbitCamera &camera) const {
        const auto &paths = _level.of(Level::List::kPaths);
        for (size_t i = 0; i < paths.size(); ++i)
            for (const Vector &p : _level.paths[i].points) {
                const Vector &from = paths[i].position;
                drawDot(screen, camera, toView({from[0] + p[0], from[1] + p[1], from[2] + p[2]}), 2, {90, 220, 255});
            }
        for (const Level::Record &object : _level.of(Level::List::kObjects))
            drawDot(screen, camera, toView(object.position), 4, {255, 220, 60});
    }

    Vec point(int x, int y) const {
        return toView(
            {float(x) * _land.scale[0], float(_land.heightAt(x, y)) * _land.scale[1], float(y) * _land.scale[2]});
    }

    void drawTile(Painter &painter, int tx, int ty) const {
        constexpr int kSquares = kTilePoints - 1;
        constexpr float kPixels = float(kLandscapeTextureSide) / kSquares;
        const Landscape::Tile &tile = _land.tiles[_land.map[size_t(ty) * size_t(_land.w) + size_t(tx)]];
        const image::Image *texture = nullptr;
        if (_textured && tile.texture < _list.size() && _list[tile.texture] < _textures.size())
            texture = &_textures[_list[tile.texture]];
        for (int y = 0; y < kSquares; ++y)
            for (int x = 0; x < kSquares; ++x) {
                std::array<Corner, 4> corners;
                constexpr std::array<std::array<int, 2>, 4> kCorners = {{{0, 0}, {1, 0}, {1, 1}, {0, 1}}};
                for (size_t c = 0; c < 4; ++c) {
                    const int px = x + kCorners[c][0];
                    const int py = y + kCorners[c][1];
                    corners[c].at = point(tx * kSquares + px, ty * kSquares + py);
                    corners[c].u = float(px) * kPixels;
                    corners[c].v = float(kLandscapeTextureSide) - float(py) * kPixels; // its bottom row first
                }
                // Lit from one side, so the shape shows; the level's own lights aren't used.
                const Vec normal =
                    soft3d::normalize(soft3d::cross(corners[1].at - corners[0].at, corners[3].at - corners[0].at));
                const Vec light = soft3d::normalize({0.5f, 0.4f, 0.8f});
                const auto shade = uint8_t(90 + 165 * std::fabs(soft3d::dot(normal, light)));
                for (Corner &corner : corners)
                    corner.color = {shade, shade, shade};
                painter.polygon(corners, texture);
            }
    }

    const ViewerData &_data;
    std::vector<GameFile> _files;
    size_t _index = 0;
    bool _loaded = false;
    std::string _error;
    Landscape _land;
    Level _level;
    std::vector<uint32_t> _list;
    std::vector<image::Image> _textures;
    Orbit _orbit;
    bool _textured = true;
    bool _objects = false;
};

} // namespace

std::vector<std::unique_ptr<Page>> makeModelPages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(std::make_unique<ModelPage>(data));
    pages.push_back(std::make_unique<LandscapePage>(data));
    return pages;
}

} // namespace reluva::factor5
