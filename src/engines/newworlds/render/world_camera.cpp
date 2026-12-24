// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The world view's cameras (world_view.h): the map pages' free one, and
// the game's (docs/engines/newworlds/systems/camera.md#cameras).

#include "common/events.h"
#include "common/maths.h"
#include "engines/newworlds/render/view3d.h"
#include "engines/newworlds/render/world_view.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace reluva::newworlds {

namespace {

constexpr float kTileSize = 8192; // ground models span -4096..4096 in x and y
constexpr float kBlockSize = 2 * kTileSize;
constexpr float kPi = 3.14159265f;
constexpr float kMaxPitch = 89.0f * kPi / 180.0f;
constexpr float kKeyTurn = 10.0f * kPi / 180.0f;

struct ViewShape {
    float distance;
    float pitch;
};
// The game's isometric cameras (docs/engines/newworlds/systems/camera.md#cameras): F2 28000 units up and
// F3 15000, both looking 45 degrees down (so that far from their target
// times the square root of two).
constexpr ViewShape kBirdsEye{28000.0f * 1.41421356f, 45.0f * kPi / 180.0f};
constexpr ViewShape kClose{15000.0f * 1.41421356f, 45.0f * kPi / 180.0f};
// F1 (docs/engines/newworlds/systems/camera.md#cameras): 2000 units up, looking level; it tilts only a
// little (the game's 512 of 65536 a turn each way).
constexpr ViewShape kFirstPerson{2000.0f, 0.0f};
constexpr float kEyeHeight = 2000;
constexpr float kEyeTilt = 512.0f / 65536 * 2 * kPi;
} // namespace

void WorldView::lookAt(int a, int b, bool ground) {
    resetView();
    if (a >= 0 && b >= 0) {
        // Row first: the second number is the column, along x.
        _targetX = float(b) / 8 * kBlockSize;
        _targetY = float(a) / 8 * kBlockSize;
        _targetZ = groundHeight(_targetX, _targetY); // the place, not the ground under a hill
        _distance = (ground ? 3.0f : 16.0f) * kBlockSize;
    }
    _pitch = (ground ? 22.0f : 60.0f) * kPi / 180.0f;
    _dirty = true;
}

void WorldView::pan(float right, float forward) {
    const float fx = -maths::sin(_yaw);
    const float fy = maths::cos(_yaw);
    _locked = _following = false;
    centreOn(_targetX + fx * forward + fy * right, _targetY + fy * forward - fx * right);
}

void WorldView::cameraPosition(int &a, int &b) const {
    a = std::clamp(int(_targetY / kBlockSize * 8), 0, std::max(0, _map.height * 8 - 1));
    b = std::clamp(int(_targetX / kBlockSize * 8), 0, std::max(0, _map.width * 8 - 1));
}

float WorldView::heading() const {
    float d = std::fmod(_yaw * 180.0f / kPi, 360.0f);
    return d < 0 ? d + 360.0f : d;
}

void WorldView::resetView() {
    _targetX = float(_map.width) * kBlockSize / 2;
    _targetY = float(_map.height) * kBlockSize / 2;
    _targetZ = 0;
    _yaw = 0, _roll = 0;
    _pitch = 50.0f * kPi / 180.0f;
    _distance = std::max(1.0f, float(std::max(_map.width, _map.height)) * kBlockSize * 0.9f);
    _dirty = true;
}

void WorldView::setView(View v) {
    _view = v;
    const ViewShape &s = v == View::kClose ? kClose : v == View::kFirstPerson ? kFirstPerson : kBirdsEye;
    _distance = s.distance;
    _camZoom = 1; // (each view's preset: zoom 1000, 0x5d53b0)
    _pitch = s.pitch;
    _targetZ = groundHeight(_targetX, _targetY) + (v == View::kFirstPerson ? kEyeHeight : 0);
    _dirty = true;
}

