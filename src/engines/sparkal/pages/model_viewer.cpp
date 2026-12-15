// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page for the models, Maxis's .MAX files
// (docs/engines/sparkal/games/streets/formats/max.md).

#include "engines/sparkal/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr int kListW = 300;
constexpr int kRowH = font::kLineHeight + 1;
constexpr int kTop = 40;
constexpr int kViewX = kListW + 8; // the model's square, right of the list
constexpr int kViewSize = kViewerW - kViewX - 8;
constexpr double kTilt = 0.45; // radians the view looks down
constexpr Color kBackground = {40, 40, 48};
constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 150, 160};
constexpr Color kSelected = {70, 90, 140};
constexpr Color kError = {255, 120, 120};
constexpr Color kTextured = {170, 170, 170};
constexpr uint8_t kTexture = 13;
constexpr uint8_t kFlat = 15;
constexpr uint8_t kAtlas = 18;
constexpr uint8_t kGradient = 19;
constexpr int kAtlasCell = 32; // an atlas is 8 by 8 cells of 32 pixels
constexpr int32_t kNoUv = INT32_MIN;

struct Projected {
    double x;
    double y;
    double depth; // larger is nearer
    double u = 0; // the texture's coordinates, 1 its width or a cell's
    double v = 0;
};

void plot(Surface &s, int x, int y, Color c) {
    if (x < kViewX || y < kTop || x >= kViewX + kViewSize || y >= kTop + kViewSize)
        return;
    uint8_t *p = s.row(y) + size_t(x) * 4;
    p[0] = c.r;
    p[1] = c.g;
    p[2] = c.b;
    p[3] = 255;
}

void line(Surface &s, Projected a, Projected b, Color c) {
    const int steps = int(std::max(std::abs(b.x - a.x), std::abs(b.y - a.y))) + 1;
    for (int i = 0; i <= steps; i++) {
        const double t = double(i) / steps;
        plot(s, int(std::lround(a.x + (b.x - a.x) * t)), int(std::lround(a.y + (b.y - a.y) * t)), c);
    }
}

// A polygon filled by rows, even-odd, so a face that folds over itself
// still draws; each pixel's colour from `colour(u, v, out)`, which says
// false where it's see-through. Coordinates are taken across the screen,
// not in depth: textures bend a little on faces seen at a slant.
template<typename ColourAt>
void fillPolygon(Surface &s, const std::vector<Projected> &p, ColourAt colour) {
    double top = p[0].y;
    double bottom = p[0].y;
    for (const Projected &q : p) {
        top = std::min(top, q.y);
        bottom = std::max(bottom, q.y);
    }
    struct Crossing {
        double x;
        double u;
        double v;
    };
    std::vector<Crossing> xs;
    for (int y = int(std::ceil(top)); y <= int(std::floor(bottom)); y++) {
        xs.clear();
        const double yc = y + 0.5;
        for (size_t i = 0; i < p.size(); i++) {
            const Projected &a = p[i];
            const Projected &b = p[(i + 1) % p.size()];
            if ((a.y <= yc) == (b.y <= yc))
                continue;
            const double t = (yc - a.y) / (b.y - a.y);
            xs.push_back({a.x + (b.x - a.x) * t, a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t});
        }
        std::sort(xs.begin(), xs.end(), [](const Crossing &a, const Crossing &b) { return a.x < b.x; });
        for (size_t i = 0; i + 1 < xs.size(); i += 2) {
            const Crossing &l = xs[i];
            const Crossing &r = xs[i + 1];
            const double span = std::max(r.x - l.x, 1e-9);
            for (int x = int(std::ceil(l.x - 0.5)); x <= int(std::floor(r.x - 0.5)); x++) {
                const double t = std::clamp((x + 0.5 - l.x) / span, 0.0, 1.0);
                Color c;
                if (colour(l.u + (r.u - l.u) * t, l.v + (r.v - l.v) * t, c))
                    plot(s, x, y, c);
            }
        }
    }
}

// How far into its repeat a coordinate is, 0 to just under 1.
double wrap(double t) {
    return t - std::floor(t);
}

