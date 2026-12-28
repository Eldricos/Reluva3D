// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/game/panorama.h"
#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace reluva::ishell {

namespace {

constexpr double kRadian = std::numbers::pi / 180;

// QuickTime VR's own, measured from a recording: a swing is steps of 2 degrees, 32 a second.
constexpr double kSwingStep = 2;
constexpr double kStepMs = 1000 / 32.0;

// A drag turns it as fast as the pointer is far from where it was pressed, slower at first; measured too.
constexpr double kStillPixels = 2;
constexpr double kTurnsPerPixel = 0.0086; // of the field of view, a second
constexpr double kStartingPart = 0.42;
constexpr double kStartingMs = 600;

constexpr int kArrowPixels = 4;        // from the press, before the pointer is an arrow
constexpr double kZoomPerSecond = 0.6; // of the field of view: ours

double wrapped(double pan) {
    pan = std::fmod(pan, 360);
    return pan < 0 ? pan + 360 : pan;
}

} // namespace

Error Panorama::open(const std::filesystem::path &file, int node) {
    if (Error err = _scene.open(file))
        return err;
    if (_scene.width() <= 0 || _scene.height() <= 0)
        return Error::fail("The scene has no size");
    _drawn.create(_scene.width(), _scene.height(), PixelFormat::kRGBA32);
    return goToNode(_scene.node(node) ? node : kDefaultNode);
}

Error Panorama::goToNode(int id) {
    const SceneNode *node = _scene.node(id == kDefaultNode ? _scene.defaultNode() : id);
    if (!node && id == kDefaultNode)
        node = &_scene.nodes().front();
    if (!node)
        return Error::fail("No node " + std::to_string(id));
    Surface picture;
    Surface hotSpots;
    if (Error err = _scene.readPictures(*node, picture, hotSpots))
        return err;
    _node = node;
    _around = std::move(picture);
    _hotSpots = std::move(hotSpots);
    _view = {node->pan, node->tilt, node->fov};
    limit(_view);
    _shown = _view;
    _swinging = false;
    _pressed = false;
    _hotSpot = 0;
    _stale = true;
    return Error::success();
}

void Panorama::limit(View &view) const {
    if (!_node->around)
        return;
    view.pan = wrapped(view.pan);
    view.fov = std::clamp(view.fov, double(_node->minFov), double(std::max(_node->maxFov, _node->minFov)));
    // The view's top and bottom stay within the picture's.
    const double highest = std::max(_node->maxTilt - view.fov / 2, 0.0);
    const double lowest = std::min(_node->minTilt + view.fov / 2, 0.0);
    view.tilt = std::clamp(view.tilt, lowest, highest);
}

void Panorama::setAngle(int which, double degrees, bool add) {
    double &angle = which == 0 ? _view.pan : which == 1 ? _view.tilt : _view.fov;
    angle = add ? angle + degrees : degrees;
    limit(_view);
}

void Panorama::swing(double now) {
    if (!_node->around || _shown == _view)
        return;
    _from = _shown;
    _swinging = true;
    _swungAt = now;
    const double furthest =
        std::max(std::abs(std::remainder(_view.pan - _from.pan, 360)), std::abs(_view.tilt - _from.tilt));
    _swingMs = std::max(std::floor(furthest / kSwingStep), 1.0) * kStepMs;
}

bool Panorama::idle(double now) {
    const double seconds = std::clamp((now - _movedAt) / 1000, 0.0, 0.1);
    _movedAt = now;
    if (_node->around && _pressed) {
        const double full = kStartingPart + (1 - kStartingPart) * std::min((now - _pressedAt) / kStartingMs, 1.0);
        const auto speed = [&](int distance) {
            const double past = std::max(std::abs(distance) - kStillPixels, 0.0);
            return std::copysign(past * kTurnsPerPixel * full * _view.fov * seconds, distance);
        };
        _view.pan -= speed(_dragX - _pressX);
        _view.tilt -= speed(_dragY - _pressY);
    }
    if (_node->around && _zoom)
        _view.fov *= 1 - _zoom * kZoomPerSecond * seconds;
    limit(_view);

    View view = _view;
    if (_swinging) {
        const double part = std::clamp((now - _swungAt) / _swingMs, 0.0, 1.0);
        if (part >= 1) {
            _swinging = false;
        } else {
            // The shorter way around.
            const double turn = std::remainder(_view.pan - _from.pan, 360);
            view = {wrapped(_from.pan + turn * part), _from.tilt + (_view.tilt - _from.tilt) * part,
                    _from.fov + (_view.fov - _from.fov) * part};
        }
    }
    if (view == _shown)
        return false;
    _shown = view;
    _stale = true;
    return true;
}

