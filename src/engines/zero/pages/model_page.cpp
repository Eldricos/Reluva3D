// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's Models page.

#include "engines/zero/pages/viewers.h"

#include "common/maths.h"
#include "graphics/font.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace reluva::zero {

namespace {

constexpr float kFov = 0.8f;       // radians, up and down
constexpr float kFrameRate = 30;   // frames a second: how fast the game plays them isn't known
constexpr float kDragTurn = 0.01f; // radians a pixel

// A line on the overlay, `color` RGBA.
void drawLine(Surface &to, float x0, float y0, float x1, float y1, const std::array<uint8_t, 4> &color) {
    const int steps = int(std::max({std::abs(x1 - x0), std::abs(y1 - y0), 1.0f}));
    for (int i = 0; i <= std::min(steps, to.w + to.h); ++i) {
        const float part = float(i) / float(steps);
        const int x = int(x0 + (x1 - x0) * part);
        const int y = int(y0 + (y1 - y0) * part);
        if (x >= 0 && y >= 0 && x < to.w && y < to.h)
            std::copy(color.begin(), color.end(), to.row(y) + size_t(x) * 4);
    }
}

} // namespace

ModelPage::ModelPage(ViewerContext &ctx) : Page(ctx), _entries(entriesOf(tag("modl"))) {
}

void ModelPage::activate() {
    _dragging = false;
    if (Error err = _ctx.sys.init3D(kScreenW, kScreenH, _renderer)) {
        _renderer = nullptr;
        use2D();
        font::drawText(_ctx.screen, 4, 4, "The Models page needs 3D drawing: " + err.message, {255, 120, 120});
        return;
    }
    if (_sets.empty())
        for (const CatalogEntry *entry : entriesOf(tag("zaa_"))) {
            LoadedChunk loaded;
            AnimationSet set;
            if (!_ctx.catalog.load(*entry, loaded) && !readAnimations(loaded.chunk(), set))
                _sets.push_back(std::move(set));
        }
    _overlay.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
    show();
}

void ModelPage::deactivate() {
    _model = nullptr;
    _assets.reset();
    _renderer = nullptr;
}

void ModelPage::show() {
    if (!_renderer)
        return;
    _assets = std::make_unique<Assets>(*_renderer, _ctx.catalog);
    const CatalogEntry &entry = *_entries[_index];
    _model = _assets->model(entry.name, entry.file);
    _error.clear();
    setTitle(entry.name);
    findClips();
    resetView();
}

// The animations that share more than half their bones with this model, and
// it with them, those with the fewest others first. The game's own way of choosing goes by the class.
void ModelPage::findClips() {
    _clips.clear();
    _clip = 0;
    _frame = 0;
    if (!_model || _model->skeleton.bones.size() < 2)
        return;
    for (const AnimationSet &set : _sets)
        for (const Animation &animation : set.animations) {
            const size_t shared = animation.bonesIn(_model->skeleton);
            if (shared > 1 && shared * 2 > animation.tracks.size() && shared * 2 > _model->skeleton.bones.size())
                _clips.push_back(
                    {&set, &animation, _model->skeleton.bones.size() + animation.tracks.size() - shared * 2});
        }
    std::stable_sort(_clips.begin(), _clips.end(), [](const Clip &a, const Clip &b) { return a.apart < b.apart; });
}

void ModelPage::resetView() {
    _yaw = 0.5f;
    _pitch = 0.3f;
    _distance = _model ? _model->radius * 2.8f : 1;
}

void ModelPage::handleEvent(const Event &ev) {
    if (!_renderer)
        return;
    constexpr float kZoom = 0.9f;
    if (ev.type == EventType::kMouseWheel) {
        _distance *= ev.wheelY > 0 ? kZoom : 1 / kZoom;
    } else if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        _dragging = ev.type == EventType::kMouseDown;
        _lastX = ev.mouseX;
        _lastY = ev.mouseY;
    } else if (ev.type == EventType::kMouseMove && _dragging) {
        _yaw -= float(ev.mouseX - _lastX) * kDragTurn;
        _pitch = std::clamp(_pitch + float(ev.mouseY - _lastY) * kDragTurn, -1.5f, 1.5f);
        _lastX = ev.mouseX;
        _lastY = ev.mouseY;
    } else if (ev.type == EventType::kKeyDown) {
        const size_t clips = _clips.size() + 1;
        if (ev.key == 'c' || ev.key == 'v') {
            _clip = (_clip + (ev.key == 'v' ? 1 : clips - 1)) % clips;
            _frame = 0;
        } else if (ev.key == ' ') {
            _playing = !_playing;
        } else if (ev.key == 'b') {
            _showBones = !_showBones;
        } else if (ev.key == 'i') {
            _showInfo = !_showInfo;
        } else if (ev.key == 'r') {
            resetView();
        } else if (ev.key == '+' || ev.key == '=') {
            _distance *= kZoom;
        } else if (ev.key == '-') {
            _distance /= kZoom;
        } else {
            Page::handleEvent(ev);
        }
    }
}

