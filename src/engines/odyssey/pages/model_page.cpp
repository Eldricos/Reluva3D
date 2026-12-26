// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's model and walkmesh pages (viewers.h), and what the 3D
// pages share (page3d.h).

#include "engines/odyssey/pages/page3d.h"

#include "engines/odyssey/formats/bwm.h"
#include "engines/odyssey/formats/resource_type.h"

#include "common/maths.h"
#include "graphics/font.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace reluva::odyssey {

namespace {

const uint16_t kMDLType = resourceTypeOf("mdl");
const uint16_t kWOKType = resourceTypeOf("wok");
const uint16_t kPWKType = resourceTypeOf("pwk");
const uint16_t kDWKType = resourceTypeOf("dwk");

std::string seconds(float s) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", double(s));
    return buffer;
}

// Every model the search finds, stepped through in 3D.
class ModelPage : public Page3D {
public:
    explicit ModelPage(ViewerContext &ctx) : Page3D(ctx), _entries(resourcesOf(ctx.resources, {kMDLType})) {}
    ~ModelPage() override { _model.release(); }
    bool empty() const override { return _entries.empty(); }
    void deactivate() override {
        _model.release();
        Page3D::deactivate();
    }
    void handleEvent(const Event &ev) override {
        if (!ready() || _orbit.handle(ev) || ev.type != EventType::kKeyDown)
            return;
        const int n = int(_entries.size());
        switch (ev.key) {
        case key::kLeft:
            show((_index + n - 1) % n);
            break;
        case key::kRight:
            show((_index + 1) % n);
            break;
        case key::kPageUp:
            show(std::max(0, _index - 100));
            break;
        case key::kPageDown:
            show(std::min(n - 1, _index + 100));
            break;
        case 'c':
        case 'v': {
            const int count = int(_model.animations().size()) + 1;
            _animation = (_animation + 1 + (ev.key == 'c' ? count - 2 : 0)) % count;
            _time = 0;
            break;
        }
        case key::kSpace:
            _playing = !_playing;
            break;
        case 'r':
            _orbit.frame(_model.bounds());
            break;
        case 't':
            _options.textures = !_options.textures;
            break;
        case 'l':
            _options.lightmaps = !_options.lightmaps;
            break;
        case 'w':
            _options.walkmesh = !_options.walkmesh;
            break;
        case 'h':
            _options.hidden = !_options.hidden;
            break;
        case 'm':
            _options.reflections = nextReflections(_options.reflections);
            break;
        case 'i':
            _showInfo = !_showInfo;
            break;
        default:
            break;
        }
    }
    bool select(std::string_view name) override {
        const int i = indexOf(_entries, name);
        if (i >= 0 && ready())
            show(i);
        return i >= 0;
    }
    void update(uint64_t nowMs) override {
        if (!ready())
            return;
        const float dt = _lastMs ? float(nowMs - _lastMs) / 1000.0f : 0;
        _lastMs = nowMs;
        // _animation 0 is the rest pose; 1 on, the model's animations.
        if (_playing)
            _time += dt;
        _model.pose(_animation - 1, _time);
        gfx::Vec3 eye{};
        const gfx::Mat4 viewProj = _orbit.viewProj(eye, float(kFrameW) / float(kFrameH));
        _renderer->beginFrame(viewProj, eye, {48, 52, 64});
        _options.time = _time;
        const auto axes = cameraAxes({_orbit.centre[0] - eye[0], _orbit.centre[1] - eye[1], _orbit.centre[2] - eye[2]});
        _options.cameraRight = axes[0];
        _options.cameraUp = axes[1];
        if (_error.empty())
            _model.draw(*_renderer, gfx::identity(), _options);
        std::vector<std::string> lines;
        const ResourceName &e = _entries[size_t(_index)];
        lines.push_back(e.resref + "  (" + std::to_string(_index + 1) + "/" + std::to_string(_entries.size()) + ")");
        if (_showInfo && _error.empty()) {
            const auto c = _model.counts();
            const Model &m = _model.model();
            std::string chain;
            for (const std::string &s : _model.chain())
                chain += " > " + s;
            lines.push_back(std::to_string(m.nodes().size()) + " nodes, " + std::to_string(c[0]) + " meshes, " +
                            std::to_string(c[1]) + " faces, " + std::to_string(c[2]) + " vertices" +
                            (chain.empty() ? "" : ";  supermodels" + chain));
            for (const std::string &p : _model.problems())
                lines.push_back(p);
            if (_animation == 0) {
                lines.push_back("rest pose; " + std::to_string(_model.animations().size()) + " animations (C/V)");
            } else {
                const SceneModel::Animation &a = _model.animations()[size_t(_animation - 1)];
                const float length = a.animation->length;
                lines.push_back("animation " + std::to_string(_animation) + "/" +
                                std::to_string(_model.animations().size()) + ": " + a.animation->name + " (" +
                                a.owner->name() + "), " + seconds(length > 0 ? std::fmod(_time, length) : 0) + " of " +
                                seconds(length) + " s" + (_playing ? "" : ", paused"));
            }
            lines.push_back("Left/Right, PgUp/PgDn: model   drag: turn   wheel, +/-: zoom   R: reset   I: info");
            lines.push_back(
                std::string("C/V: animation   Space: pause   T: textures (") + (_options.textures ? "on" : "off") +
                ")   L: lightmaps (" + (_options.lightmaps ? "on" : "off") + ")   W: walkmesh (" +
                (_options.walkmesh ? "on" : "off") + ")   H: hidden meshes (" + (_options.hidden ? "on" : "off") +
                ")   M: reflections (" + reflectionsName(_options.reflections) + ")");
        }
        overlay(lines, _error);
    }

protected:
    void shown() override { show(_index); }

private:
    void show(int index) {
        _index = index;
        _animation = 0;
        _time = 0;
        _error.clear();
        const ResourceName &e = _entries[size_t(index)];
        setTitle("Models: " + e.resref);
        if (Error err = _model.load(_ctx.resources, e.resref, *_renderer, *_textures))
            _error = err.message;
        _orbit.frame(_model.bounds());
    }