Panorama::Camera::Camera(const View &view, int width, int height, const Surface &around)
    : _middleX(width / 2.0), _middleY(height / 2.0), _ahead(_middleY / maths::tan(view.fov * kRadian / 2)),
      _sine(maths::sin(view.tilt * kRadian)), _cosine(maths::cos(view.tilt * kRadian)), _turn(view.pan / 360),
      _width(around.w), _height(around.h) {
}

void Panorama::Camera::look(double x, double y, double &column, double &row) const {
    // The picture is a cylinder's inside, stored on its side: around it from the bottom up, its top on the left.
    const double right = x - _middleX;
    const double up = _middleY - y;
    const double height = up * _cosine + _ahead * _sine;
    const double depth = _ahead * _cosine - up * _sine;
    const double angle = maths::atan2(right, depth) / (2 * std::numbers::pi) - _turn;
    column = _width / 2.0 - height / maths::hypot(right, depth) * _height / (2 * std::numbers::pi);
    row = (1 - (angle - std::floor(angle))) * _height;
}

void Panorama::drawStill() {
    std::fill(_drawn.pixels.begin(), _drawn.pixels.end(), uint8_t(0));
    for (int y = 0; y < std::min(_drawn.h, _around.h); y++)
        std::copy_n(_around.row(y), size_t(std::min(_drawn.w, _around.w)) * 4, _drawn.row(y));
}

void Panorama::draw(const View &view) {
    const Camera camera(view, _drawn.w, _drawn.h, _around);
    // Worked out for every few pixels, and evenly between those: it bends too little there to see.
    constexpr int kStep = 8;
    for (int y = 0; y < _drawn.h; y++) {
        uint8_t *to = _drawn.row(y);
        double nextColumn = 0;
        double nextRow = 0;
        camera.look(0.5, y + 0.5, nextColumn, nextRow);
        for (int x = 0; x < _drawn.w; x += kStep) {
            double column = nextColumn;
            double row = nextRow;
            camera.look(x + kStep + 0.5, y + 0.5, nextColumn, nextRow);
            const double columnStep = (nextColumn - column) / kStep;
            const double rowStep = std::remainder(nextRow - row, _around.h) / kStep;
            for (const uint8_t *end = _drawn.row(y) + ptrdiff_t(std::min(x + kStep, _drawn.w)) * 4; to < end;
                 to += 4, column += columnStep, row += rowStep)
                blend(column, row, to);
        }
    }
}

void Panorama::blend(double column, double row, uint8_t *to) const {
    to[0] = to[1] = to[2] = 0;
    to[3] = 255;
    if (column < 0 || column >= _around.w)
        return;
    // Between the four pixels around the point, in 256ths; the picture's two ends meet.
    const int across = int(std::clamp(column - 0.5, 0.0, _around.w - 1.0) * 256);
    const int down = int((row - 0.5 + _around.h) * 256);
    const int x0 = across >> 8;
    const int y0 = (down >> 8) % _around.h;
    const uint8_t *a = _around.row(y0);
    const uint8_t *b = _around.row(y0 + 1 < _around.h ? y0 + 1 : 0);
    const int next = x0 + 1 < _around.w ? 4 : 0;
    const int right = across & 255;
    const int below = down & 255;
    for (int n = 0; n < 3; n++) {
        const int upper = a[x0 * 4 + n] * (256 - right) + a[x0 * 4 + next + n] * right;
        const int lower = b[x0 * 4 + n] * (256 - right) + b[x0 * 4 + next + n] * right;
        to[n] = uint8_t((upper * (256 - below) + lower * below) >> 16);
    }
}

