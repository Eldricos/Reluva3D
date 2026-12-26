// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's area page (viewers.h): a module's area (area.h), and
// a camera flying through it.

#include "engines/odyssey/pages/area.h"
#include "engines/odyssey/pages/page3d.h"

#include "common/fs.h"
#include "common/maths.h"

#include <algorithm>
#include <set>

namespace reluva::odyssey {

namespace {

constexpr float kPi = 3.14159265f;

// The most shadow-volume vertices a frame (drawShadows).
constexpr size_t kMostVolume = 300000;

class AreaPage : public Page3D {
public:
    explicit AreaPage(ViewerContext &ctx)
        : Page3D(ctx), _modules(modulesIn(ctx.folder)), _scene(ctx.resources, ctx.talk) {}
    bool empty() const override { return _modules.empty(); }
    void deactivate() override {
        if (_renderer) {
            if (_volumeMesh)
                _renderer->destroyMesh(_volumeMesh);
            if (_shadeMesh)
                _renderer->destroyMesh(_shadeMesh);
        }
        _volumeMesh = _shadeMesh = 0;
        _volumeRoom = 0;
        _scene.release();
        _ctx.resources.unloadModule();
        Page3D::deactivate();
    }
    void handleEvent(const Event &ev) override {
        if (!ready())
            return;
        if (ev.type == EventType::kMouseDown) {
            _dragging = true;
            _lastX = ev.mouseX;
            _lastY = ev.mouseY;
        } else if (ev.type == EventType::kMouseUp) {
            _dragging = false;
        } else if (ev.type == EventType::kMouseMove && _dragging) {
            _yaw -= float(ev.mouseX - _lastX) * 0.005f;
            _pitch = std::clamp(_pitch - float(ev.mouseY - _lastY) * 0.005f, -1.5f, 1.5f);
            _lastX = ev.mouseX;
            _lastY = ev.mouseY;
        } else if (ev.type == EventType::kKeyUp) {
            _held.erase(ev.key);
            if (ev.key == key::kLShift || ev.key == key::kRShift)
                _fast = false;
        } else if (ev.type == EventType::kKeyDown) {
            _held.insert(ev.key);
            const int n = int(_modules.size());
            switch (ev.key) {
            case key::kLShift:
            case key::kRShift:
                _fast = true;
                break;
            case key::kLeft:
                show((_index + n - 1) % n);
                break;
            case key::kRight:
                show((_index + 1) % n);
                break;
            case 'o':
                _showObjects = !_showObjects;
                break;
            case 'k':
                _showWalkmeshes = !_showWalkmeshes;
                break;
            case 'v':
                _useVisibility = !_useVisibility;
                break;
            case 'm':
                _reflections = nextReflections(_reflections);
                break;
            case 'f':
                _useFog = !_useFog;
                break;
            case 'g':
                _showGrass = !_showGrass;
                break;
            case 'h':
                _showShadows = !_showShadows;
                break;
            case 'r':
                resetCamera();
                break;
            case 'b':
                overview();
                break;
            default:
                break;
            }
        }
    }
    bool select(std::string_view name) override {
        for (size_t i = 0; i < _modules.size(); ++i)
            if (fs::toLower(_modules[i]) == fs::toLower(std::string(name))) {
                if (ready())
                    show(int(i));
                return true;
            }
        return false;
    }
    void update(uint64_t nowMs) override {
        if (!ready())
            return;
        const float dt = _lastMs ? std::min(0.1f, float(nowMs - _lastMs) / 1000.0f) : 0;
        _lastMs = nowMs;
        _time += dt;
        fly(dt);
        const gfx::Vec3 forward{maths::cos(_pitch) * maths::cos(_yaw), maths::cos(_pitch) * maths::sin(_yaw),
                                maths::sin(_pitch)};
        const gfx::Mat4 viewProj = gfx::multiply(gfx::perspective(1.0f, float(kFrameW) / float(kFrameH), 0.1f, 2000.0f),
                                                 gfx::lookAlong(_eye, forward, {0, 0, 1}));
        const Area::Fog &fog = _scene.fog();
        const bool fogged = _useFog && fog.far > 0;
        // What's past the rooms is in the fog too (guessed).
        _renderer->beginFrame(
            viewProj, _eye,
            fogged ? Color{uint8_t(fog.color[0] * 255), uint8_t(fog.color[1] * 255), uint8_t(fog.color[2] * 255)}
                   : Color{20, 22, 30});
        const Area::Room *inside = _scene.roomAt(_eye);
        const std::vector<std::string> *seen =
            _useVisibility && inside ? _scene.visibility().seenFrom(inside->name) : nullptr;
        DrawOptions roomOptions;
        roomOptions.lit = false;
        roomOptions.reflections = _reflections;
        if (fogged) {
            roomOptions.fogColor = fog.color;
            roomOptions.fogNear = fog.near;
            roomOptions.fogFar = fog.far;
        }
        roomOptions.time = _time;
        const auto axes = cameraAxes(forward);
        roomOptions.cameraRight = axes[0];
        roomOptions.cameraUp = axes[1];
        DrawOptions objectOptions;
        objectOptions.time = _time;
        objectOptions.cameraRight = axes[0];
        objectOptions.cameraUp = axes[1];
        objectOptions.reflections = _reflections;
        objectOptions.fogColor = roomOptions.fogColor;
        objectOptions.fogNear = roomOptions.fogNear;
        objectOptions.fogFar = roomOptions.fogFar;
        size_t drawn = 0;
        for (const Area::Room &r : _scene.rooms()) {
            if (!r.model)
                continue;
            if (_useVisibility && inside && &r != inside &&
                (!seen || std::none_of(seen->begin(), seen->end(),
                                       [&](const std::string &s) { return fs::toLower(s) == fs::toLower(r.name); })))
                continue;
            ++drawn;
            // A room with no lightmaps is lit as the models are.
            roomOptions.lit = !r.lightmapped;
            r.model->pose(-1, _time);
            r.model->draw(*_renderer, placement(r.position, 0.0f), roomOptions);
        }
        // The creatures after the shadows they cast, so the shadows fall
        // on the rooms, doors and placeables only (guessed).
        const auto drawObjects = [&](bool creatures) {
            for (const Area::Placed &p : _scene.placed()) {
                if (p.creature != creatures)
                    continue;
                p.model->pose(p.animation, _time);
                objectOptions.lighting = &p.lighting;
                p.model->draw(*_renderer, p.place, objectOptions);
                if (p.head) {
                    p.head->pose(p.head->findAnimation("pause1"), _time);
                    p.head->draw(*_renderer, gfx::multiply(p.place, p.model->nodeMatrix(p.hook)), objectOptions);
                }
            }
        };
        if (_showObjects) {
            drawObjects(false);
            if (_showShadows && _renderer->hasStencil())
                drawShadows(forward, axes);
            drawObjects(true);
        }
        if (_showGrass)
            for (const Area::WalkmeshMesh &g : _scene.grass()) {
                gfx::DrawCall call;
                call.mesh = g.mesh;
                call.indexCount = g.indices;
                call.texture = _scene.grassTexture();
                // Lit by the area's ambient, doubled (guessed): the ARE's
                // Grass_Ambient and Grass_Diffuse are 0 in every area.
                call.color = {std::min(1.0f, _scene.ambient()[0] * 2), std::min(1.0f, _scene.ambient()[1] * 2),
                              std::min(1.0f, _scene.ambient()[2] * 2), 1};
                call.state.cull = gfx::Cull::kNone;
                call.state.alphaTest = gfx::AlphaTest::kGe128;
                call.fogColor = roomOptions.fogColor;
                call.fogNear = roomOptions.fogNear;
                call.fogFar = roomOptions.fogFar;
                _renderer->draw(call);
            }
        if (_showWalkmeshes)
            for (const Area::WalkmeshMesh &w : _scene.walkmeshes()) {
                gfx::DrawCall call;
                call.mesh = w.mesh;
                call.indexCount = w.indices;
                call.rgbSource = gfx::ColorSource::kVertex;
                call.alphaSource = gfx::ColorSource::kVertex;
                call.state.cull = gfx::Cull::kNone;
                call.state.src = gfx::Blend::kSrcAlpha;
                call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
                call.state.depthWrite = false;
                call.state.depthBias = true;
                _renderer->draw(call);
            }
        std::vector<std::string> lines;
        lines.push_back(_modules[size_t(_index)] + "  (" + std::to_string(_index + 1) + "/" +
                        std::to_string(_modules.size()) + ")  area " + _scene.area() +
                        (_scene.name().empty() ? "" : ": " + _scene.name()));
        lines.push_back(std::to_string(_scene.rooms().size()) + " rooms (" + std::to_string(drawn) + " drawn" +
                        (inside ? ", in " + inside->name : "") + "), " + std::to_string(_scene.placed().size()) +
                        " objects, " + std::to_string(_textures->missing()) + " textures not found");
        const std::vector<std::string> &problems = _scene.problems();
        for (size_t i = 0; i < problems.size() && i < 6; ++i)
            lines.push_back(problems[i]);
        if (problems.size() > 6)
            lines.push_back("and " + std::to_string(problems.size() - 6) + " more");
        lines.push_back(
            "Left/Right: module   drag: look   W/A/S/D/Q/E: move (Shift: faster)   R: where the player comes in   B: from above");
        lines.push_back(std::string("O: objects (") + (_showObjects ? "on" : "off") + ")   K: walkmeshes (" +
                        (_showWalkmeshes ? "on" : "off") + ")   V: only the rooms seen (" +
                        (_useVisibility ? "on" : "off") + ")   M: reflections (" + reflectionsName(_reflections) +
                        ")   F: fog (" +
                        (fog.far <= 0 ? "none"
                         : _useFog    ? "on"
                                      : "off") +
                        ")   G: grass (" +
                        (_scene.grass().empty() ? "none"
                         : _showGrass           ? "on"
                                                : "off") +
                        ")   H: shadows (" +
                        (!_renderer->hasStencil() ? "none"
                         : _showShadows           ? "on"
                                                  : "off") +
                        ")");
        overlay(lines, _scene.error());
    }

protected:
    void shown() override { show(_index); }

private:
    // The objects' shadows: their volumes counted in the stencil, then a
    // quad just before the eye darkening what they cover, by half
    // (guessed). The volumes end 5 cm under each object's feet (guessed:
    // the game stops its volumes at a plane, drawing.md).
    void drawShadows(const gfx::Vec3 &forward, const std::array<gfx::Vec3, 2> &axes) {
        using Mode = gfx::Renderer3D::StencilMode;
        _volume.clear();
        // Only creatures (guessed): their models have meshes that cast and
        // aren't drawn, made for it (drawing.md); doors cast on themselves.
        // The nearest first, until the volumes hold kMostVolume vertices:
        // much more than that crashed Mesa's software Vulkan (seen).
        std::vector<std::pair<float, const Area::Placed *>> casters;
        for (const Area::Placed &p : _scene.placed())
            if (p.creature && p.lighting.casts) {
                const float dx = p.place[12] - _eye[0];
                const float dy = p.place[13] - _eye[1];
                const float dz = p.place[14] - _eye[2];
                casters.emplace_back(dx * dx + dy * dy + dz * dz, &p);
            }
        std::stable_sort(casters.begin(), casters.end(),
                         [](const auto &a, const auto &b) { return a.first < b.first; });
        for (const auto &[distance, caster] : casters) {
            if (_volume.size() >= kMostVolume)
                break;
            const Area::Placed &p = *caster;
            const float floor = p.place[14] - 0.05f;
            p.model->shadowVolume(p.place, p.lighting.shadowFrom, floor, _volume);
            if (p.head)
                p.head->shadowVolume(gfx::multiply(p.place, p.model->nodeMatrix(p.hook)), p.lighting.shadowFrom, floor,
                                     _volume);
        }
        if (_volume.empty())
            return;
        // Both meshes filled before either is drawn: an upload after a big
        // volume's draw is what crashed Mesa's software Vulkan (seen).
        std::vector<gfx::Vertex> quad(4);
        for (int corner = 0; corner < 4; ++corner) {
            const float sx = (corner & 1) ? 1.0f : -1.0f;
            const float sy = corner >= 2 ? 1.0f : -1.0f;
            for (size_t k = 0; k < 3; ++k)
                quad[size_t(corner)].pos[k] = _eye[k] + forward[k] * 0.2f + axes[0][k] * sx + axes[1][k] * sy;
        }
        if (!_shadeMesh && _renderer->createMesh(quad, {0, 1, 3, 0, 3, 2}, _shadeMesh))
            _shadeMesh = 0;
        const bool shade = _shadeMesh && !_renderer->setMeshVertices(_shadeMesh, quad);

        if (_volume.size() > _volumeRoom) {
            if (_volumeMesh)
                _renderer->destroyMesh(_volumeMesh);
            _volumeMesh = 0;
            _volumeRoom = std::max(_volume.size(), _volumeRoom * 2);
            std::vector<uint32_t> indices(_volumeRoom);
            for (size_t i = 0; i < indices.size(); ++i)
                indices[i] = uint32_t(i);
            if (_renderer->createMesh(std::vector<gfx::Vertex>(_volumeRoom), indices, _volumeMesh)) {
                _volumeMesh = 0;
                _volumeRoom = 0;
                return;
            }
        }
        const size_t count = _volume.size();
        _volume.resize(_volumeRoom);
        if (_renderer->setMeshVertices(_volumeMesh, _volume))
            return;
        gfx::DrawCall volume;
        volume.mesh = _volumeMesh;
        volume.indexCount = uint32_t(count);
        volume.state.src = gfx::Blend::kZero;
        volume.state.dst = gfx::Blend::kOne;
        volume.state.depthWrite = false;
        volume.state.cull = gfx::Cull::kNone;
        _renderer->setStencilMode(Mode::kVolume);
        _renderer->draw(volume);

        if (shade) {
            gfx::DrawCall darken;
            darken.mesh = _shadeMesh;
            darken.indexCount = 6;
            darken.color = {0, 0, 0, _scene.shadowOpacity()};
            darken.state.src = gfx::Blend::kSrcAlpha;
            darken.state.dst = gfx::Blend::kOneMinusSrcAlpha;
            darken.state.depthTest = false;
            darken.state.depthWrite = false;
            darken.state.cull = gfx::Cull::kNone;
            _renderer->setStencilMode(Mode::kShadowed);
            _renderer->draw(darken);
        }
        _renderer->setStencilMode(Mode::kNone);
    }