void WorldView::centreOn(float x, float y) {
    // The game holds its camera within 440000 of the map's middle each way
    // (docs/engines/newworlds/systems/camera.md#cameras), whatever the player has seen.
    constexpr float kReach = 440000;
    const float cx = worldWidth() / 2;
    const float cy = worldHeight() / 2;
    _targetX = std::clamp(std::clamp(x, cx - kReach, cx + kReach), 0.0f, worldWidth());
    _targetY = std::clamp(std::clamp(y, cy - kReach, cy + kReach), 0.0f, worldHeight());
    _targetZ = groundHeight(_targetX, _targetY) + (_view == View::kFirstPerson ? kEyeHeight : 0);
    _dirty = true;
}

void WorldView::jumpTo(float x, float y, float eyeZ) {
    constexpr float kBack = 12000; // (mode 2's, 0x54dc80)
    if (_view != View::kClose) {
        centreOn(x, y);
        return;
    }
    if (std::isnan(eyeZ))
        eyeZ = _targetZ + _distance * maths::sin(_pitch);
    const float fx = -maths::sin(_yaw);
    const float fy = maths::cos(_yaw);
    const float slope = maths::tan(_pitch);
    const float ex = x - kBack * fx;
    const float ey = y - kBack * fy;
    // Where the middle of the screen meets the ground (twice round: the
    // ground's height there moves it).
    float g = groundHeight(x, y);
    for (int i = 0; i < 2; ++i) {
        const float run = std::max(1.0f, eyeZ - g) / slope;
        g = groundHeight(ex + fx * run, ey + fy * run);
    }
    const float run = std::max(1.0f, eyeZ - g) / slope;
    centreOn(ex + fx * run, ey + fy * run);
    _distance = std::max(1.0f, eyeZ - _targetZ) / maths::sin(_pitch);
    _dirty = true;
}

void WorldView::lockOn(float x, float y) {
    centreOn(x, y);
    _distance = std::min(_distance, 1.5f * kBlockSize);
    _locked = true;
    _dirty = true;
}

void WorldView::startFollowing() {
    _following = true;
    _locked = false;
    _followDistance = 1000, _followOrbit = 0, _followRise = 0;
}

// Behind the object along its heading, turned by the orbit, as the
// game's: from the model's size, 5 radii out (times distance/800) and 0.8
// up, looking a little down at it.
void WorldView::follow(float x, float y, float heading, const std::string &model) {
    if (!_following)
        return;
    const TileModel &m = namedModel(model, false);
    const float radius = m.error.empty() && m.geo.radius > 0 ? m.geo.radius * 1.5f : 600.0f;
    const float z = groundHeight(x, y) + 0.8f * radius;
    const float yaw = heading - kPi / 2 + _followOrbit;
    const float pitch = std::clamp(0.16f + _followRise, 0.02f, kMaxPitch);
    const float distance = 5 * radius * _followDistance / 800;
    if (x == _targetX && y == _targetY && z == _targetZ && yaw == _yaw && pitch == _pitch && distance == _distance)
        return; // (redrawn only when the camera moved)
    _targetX = x, _targetY = y, _targetZ = z;
    _yaw = yaw, _pitch = pitch, _distance = distance, _roll = 0;
    _dirty = true;
}

void WorldView::zoomAt(int sx, int sy, bool in) {
    float x = 0;
    float y = 0;
    if (in && screenToGround(sx, sy, x, y))
        centreOn(x, y);
    _distance = std::clamp(_distance * (in ? 0.6f : 1.6f), kTileSize * 0.3f, 40.0f * kBlockSize);
    _dirty = true;
}

namespace {
// The held keys' bits (arrows; numpad 4, 6, 8, 2, 7, 1, 9, 3; PgUp and PgDn
// as 9 and 3).
uint32_t heldBit(uint32_t k) {
    switch (k) {
    case key::kUp:
        return 1;
    case key::kDown:
        return 2;
    case key::kLeft:
        return 4;
    case key::kRight:
        return 8;
    case key::kKp0 + 4:
        return 16;
    case key::kKp0 + 6:
        return 32;
    case key::kKp0 + 8:
        return 64;
    case key::kKp0 + 2:
        return 128;
    case key::kKp0 + 7:
        return 256;
    case key::kKp0 + 1:
        return 512;
    case key::kKp0 + 9:
    case key::kPageUp:
        return 1024;
    case key::kKp0 + 3:
    case key::kPageDown:
        return 2048;
    default:
        return 0;
    }
}
} // namespace