    std::vector<ResourceName> _entries;
    int _index = 0;
    SceneModel _model;
    Orbit _orbit;
    DrawOptions _options;
    int _animation = 0;
    float _time = 0;
    bool _playing = true;
    bool _showInfo = true;
    uint64_t _lastMs = 0;
    std::string _error;
};

// Every walkmesh, its faces coloured by material, the walkable ones
// brighter.
class WalkmeshPage : public Page3D {
public:
    explicit WalkmeshPage(ViewerContext &ctx)
        : Page3D(ctx), _entries(resourcesOf(ctx.resources, {kWOKType, kPWKType, kDWKType})) {}
    ~WalkmeshPage() override { releaseMesh(); }
    bool empty() const override { return _entries.empty(); }
    void deactivate() override {
        releaseMesh();
        Page3D::deactivate();
    }
    void handleEvent(const Event &ev) override {
        if (!ready() || _orbit.handle(ev) || ev.type != EventType::kKeyDown)
            return;
        const int n = int(_entries.size());
        if (ev.key == key::kLeft)
            show((_index + n - 1) % n);
        else if (ev.key == key::kRight)
            show((_index + 1) % n);
        else if (ev.key == key::kPageUp)
            show(std::max(0, _index - 100));
        else if (ev.key == key::kPageDown)
            show(std::min(n - 1, _index + 100));
        else if (ev.key == 'r')
            _orbit.frame(_bounds);
    }
    bool select(std::string_view name) override {
        const int i = indexOf(_entries, name);
        if (i >= 0 && ready())
            show(i);
        return i >= 0;
    }
    void update(uint64_t) override {
        if (!ready())
            return;
        gfx::Vec3 eye{};
        _renderer->beginFrame(_orbit.viewProj(eye, float(kFrameW) / float(kFrameH)), eye, {40, 44, 52});
        if (_mesh) {
            gfx::DrawCall call;
            call.mesh = _mesh;
            call.indexCount = _indices;
            call.rgbSource = gfx::ColorSource::kVertex;
            call.state.cull = gfx::Cull::kNone;
            _renderer->draw(call);
        }
        const ResourceName &e = _entries[size_t(_index)];
        std::vector<std::string> lines{resourceName(e.resref, e.type) + "  (" + std::to_string(_index + 1) + "/" +
                                       std::to_string(_entries.size()) + ")"};
        if (_error.empty()) {
            lines.push_back(std::to_string(_walk.vertices.size()) + " vertices, " + std::to_string(_walk.faces.size()) +
                            " faces (" + std::to_string(_walkable) + " walkable), " +
                            std::to_string(_walk.boxes.size()) + " boxes, " + std::to_string(_walk.edges.size()) +
                            " open edges, " + std::to_string(_walk.perimeters.size()) + " loops");
            lines.push_back("Bright: walkable (surfacemat.2da's walk); dark: not.");
        }
        lines.push_back("Left/Right, PgUp/PgDn: walkmesh   drag: turn   wheel, +/-: zoom   R: reset");
        overlay(lines, _error);
    }

protected:
    void shown() override {
        _walkRows.clear();
        std::vector<uint8_t> bytes;
        TwoDA table;
        if (!_ctx.resources.read("surfacemat", resourceTypeOf("2da"), bytes) && !table.parse(bytes))
            for (size_t r = 0; r < table.rows(); ++r)
                _walkRows.push_back(table.cell(r, "walk") == "1");
        show(_index);
    }

private:
    void releaseMesh() {
        if (_renderer && _mesh)
            _renderer->destroyMesh(_mesh);
        _mesh = 0;
    }
    void show(int index) {
        releaseMesh();
        _index = index;
        _error.clear();
        _walkable = 0;
        const ResourceName &e = _entries[size_t(index)];
        setTitle("Walkmeshes: " + resourceName(e.resref, e.type));
        std::vector<uint8_t> bytes;
        if (Error err = _ctx.resources.read(e.resref, e.type, bytes))
            _error = err.message;
        else if (Error err2 = _walk.load(bytes))
            _error = err2.message;
        std::vector<gfx::Vertex> vertices;
        std::vector<uint32_t> indices;
        _bounds = {};
        for (size_t f = 0; f < _walk.faces.size(); ++f) {
            const uint32_t material = _walk.materials[f];
            const bool walk = material < _walkRows.size() && _walkRows[material];
            _walkable += walk;
            // A colour for each material, the same each time.
            const uint32_t hash = material * 2654435761u;
            const float shade = walk ? 1.0f : 0.45f;
            const std::array<float, 3> n = _walk.normals[f];
            const float light = 0.55f + 0.45f * std::max(0.0f, n[0] * 0.32f - n[1] * 0.55f + n[2] * 0.77f);
            for (const uint32_t v : _walk.faces[f]) {
                gfx::Vertex out{};
                for (size_t k = 0; k < 3; ++k) {
                    out.pos[k] = _walk.vertices[v][k];
                    out.normal[k] = n[k];
                }
                out.color[0] = uint8_t(float(96 + (hash >> 8 & 0x7f)) * shade * light);
                out.color[1] = uint8_t(float(96 + (hash >> 16 & 0x7f)) * shade * light);
                out.color[2] = uint8_t(float(96 + (hash >> 24 & 0x7f)) * shade * light);
                out.color[3] = 255;
                indices.push_back(uint32_t(vertices.size()));
                vertices.push_back(out);
                for (size_t k = 0; k < 3; ++k) {
                    _bounds[0][k] = indices.size() == 1 ? out.pos[k] : std::min(_bounds[0][k], out.pos[k]);
                    _bounds[1][k] = indices.size() == 1 ? out.pos[k] : std::max(_bounds[1][k], out.pos[k]);
                }
            }
        }
        _indices = 0;
        if (!vertices.empty() && !_renderer->createMesh(vertices, indices, _mesh))
            _indices = uint32_t(indices.size());
        if (_error.empty() && _walk.faces.empty())
            _error = "no faces";
        _orbit.frame(_bounds);
    }

