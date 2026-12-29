// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's area page (viewers.h): a module's area (area.h), and
// a camera flying through it.

#include "engines/odyssey/render/area.h"
#include "engines/odyssey/render/area_view.h"
#include "engines/odyssey/pages/page3d.h"

#include "common/fs.h"
#include "common/maths.h"

#include <algorithm>
#include <memory>
#include <set>

namespace reluva::odyssey {

namespace {

constexpr float kPi = 3.14159265f;

class AreaPage : public Page3D {
public:
    explicit AreaPage(ViewerContext &ctx)
        : Page3D(ctx), _modules(modulesIn(ctx.folder)), _scene(ctx.resources, ctx.talk) {}
    bool empty() const override { return _modules.empty(); }
    void deactivate() override {
        _view.reset();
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
        AreaViewOptions options;
        options.objects = _showObjects;
        options.walkmeshes = _showWalkmeshes;
        options.visibility = _useVisibility;
        options.reflections = _reflections;
        options.fog = _useFog;
        options.grass = _showGrass;
        options.shadows = _showShadows;
        const AreaViewDrawn drawn = _view->draw(_scene, viewProj, _eye, forward, _time, options);
        const Area::Room *inside = drawn.inside;
        const Area::Fog &fog = _scene.fog();
        std::vector<std::string> lines;
        lines.push_back(_modules[size_t(_index)] + "  (" + std::to_string(_index + 1) + "/" +
                        std::to_string(_modules.size()) + ")  area " + _scene.area() +
                        (_scene.name().empty() ? "" : ": " + _scene.name()));
        lines.push_back(std::to_string(_scene.rooms().size()) + " rooms (" + std::to_string(drawn.rooms) + " drawn" +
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
    void show(int index) {
        if (!_view)
            _view = std::make_unique<AreaView>(*_renderer);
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
    Reflections _reflections = Reflections::kMixed;
    bool _useFog = true;
    bool _showGrass = true;
    bool _showShadows = true;
    std::unique_ptr<AreaView> _view; // while shown
};

} // namespace

std::unique_ptr<Page> makeAreaPage(ViewerContext &ctx) {
    return std::make_unique<AreaPage>(ctx);
}

} // namespace reluva::odyssey
