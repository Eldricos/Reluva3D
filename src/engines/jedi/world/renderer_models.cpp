// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Models: their polygons put in order, lit and coloured in.

#include "engines/jedi/world/polygons.h"
#include "engines/jedi/world/scene_drawer.h"
#include "engines/jedi/world/sorting.h"

#include <algorithm>
#include <cstddef>
#include <span>

namespace reluva::jedi {

namespace {

constexpr Fixed kFullLight = fromWhole(Colormap::kLevels - 1);

// Of how plain models are: with a texture or two, and with none.
constexpr int kFewTextures = 2;
constexpr int kFlatModels = 3;

/** A model's places and directions, as the camera has them. */
template<typename Number>
std::vector<VectorOf<Number>> toView(const std::vector<Vector3> &from, const MatrixOf<Number> &turn,
                                     const VectorOf<Number> &place) {
    std::vector<VectorOf<Number>> out;
    out.reserve(from.size());
    for (const Vector3 &v : from)
        out.push_back(turn * toNumbers<Number>(v) + place);
    return out;
}

Fixed half(Fixed value) {
    return value >> 1;
}
Fine half(Fine value) {
    return value / 2;
}

bool isTextured(Shading shading) {
    return shading == Shading::kTexture || shading == Shading::kGouraudTexture;
}

bool isLitByCorner(Shading shading) {
    return shading == Shading::kGouraud || shading == Shading::kGouraudTexture;
}

/** How a polygon is coloured in when the player asks for plainer models (0x594f2). */
Shading plainer(Shading shading, int plainness) {
    if (plainness >= kFlatModels || (plainness == kFewTextures && shading == Shading::kTexture))
        return Shading::kFlat;
    if (plainness > 0 && shading == Shading::kGouraudTexture)
        return Shading::kGouraud;
    return shading;
}

} // namespace

// 0x59298
template<typename Number>
bool SceneDrawer<Number>::drawModel(const SceneObject &object, const SceneModel &model) {
    if (model.polygons.empty())
        return false;
    const Matrix camera{
        {_view->cosYaw(), 0, -_view->sinYaw()}, {0, wholeNumber<Number>(1), 0}, {_view->sinYaw(), 0, _view->cosYaw()}};
    const Vector place = camera * toNumbers<Number>(object.place - _view->camera().place);
    const Matrix turn = camera * toNumbers<Number>(object.turn);
    const std::vector<Vector> vertices = toView(model.vertices, turn, place);
    if (model.dots) {
        drawDots(vertices, uint8_t(model.polygons.front().color));
        return false;
    }
    std::vector<Fixed> lights;
    const std::vector<Vector> normals = toView(model.normals, turn, place);
    for (size_t i = 0; i < normals.size(); ++i)
        lights.push_back(cornerLight(normals[i] - vertices[i], toFixed(vertices[i].z)));

    struct Face {
        const SceneModel::Polygon *polygon;
        Vector normal;
        Number z;
    };
    std::vector<Face> faces;
    for (const SceneModel::Polygon &polygon : model.polygons) {
        const Vector &corner = vertices[size_t(polygon.vertices[1])];
        const Vector normal = turn * toNumbers<Number>(polygon.normal) + place - corner;
        if (dot(normal, Vector() - corner) < 0)
            continue; // seen from behind
        Number sum = 0;
        for (int i = 0; i < polygon.corners; ++i)
            sum = add(sum, vertices[size_t(polygon.vertices[size_t(i)])].z);
        faces.push_back({&polygon, normal, divide(sum, wholeNumber<Number>(polygon.corners))});
    }
    sortAsOriginal(std::span(faces), [](const Face &a, const Face &b) { return a.z < b.z; }); // 0x597e4

    bool isDrawn = false;
    for (const Face &face : faces) {
        const SceneModel::Polygon &polygon = *face.polygon;
        std::vector<PolygonCorner> corners;
        for (size_t i = 0; i < size_t(polygon.corners); ++i) {
            const size_t vertex = size_t(polygon.vertices[i]);
            const Vector &v = vertices[vertex];
            corners.push_back({{},
                               {v.x, v.y, v.z, toNumber<Number>(polygon.u[i]), toNumber<Number>(polygon.v[i]),
                                vertex < lights.size() ? toNumber<Number>(lights[vertex]) : Number(0)}});
        }
        corners = cutToView(*_view, std::move(corners));
        if (corners.size() < 3)
            continue;
        isDrawn = true;
        putOnScreen(*_view, corners);
        const Bitmap::Part *texture = nullptr;
        if (polygon.texture >= 0 && !model.textures[size_t(polygon.texture)].parts.empty())
            texture = &model.textures[size_t(polygon.texture)].parts.front();
        const Shading shading = plainer(polygon.shading, _settings.modelPlainness);
        if (shading == Shading::kPlane) {
            if (texture)
                drawPlane(corners, *texture,
                          toNumber<Number>(add(model.vertices[size_t(polygon.vertices[0])].y, object.place.y)));
            continue;
        }
        PolygonLook look;
        look.texture = texture && isTextured(shading) ? &texture->picture : nullptr;
        look.color = uint8_t(polygon.color);
        look.isLitByCorner = isLitByCorner(shading);
        look.shades = faceShades(face.normal, toFixed(face.z));
        drawPolygon(corners, look);
    }
    return isDrawn;
}

// 0x59c98
template<typename Number>
void SceneDrawer<Number>::drawDots(const std::vector<Vector> &vertices, uint8_t color) {
    for (const Vector &v : vertices) {
        if (v.z <= wholeNumber<Number>(1))
            continue;
        const int left = toWhole(_view->columnOf(v.x, v.z));
        const int top = toWhole(_view->rowOf(v.y, v.z));
        const int size = _view->frame().screen.scale;
        for (int x = std::max(left, _view->frame().left()); x <= std::min(left + size - 1, _view->frame().right());
             ++x) {
            if (v.z >= (*_depths)[size_t(x)])
                continue;
            const int first = std::max({top, _window.top, (*_window.tops)[size_t(x)]});
            const int last = std::min({top + size - 1, _window.bottom, (*_window.bottoms)[size_t(x)]});
            for (int row = first; row <= last; ++row)
                *pixelAt(x, row) = color;
        }
    }
}

template<typename Number>
Fixed SceneDrawer<Number>::lampLight(const Vector &normal) const {
    Fixed sum = 0;
    for (const Vector &lamp : _lamps)
        sum = add(sum, multiply(std::max(toFixed(dot(normal, lamp)), 0), kFullLight));
    return multiply(sum, _light.own << 11);
}

// 0x59ae0
template<typename Number>
Fixed SceneDrawer<Number>::cornerLight(const Vector &normal, Fixed z) const {
    if (_light.own >= Colormap::kLevels - 1)
        return kFullLight;
    const Fixed far = std::max(z, 0);
    const Fixed light =
        std::max(lampLight(normal) + fromWhole(beamAt(z)), fromWhole(_light.own)) - (far >> 21) - (far >> 20);
    return std::clamp(std::max(light, _light.least), 0, kFullLight);
}

// 0x5f654, 0x5f7cc
template<typename Number>
const uint8_t *SceneDrawer<Number>::faceShades(const Vector &normal, Fixed z) const {
    if (_light.own >= Colormap::kLevels - 1)
        return nullptr;
    const Fixed far = std::max(z, 0);
    const int lamps = lampLight(normal) >> 16;
    if (lamps >= Colormap::kLevels - 1)
        return nullptr;
    return shadesOf(std::max(std::max(lamps + beamAt(z), _light.own) - (far >> 21) - (far >> 20), _light.least));
}

// 0x5e238, 0x5e4d0, 0x5e914, 0x5ec80: in columns, between its upper and
// its lower edges.
template<typename Number>
void SceneDrawer<Number>::drawPolygon(const std::vector<PolygonCorner> &corners, const PolygonLook &look) {
    constexpr size_t kX = PolygonCorner::kX;
    constexpr size_t kY = PolygonCorner::kY;
    size_t left = 0;
    size_t right = 0;
    for (size_t i = 1; i < corners.size(); ++i) {
        if (corners[i].at[kX] < corners[left].at[kX])
            left = i;
        if (corners[i].at[kX] > corners[right].at[kX])
            right = i;
    }
    const auto [least, most] =
        std::ranges::minmax(corners, {}, [](const PolygonCorner &corner) { return corner.at[kY]; });
    if (corners[left].at[kX] >= corners[right].at[kX] || least.at[kY] > _window.bottom || most.at[kY] < _window.top)
        return;
    const bool isPlain = !look.texture && !look.isLitByCorner;
    EdgeWalk<Number> upper(corners, PolygonCorner::kX, right, 1, _view->frame().right(), isPlain);
    EdgeWalk<Number> lower(corners, PolygonCorner::kX, right, -1, _view->frame().right(), isPlain);
    if (!upper.start(left) || !lower.start(left))
        return;
    for (int x = corners[left].pixel(kX); x <= _view->frame().right(); ++x) {
        if (x >= _view->frame().left())
            drawPolygonColumn(x, look, upper.now, lower.now);
        const Number depth = lower.now.at[PolygonCorner::kZ];
        const bool turned = upper.turns();
        const bool turnsToo = lower.turns();
        if (!upper.step() || !lower.step())
            return;
        // The original moves the lower edge's depth on with the upper edge,
        // and so not where that goes round a corner (0x5e803).
        if (turned && !turnsToo)
            lower.now.at[PolygonCorner::kZ] = depth;
    }
}

template<typename Number>
void SceneDrawer<Number>::drawPolygonColumn(int x, const PolygonLook &look, PolygonCorner &upper,
                                            PolygonCorner &lower) {
    constexpr size_t kU = PolygonCorner::kU;
    constexpr size_t kV = PolygonCorner::kV;
    constexpr size_t kLight = PolygonCorner::kLight;
    const int from = upper.pixel(PolygonCorner::kY);
    const int to = lower.pixel(PolygonCorner::kY);
    if (half(add(upper.at[PolygonCorner::kZ], lower.at[PolygonCorner::kZ])) >= (*_depths)[size_t(x)] ||
        from > _window.bottom || to < _window.top)
        return;
    const int top = std::max(from, (*_objectTops)[size_t(x)]);
    const int bottom = std::min(to, (*_objectBottoms)[size_t(x)]);
    if (top > bottom)
        return;
    if (look.texture) {
        const auto keepWithin = [](Number &at, int size) {
            at = at < wholeNumber<Number>(size) ? std::max(at, Number(0)) : wholeNumber<Number>(size - 1);
        };
        for (PolygonCorner *corner : {&upper, &lower}) {
            keepWithin(corner->at[kU], look.texture->w);
            keepWithin(corner->at[kV], look.texture->h);
        }
    }
    const Number length = wholeNumber<Number>(to - from + 1);
    const Number perRow = divide(wholeNumber<Number>(1), length);
    const auto slope = [&](size_t i) { return multiply(subtract(upper.at[i], lower.at[i]), perRow); };
    const Fixed stepU = toFixed(slope(kU));
    const Fixed stepV = toFixed(slope(kV));
    const Fixed stepLight =
        toFixed(look.texture ? slope(kLight) : divide(subtract(upper.at[kLight], lower.at[kLight]), length));
    const Fixed below = fromWhole(to - bottom);
    Fixed u = add(toFixed(lower.at[kU]), multiply(below, stepU));
    Fixed v = add(toFixed(lower.at[kV]), multiply(below, stepV));
    Fixed light = add(toFixed(lower.at[kLight]), multiply(below, stepLight));
    // Every other pixel is half a level darker, for smoother changes.
    bool isDarker = (x & 1) == (bottom & 1);
    uint8_t *pixel = pixelAt(x, bottom);
    for (int row = bottom; row >= top; --row, pixel -= _screen->pitch) {
        uint8_t color = look.color;
        if (look.texture) {
            // Rounding can take it past a column's end, into the next one.
            const int at = (u >> 16) * look.texture->h + (v >> 16);
            color = look.texture->pixels[size_t(std::clamp(at, 0, int(look.texture->pixels.size()) - 1))];
        }
        if (look.isLitByCorner) {
            const Fixed darker = light - kHalf;
            const int level = (isDarker && darker >= 0 ? darker : light) >> 16;
            color = _scene.colormap.shades[size_t(std::clamp(level, 0, Colormap::kLevels - 1)) * 256 + color];
        } else if (look.shades) {
            color = look.shades[color];
        }
        *pixel = color;
        isDarker = !isDarker;
        u = add(u, stepU);
        v = add(v, stepV);
        light = add(light, stepLight);
    }
}

// 0x5f1ac: in rows, as a floor or a ceiling, moved as the sector's is.
template<typename Number>
void SceneDrawer<Number>::drawPlane(const std::vector<PolygonCorner> &corners, const Bitmap::Part &texture,
                                    Number height) {
    constexpr size_t kX = PolygonCorner::kX;
    constexpr size_t kY = PolygonCorner::kY;
    size_t top = 0;
    size_t bottom = 0;
    for (size_t i = 1; i < corners.size(); ++i) {
        if (corners[i].at[kY] < corners[top].at[kY])
            top = i;
        if (corners[i].at[kY] > corners[bottom].at[kY])
            bottom = i;
    }
    if (corners[top].at[kY] >= corners[bottom].at[kY] || corners[top].at[kY] > _window.bottom ||
        corners[bottom].at[kY] < _window.top)
        return;
    const SceneSector &sector = sectorOf(_window.sector);
    const Covering &moved = corners[bottom].at[kY] <= _view->middleRow() ? sector.ceiling : sector.floor;
    const FlatPlane plane{&texture, subtract(height, toNumber<Number>(_view->camera().place.y)),
                          toNumber<Number>(moved.x), toNumber<Number>(moved.y), texture.seeThrough()};
    EdgeWalk<Number> left(corners, PolygonCorner::kY, bottom, -1, _view->frame().bottom(), true);
    EdgeWalk<Number> right(corners, PolygonCorner::kY, bottom, 1, _view->frame().bottom(), true);
    if (!left.start(top) || !right.start(top))
        return;
    for (int row = corners[top].pixel(kY); row <= _view->frame().bottom(); ++row) {
        int first = left.now.pixel(kX);
        int last = right.now.pixel(kX);
        if (row >= _window.top && trim(row, first, last))
            drawSpan(row, first, last, plane, last - 1);
        if (!left.step() || !right.step())
            return;
    }
}

template bool SceneDrawer<Fixed>::drawModel(const SceneObject &object, const SceneModel &model);
template bool SceneDrawer<Fine>::drawModel(const SceneObject &object, const SceneModel &model);

} // namespace reluva::jedi
