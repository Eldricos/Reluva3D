// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/camera.h"

#include "engines/stlegacy/formats/sol.h"

#include <algorithm>
#include <cmath>

namespace reluva::stlegacy {

namespace {

Vec3 minus(const Vec3 &a, const Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

float length(const Vec3 &v) {
    const double s = double(v[0]) * v[0] + double(v[1]) * v[1] + double(v[2]) * v[2];
    return s > 0 ? float(std::sqrt(s)) : 0;
}

// 0x4083c0: a vector under 1e-6 in each part is left as the program's zero.
Vec3 normalised(const Vec3 &v) {
    if (std::fabs(v[0]) < 1e-6f && std::fabs(v[1]) < 1e-6f && std::fabs(v[2]) < 1e-6f)
        return {0, 0, 0};
    const double inverse = 1 / std::sqrt(double(v[0]) * v[0] + double(v[1]) * v[1] + double(v[2]) * v[2]);
    return {float(inverse * v[0]), float(inverse * v[1]), float(inverse * v[2])};
}

Vec3 cross(const Vec3 &a, const Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// A vector in a frame's axes taken to the world's (0x41ecd0).
Vec3 turned(const CameraFrame &f, const Vec3 &v) {
    Vec3 out;
    for (size_t i = 0; i < 3; ++i)
        out[i] = f.right[i] * v[0] + f.up[i] * v[1] + f.forward[i] * v[2];
    return out;
}

const Vec3 &point(const SolPath &path, int i) {
    return path.points[size_t(i)];
}

// The Hermite curve between p1 and p2 at t (0x61f480): each end's tangent
// the way between its neighbours, as long as the leg.
PathSample hermite(float t, const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &p3) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    const float h00 = 2 * t3 - 3 * t2 + 1;
    const float h01 = -2 * t3 + 3 * t2;
    const float h10 = t3 - 2 * t2 + t;
    const float h11 = t3 - t2;
    const float d00 = 6 * t2 - 6 * t;
    const float d01 = -6 * t2 + 6 * t;
    const float d10 = 3 * t2 - 4 * t + 1;
    const float d11 = 3 * t2 - 2 * t;
    const float leg = length(minus(p1, p2));
    const Vec3 n1 = normalised(minus(p2, p0));
    const Vec3 n2 = normalised(minus(p3, p1));
    PathSample s;
    s.done = false;
    for (size_t k = 0; k < 3; ++k) {
        const float m1 = leg * n1[k];
        const float m2 = leg * n2[k];
        s.at[k] = h01 * p2[k] + h00 * p1[k] + h10 * m1 + h11 * m2;
        s.tangent[k] = d01 * p2[k] + d00 * p1[k] + d10 * m1 + d11 * m2;
    }
    return s;
}

} // namespace

CameraFrame lookAlong(const Vec3 &eye, const Vec3 &direction) {
    CameraFrame f;
    const double squares =
        double(direction[0]) * direction[0] + double(direction[1]) * direction[1] + double(direction[2]) * direction[2];
    if (squares < 1e-7) {
        f.forward = {1, 0, 0};
    } else {
        const double inverse = 1 / std::sqrt(squares);
        f.forward = {float(inverse * direction[0]), float(inverse * direction[1]), float(inverse * direction[2])};
    }
    // Looking all but straight up or down, right is the world's x (0x59ec58).
    if (double(f.forward[0]) * f.forward[0] + double(f.forward[2]) * f.forward[2] < 0.02)
        f.right = {1, 0, 0};
    else
        f.right = normalised(cross({0, 1, 0}, f.forward));
    f.up = cross(f.forward, f.right);
    f.at = eye;
    return f;
}

PathSample samplePath(const SolPath &path, int type, int start, float progress, bool relative) {
    PathSample s;
    const int count = int(path.points.size());
    if (count <= 0)
        return s;
    if (count <= start) {
        s.at = path.points.back();
        return s;
    }
    const float t = float(start) + progress;
    const float fraction = float(std::fmod(double(t), 1.0));
    const int i = int(std::floor(double(t)));
    const bool closed = type == 2;
    if (i < start) {
        s.at = point(path, start);
        s.done = false;
    } else if (!closed && i >= count - 1) {
        s.at = path.points.back();
    } else {
        const int at = i % count;
        const Vec3 &p1 = point(path, at);
        const Vec3 &p2 = point(path, (at + 1) % count);
        Vec3 p0;
        Vec3 p3;
        if (at == start && !closed)
            p0 = {2 * p1[0] - p2[0], 2 * p1[1] - p2[1], 2 * p1[2] - p2[2]};
        else
            p0 = point(path, (at + count - 1) % count);
        if (at == count - 2 && !closed)
            p3 = {2 * p2[0] - p1[0], 2 * p2[1] - p1[1], 2 * p2[2] - p1[2]};
        else
            p3 = point(path, (at + 2) % count);
        s = hermite(fraction, p0, p1, p2, p3);
    }
    if (relative && start >= 1)
        s.at = minus(s.at, point(path, start - 1));
    return s;
}

std::vector<float> evenPace(const SolPath &path) {
    const size_t n = path.points.size();
    if (n < 2)
        return {};
    std::vector<float> pace(n, 0);
    const float first = length(minus(path.points[0], path.points[1]));
    pace[0] = 1;
    for (size_t i = 1; i < n; ++i)
        pace[i] = first / length(minus(path.points[(i + 1) % n], path.points[i]));
    return pace;
}

float pacedStep(const std::vector<float> &pace, bool closed, float progress, float step) {
    if (pace.size() < 2)
        return step;
    const int n = int(pace.size());
    float left = step;
    float gone = 0;
    float at = progress;
    int leg = int(std::floor(double(at)));
    for (;;) {
        const int k = closed ? leg % n : std::min(leg, n - 2);
        const float rate = pace[size_t(k)];
        // A leg of no length, whose pace the program would go on through for ever.
        if (!std::isfinite(rate))
            return gone;
        const float scaled = rate * left;
        float moved;
        if (double(at) + double(scaled) < double(leg) + 1) {
            moved = scaled;
            left = 0;
        } else {
            // To the leg's end, and the rest at the next leg's pace.
            ++leg;
            moved = float(leg) - at;
            at = float(leg);
            left -= moved / rate;
        }
        gone += moved;
        if (!(left > 0))
            return gone;
    }
}

Cineractive::Cineractive(uint32_t script) : _script(script) {
    _tracks[2].relative = true;
    _tracks[3].relative = true;
    _tracks[2].start = 1;
    _tracks[3].start = 1;
    take(script);
}

bool Cineractive::take(uint32_t script) {
    if (_script != script) {
        _holding = false;
        _script = script;
    }
    if (_holding)
        return false;
    _holding = true;
    return _script != 0;
}

uint32_t Cineractive::release() {
    if (!_holding)
        return 0;
    _holding = false;
    return _script;
}

void Cineractive::evaluate(Track &t, const CameraObject &objects) const {
    t.done = true;
    switch (t.mode) {
    case Mode::kPoint:
        t.at = t.point;
        t.tangent = {0, 0, 1};
        return;
    case Mode::kObject: {
        // An object not there leaves the track where it was (0x61fefc).
        Vec3 at;
        Vec3 forward;
        if (objects && objects(t.object, at, forward)) {
            t.at = at;
            t.tangent = forward;
        }
        return;
    }
    case Mode::kPath: {
        if (!t.path)
            return;
        const PathSample s = samplePath(*t.path, t.pathType, t.start, t.progress, t.relative);
        t.at = s.at;
        if (!s.done)
            t.tangent = s.tangent;
        t.done = s.done;
        return;
    }
    default:
        // The following mode (4), an object led by its speed, is asked by none of the slots made here.
        t.at = {0, 0, 0};
        t.tangent = {0, 0, 1};
        return;
    }
}

void Cineractive::reset(const CameraObject &objects) {
    _tracks[0].progress = 0;
    evaluate(_tracks[0], objects);
    _tracks[1].progress = 0;
    evaluate(_tracks[1], objects);
    for (int i = 2; i < 4; ++i) {
        Track &t = _tracks[size_t(i)];
        t.mode = Mode::kPoint;
        t.point = {0, 0, 0};
        t.progress = 0;
        evaluate(t, objects);
    }
    _turnEye = false;
    _turnTarget = false;
    _even = false;
    apply();
}

void Cineractive::shotAlong(const SolPath &path, int type, float speed, int32_t target, const CameraObject &objects) {
    Vec3 at;
    Vec3 forward;
    if (!objects || !objects(target, at, forward))
        return;
    Track &eye = _tracks[0];
    eye.mode = Mode::kPath;
    eye.path = &path;
    eye.pathType = type;
    eye.progress = 0;
    evaluate(eye, objects);
    _lookAlong = false;
    _tracks[1].mode = Mode::kObject;
    _tracks[1].object = target;
    _speeds[0] = speed;
    reset(objects);
}

void Cineractive::shotBetween(int32_t eye, int32_t target, const CameraObject &objects) {
    Vec3 at;
    Vec3 forward;
    if (!objects || !objects(eye, at, forward) || !objects(target, at, forward))
        return;
    _tracks[0].mode = Mode::kObject;
    _tracks[0].object = eye;
    _lookAlong = false;
    _tracks[1].mode = Mode::kObject;
    _tracks[1].object = target;
    reset(objects);
}

void Cineractive::eyeOffset(const Vec3 &offset, bool turned, const CameraObject &objects) {
    _turnEye = turned;
    Track &t = _tracks[2];
    t.mode = Mode::kPoint;
    t.point = offset;
    t.progress = 0;
    evaluate(t, objects);
}

void Cineractive::setEvenPace(bool even) {
    _even = even;
    const Track &eye = _tracks[0];
    if (eye.mode != Mode::kPath || !eye.path || eye.path->points.size() < 2) {
        _even = false;
        return;
    }
    // The program's list only grows: a shorter path keeps a longer one's last legs' pace past its own.
    const std::vector<float> pace = evenPace(*eye.path);
    if (_pace.size() < pace.size())
        _pace.resize(pace.size(), 0);
    std::copy(pace.begin(), pace.end(), _pace.begin());
}

void Cineractive::step(float dt, const CameraObject &objects) {
    _clock += dt;
    std::array<float, 4> steps;
    for (size_t i = 0; i < 4; ++i)
        steps[i] = dt * _speeds[i];
    if (_even)
        steps[0] = pacedStep(_pace, _tracks[0].pathType == 2, _tracks[0].progress, steps[0]);
    for (size_t i = 0; i < 4; ++i) {
        _tracks[i].progress += steps[i];
        evaluate(_tracks[i], objects);
    }
    apply();
}

bool Cineractive::done() const {
    for (const Track &t : _tracks)
        if (!t.done)
            return false;
    return true;
}

void Cineractive::apply() {
    const Track &eye = _tracks[0];
    Vec3 offset = _tracks[2].at;
    if (_turnEye)
        offset = turned(lookAlong({0, 0, 0}, eye.tangent), offset);
    const Vec3 at = {eye.at[0] + offset[0], eye.at[1] + offset[1], eye.at[2] + offset[2]};
    Vec3 direction;
    if (_lookAlong) {
        direction = _alongOffset ? _tracks[2].tangent : eye.tangent;
    } else {
        Vec3 aim = _tracks[3].at;
        if (_turnTarget)
            aim = turned(lookAlong({0, 0, 0}, _tracks[1].tangent), aim);
        const Vec3 &target = _tracks[1].at;
        direction = {target[0] + aim[0] - at[0], target[1] + aim[1] - at[1], target[2] + aim[2] - at[2]};
    }
    // No way to look along: the camera's axes are the world's (0x61fbb7).
    if (std::fabs(direction[0]) + std::fabs(direction[1]) + std::fabs(direction[2]) > 1e-4f) {
        _camera = lookAlong(at, direction);
    } else {
        _camera = CameraFrame();
        _camera.at = at;
    }
}

void ScreenFade::start(bool out, float overSeconds, float after, bool toWhite, uint32_t holding) {
    seconds = overSeconds;
    delay = after;
    white = toWhite;
    script = holding;
    state = out ? 1 : 2;
    alpha = out ? 0.0f : 1.0f;
    rate = 0;
}

void ScreenFade::clear() {
    state = 0;
    alpha = 0;
    rate = 0;
    delay = 0;
}

uint32_t ScreenFade::step(float dt) {
    if (state == 0)
        return 0;
    // The update (0x50cea0): the delay first, the rate set once it's over.
    if (delay != 0) {
        delay -= dt;
        if (delay <= 0)
            delay = 0;
    } else {
        rate = dt / seconds;
        if (state == 2)
            rate = -rate;
    }
    // The drawing (0x50cfc0): cleared, it's over; dark, it stays.
    if (alpha <= 1)
        alpha += rate;
    uint32_t over = 0;
    if (alpha < 0) {
        state = 0;
        over = script;
        script = 0;
    } else if (alpha > 1) {
        alpha = 1;
        over = script;
        script = 0;
    }
    return over;
}

} // namespace reluva::stlegacy