const Surface *Panorama::picture() {
    if (!_node)
        return nullptr;
    if (_stale && _node->around)
        draw(_shown);
    else if (_stale)
        drawStill();
    _stale = false;
    return &_drawn;
}

int Panorama::hotSpotAt(int x, int y) const {
    if (!_node || _hotSpots.pixels.empty())
        return 0;
    double column = x;
    double row = y;
    if (_node->around)
        Camera(_shown, _drawn.w, _drawn.h, _hotSpots).look(x + 0.5, y + 0.5, column, row);
    if (column < 0 || row < 0 || column >= _hotSpots.w || row > _hotSpots.h)
        return 0;
    return _hotSpots.row(int(row) % _hotSpots.h)[int(column)];
}

const SceneHotSpot *Panorama::findHotSpot(int id) const {
    for (const SceneHotSpot &spot : _node->hotSpots)
        if (spot.id == id)
            return &spot;
    return nullptr;
}

bool Panorama::viewOf(int hotSpot, View &out) const {
    if (_hotSpots.pixels.empty())
        return false;
    // Around the picture's end too: the middle of its rows' directions.
    double sine = 0;
    double cosine = 0;
    double columns = 0;
    int count = 0;
    for (int y = 0; y < _hotSpots.h; y++)
        for (int x = 0; x < _hotSpots.w; x++)
            if (_hotSpots.row(y)[x] == hotSpot) {
                const double turn = (y + 0.5) / _hotSpots.h * 2 * std::numbers::pi;
                sine += maths::sin(turn);
                cosine += maths::cos(turn);
                columns += x + 0.5;
                count++;
            }
    if (!count)
        return false;
    const double radius = _hotSpots.h / (2 * std::numbers::pi);
    out = {wrapped(maths::atan2(sine, cosine) / kRadian),
           maths::atan((_hotSpots.w / 2.0 - columns / count) / radius) / kRadian, _view.fov};
    return true;
}

void Panorama::press(int x, int y, double now) {
    _pressed = true;
    _pressX = _dragX = x;
    _pressY = _dragY = y;
    _movedAt = _pressedAt = now;
    _moved = false;
}

void Panorama::drag(int x, int y) {
    _moved |= std::abs(x - _pressX) > kArrowPixels || std::abs(y - _pressY) > kArrowPixels;
    _dragX = x;
    _dragY = y;
}

std::string Panorama::pointer() const {
    const int across = _pressed ? _dragX - _pressX : 0;
    const int down = _pressed ? _dragY - _pressY : 0;
    std::string arrow;
    if (down < -kArrowPixels)
        arrow += "Up";
    else if (down > kArrowPixels)
        arrow += "Down";
    if (across < -kArrowPixels)
        arrow += "Left";
    else if (across > kArrowPixels)
        arrow += "Right";
    if (!_node->around || arrow.empty())
        return _hotSpot ? "sceneHand" : "scene";
    if (hotSpotAt(_dragX, _dragY))
        return "sceneOver";
    View further = _view;
    further.tilt += std::abs(down) <= kArrowPixels ? 0 : down < 0 ? 1 : -1;
    limit(further);
    const bool stopped = std::abs(down) > kArrowPixels && further.tilt == _view.tilt;
    return "scene" + arrow + (stopped ? "Stop" : "");
}

bool Panorama::clicked(double now) const {
    // QuickTime VR's own limit: 30 ticks.
    constexpr double kClickMs = 500;
    return !_moved && now - _pressedAt < kClickMs;
}

std::string Panorama::get(int target, int type) const {
    constexpr int kNode = 2;
    constexpr int kHotSpot = 3;
    constexpr int kView = 4;
    if (target == kNode)
        return type == 2 ? std::to_string(node()) : std::string();
    if (target == kHotSpot) {
        if (type == 2)
            return std::to_string(_hotSpot);
        const SceneHotSpot *spot = findHotSpot(_hotSpot);
        return spot ? spot->name : std::string();
    }
    if (target != kView)
        return {};
    char text[32];
    std::snprintf(text, sizeof(text), "%.4f", type == 0 ? _view.pan : type == 1 ? _view.tilt : _view.fov);
    return text;
}

} // namespace reluva::ishell