void WorldView::gameKeyUp(uint32_t k) {
    _heldKeys &= ~heldBit(k);
}

// The main camera's ray through the pointer (the middle without one).
Vec WorldView::pointerRay() const {
    const OrbitCamera cam = mainCamera(std::max(1, _screen.w), std::max(1, _screen.h));
    const float px = _pointerX >= 0 ? float(_pointerX) : cam.halfW;
    const float py = _pointerY >= 0 ? float(_pointerY) : cam.halfH;
    return normalize(cam.forward * cam.focal + cam.right * (px - cam.halfW) + cam.up * (cam.halfH - py));
}

// The look turned a tick towards a direction, the eye kept (STNW.exe's
// 0x514eb0 at 128 and 2: within 64 of 65536 a turn snapped; else the
// spin aimed at sqrt(2 x 128 x the angle) about their cross, changed by at
// most 256 a tick, and the look turned by the spin less 64), no roll.
void WorldView::turnTowards(Vec want) {
    constexpr float kUnit = 2 * kPi / 65536;
    const OrbitCamera cam = mainCamera(std::max(1, _screen.w), std::max(1, _screen.h));
    Vec look = cam.forward;
    want = normalize(want);
    const float angle = maths::acos(std::clamp(dot(look, want), -1.0f, 1.0f)) / kUnit;
    Vec axis = cross(look, want);
    if (angle <= 64) {
        look = want, _aimOmega = axis;
    } else {
        const float len = std::sqrt(dot(axis, axis));
        if (len > 1e-6f)
            axis = axis * (1 / len);
        else if (dot(_aimOmega, _aimOmega) > 1e-12f)
            axis = normalize(_aimOmega);
        else
            return;
        Vec delta = axis * std::sqrt(256 * angle) - _aimOmega;
        const float dl = std::sqrt(dot(delta, delta));
        if (dl > 256)
            delta = delta * (256 / dl);
        _aimOmega = _aimOmega + delta;
        const float spin = std::floor(std::sqrt(dot(_aimOmega, _aimOmega)));
        const float step = (spin >= 64 ? spin - 64 : spin) * kUnit;
        const Vec k = normalize(_aimOmega);
        // (Rodrigues: the look turned by step about k.)
        look =
            look * maths::cos(step) + cross(k, look) * maths::sin(step) + k * (dot(k, look) * (1 - maths::cos(step)));
        look = normalize(look);
    }
    const Vec eye = cam.eye;
    _pitch = std::clamp(maths::asin(std::clamp(-look.z, -1.0f, 1.0f)), -kMaxPitch, kMaxPitch);
    _yaw = maths::atan2(-look.x, look.y), _roll = 0;
    const Vec toCamera{maths::cos(_pitch) * maths::sin(_yaw), -maths::cos(_pitch) * maths::cos(_yaw),
                       maths::sin(_pitch)};
    const Vec target = eye - toCamera * _distance;
    _targetX = target.x, _targetY = target.y, _targetZ = target.z;
    _locked = false, _dirty = true;
}

OrbitCamera WorldView::mainCamera(int w, int h) const {
    OrbitCamera cam(Vec{_targetX, _targetY, _targetZ}, _yaw, _pitch, _distance, w, h, _roll);
    cam.focal *= _camZoom; // (the zoom: 0x5d5b36, camera +0x14c / 1000)
    return cam;
}

