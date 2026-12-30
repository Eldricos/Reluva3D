// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/area_play.h"

#include "engines/odyssey/kotor/chargen.h"
#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/resources.h"

#include "common/maths.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace reluva::odyssey {

namespace {

constexpr float kRadiansPerDegree = 3.14159265f / 180;

// What the camera turns about stands this far above the player's feet,
// before the style's HEIGHT (guessed: the program's own part, the
// camera's +0x6c at 0x6324ee, isn't traced).
constexpr float kPivotHeight = 1.0f;

float number(const std::string &text, float otherwise) {
    float f = 0;
    return std::from_chars(text.data(), text.data() + text.size(), f).ec == std::errc() ? f : otherwise;
}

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
    _facing = _yaw;
    // creaturespeed.2da's PLAYER row, the first (inferred: by its name; a
    // creature's MOVERATE names its row, 0x5a5100).
    _runRate = number(_area->cell("creaturespeed", 0, "runrate"), 5.4f);
    _runDistance = 0;
    _rest = _run = -1;
    _door = -1;
    if (look.portrait >= 0) {
        const std::string row = _area->cell("portraits", look.portrait, kotor::appearanceColumn(look.classRow));
        if (!row.empty()) {
            const int appearance = std::atoi(row.c_str());
            _player[0] = _area->creature(appearance, 1, 1, _feet, _facing);
            _runDistance = number(_area->cell("appearance", appearance, "rundist"), 0);
        }
        if (_player[0].model) {
            _rest = _player[0].model->findAnimation("pause1");
            _run = _player[0].model->findAnimation("run");
        }
        placePlayer();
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
    if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
        click(ev.mouseX, ev.mouseY);
        return;
    }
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
    walk(seconds);
    _area->update(seconds);
    // Pan Camera Left and Right turn it about the player at the style's
    // ROTATION a second (guessed).
    const float turn = float(int(held("camera_left")) - int(held("camera_right")));
    _yaw += turn * _area->cameraStyle().rotation * kRadiansPerDegree * seconds;
    _camera = followCamera(_area->cameraStyle(), _feet, _yaw);
}

// The ray from the eye through the pixel, by the view's angle; a closed
// door it meets is run to, to the use point on the player's side, and
// opened there (guessed: the program's clicking isn't traced).
void AreaPlay::click(int x, int y) {
    if (!_area || _width <= 0 || _height <= 0)
        return;
    const gfx::Vec3 &f = _camera.forward;
    gfx::Vec3 right{f[1], -f[0], 0};
    const float r = std::sqrt(right[0] * right[0] + right[1] * right[1]);
    if (r == 0)
        return;
    right = {right[0] / r, right[1] / r, 0};
    const gfx::Vec3 up{right[1] * f[2] - right[2] * f[1], right[2] * f[0] - right[0] * f[2],
                       right[0] * f[1] - right[1] * f[0]};
    const float half = maths::tan(_area->cameraStyle().viewAngle * kRadiansPerDegree / 2);
    const float across = (2.0f * (float(x) + 0.5f) / float(_width) - 1) * half * float(_width) / float(_height);
    const float down = (1 - 2.0f * (float(y) + 0.5f) / float(_height)) * half;
    const gfx::Vec3 ray{f[0] + right[0] * across + up[0] * down, f[1] + right[1] * across + up[1] * down,
                        f[2] + right[2] * across + up[2] * down};
    const int door = _area->doorAt(_camera.eye, ray);
    if (door < 0)
        return;
    const Area::Door &d = _area->doors()[size_t(door)];
    const auto away = [&](const std::array<float, 3> &p) {
        return (p[0] - _feet[0]) * (p[0] - _feet[0]) + (p[1] - _feet[1]) * (p[1] - _feet[1]);
    };
    _door = door;
    _goal = away(d.uses[0]) <= away(d.uses[1]) ? d.uses[0] : d.uses[1];
    // Given up on after as long as the run would take twice over (guessed).
    _goalLeft = 2 * std::sqrt(away(_goal)) / std::max(0.1f, _runRate) + 0.5f;
}

// Move Forward and Backwards run along the camera's way, Move Left and
// Right across it, the player turned to the way they go, at the run rate;
// with none held, toward a door clicked, opening it once there or once
// they can get no nearer, within a quarter of a metre (guessed).
void AreaPlay::walk(float seconds) {
    Area::Placed &p = _player[0];
    const float ahead = float(int(held("forward")) - int(held("backward")));
    const float across = float(int(held("right")) - int(held("left")));
    if (ahead != 0 || across != 0) {
        _door = -1;
        step(maths::cos(_yaw) * ahead + maths::sin(_yaw) * across, maths::sin(_yaw) * ahead - maths::cos(_yaw) * across,
             seconds);
        return;
    }
    if (_door >= 0) {
        const float x = _goal[0] - _feet[0];
        const float y = _goal[1] - _feet[1];
        const float away = std::sqrt(x * x + y * y);
        _goalLeft -= seconds;
        if (away > 0.25f && _goalLeft > 0) {
            step(x, y, std::min(seconds, away / std::max(0.1f, _runRate)));
            return;
        }
        // Turned to the door as it opens.
        const std::array<float, 3> &at = _area->doors()[size_t(_door)].position;
        if (at[0] != _feet[0] || at[1] != _feet[1])
            _facing = maths::atan2(at[1] - _feet[1], at[0] - _feet[0]);
        _area->openDoor(_door);
        _door = -1;
        placePlayer();
    }
    if (p.animation != _rest) {
        p.animation = _rest;
        p.animationTime = 0;
    }
    p.animationTime += seconds;
}

// A run of `seconds` the way (x, y), kept on the walkmesh and off doors
// and placeables: a step onto no walkable face, or into an obstacle, is
// tried along x and y alone, else not taken (guessed: the program's
// moving isn't traced).
void AreaPlay::step(float x, float y, float seconds) {
    Area::Placed &p = _player[0];
    const float length = std::sqrt(x * x + y * y);
    if (length == 0)
        return;
    const float step = _runRate * seconds / length;
    _facing = maths::atan2(y, x);
    const std::array<std::array<float, 2>, 3> tries{{{x * step, y * step}, {x * step, 0}, {0, y * step}}};
    for (const auto &t : tries) {
        if (t[0] == 0 && t[1] == 0)
            continue;
        const std::optional<float> ground = _area->groundAt(_feet[0] + t[0], _feet[1] + t[1], _feet[2]);
        if (ground && !_area->blocked(_feet, {_feet[0] + t[0], _feet[1] + t[1], *ground})) {
            _feet = {_feet[0] + t[0], _feet[1] + t[1], *ground};
            break;
        }
    }
    // The run played a loop each `rundist` gone (guessed).
    if (p.animation != _run) {
        p.animation = _run;
        p.animationTime = 0;
    }
    const float loop = _run >= 0 && p.model ? p.model->animations()[size_t(_run)].animation->length : 0;
    p.animationTime += _runDistance > 0 && loop > 0 ? seconds * _runRate * loop / _runDistance : seconds;
    placePlayer();
}

void AreaPlay::placePlayer() {
    Area::Placed &p = _player[0];
    if (!p.model)
        return;
    // The models look along +y at rest (guessed, as Area::creature).
    p.place = placement(_feet, _facing - 3.14159265f / 2);
    p.lighting = _area->lightingAt({_feet[0], _feet[1], _feet[2] + 1});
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