    void show(int index) {
        _index = index;
        setTitle("Areas: " + _modules[size_t(index)]);
        _scene.load(_modules[size_t(index)], *_renderer, *_textures);
        resetCamera();
    }

    // Where the player comes in, at a person's eyes (guessed: 1.7), facing
    // the way they do; from above if the module gives no place.
    void resetCamera() {
        const gfx::Vec3 &at = _scene.entry();
        const std::array<float, 2> &facing = _scene.entryFacing();
        if (at[0] == 0 && at[1] == 0 && at[2] == 0) {
            overview();
            return;
        }
        _eye = {at[0], at[1], at[2] + 1.7f};
        _yaw = facing[0] == 0 && facing[1] == 0 ? 0.0f : maths::atan2(facing[1], facing[0]);
        _pitch = -0.1f;
    }

    // Above the middle of the rooms one can walk in, looking down across
    // them: a sky room is far bigger than the area (m13aa_99z's).
    void overview() {
        const std::array<gfx::Vec3, 2> box = _scene.walkableBox();
        const float across = std::max(box[1][0] - box[0][0], box[1][1] - box[0][1]);
        _eye = {(box[0][0] + box[1][0]) / 2, box[0][1] - across * 0.2f, box[1][2] + across * 0.4f + 5};
        _yaw = kPi / 2;
        _pitch = -0.7f;
    }