Color shade(Color c, double light) {
    return {uint8_t(c.r * light), uint8_t(c.g * light), uint8_t(c.b * light)};
}

} // namespace

ModelPage::ModelPage(Surface &screen, const std::vector<std::filesystem::path> &files, const TextureFile *textures)
    : _screen(screen), _textures(textures) {
    for (const std::filesystem::path &path : files) {
        MaxFile file;
        if (Error e = file.open(path)) {
            _errors.push_back(path.filename().string() + ": " + e.message);
            continue;
        }
        for (size_t i = 0; i < file.objects().size(); i++)
            _models.push_back({_files.size(), i});
        _files.push_back(std::move(file));
    }
}

void ModelPage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown || _models.empty())
        return;
    const size_t n = _models.size();
    switch (ev.key) {
    case key::kUp:
        _current = _current > 0 ? _current - 1 : 0;
        break;
    case key::kDown:
        _current = std::min(_current + 1, n - 1);
        break;
    case key::kPageUp:
        _current = _current > 10 ? _current - 10 : 0;
        break;
    case key::kPageDown:
        _current = std::min(_current + 10, n - 1);
        break;
    case key::kHome:
        _current = 0;
        break;
    case key::kEnd:
        _current = n - 1;
        break;
    case key::kLeft:
        _turn = (_turn + 345) % 360;
        break;
    case key::kRight:
        _turn = (_turn + 15) % 360;
        break;
    case 'w':
        _wires = !_wires;
        break;
    case 't':
        _textured = !_textured;
        break;
    default:
        return;
    }
    redraw();
}

void ModelPage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    if (_models.empty())
        return;
    font::drawText(_screen, 4, 4,
                   std::to_string(_current + 1) + "/" + std::to_string(_models.size()) +
                       " models (Up/Down: another, Left/Right: turn, W: wires, T: textures, Tab: next page)",
                   kDim);
    const int rows = (_screen.h - kTop - 4) / kRowH;
    const size_t first = _current > size_t(rows / 2) ? _current - size_t(rows / 2) : 0;
    for (int i = 0; i < rows && first + size_t(i) < _models.size(); i++) {
        const Model &m = _models[first + size_t(i)];
        const MaxObject &o = _files[m.file].objects()[m.object];
        const int y = kTop + i * kRowH;
        if (first + size_t(i) == _current)
            fillRect(_screen, 0, y - 1, kListW, kRowH, kSelected);
        font::drawText(_screen, 4, y, _files[m.file].name() + " " + std::to_string(o.id) + " " + o.name, kText);
    }
    const Model &m = _models[_current];
    const MaxObject &o = _files[m.file].objects()[m.object];
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s (%s): %zu points, %zu faces, radius %.1f", o.name.c_str(), o.label.c_str(),
                  o.points.size(), o.faces.size(), o.radius / 65536.0);
    font::drawText(_screen, kViewX, kTop - kRowH - 4, buf, kText);
    drawModel(_files[m.file], o);
    if (!_errors.empty())
        font::drawText(_screen, kViewX, kViewerH - kRowH, _errors.front(), kError);
}