// A tick of the play camera (STNW.exe 0x5d2270, mode 5, a drawn frame each;
// here 20 a second): each held key builds its rate up a step a tick, to a
// cap, and a let-go one stops it (a turn eases off a step a tick).
void WorldView::tickCamera() {
    const bool fp = _view == View::kFirstPerson;
    // Edge scrolling (0x517c90): the pointer on the outermost row or column
    // as the arrows; in F1's view the side edges turn and the top and
    // bottom raise and lower the eye.
    uint32_t held = _heldKeys;
    if (_pointerX >= 0 && _pointerY >= 0 && _screen.w > 0) {
        const bool l = _pointerX <= 0;
        const bool r = _pointerX >= _screen.w - 1;
        const bool t = _pointerY <= 0;
        const bool b = _pointerY >= _screen.h - 1;
        held |= fp ? (l ? 16u : 0u) | (r ? 32u : 0u) | (t ? 256u : 0u) | (b ? 512u : 0u)
                   : (l ? 4u : 0u) | (r ? 8u : 0u) | (t ? 1u : 0u) | (b ? 2u : 0u);
    }
    auto ramp = [](float &rate, int dir, float step, float cap) {
        rate = dir == 0 ? 0 : std::clamp(rate + float(dir) * step, -cap, cap);
    };
    auto dir = [&](uint32_t plus, uint32_t minus) { return ((held & plus) ? 1 : 0) - ((held & minus) ? 1 : 0); };
    // Moving: 80 a tick more, up to 6400 (+0x144, +0x148).
    ramp(_moveRate, dir(1, 2), 80, 6400);
    ramp(_strafeRate, dir(8, 4), 80, 6400);
    // Turning: 64 of 65536 a turn more, up to 512 (+0x16c); let go, it
    // eases off by 64 a tick.
    if (const int d = dir(32, 16))
        _turnRate = std::clamp(_turnRate + float(d) * 64, -512.0f, 512.0f);
    else
        _turnRate = _turnRate > 0 ? std::max(0.0f, _turnRate - 64) : std::min(0.0f, _turnRate + 64);
    // Zoom (0x5d46f6): asked for by numpad 8/2 or Ctrl + the left/right
    // button held (0x55da90). The first ask aims (0x517c50: the pointer's
    // ray kept) and does nothing more that tick; after, zooming in 40 more
    // a tick up to 320 (+0x150) turns the look towards the aim
    // (turnTowards) and puts the pointer in the middle, zooming out 40
    // less down to -320 doesn't turn, and unasked (or at the cap) the rate
    // eases 40 a tick towards 0, the aim let go at 0. The zoom 750 to 8000.
    {
        const bool in = (held & 64) || _mouseZoom > 0;
        const bool out = (held & 128) || _mouseZoom < 0;
        if (!_aimSet) {
            if (in || out) {
                _aimDir = pointerRay();
                _aimOmega = Vec{0, 0, 0};
                _aimSet = true;
            }
        } else if (out && _zoomRate > -320) {
            _zoomRate -= 40;
        } else if (in && _zoomRate < 320) {
            _zoomRate += 40;
            turnTowards(_aimDir);
            // (The game also puts the pointer in the screen's middle,
            // 0x517d50 -> 0x517d00: SetCursorPos at half the display's
            // size, each turning tick. System has no way to move the
            // pointer, so here it stays where the player left it.)
        } else if (_zoomRate != 0) {
            _zoomRate += _zoomRate > 0 ? -40.0f : 40.0f;
        } else {
            _aimSet = false;
        }
    }
    // F1's only: tilt (64 to 512, +0x170) and the eye's height (16 to 128,
    // +0x160).
    ramp(_tiltRate, fp ? dir(1024, 2048) : 0, 64, 512);
    ramp(_riseRate, fp ? dir(256, 512) : 0, 16, 128);
    bool moved = false;
    if (_aboutFace > 0) {
        const float step = std::min(_aboutFace, 512.0f / 65536 * 2 * kPi);
        _yaw += step, _aboutFace -= step, moved = true;
    }
    if (_moveRate != 0 || _strafeRate != 0) {
        const float fx = -maths::sin(_yaw);
        const float fy = maths::cos(_yaw);
        _locked = false;
        centreOn(_targetX + fx * _moveRate + fy * _strafeRate, _targetY + fy * _moveRate - fx * _strafeRate);
        moved = true;
    }
    if (_turnRate != 0)
        _yaw += _turnRate / 65536 * 2 * kPi, moved = true;
    if (_zoomRate != 0) {
        const float z = std::clamp(_camZoom * 1000 + _zoomRate, 750.0f, 8000.0f);
        if (z == 750.0f || z == 8000.0f)
            _zoomRate = 0;
        _camZoom = z / 1000, moved = true;
    }
    if (_tiltRate != 0)
        _pitch = std::clamp(_pitch - _tiltRate / 65536 * 2 * kPi, -kMaxPitch, kMaxPitch), moved = true;
    if (_riseRate != 0)
        _targetZ += _riseRate, moved = true;
    if (moved) {
        _dirty = true;
        constrainCamera();
    }
}

