// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/radar.h"

#include "engines/gamepp/world/landscapes.h"
#include "engines/gamepp/world/unit_register.h"

#include <algorithm>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr float kBehind = 10; // how far the landscape's picture is behind the dots (0x6a4500)
constexpr int kFogSize = 128;
constexpr SceneColour kWhite{1, 1, 1, 1};
constexpr SceneColour kYellow{1, 1, 0, 1};

float acrossOf(const Radar::Rect &r) {
    return float(r[2] - r[0]);
}
float downOf(const Radar::Rect &r) {
    return float(r[3] - r[1]);
}

std::array<float, 4> floats(const Radar::Rect &r) {
    return {float(r[0]), float(r[1]), float(r[2]), float(r[3])};
}

float squared(const Radar::Place &a, const Radar::Place &b) {
    float out = 0;
    for (size_t k = 0; k < 3; ++k)
        out += (a[k] - b[k]) * (a[k] - b[k]);
    return out;
}

/** A line of `count` bytes, each half its own and a quarter each of those beside it, 0 past the ends. */
void blur(uint8_t *at, int count, int apart) {
    int before = 0;
    for (int i = 0; i < count; ++i, at += apart) {
        const int own = *at;
        const int after = i + 1 < count ? at[apart] : 0;
        *at = uint8_t((((before + after) >> 1) + own) >> 1);
        before = own;
    }
}

} // namespace

void Radar::start(const Settings &settings) {
    _settings = settings;
    _started = true;
    _processed = true;
    _dots.clear();
    _placed.clear();
}

void Radar::add(const Dot &dot) {
    if (!_started)
        return;
    if (std::exchange(_processed, false))
        _dots.clear();
    _dots.push_back(dot);
}

Radar::Place Radar::middleOf(const Place &centre, float scale) const {
    // What's shown is kept over the landscape (0x6a5790).
    Place out = centre;
    for (size_t k = 0; k < 2; ++k) {
        const float least = _units.least()[k];
        const float most = _units.most()[k];
        float &at = out[k * 2];
        const float half = (most - least) * scale * 0.5f;
        float from = at - half;
        float to = at + half;
        if (from < least) {
            to += least - from;
            from = least;
        }
        if (to > most) {
            from -= to - most;
            to = most;
        }
        at = (from + to) * 0.5f;
    }
    return out;
}

std::array<int32_t, 2> Radar::pointOf(const Place &place, const Place &centre, float scale) const {
    const Place middle = middleOf(centre, scale);
    const float x = (place[0] - middle[0]) / (scale * _settings.units[0]) + acrossOf(_settings.frame) * 0.5f;
    const float y = -(place[2] - middle[2]) / (scale * _settings.units[1]) + downOf(_settings.frame) * 0.5f;
    return {int32_t(x), int32_t(y)};
}

Radar::Place Radar::placeOf(const std::array<int32_t, 2> &point, const Place &centre, float scale) const {
    const Place middle = middleOf(centre, scale);
    const float x = (float(point[0]) - acrossOf(_settings.frame) * 0.5f) * (scale * _settings.units[0]);
    const float z = -((float(point[1]) - downOf(_settings.frame) * 0.5f) * (scale * _settings.units[1]));
    return {middle[0] + x, 0, middle[2] + z};
}

std::array<float, 4> Radar::look(const Place &centre, float scale) {
    const std::array<float, 2> least = _units.least();
    const std::array<float, 2> most = _units.most();
    const auto [x, y] = pointOf({(most[0] + least[0]) * 0.5f, 0, (most[1] + least[1]) * 0.5f}, centre, scale);
    const float across = acrossOf(_settings.frame);
    const float down = downOf(_settings.frame);
    _part = {float(-x) * scale / across + 0.5f, float(-y) * scale / down + 0.5f,
             (across - float(x)) * scale / across + 0.5f, (down - float(y)) * scale / down + 0.5f};
    return _part;
}

void Radar::process(const View &view) {
    _processed = true;
    if (!_started)
        return;
    _view = view;
    _placed.clear();
    const Rect &frame = _settings.frame;
    const Place middle = middleOf(view.centre, view.scale);
    for (const Dot &dot : _dots) {
        if (!dot.shown)
            continue;
        Placed p;
        p.x = (dot.place[0] - middle[0]) / (view.scale * _settings.units[0]) + float(frame[2] + frame[0]) * 0.5f;
        p.y = -(dot.place[2] - middle[2]) / (view.scale * _settings.units[1]) + float(frame[1] + frame[3]) * 0.5f;
        if (p.x < float(frame[0]) || p.x >= float(frame[2]) || p.y < float(frame[1]) || p.y >= float(frame[3]))
            continue;
        p.size = dot.size * _settings.dotSize;
        p.colour = dot.flashes ? kYellow : dot.chosen ? _settings.chosen : dot.colour;
        _placed.push_back(p);
    }
}

SceneBatch Radar::square(const std::array<float, 4> &rect, const std::array<float, 4> &part, float depth) const {
    SceneBatch out;
    for (const auto &[x, y] : {std::pair(0u, 1u), {2u, 1u}, {0u, 3u}, {0u, 3u}, {2u, 1u}, {2u, 3u}})
        out.vertices.push_back({{rect[x], rect[y], depth}, {part[x], part[y]}, kWhite});
    return out;
}

