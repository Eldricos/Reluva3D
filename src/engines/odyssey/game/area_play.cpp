// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/area_play.h"

#include "engines/odyssey/kotor/chargen.h"
#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/resources.h"

#include "common/maths.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace reluva::odyssey {

namespace {

constexpr float kRadiansPerDegree = 3.14159265f / 180;

// What the camera turns about stands this far above the player's feet,
// before the style's HEIGHT (guessed: the program's own part, the
// camera's +0x6c at 0x6324ee, isn't traced).
constexpr float kPivotHeight = 1.0f;

} // namespace

CameraPlace followCamera(const Area::CameraStyle &style, const gfx::Vec3 &feet, float yaw) {
    const float pitch = style.pitch * kRadiansPerDegree;
    CameraPlace c;
    const float across = maths::sin(pitch);
    c.forward = {maths::cos(yaw) * across, maths::sin(yaw) * across, -maths::cos(pitch)};
    const gfx::Vec3 pivot{feet[0], feet[1], feet[2] + kPivotHeight + style.height};
    for (size_t k = 0; k < 3; ++k)
        c.eye[k] = pivot[k] - c.forward[k] * style.distance;
    return c;
}

Error AreaPlay::open(kotor::Resources &resources, const TalkTable *talk, gfx::Renderer3D &renderer,
                     const std::string &module, int width, int height, std::vector<int> keys, PlayerLook look) {
    close();
    _renderer = &renderer;
    _width = width;
    _height = height;
    _keys = std::move(keys);
    _textures = std::make_unique<TextureCache>(resources, renderer);
    _area = std::make_unique<Area>(resources, talk);
    _area->load(module, renderer, *_textures);
    if (!_area->error().empty()) {
        const std::string why = module + ": " + _area->error();
        close();
        return Error::fail(why);
    }
    _view = std::make_unique<AreaView>(renderer);
    _feet = _area->entry();
    const std::array<float, 2> &facing = _area->entryFacing();
    _yaw = facing[0] == 0 && facing[1] == 0 ? 0.0f : maths::atan2(facing[1], facing[0]);
    _time = 0;
    _camera = followCamera(_area->cameraStyle(), _feet, _yaw);
    // The player in nothing but the body's first variation, as the Endar
    // Spire starts them (guessed until equipment is worn: phase 10).
    _player[0] = {};
    if (look.portrait >= 0) {
        const std::string row = _area->cell("portraits", look.portrait, kotor::appearanceColumn(look.classRow));
        if (!row.empty())
            _player[0] = _area->creature(std::atoi(row.c_str()), 1, 1, _feet, _yaw);
        _player[0].lighting = _area->lightingAt({_feet[0], _feet[1], _feet[2] + 1});
    }
    return Error::success();
}

void AreaPlay::close() {
    _view.reset();
    _area.reset();
    _textures.reset();
    _down.clear();
}

bool AreaPlay::held(const char *action) const {
    const std::vector<kotor::ControlAction> &table = kotor::controlTable();
    for (size_t i = 0; i < table.size() && i < _keys.size(); ++i)
        if (std::strcmp(table[i].id, action) == 0 && std::strcmp(table[i].context, "play") == 0)
            return std::find(_down.begin(), _down.end(), _keys[i]) != _down.end();
    return false;
}

void AreaPlay::event(const Event &ev) {
    const int code = ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp ? kotor::eventKey(ev.key) : -1;
    if (code < 0)
        return;
    if (ev.type == EventType::kKeyDown && std::find(_down.begin(), _down.end(), code) == _down.end())
        _down.push_back(code);
    else if (ev.type == EventType::kKeyUp)
        _down.erase(std::remove(_down.begin(), _down.end(), code), _down.end());
}

void AreaPlay::update(float seconds) {
    if (!_area)
        return;
    _time += seconds;
    // Pan Camera Left and Right turn it about the player at the style's
    // ROTATION a second (guessed).
    const float turn = float(int(held("camera_left")) - int(held("camera_right")));
    _yaw += turn * _area->cameraStyle().rotation * kRadiansPerDegree * seconds;
    _camera = followCamera(_area->cameraStyle(), _feet, _yaw);
}

void AreaPlay::draw() {
    if (!_area || !_view)
        return;
    // VIEWANGLE taken as the height's angle (guessed).
    const float fov = _area->cameraStyle().viewAngle * kRadiansPerDegree;
    const gfx::Mat4 viewProj =
        gfx::multiply(gfx::perspective(fov, float(_width) / float(std::max(1, _height)), 0.1f, 2000.0f),
                      gfx::lookAlong(_camera.eye, _camera.forward, {0, 0, 1}));
    _view->draw(*_area, viewProj, _camera.eye, _camera.forward, _time, AreaViewOptions{}, _player);
}

} // namespace reluva::odyssey