void WorldView::constrainCamera() {
    if (_map.width <= 0)
        return;
    // In play, F2 and F3 hold the eye at their own height in the world.
    if (_playCamera && !_following && !_locked && _view != View::kFirstPerson && maths::sin(_pitch) > 0.1f) {
        const float height = _view == View::kClose ? 15000.0f : 28000.0f;
        _distance = std::max(1.0f, height - _targetZ) / maths::sin(_pitch);
    }
    OrbitCamera cam = mainCamera(std::max(1, _screen.w), std::max(1, _screen.h));
    Vec eye = cam.eye;
    // Out of the objects first (0x5d5580): within R + 500 of one's origin,
    // pushed out along the line from it to exactly that.
    auto pushOut = [&](float ox, float oy, float oz, float r) {
        const Vec d = eye - Vec{ox, oy, oz};
        const float len = std::sqrt(dot(d, d));
        const float keep = r + 500;
        if (len >= keep || std::fabs(eye.x - ox) > 10000 || std::fabs(eye.y - oy) > 10000)
            return;
        eye = len > 1 ? Vec{ox, oy, oz} + d * (keep / len) : Vec{ox, oy, oz + keep};
    };
    for (const UnitDraw &u : _units)
        if (const TileModel &m = namedModel(u.model, false); m.error.empty())
            pushOut(u.x, u.y, groundHeight(u.x, u.y) + u.lift, m.geo.radius * u.scale);
    for (const Placed &b : _buildings)
        if (b.model)
            pushOut(b.position.x, b.position.y, b.position.z, b.model->geo.radius * b.scale);
    // Then over the ground (0x5d56f0): 800 over it under the eye and the
    // point 800 ahead along the view kept 800 over the ground under it
    // (0x625850).
    const Vec ahead = eye + cam.forward * 800.0f;
    const float floor =
        std::max(groundHeight(eye.x, eye.y), groundHeight(ahead.x, ahead.y) - cam.forward.z * 800.0f) + 800;
    if (eye.z < floor)
        eye.z = floor;
    const Vec shift = eye - cam.eye;
    if (dot(shift, shift) > 0.01f) {
        _targetX += shift.x, _targetY += shift.y, _targetZ += shift.z;
        _dirty = true;
    }
}