    std::vector<ResourceName> _entries;
    int _index = 0;
    Walkmesh _walk;
    std::vector<bool> _walkRows; // surfacemat.2da's walk, by row
    size_t _walkable = 0;
    gfx::MeshId _mesh = 0;
    uint32_t _indices = 0;
    std::array<gfx::Vec3, 2> _bounds{};
    Orbit _orbit;
    std::string _error;
};

} // namespace

void Page3D::activate() {
    if (Error err = _ctx.sys.init3D(kFrameW, kFrameH, _renderer)) {
        _renderer = nullptr;
        use2D();
        clear(16, 18, 24);
        text(8, 8, "This page needs 3D rendering, which isn't available:", {255, 120, 120});
        text(8, 8 + font::kLineHeight, err.message);
        _ctx.sys.updateScreen(_ctx.screen);
        setTitle("3D rendering not available");
        return;
    }
    _textures = std::make_unique<TextureCache>(_ctx.resources, *_renderer);
    _overlay.create(kFrameW, kFrameH, PixelFormat::kRGBA32);
    shown();
}

void Page3D::deactivate() {
    _textures.reset();
    _renderer = nullptr;
}

void Page3D::overlay(const std::vector<std::string> &lines, const std::string &error) {
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), uint8_t(0));
    std::vector<std::string> all = lines;
    if (!error.empty())
        all.push_back(error);
    const int lh = font::kLineHeight;
    size_t widest = 0;
    for (const std::string &l : all)
        widest = std::max(widest, font::length(l));
    const int boxW = std::min(kFrameW, int(widest) * font::kAdvance + 8);
    const int boxH = std::min(kFrameH, int(all.size()) * lh + 6);
    for (int y = 0; y < boxH; ++y)
        for (int x = 0; x < boxW; ++x)
            _overlay.row(y)[x * 4 + 3] = 150;
    for (size_t i = 0; i < all.size(); ++i)
        font::drawText(_overlay, 4, 3 + int(i) * lh, all[i],
                       !error.empty() && i + 1 == all.size() ? Color{255, 120, 120} : Color{230, 230, 230});
    _renderer->endFrame(&_overlay);
}