// Seen from the side, turned about the up axis (y) and tilted down, at a
// scale that fits its points in the square.
void ModelPage::drawModel(const MaxFile &file, const MaxObject &object) {
    const double turn = _turn * std::numbers::pi / 180;
    const double ct = std::cos(turn);
    const double st = std::sin(turn);
    const double cp = std::cos(kTilt);
    const double sp = std::sin(kTilt);
    struct View {
        double x;
        double y;
        double z;
    };
    // Its middle and reach from the points as they are, so it keeps its
    // size as it turns.
    double lo[3] = {1e30, 1e30, 1e30};
    double hi[3] = {-1e30, -1e30, -1e30};
    for (size_t i = 1; i < object.points.size(); i++) {
        const MaxPoint &p = object.points[i];
        const double c[3] = {p.x / 65536.0, p.y / 65536.0, p.z / 65536.0};
        for (int a = 0; a < 3; a++) {
            lo[a] = std::min(lo[a], c[a]);
            hi[a] = std::max(hi[a], c[a]);
        }
    }
    if (object.points.size() < 2)
        return;
    const double mid[3] = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
    double reach = 1e-6;
    std::vector<View> view;
    for (const MaxPoint &p : object.points) {
        const double x = p.x / 65536.0 - mid[0];
        const double y = p.y / 65536.0 - mid[1];
        const double z = p.z / 65536.0 - mid[2];
        const double rx = x * ct - z * st;
        const double rz = x * st + z * ct;
        view.push_back({rx, y * cp - rz * sp, y * sp + rz * cp});
        if (view.size() > 1)
            reach = std::max(reach, std::sqrt(x * x + y * y + z * z));
    }
    const double scale = (kViewSize - 20) / (2 * reach);
    auto project = [&](uint16_t i) {
        const View &v = view[i];
        return Projected{kViewX + kViewSize / 2.0 + v.x * scale, kTop + kViewSize / 2.0 - v.y * scale, v.z};
    };

    std::vector<std::pair<double, size_t>> order;
    for (size_t i = 0; i < object.faces.size(); i++) {
        double depth = 0;
        for (uint16_t p : object.faces[i].points)
            depth += view[p].z;
        order.push_back({object.faces[i].points.empty() ? 0 : depth / double(object.faces[i].points.size()), i});
    }
    std::sort(order.begin(), order.end());
    std::vector<Projected> poly;
    for (const auto &[depth, i] : order) {
        const MaxFace &f = object.faces[i];
        poly.clear();
        bool hasUvs = true;
        for (size_t k = 0; k < f.points.size(); k++) {
            Projected q = project(f.points[k]);
            if (f.uvs[k].u == kNoUv || f.uvs[k].v == kNoUv)
                hasUvs = false;
            q.u = f.uvs[k].u / 65536.0;
            q.v = f.uvs[k].v / 65536.0;
            poly.push_back(q);
        }
        const Color base = f.type == kFlat || f.type == kGradient ? file.palette()[f.colour] : kTextured;
        if (_wires || poly.size() < 3) {
            for (size_t k = 0; k < poly.size(); k++)
                line(_screen, poly[k], poly[(k + 1) % poly.size()], base);
            continue;
        }
        // Lit by how squarely the face looks at the viewer.
        const View &a = view[f.points[0]];
        const View &b = view[f.points[1]];
        const View &c = view[f.points[2]];
        const double nx = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y);
        const double ny = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
        const double nz = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
        const double light = len > 0 ? 0.45 + 0.55 * std::abs(nz) / len : 1.0;
        // A texture by its number, or a cell of an atlas, repeated where
        // the coordinates pass 1 (formats/textures.md).
        const std::vector<Texture> *pictures = _textures ? &_textures->textures() : nullptr;
        const size_t which = f.type == kAtlas ? f.atlas : f.colour;
        const bool textured = _textured && hasUvs && pictures && which < pictures->size() &&
                              (f.type == kTexture || (f.type == kAtlas && (*pictures)[which].width >= 8 * kAtlasCell &&
                                                      (*pictures)[which].height >= 8 * kAtlasCell));
        if (!textured) {
            const Color flat = shade(base, light);
            fillPolygon(_screen, poly, [&](double, double, Color &out) {
                out = flat;
                return true;
            });
            continue;
        }
        const Texture &t = (*pictures)[which];
        const std::array<Color, 256> &palette = file.palette();
        if (f.type == kTexture) {
            fillPolygon(_screen, poly, [&](double u, double v, Color &out) {
                const uint8_t index = t.at(int(wrap(u) * t.width), int(wrap(v) * t.height));
                out = shade(palette[index], light);
                return index != 0;
            });
            continue;
        }
        const int cellX = (f.colour % 8) * kAtlasCell;
        const int cellY = (f.colour / 8) * kAtlasCell;
        fillPolygon(_screen, poly, [&](double u, double v, Color &out) {
            const uint8_t index = t.at(cellX + int(wrap(u) * kAtlasCell), cellY + int(wrap(v) * kAtlasCell));
            out = shade(palette[index], light);
            return index != 0;
        });
    }
}

} // namespace reluva::sparkal