bool WorldView::gameKey(uint32_t k, int mouseX, int mouseY) {
    (void)mouseX, (void)mouseY;
    // Following an object: the arrows bring the camera nearer or further,
    // the numpad orbits, raises and lowers it; nothing else moves it.
    if (_following) {
        switch (k) {
        case key::kUp:
            _followDistance = std::max(800.0f, _followDistance - 80);
            return true;
        case key::kDown:
            _followDistance = std::min(2000.0f, _followDistance + 80);
            return true;
        case key::kLeft:
        case key::kRight:
        case key::kKp0 + 8:
        case key::kKp0 + 2:
            return true;
        case key::kKp0 + 4:
            _followOrbit -= kKeyTurn;
            return true;
        case key::kKp0 + 6:
            _followOrbit += kKeyTurn;
            return true;
        case key::kKp0 + 7:
        case key::kKp0 + 9:
            _followRise = std::min(_followRise + kKeyTurn / 4, kMaxPitch);
            return true;
        case key::kKp0 + 1:
        case key::kKp0 + 3:
            _followRise = std::max(_followRise - kKeyTurn / 4, -0.14f);
            return true;
        case key::kF1:
        case key::kF1 + 1:
        case key::kF1 + 2:
        case 'q':
            _following = false;
            break;
        default:
            break;
        }
    }
    // The held keys (polled each tick, as the game's, tickCamera): the
    // arrows move, numpad 4/6 turn and 8/2 zoom; in F1's view 7/1 raise
    // and lower the eye and 9/3 (PgUp/PgDn) tilt it.
    if (const uint32_t bit = heldBit(k)) {
        _heldKeys |= bit;
        _locked = false;
        return true;
    }
    if (k == key::kKp0 + 5) {
        // A smooth about-face (+0x19d): half a turn at the turn's top rate.
        _aboutFace = kPi;
        return true;
    }
    switch (k) {
    // F1, F2, F3 the game's cameras; Q the next of them; Z keeps the
    // camera's place, X goes back to it.
    case key::kF1:
        setView(View::kFirstPerson);
        break;
    case key::kF1 + 1:
        setView(View::kBirdsEye);
        break;
    case key::kF1 + 2:
        setView(View::kClose);
        break;
    case 'q':
        setView(_view == View::kFirstPerson ? View::kBirdsEye
                : _view == View::kBirdsEye  ? View::kClose
                                            : View::kFirstPerson);
        break;
    case 'z':
        _markX = _targetX, _markY = _targetY, _marked = true;
        break;
    case 'x':
        if (!_marked)
            return false;
        _locked = false;
        centreOn(_markX, _markY);
        break;
    default:
        return false;
    }
    _dirty = true;
    return true;
}

bool WorldView::worldToScreen(float x, float y, float z, int &sx, int &sy) const {
    const OrbitCamera cam = mainCamera(_screen.w, _screen.h);
    const ViewVertex v = cam.toView(Vec{x, y, z});
    if (v.z < cam.nearZ)
        return false;
    const ScreenVertex s = cam.project(v);
    sx = int(s.x), sy = int(s.y);
    return true;
}

bool WorldView::worldToScreen(float x, float y, float z, float &sx, float &sy, float &invZ) const {
    const OrbitCamera cam = mainCamera(_screen.w, _screen.h);
    const ViewVertex v = cam.toView(Vec{x, y, z});
    if (v.z < cam.nearZ)
        return false;
    const ScreenVertex s = cam.project(v);
    sx = s.x, sy = s.y, invZ = s.invZ;
    return true;
}

bool WorldView::screenToGround(int sx, int sy, float &x, float &y) {
    if (_map.width <= 0)
        return false;
    const OrbitCamera cam = mainCamera(_screen.w, _screen.h);
    const Vec dir = normalize(cam.forward + cam.right * ((float(sx) - cam.halfW) / cam.focal) +
                              cam.up * ((cam.halfH - float(sy)) / cam.focal));
    // March along the ray until it's below the ground, then narrow it down.
    const float stepLen = kTileSize * 0.25f;
    const float far = _distance * 6 + worldWidth() + worldHeight();
    auto below = [&](float t) {
        const Vec p = cam.eye + dir * t;
        return p.z <= groundHeight(p.x, p.y);
    };
    float t0 = 0;
    for (float t = stepLen; t < far; t += stepLen) {
        const Vec p = cam.eye + dir * t;
        if (p.x < -kBlockSize || p.y < -kBlockSize || p.x > worldWidth() + kBlockSize ||
            p.y > worldHeight() + kBlockSize) {
            if (dir.z >= 0)
                return false;
            t0 = t;
            continue;
        }
        if (below(t)) {
            float lo = t0;
            float hi = t;
            for (int i = 0; i < 12; ++i) {
                const float mid = (lo + hi) / 2;
                (below(mid) ? hi : lo) = mid;
            }
            const Vec hit = cam.eye + dir * hi;
            x = hit.x, y = hit.y;
            return true;
        }
        t0 = t;
    }
    return false;
}

void WorldView::wheelZoom(int clicks) {
    _distance = std::clamp(_distance * maths::pow(0.85f, float(clicks)), kTileSize * 0.5f, 1e8f);
    _dirty = true;
}

} // namespace reluva::newworlds