void Orbit::frame(const std::array<gfx::Vec3, 2> &box) {
    float size = 0;
    for (size_t k = 0; k < 3; ++k) {
        centre[k] = (box[0][k] + box[1][k]) / 2;
        size = std::max(size, box[1][k] - box[0][k]);
    }
    distance = std::max(1.0f, size * 1.6f);
}

bool Orbit::handle(const Event &ev) {
    switch (ev.type) {
    case EventType::kMouseDown:
        dragging = true;
        lastX = ev.mouseX;
        lastY = ev.mouseY;
        return true;
    case EventType::kMouseUp:
        dragging = false;
        return true;
    case EventType::kMouseMove:
        if (dragging) {
            yaw -= float(ev.mouseX - lastX) * 0.01f;
            pitch = std::clamp(pitch + float(ev.mouseY - lastY) * 0.01f, -1.5f, 1.5f);
            lastX = ev.mouseX;
            lastY = ev.mouseY;
        }
        return true;
    case EventType::kMouseWheel:
        distance *= ev.wheelY > 0 ? 0.85f : 1.0f / 0.85f;
        return true;
    case EventType::kKeyDown:
        if (ev.key == '+' || ev.key == '=' || ev.key == key::kKpPlus) {
            distance *= 0.85f;
            return true;
        }
        if (ev.key == '-' || ev.key == key::kKpMinus) {
            distance /= 0.85f;
            return true;
        }
        return false;
    default:
        return false;
    }
}

gfx::Mat4 Orbit::viewProj(gfx::Vec3 &eye, float aspect) const {
    const gfx::Vec3 back{maths::cos(pitch) * maths::cos(yaw), maths::cos(pitch) * maths::sin(yaw), maths::sin(pitch)};
    for (size_t k = 0; k < 3; ++k)
        eye[k] = centre[k] + back[k] * distance;
    return gfx::multiply(gfx::perspective(0.9f, aspect, std::max(0.01f, distance / 200), distance * 20 + 100),
                         gfx::lookAlong(eye, {-back[0], -back[1], -back[2]}, {0, 0, 1}));
}

std::unique_ptr<Page> makeModelPage(ViewerContext &ctx) {
    return std::make_unique<ModelPage>(ctx);
}

std::unique_ptr<Page> makeWalkmeshPage(ViewerContext &ctx) {
    return std::make_unique<WalkmeshPage>(ctx);
}

} // namespace reluva::odyssey