void ModelPage::drawInfo(const std::vector<gfx::Mat4> &pose, const gfx::Mat4 &viewProj) {
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), 0);
    if (_showBones && _model) {
        const auto at = [&](size_t bone) {
            const gfx::Mat4 &m = pose[bone];
            const gfx::Vec3 p = gfx::transformPoint(viewProj, {m[12], m[13], m[14]});
            return std::array<float, 2>{(p[0] + 1) * float(kScreenW) / 2, (1 - p[1]) * float(kScreenH) / 2};
        };
        for (size_t i = 0; i < pose.size(); ++i)
            if (const int parent = _model->skeleton.bones[i].parent; parent >= 0) {
                const std::array<float, 2> a = at(i);
                const std::array<float, 2> b = at(size_t(parent));
                drawLine(_overlay, a[0], a[1], b[0], b[1], {255, 230, 0, 255});
            }
    }
    if (!_showInfo)
        return;
    int y = 4;
    const auto line = [&](const std::string &text, Color color) {
        font::drawText(_overlay, 4, y, text, color);
        y += font::kLineHeight;
    };
    line(heading(*_entries[_index]), {150, 200, 255});
    if (!_error.empty())
        line(_error, {255, 120, 120});
    if (_model) {
        size_t triangles = 0;
        for (const ModelSegment &segment : _model->model.segments)
            triangles += segment.indices.size() / 3;
        line(std::to_string(_model->model.segments.size()) + " segments, " + std::to_string(triangles) +
                 " triangles, " + std::to_string(_model->skeleton.bones.size()) + " bones",
             {230, 230, 230});
        char text[120];
        if (_clip) {
            const Clip &clip = _clips[_clip - 1];
            std::snprintf(text, sizeof text, "animation %zu/%zu: %s 0x%08x, frame %.0f of %zu", _clip, _clips.size(),
                          clip.set->name.c_str(), unsigned(clip.animation->name), _frame, clip.animation->frames);
        } else {
            std::snprintf(text, sizeof text, "at rest; %zu animations (C, V)", _clips.size());
        }
        line(text, {230, 230, 230});
        constexpr size_t kMostSegments = 16;
        for (size_t i = 0; i < std::min(_model->parts.size(), kMostSegments); ++i) {
            const ModelSegment &segment = _model->model.segments[i];
            std::snprintf(text, sizeof text, "  %s 0x%x %s%s%s", segment.material.c_str(), unsigned(segment.flags),
                          segment.textures[0].c_str(), segment.bone.empty() ? "" : " on ", segment.bone.c_str());
            line(text, {180, 180, 180});
        }
    }
    for (const std::string &problem : _assets->problems())
        line(problem, {255, 200, 120});
}

void ModelPage::update(uint64_t nowMs) {
    if (!_renderer) {
        present();
        return;
    }
    const float seconds = _lastMs ? std::min(0.1f, float(nowMs - _lastMs) / 1000) : 0;
    _lastMs = nowMs;
    _seconds += seconds;
    std::vector<gfx::Mat4> pose;
    if (_model) {
        pose = _model->rest;
        if (_clip) {
            const Animation &animation = *_clips[_clip - 1].animation;
            if (_playing)
                _frame = std::fmod(_frame + seconds * kFrameRate, float(animation.frames));
            pose = _model->skeleton.pose(animation.locals(_model->skeleton, _frame));
        }
        _error = _assets->bend(*_model, pose).message;
    }
    const gfx::Vec3 back{maths::cos(_pitch) * maths::sin(_yaw), maths::sin(_pitch),
                         maths::cos(_pitch) * maths::cos(_yaw)};
    gfx::Vec3 eye{};
    for (size_t i = 0; i < 3; ++i)
        eye[i] = (_model ? _model->centre[i] : 0) + back[i] * _distance;
    const float radius = _model ? _model->radius : 1;
    const gfx::Mat4 viewProj = gfx::multiply(
        gfx::perspective(kFov, float(kScreenW) / float(kScreenH), _distance * 0.01f, _distance + radius * 4),
        gfx::lookAlong(eye, {-back[0], -back[1], -back[2]}, {0, 1, 0}));
    _renderer->beginFrame(viewProj, eye, {48, 52, 60});
    Light light;
    light.seconds = _seconds;
    if (_model)
        for (const Pass pass : {Pass::kOpaque, Pass::kTranslucent})
            _assets->draw(*_model, gfx::identity(), pose, light, pass);
    drawInfo(pose, viewProj);
    _renderer->endFrame(&_overlay);
}

} // namespace reluva::zero
