// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's Maps page.

#include "engines/zero/pages/viewers.h"

#include "common/maths.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>

namespace reluva::zero {

namespace {

constexpr float kFov = 1.0f; // radians, up and down
constexpr float kNear = 0.3f;
constexpr float kFar = 6000;
constexpr float kSpeed = 25; // metres a second
constexpr float kFaster = 5; // with Shift
constexpr float kLook = 0.005f;

enum : uint32_t { kForward = 1, kBack = 2, kLeft = 4, kRight = 8, kUp = 16, kDown = 32, kFast = 64 };

uint32_t moveKey(uint32_t k) {
    switch (k) {
    case 'w':
        return kForward;
    case 's':
        return kBack;
    case 'a':
        return kLeft;
    case 'd':
        return kRight;
    case 'e':
        return kUp;
    case 'q':
        return kDown;
    case key::kLShift:
    case key::kRShift:
        return kFast;
    default:
        return 0;
    }
}

} // namespace

MapPage::MapPage(ViewerContext &ctx) : Page(ctx), _files(mapFiles(ctx.catalog)) {
}

void MapPage::activate() {
    _keys = 0;
    _dragging = false;
    if (Error err = _ctx.sys.init3D(kScreenW, kScreenH, _renderer)) {
        _renderer = nullptr;
        use2D();
        font::drawText(_ctx.screen, 4, 4, "The Maps page needs 3D drawing: " + err.message, {255, 120, 120});
        return;
    }
    _overlay.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
    _scene = std::make_unique<MapScene>(*_renderer, _ctx.catalog);
    show();
}

void MapPage::deactivate() {
    _sounds.reset();
    _player.reset();
    _scene.reset();
    _renderer = nullptr;
}

void MapPage::show() {
    if (!_scene)
        return;
    _error = _scene->load(_files[_index]).message;
    setTitle(_ctx.catalog.files()[_files[_index]]);
    resetView();
    loadSounds();
}

// As in the Civil War's battles, or where there are none, the Clone Wars'.
void MapPage::loadSounds() {
    _sounds.reset();
    _player = std::make_unique<SoundPlayer>(_ctx.mixer);
    const std::string map = std::filesystem::path(_ctx.catalog.files()[_files[_index]]).stem().string();
    if (swbf::learnMapSounds(*_player, _ctx.catalog, _ctx.data, map, swbf::Era::kCivilWar) ||
        swbf::learnMapSounds(*_player, _ctx.catalog, _ctx.data, map, swbf::Era::kCloneWars))
        _sounds = std::make_unique<swbf::MapSounds>(*_player,
                                                    swbf::mapSoundsOf(_scene->world(), _ctx.catalog, _files[_index]));
}

void MapPage::resetView() {
    constexpr float kAbove = 40;
    _eye = _scene->middle();
    _eye[1] += kAbove;
    _yaw = 0;
    _pitch = -0.3f;
}

void MapPage::handleEvent(const Event &ev) {
    if (!_scene)
        return;
    if (ev.type == EventType::kKeyUp) {
        _keys &= ~moveKey(ev.key);
    } else if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        _dragging = ev.type == EventType::kMouseDown;
        _lastX = ev.mouseX;
        _lastY = ev.mouseY;
    } else if (ev.type == EventType::kMouseMove && _dragging) {
        _yaw -= float(ev.mouseX - _lastX) * kLook;
        _pitch = std::clamp(_pitch - float(ev.mouseY - _lastY) * kLook, -1.5f, 1.5f);
        _lastX = ev.mouseX;
        _lastY = ev.mouseY;
    } else if (ev.type == EventType::kKeyDown) {
        _keys |= moveKey(ev.key);
        if (ev.key == 'g')
            _shown.ground = !_shown.ground;
        else if (ev.key == 'o')
            _shown.objects = !_shown.objects;
        else if (ev.key == 'v')
            _shown.plants = !_shown.plants;
        else if (ev.key == 'u')
            _shown.water = !_shown.water;
        else if (ev.key == 'k')
            _shown.sky = !_shown.sky;
        else if (ev.key == 'f')
            _shown.fog = !_shown.fog;
        else if (ev.key == 'm')
            _player->setEnabled(!_player->isEnabled());
        else if (ev.key == 'i')
            _showInfo = !_showInfo;
        else if (ev.key == 'r')
            resetView();
        else
            Page::handleEvent(ev);
    }
}

void MapPage::drawInfo() {
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), 0);
    if (!_showInfo && _error.empty())
        return;
    const World &world = _scene->world();
    int y = 4;
    const auto line = [&](const std::string &text, Color color) {
        font::drawText(_overlay, 4, y, text, color);
        y += font::kLineHeight;
    };
    line(world.name + "  (" + std::to_string(_index + 1) + "/" + std::to_string(count()) + ")  " +
             _ctx.catalog.files()[_files[_index]],
         {150, 200, 255});
    if (!_error.empty())
        line(_error, {255, 120, 120});
    char text[160];
    std::snprintf(text, sizeof text, "%zu things placed, %zu with a model; %zu regions, %zu barriers, %zu hints",
                  world.objects.size(), _scene->drawn(), world.regions.size(), world.barriers.size(),
                  world.hints.size());
    line(text, {230, 230, 230});
    std::snprintf(text, sizeof text, "at %.0f %.0f %.0f, with %zu of its own sounds heard", _eye[0], _eye[1], _eye[2],
                  _sounds ? _sounds->heard() : 0);
    line(text, {230, 230, 230});
    constexpr size_t kMostProblems = 8;
    size_t shown = 0;
    for (const std::string &problem : _scene->problems())
        if (shown++ < kMostProblems)
            line(problem, {255, 200, 120});
}

void MapPage::update(uint64_t nowMs) {
    if (!_scene) {
        present();
        return;
    }
    const float seconds = _lastMs ? std::min(0.1f, float(nowMs - _lastMs) / 1000) : 0;
    _lastMs = nowMs;
    _seconds += seconds;
    const gfx::Vec3 forward{-maths::cos(_pitch) * maths::sin(_yaw), maths::sin(_pitch),
                            -maths::cos(_pitch) * maths::cos(_yaw)};
    const gfx::Vec3 right{maths::cos(_yaw), 0, -maths::sin(_yaw)};
    const gfx::Vec3 up{maths::sin(_pitch) * maths::sin(_yaw), maths::cos(_pitch),
                       maths::sin(_pitch) * maths::cos(_yaw)};
    const gfx::Vec3 back{-forward[0], -forward[1], -forward[2]};
    const float step = kSpeed * (_keys & kFast ? kFaster : 1) * seconds;
    const auto way = [&](uint32_t to, uint32_t from) {
        return step * (float((_keys & to) != 0) - float((_keys & from) != 0));
    };
    for (size_t i = 0; i < 3; ++i)
        _eye[i] += forward[i] * way(kForward, kBack) + right[i] * way(kRight, kLeft);
    _eye[1] += way(kUp, kDown);
    if (_sounds)
        _sounds->update({_eye, right, {}});
    _player->update(seconds);

    const gfx::Mat4 viewProj = gfx::multiply(gfx::perspective(kFov, float(kScreenW) / float(kScreenH), kNear, kFar),
                                             gfx::lookAlong(_eye, forward, {0, 1, 0}));
    _renderer->beginFrame(viewProj, _eye, _scene->farColor());
    _scene->air().update(seconds, _eye, {right, up, back});
    _scene->draw(_eye, {right, up, back}, _shown, _seconds);
    drawInfo();
    _renderer->endFrame(&_overlay);
}

} // namespace reluva::zero
