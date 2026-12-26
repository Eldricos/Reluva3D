// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/renderer.h"

#include <algorithm>
#include <cstddef>
#include <limits>

namespace reluva::jedi {

namespace {

// What the original has room for in a picture; what comes after isn't drawn.
constexpr size_t kMostPieces = 384;
constexpr size_t kMostWindows = 40; // seen one through another

constexpr int kUnlit = Colormap::kLevels - 1;
constexpr int kGogglesLight = 16;

// The camera is as high over the player's feet as the player is tall: 5.8 (0x30b9e).
constexpr Fixed kEyeHeight = 0x5cccc;

} // namespace

Camera cameraAtStart(const Scene &scene) {
    Vector3 place = scene.start.place;
    place.y = subtract(place.y, kEyeHeight);
    return {place, scene.start.yaw, 0, scene.start.sector};
}

// 0x50574
void SceneRenderer::draw(const Camera &camera, Surface &screen) {
    if (camera.sector < 0)
        return;
    _screen = &screen;
    _view.emplace(camera, _frame);
    _seen.assign(_scene.sectors.size(), {});
    _drawnWalls.clear();
    _drawnObjects.clear();
    _fitted = _pieces = _edgesUsed = _doorwaysUsed = 0;
    _layers.resize(kMostWindows + 1);
    _depth = 0;

    _firstWalls.clear();
    size_t walls = 0;
    for (const SceneSector &sector : _scene.sectors) {
        _firstWalls.push_back(walls);
        walls += sector.walls.size();
    }
    _open.assign(walls, false);

    // Three lamps light every model, each along one of the level's axes (0x8e424).
    const Vector3 middle = _view->toView({});
    const std::array<Vector3, 3> axes = {{{0, 0, kOne}, {0, kOne, 0}, {kOne, 0, 0}}};
    for (size_t i = 0; i < _lamps.size(); ++i)
        _lamps[i] = normalized(middle - _view->toView(axes[i]));

    Layer &layer = _layers.front();
    layer.tops.fill(_frame.top());
    layer.bottoms.fill(_frame.bottom());
    layer.depths.fill(std::numeric_limits<Fixed>::max());
    _window = wholeWindow();
    _window.sector = camera.sector;
    _window.tops = _window.outerTops = &layer.tops;
    _window.bottoms = _window.outerBottoms = &layer.bottoms;
    drawSector();
}

SceneRenderer::Window SceneRenderer::wholeWindow() const {
    Window window;
    window.left = window.spriteLeft = _frame.left();
    window.right = window.spriteRight = _frame.right();
    window.top = window.topMost = _frame.top();
    window.bottom = window.bottomLeast = _frame.bottom();
    window.lastCeiling = window.top - 1;
    window.firstFloor = window.bottom + 1;
    return window;
}

// 0x8e230, 0x8e314; smaller, 0x8deac, 0x8e07c
void SceneRenderer::drawInFront(const Picture &picture, int x, int y, Fixed distance) {
    if (!_view)
        return;
    const Fixed scale = _frame.scale();
    const auto scaled = [&](int size) { return multiply(fromWhole(size), scale) >> 16; };
    if (scale < kOne) {
        x = _frame.middleX + scaled(x - kScreenWidth / 2);
        y = _frame.middleY + scaled(y - kScreenHeight / 2);
    }
    const int right = x + scaled(picture.w - 1);
    const int bottom = y + scaled(picture.h - 1);
    const Fixed step = _frame.unscaled();
    const uint8_t *shades = shadesAt(distance, 0);
    for (int column = std::max(x, _frame.left()); column <= std::min(right, _frame.right()); ++column) {
        const int from = multiply(fromWhole(column - x), step) >> 16;
        const int last = std::min(bottom, _frame.bottom());
        drawColumn(column, std::max(y, _frame.top()), last,
                   {&picture.pixels[size_t(from) * size_t(picture.h)], picture.h, false,
                    multiply(fromWhole(bottom - last), step), step, true},
                   shades);
    }
}

// The original draws each only once, and widens it as it's put on the
// screen (0x5dfd0, 0x5e10c).
void SceneRenderer::widenColumns() {
    if (!_view || _columnStep <= 1)
        return;
    for (int row = _frame.top(); row <= _frame.bottom(); ++row)
        for (int column = _frame.left(); column <= _frame.right(); ++column)
            *pixelAt(column, row) = *pixelAt(column - column % _columnStep, row);
}

// 0x506a0
void SceneRenderer::drawSector() {
    const SceneSector &sector = sectorOf(_window.sector);
    Seen &seen = _seen[size_t(_window.sector)];
    const int light = _view->camera().hasGoggles ? kGogglesLight : sector.light >> 16;
    _light = {light, (light >> 1) + (light >> 2) + (light >> 3)};
    _depths = &_layers[_depth].depths;
    if (_depth > 0)
        *_depths = _layers[_depth - 1].depths;
    if (!seen.fitted)
        fitWalls(sector, seen);

    std::vector<WallPiece> walls;
    for (const WallPiece &piece : seen.walls)
        if (!_open[_firstWalls[size_t(_window.sector)] + size_t(piece.wall)])
            walls.push_back(piece);
    const std::vector<WallPiece> pieces =
        visiblePieces(walls, {_window.left, _window.right, _window.depth}, kMostPieces - _pieces);
    _pieces += pieces.size();
    _edges.clear();
    std::vector<Doorway> doorways;
    for (const WallPiece &piece : pieces) {
        drawWall(piece, doorways);
        _drawnWalls.push_back({_window.sector, piece.wall});
    }

    if (sector.flags[0] & Level::kSectorSky)
        drawSky(sector, Flat::kCeiling);
    else
        drawFlat(sector, Flat::kCeiling);
    if (sector.flags[0] & Level::kSectorPit)
        drawSky(sector, Flat::kFloor);
    else
        drawFlat(sector, Flat::kFloor);

    if (_depth < kMostWindows)
        drawOpenings(doorways);
    keepDepths();
    drawObjects(sector);
    seen.drawn = true;
}

void SceneRenderer::fitWalls(const SceneSector &sector, Seen &seen) {
    seen.fitted = true;
    std::vector<PlanPoint> places;
    for (const Level::Vertex &vertex : sector.vertices) {
        const Vector3 place = _view->toView({vertex.x, 0, vertex.z});
        places.push_back({place.x, place.z});
    }
    for (size_t i = 0; i < sector.walls.size() && _fitted < kMostPieces; ++i) {
        const SceneWall &wall = sector.walls[i];
        std::optional<WallPiece> piece =
            fitWall(*_view, places[size_t(wall.left)], places[size_t(wall.right)], wall.length);
        if (!piece)
            continue;
        piece->wall = int(i);
        seen.walls.push_back(*piece);
        ++_fitted;
    }
}

void SceneRenderer::drawOpenings(const std::vector<Doorway> &doorways) {
    if (doorways.empty())
        return;
    clipOpenings(doorways);
    const Window window = _window;
    const Light light = _light;
    Depths *const depths = _depths;
    const size_t firstWall = _firstWalls[size_t(window.sector)];
    for (size_t i = 0; i < doorways.size(); ++i) {
        const Doorway &doorway = doorways[i];
        const SceneWall &wall = sectorOf(window.sector).walls[size_t(doorway.piece.wall)];
        const size_t open = firstWall + size_t(doorway.piece.wall);
        _window = windowThrough(doorway);
        _window.sector = wall.next;
        // A sprite may reach into the openings on either side.
        if (i > 0 && doorways[i - 1].piece.right + 1 == doorway.piece.left)
            _window.spriteLeft = _window.left;
        if (i + 1 < doorways.size() && doorways[i + 1].piece.left - 1 == doorway.piece.right)
            _window.spriteRight = _window.right;
        _open[open] = true;
        ++_depth;
        drawSector();
        --_depth;
        _open[open] = false;
        _window = window;
        _light = light;
        _depths = depths;
        if (wall.flags[0] & SceneWall::kFence)
            drawFence(doorway);
    }
}

// Cuts each opening's rows to its window's, in the next layer (0x51378).
void SceneRenderer::clipOpenings(const std::vector<Doorway> &doorways) {
    Layer &next = _layers[_depth + 1];
    next.tops = *_window.tops;
    next.bottoms = *_window.bottoms;
    for (const Doorway &doorway : doorways) {
        const Edge &edge = doorway.edge;
        for (int x = edge.left; x <= edge.right; ++x) {
            const int top = (*_window.tops)[size_t(x)];
            const int bottom = (*_window.bottoms)[size_t(x)];
            const int from = toWhole(edge.top.at(x - edge.left));
            const int to = toWhole(edge.bottom.at(x - edge.left));
            if (from > top)
                next.tops[size_t(x)] = std::min(from, bottom + 1);
            if (to < bottom)
                next.bottoms[size_t(x)] = std::max(to, top - 1);
        }
    }
}

// 0x5155c
SceneRenderer::Window SceneRenderer::windowThrough(const Doorway &doorway) const {
    const Edge &edge = doorway.edge;
    Window window = _window;
    window.previous = _window.sector;
    window.top = std::max(_window.top, edge.topLeast);
    window.bottom = std::min(_window.bottom, edge.bottomMost);
    window.topMost = std::max(_window.topMost, edge.topMost);
    window.bottomLeast = std::min(_window.bottomLeast, edge.bottomLeast);
    window.lastCeiling = window.top - 1;
    window.firstFloor = window.bottom + 1;
    window.left = doorway.piece.left;
    window.right = doorway.piece.right;
    window.depth = std::min(doorway.piece.start.z, doorway.piece.endZ);
    window.outerTops = _window.tops;
    window.outerBottoms = _window.bottoms;
    window.tops = &_layers[_depth + 1].tops;
    window.bottoms = &_layers[_depth + 1].bottoms;
    return window;
}

// What stands in the sector a window is in may be hidden by what's seen through it.
void SceneRenderer::keepDepths() {
    if (_depth == 0 || (sectorOf(_window.sector).flags[0] & Level::kSectorHidesNothing) ||
        _seen[size_t(_window.previous)].drawn)
        return;
    std::copy(_depths->begin() + _window.left, _depths->begin() + _window.right + 1,
              _layers[_depth - 1].depths.begin() + _window.left);
}

const uint8_t *SceneRenderer::shadesOf(int level) const {
    if (level >= kUnlit)
        return nullptr;
    return &_scene.colormap.shades[size_t(std::max(level, 0)) * 256];
}

const uint8_t *SceneRenderer::shadesAt(Fixed z, int wallLight) const {
    if (_light.own >= kUnlit)
        return nullptr;
    const Fixed far = std::max(z, 0);
    const int light = std::max(beamAt(far), _light.own);
    return shadesOf(std::max(light - (far >> 20) - (far >> 21), _light.least) + wallLight);
}

int SceneRenderer::beamAt(Fixed z) const {
    const int given = _view->camera().light;
    if (given <= 0)
        return 0;
    const auto &falloff = _scene.colormap.falloff;
    return std::max(given - falloff[std::min(size_t(std::max(z, 0) >> 14), falloff.size() - 1)], 0);
}

const Bitmap::Part *SceneRenderer::textureOf(int index, int part) const {
    if (index < 0 || size_t(part) >= _scene.textures[size_t(index)].parts.size())
        return nullptr;
    return &_scene.textures[size_t(index)].parts[size_t(part)];
}

void SceneRenderer::drawColumn(int x, int top, int bottom, const Column &column, const uint8_t *shades) {
    Fixed v = column.v;
    uint8_t *to = pixelAt(x, bottom);
    for (int row = bottom; row >= top; --row) {
        const int at = column.repeats ? (v >> 16) & (column.height - 1) : v >> 16;
        if (at >= 0 && at < column.height) {
            const uint8_t color = column.pixels[at];
            if (color != 0 || !column.seeThrough)
                *to = shades ? shades[color] : color;
        }
        v = add(v, column.step);
        to -= kScreenWidth;
    }
}

} // namespace reluva::jedi