SceneBatch Radar::unknown() {
    const int columns = std::min(_units.columns(), kFogSize);
    const int rows = std::min(_units.rows(), kFogSize);
    std::vector<uint8_t> known(size_t(columns) * size_t(rows));
    for (int row = 0; row < rows; ++row)
        for (int column = 0; column < columns; ++column) {
            constexpr std::array<uint8_t, 3> kClear{0, 127, 255};
            known[size_t(row) * size_t(columns) + size_t(column)] = kClear[_units.known(column, row)];
        }
    if (!known.empty() && (!_fogPicture || known != _known)) {
        _known = known;
        for (int row = 0; row < rows; ++row)
            blur(known.data() + size_t(row) * size_t(columns), columns, 1);
        for (int column = 0; column < columns; ++column)
            blur(known.data() + column, rows, columns);
        auto picture = std::make_shared<image::Image>();
        picture->w = picture->h = kFogSize;
        picture->rgba.resize(size_t(kFogSize) * kFogSize * 4);
        // Past the landscape, what's nearest going round, for the edges to blend with.
        const auto nearest = [](int at, int count) {
            return at < count ? at : at < (count + kFogSize) / 2 ? count - 1 : 0;
        };
        for (int y = 0; y < kFogSize; ++y)
            for (int x = 0; x < kFogSize; ++x) {
                // The picture's top row is the furthest in z.
                const int row = rows - 1 - nearest(y, rows);
                const uint8_t clear = known[size_t(row) * size_t(columns) + size_t(nearest(x, columns))];
                picture->pixel(x, y)[3] = uint8_t(255 - clear);
            }
        _fogPicture = std::move(picture);
    }
    // Where the whole radar is, as the program has it, in 500ths and the other way up (0x69fa60).
    constexpr float kPart = 0.002f;
    const std::array<float, 4> whole = floats(_settings.whole);
    const float left = whole[0] * -kPart;
    const float across = 3 - whole[2] * kPart - left;
    const float top = whole[1] * -kPart;
    const float down = 3 - whole[3] * kPart - top;
    const float u = float(columns) / kFogSize;
    const float v = float(rows) / kFogSize;
    SceneBatch out = square(floats(_settings.frame),
                            {(across * _part[0] + left) * u, (down * _part[1] + top) * v,
                             (across * _part[2] + left) * u, (down * _part[3] + top) * v},
                            _view.depth - kBehind);
    out.picture = _fogPicture;
    out.blended = true;
    return out;
}

SceneBatch Radar::seen(const Scene &scene, const HeightMap *ground) const {
    // The screen's edges, by their points of a flat stage, 3,200 across:
    // most along the top, where the ground is far off.
    constexpr float kFurthest = -1000;
    constexpr float kBottom = 1560; // where the panel starts
    struct Edge {
        float x, y, u, v;
    };
    constexpr std::array<Edge, 11> kEdges{{{0, 0, 0, 0},
                                           {400, 0, 0.125f, 0},
                                           {800, 0, 0.25f, 0},
                                           {1200, 0, 0.375f, 0},
                                           {1600, 0, 0.5f, 0},
                                           {2000, 0, 0.625f, 0},
                                           {2400, 0, 0.75f, 0},
                                           {2800, 0, 0.875f, 0},
                                           {3200, 0, 1, 0},
                                           {3200, kBottom, 1, 1},
                                           {0, kBottom, 0, 1}}};
    const float depth = _view.depth - kBehind;
    const auto vertex = [&](const Place &place, float u, float v) {
        auto [x, y] = pointOf(place, _view.centre, _view.scale);
        x = std::clamp(x + _rect[0], _rect[0], std::max(_rect[0], _rect[2]));
        y = std::clamp(y + _rect[1], _rect[1], std::max(_rect[1], _rect[3]));
        return SceneVertex{{float(x), float(y), depth}, {u, v}, kYellow};
    };
    const Place from = scene.cameraOf(_cameraStage).place;
    std::array<SceneVertex, kEdges.size()> around;
    for (size_t i = 0; i < kEdges.size(); ++i) {
        const Edge &edge = kEdges[i];
        Place to = scene.convert(_settings.stage, {edge.x, edge.y, kFurthest}, _cameraStage);
        constexpr int32_t kHalvings = 8;
        const Place by{(to[0] - from[0]) / 16, (to[1] - from[1]) / 16, (to[2] - from[2]) / 16};
        if (ground)
            if (const auto met = groundMet(*ground, from, by, kHalvings);
                met && squared(*met, from) < squared(to, from))
                to = *met;
        around[i] = vertex(to, edge.u, edge.v);
    }
    SceneBatch out;
    out.texture = _cameraPicture;
    out.blended = true;
    out.adds = isAdded(_cameraPicture);
    const SceneVertex middle = vertex(from, 0.5f, 0.5f);
    for (size_t i = 0; i < around.size(); ++i)
        for (const SceneVertex &v : {middle, around[i], around[(i + 1) % around.size()]})
            out.vertices.push_back(v);
    return out;
}

void Radar::draw(Scene &scene, const HeightMap *ground) {
    if (!_started)
        return;
    std::vector<SceneBatch> &drawn = scene.stage(_settings.stage).drawn;
    drawn.clear();
    if (!_view.shown)
        return;
    if (_shown) {
        SceneBatch land = square(floats(_rect), _part, _view.depth - kBehind);
        land.texture = _picture;
        land.blended = true; // so that what's over it, at the same depth, shows
        drawn.push_back(std::move(land));
        if (_fog)
            drawn.push_back(unknown());
        if (_camera)
            drawn.push_back(seen(scene, ground));
    }
    SceneBatch dots;
    for (const Placed &p : _placed) {
        const float half = p.size / 2;
        SceneBatch one = square({p.x - half, p.y - half, p.x + half, p.y + half}, {}, _view.depth);
        for (SceneVertex &v : one.vertices)
            v.colour = p.colour;
        dots.vertices.insert(dots.vertices.end(), one.vertices.begin(), one.vertices.end());
    }
    drawn.push_back(std::move(dots));
}

} // namespace reluva::gamepp
