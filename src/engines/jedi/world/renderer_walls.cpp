// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The walls of a sector: their parts over and under an opening, the signs
// on them, and what's in an opening that's seen through. The original has
// a drawer for each kind of wall, alike but for the parts they have
// (0x534c8, 0x53d94, 0x54970, 0x55534, 0x56500).

#include "engines/jedi/world/renderer.h"

#include <algorithm>
#include <cstddef>

namespace reluva::jedi {

namespace {

constexpr size_t kMostEdges = 384;
constexpr size_t kMostDoorways = 128;

} // namespace

SceneRenderer::Ends SceneRenderer::rowsOf(const WallPiece &piece, Fixed height) const {
    const Fixed under = subtract(height, _view->camera().place.y);
    return {_view->rowOf(under, piece.start.z), _view->rowOf(under, piece.endZ)};
}

SceneRenderer::Line SceneRenderer::lineAt(const WallPiece &piece, const Ends &rows) const {
    const Fixed slope = divide(subtract(rows.right, rows.left), fromWhole(piece.fullRight - piece.fullLeft));
    return {add(rows.left, multiply(slope, fromWhole(piece.left - piece.fullLeft))), slope};
}

SceneRenderer::Hit SceneRenderer::hit(const WallPiece &piece, int column) const {
    const Fixed x = piece.start.x;
    const Fixed z = piece.start.z;
    if (piece.alongZ) {
        const Fixed across = add(x, multiply(-piece.slope, z));
        const Fixed at = divide(across, subtract(_view->widthPerDepth(column), piece.slope));
        return {at, add(piece.u, multiply(subtract(at, z), piece.uSlope))};
    }
    const Fixed ahead = add(z, multiply(-piece.slope, x));
    const Fixed along = subtract(divide(ahead, subtract(_view->depthPerWidth(column), piece.slope)), x);
    return {add(z, multiply(along, piece.slope)), add(piece.u, multiply(along, piece.uSlope))};
}

SceneRenderer::Edge SceneRenderer::edgeOf(const WallPiece &piece, const Line &top, const Line &bottom) const {
    const auto rows = [&](const Line &line) {
        return std::minmax(
            {toWhole(line.y), toWhole(add(line.y, multiply(line.slope, fromWhole(piece.right - piece.left))))});
    };
    const auto [topLeast, topMost] = rows(top);
    const auto [bottomLeast, bottomMost] = rows(bottom);
    return {piece.left, piece.right, top, bottom, topLeast, topMost, bottomLeast, bottomMost};
}

void SceneRenderer::stopFlats(const Edge &edge) {
    if (_edgesUsed == kMostEdges)
        return;
    ++_edgesUsed;
    _edges.push_back(edge);
    _window.lastCeiling = std::min(std::max(_window.lastCeiling, edge.topMost - 1), _window.bottom);
    _window.firstFloor = std::max(std::min(_window.firstFloor, edge.bottomLeast + 1), _window.top);
}

void SceneRenderer::openDoorway(const WallPiece &piece, const Line &top, const Line &bottom,
                                std::vector<Doorway> &doorways) {
    if (_doorwaysUsed == kMostDoorways)
        return;
    ++_doorwaysUsed;
    doorways.push_back({piece, edgeOf(piece, top, bottom)});
}

// A wall whose ceiling is under the window, or its floor over it.
void SceneRenderer::hideWall(const WallPiece &piece, bool below) {
    const Line line{fromWhole(below ? _window.bottom + 1 : _window.top - 1), 0};
    stopFlats(edgeOf(piece, line, line));
    for (int x = piece.left; x <= piece.right; ++x) {
        // The other row stays as an earlier wall left it.
        if (below)
            _ceilingEnds[size_t(x)] = _window.bottom;
        else
            _floorStarts[size_t(x)] = _window.top;
        (*_depths)[size_t(x)] = hit(piece, x).z;
    }
}

void SceneRenderer::drawWall(const WallPiece &piece, std::vector<Doorway> &doorways) {
    const SceneSector &sector = sectorOf(_window.sector);
    const SceneWall &wall = sector.walls[size_t(piece.wall)];
    const SceneSector *next = wall.next >= 0 ? &sectorOf(wall.next) : nullptr;
    // Between two skies there's no wall, nor between two pits.
    const bool noTop = next && (next->flags[0] & Level::kSectorJoinsSky);
    const bool noBottom = next && (next->flags[0] & Level::kSectorJoinsPit);
    const bool hasTop = next && (wall.parts & SceneWall::kHasTop) && !noTop;
    const bool hasBottom = next && (wall.parts & SceneWall::kHasBottom) && !noBottom;

    const auto isBelow = [&](const Ends &rows) {
        return toWhole(rows.left) > _window.bottom && toWhole(rows.right) > _window.bottom;
    };
    const auto isAbove = [&](const Ends &rows) {
        return toWhole(rows.left) < _window.top && toWhole(rows.right) < _window.top;
    };
    Ends ceilingRows = rowsOf(piece, sector.ceilingHeight);
    if (noTop && (sector.flags[0] & Level::kSectorSky))
        ceilingRows = {fromWhole(_view->frame().top()), fromWhole(_view->frame().top())};
    if (isBelow(ceilingRows))
        return hideWall(piece, true);
    Ends floorRows = rowsOf(piece, sector.floorHeight);
    if (noBottom && (sector.flags[0] & Level::kSectorPit))
        floorRows = {fromWhole(_view->frame().bottom()), fromWhole(_view->frame().bottom())};
    if (isAbove(floorRows))
        return hideWall(piece, false);

    const Line ceiling = lineAt(piece, ceilingRows);
    const Line floor = lineAt(piece, floorRows);
    stopFlats(edgeOf(piece, ceiling, floor));
    for (int x = piece.left; x <= piece.right; ++x) {
        _ceilingEnds[size_t(x)] = toWhole(ceiling.at(x - piece.left)) - 1;
        _floorStarts[size_t(x)] = toWhole(floor.at(x - piece.left)) + 1;
    }
    // With both an upper and a lower part, and neither in the window, what
    // was there stays (0x55534).
    const bool hasBoth = hasTop && hasBottom;
    if (!hasBoth || !isAbove(rowsOf(piece, next->ceilingHeight)) || !isBelow(rowsOf(piece, next->floorHeight)))
        for (int x = piece.left; x <= piece.right; ++x)
            (*_depths)[size_t(x)] = hit(piece, x).z;
    if (!next) {
        drawPart(wall, piece, {wall.middle, wall.middleHeight, ceiling, floor, true});
        return;
    }

    Line openTop = ceiling;
    Line openBottom = floor;
    bool isSeen = next->floorHeight > next->ceilingHeight;
    if (hasTop) {
        const Ends rows = rowsOf(piece, next->ceilingHeight);
        openTop = lineAt(piece, rows);
        isSeen = (hasBottom ? isSeen : sector.floorHeight > next->ceilingHeight) &&
                 (toWhole(rows.left) < _window.bottom || toWhole(rows.right) < _window.bottom);
        if (isAbove(rows)) {
            for (int x = piece.left; x <= piece.right; ++x) {
                _ceilingEnds[size_t(x)] = _window.top - 1;
                if (!hasBottom)
                    _floorStarts[size_t(x)] = std::min(_floorStarts[size_t(x)], (*_window.bottoms)[size_t(x)] + 1);
            }
        } else {
            drawPart(wall, piece, {wall.top, wall.topHeight, ceiling, openTop, !hasBottom});
        }
        openTop = openTop.moved(kOne);
    }
    if (hasBottom) {
        const Ends rows = rowsOf(piece, next->floorHeight);
        openBottom = lineAt(piece, rows);
        isSeen = (hasTop ? isSeen : sector.ceilingHeight < next->floorHeight) &&
                 (toWhole(rows.left) > _window.top || toWhole(rows.right) > _window.top);
        if (isBelow(rows)) {
            for (int x = piece.left; x <= piece.right; ++x) {
                _floorStarts[size_t(x)] = _window.bottom + 1;
                if (!hasTop)
                    _ceilingEnds[size_t(x)] = std::min(_ceilingEnds[size_t(x)], (*_window.bottoms)[size_t(x)] - 1);
            }
        } else {
            drawPart(wall, piece, {wall.bottom, wall.bottomHeight, openBottom, floor, true});
        }
        openBottom = openBottom.moved(-kOne);
    }
    if (isSeen)
        openDoorway(piece, openTop, openBottom, doorways);
}

void SceneRenderer::drawPart(const SceneWall &wall, const WallPiece &piece, const Part &part) {
    const Bitmap::Part *texture = textureOf(part.covering.texture);
    if (!texture)
        return;
    const Picture &picture = texture->picture;
    for (int x = piece.left; x <= piece.right; ++x) {
        const Fixed from = part.top.at(x - piece.left);
        const Fixed to = part.bottom.at(x - piece.left);
        const int top = std::max(toWhole(from), (*_window.tops)[size_t(x)]);
        const int bottom = std::min(toWhole(to), (*_window.bottoms)[size_t(x)]);
        if (top > bottom)
            continue;
        const Hit at = hit(piece, x);
        const Fixed u = add(at.u, part.covering.x);
        int column = (u >> 16) & (picture.w - 1);
        if (wall.flags[0] & SceneWall::kFlipped)
            column = picture.w - 1 - column;
        const Fixed step = divide(part.height, add(subtract(to, from), kOne));
        const Fixed v = add(multiply(add(subtract(to, fromWhole(bottom)), kHalf), step), part.covering.y);
        const uint8_t *shades = shadesAt(at.z, toWhole(wall.light));
        drawColumn(x, top, bottom,
                   {&picture.pixels[size_t(column) * size_t(picture.h)], picture.h, true, v, step, false}, shades);
        if (part.hasSign)
            drawSign(wall, x, top, bottom, u, to, step, shades);
    }
}

void SceneRenderer::drawSign(const SceneWall &wall, int x, int top, int bottom, Fixed u, Fixed foot, Fixed step,
                             const uint8_t *shades) {
    const Bitmap::Part *texture = textureOf(wall.sign.texture, wall.signFrame);
    if (!texture || u < wall.sign.x)
        return;
    const Picture &picture = texture->picture;
    const int column = subtract(u, wall.sign.x) >> 16;
    if (column < 0 || column >= picture.w)
        return;
    const Fixed last = add(foot, divide(wall.sign.y, step));
    const Fixed first = subtract(last, divide(fromWhole(picture.h), step));
    const int from = std::max(add(first, kOne + kHalf) >> 16, top);
    const int to = std::min(toWhole(last), bottom);
    if (from > to)
        return;
    const Fixed v = multiply(add(subtract(last, fromWhole(to)), kHalf), step);
    drawColumn(x, from, to,
               {&picture.pixels[size_t(column) * size_t(picture.h)], picture.h, false, v, step, texture->seeThrough()},
               (wall.flags[0] & SceneWall::kBrightSign) ? nullptr : shades);
}

// 0x53130
void SceneRenderer::drawFence(const Doorway &doorway) {
    const WallPiece &piece = doorway.piece;
    const SceneWall &wall = sectorOf(_window.sector).walls[size_t(piece.wall)];
    const Bitmap::Part *texture = textureOf(wall.middle.texture);
    if (!texture)
        return;
    const Picture &picture = texture->picture;
    for (int x = piece.left; x <= piece.right; ++x) {
        const Fixed from = doorway.edge.top.at(x - piece.left);
        const Fixed to = doorway.edge.bottom.at(x - piece.left);
        const int top = std::max(toWhole(from), (*_window.tops)[size_t(x)]);
        const int bottom = std::min(toWhole(to), (*_window.bottoms)[size_t(x)]);
        if (top > bottom)
            continue;
        const Hit at = hit(piece, x);
        int column = (add(at.u, wall.middle.x) >> 16) & (picture.w - 1);
        if (wall.flags[0] & SceneWall::kFlipped)
            column = picture.w - 1 - column;
        const Fixed step = divide(wall.middleHeight, add(subtract(to, from), kOne));
        const Fixed v = add(multiply(add(subtract(to, fromWhole(bottom)), kHalf), step), wall.middle.y);
        (*_depths)[size_t(x)] = at.z;
        drawColumn(
            x, top, bottom,
            {&picture.pixels[size_t(column) * size_t(picture.h)], picture.h, true, v, step, texture->seeThrough()},
            shadesAt(at.z, toWhole(wall.light)));
    }
}

} // namespace reluva::jedi