    void fly(float dt) {
        const float speed = (_fast ? 40.0f : 10.0f) * dt;
        const gfx::Vec3 ahead{maths::cos(_yaw), maths::sin(_yaw), 0};
        const gfx::Vec3 side{maths::sin(_yaw), -maths::cos(_yaw), 0};
        const auto held = [&](uint32_t k) { return _held.count(k) > 0; };
        for (size_t k = 0; k < 3; ++k) {
            _eye[k] += ahead[k] * speed * float(held('w') - held('s'));
            _eye[k] += side[k] * speed * float(held('d') - held('a'));
        }
        _eye[2] += speed * float(held('e') - held('q'));
    }

    std::vector<std::string> _modules;
    int _index = 0;
    Area _scene;
    gfx::Vec3 _eye{};
    float _yaw = 0;
    float _pitch = 0;
    float _time = 0;
    uint64_t _lastMs = 0;
    bool _dragging = false;
    bool _fast = false;
    int _lastX = 0;
    int _lastY = 0;
    std::set<uint32_t> _held;
    bool _showObjects = true;
    bool _showWalkmeshes = false;
    bool _useVisibility = false;
    Reflections _reflections = Reflections::kOneMinusAlpha;
    bool _useFog = true;
    bool _showGrass = true;
    bool _showShadows = true;
    std::vector<gfx::Vertex> _volume; // this frame's shadow volumes
    gfx::MeshId _volumeMesh = 0;
    size_t _volumeRoom = 0; // the vertices _volumeMesh holds
    gfx::MeshId _shadeMesh = 0;
};

} // namespace

std::unique_ptr<Page> makeAreaPage(ViewerContext &ctx) {
    return std::make_unique<AreaPage>(ctx);
}

} // namespace reluva::odyssey
