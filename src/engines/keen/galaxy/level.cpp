// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/level.h"

#include <algorithm>
#include <cstddef>

namespace reluva::keen::galaxy {

namespace {

// In the info layer, the place in the program's data that has what a moving
// tile is now, for the first of them.
constexpr int kAnimationsPlace = 0xddae;
constexpr int kAnimationSize = 4;

} // namespace

Level::Level(const Program &program, const Map &map) : _program(program), _map(map) {
    _mostX = std::max((_map.width - 2 - kViewWidth) * 256, kLeastView);
    _mostY = std::max((_map.height - 2 - kViewHeight) * 256, kLeastView);
    blockRow(1);
    blockRow(_map.height - 2);
    blockColumn(1);
    blockColumn(_map.width - 2);
}

const FrontTile &Level::tile(int number) const {
    static const FrontTile kNothing = {};
    const std::vector<FrontTile> &tiles = _program.frontTiles();
    return size_t(number) < tiles.size() ? tiles[size_t(number)] : kNothing;
}

const std::vector<uint16_t> &Level::plane(Plane plane) const {
    return plane == Plane::kBack ? _map.back : plane == Plane::kFront ? _map.front : _map.info;
}

std::vector<uint16_t> &Level::planeOf(Plane plane) {
    return plane == Plane::kBack ? _map.back : plane == Plane::kFront ? _map.front : _map.info;
}

void Level::set(Plane plane, int x, int y, int value) {
    planeOf(plane)[at(x, y)] = uint16_t(value);
}

void Level::change(Plane plane, int x, int y, int tile) {
    const auto number = uint16_t(tile);
    change(plane, {x, y}, {&number, 1});
}

void Level::change(Plane plane, const TileArea &area, std::span<const uint16_t> tiles) {
    forget(area);
    for (int y = 0; y < area.height; ++y)
        for (int x = 0; x < area.width; ++x) {
            set(plane, area.x + x, area.y + y, tiles[size_t(y * area.width + x)]);
            watch(area.x + x, area.y + y);
        }
}

void Level::copy(int fromX, int fromY, const TileArea &to) {
    forget(to);
    for (int y = 0; y < to.height; ++y)
        for (int x = 0; x < to.width; ++x) {
            const size_t from = at(fromX + x, fromY + y);
            for (const Plane plane : {Plane::kBack, Plane::kFront, Plane::kInfo})
                set(plane, to.x + x, to.y + y, planeOf(plane)[from]);
            watch(to.x + x, to.y + y);
        }
}

void Level::startAnimation() {
    _animations.clear();
    findAnimations(false);
    findAnimations(true);
}

void Level::findAnimations(bool front) {
    const std::vector<uint16_t> &tiles = front ? _map.front : _map.back;
    for (size_t place = 0; place < tiles.size(); ++place) {
        const int number = tiles[place];
        const BackTile tile =
            front ? BackTile{this->tile(number).ticks, this->tile(number).next} : _program.backTiles()[size_t(number)];
        if (tile.next == 0 || tile.ticks == 0)
            continue;
        size_t i = 0;
        while (i < _animations.size() && (_animations[i].front != front || _animations[i].tile != number))
            ++i;
        if (i == _animations.size())
            _animations.push_back({front, number, tile.ticks});
        _map.info[place] = uint16_t(kAnimationsPlace + int(i) * kAnimationSize);
    }
}

void Level::watch(int x, int y) {
    if (x < viewLeft() || x > viewRight() || y < viewTop() || y > viewBottom())
        return;
    const int animation = info(x, y) - kAnimationsPlace;
    if (animation < 0 || size_t(animation / kAnimationSize) >= _animations.size())
        return;
    const auto moves = [](int ticks, int next) { return ticks != 0 && next != 0; };
    const BackTile &back = _program.backTiles()[size_t(this->back(x, y))];
    const FrontTile &front = frontTile(x, y);
    if (moves(back.ticks, back.next))
        _moving.push_back({x, y, false, size_t(animation / kAnimationSize)});
    if (moves(front.ticks, front.next))
        _moving.push_back({x, y, true, size_t(animation / kAnimationSize)});
}

void Level::forget(const TileArea &area) {
    std::erase_if(_moving, [&](const Moving &m) {
        return m.x >= area.x && m.x < area.x + area.width && m.y >= area.y && m.y < area.y + area.height;
    });
}

void Level::animate(int ticks) {
    for (Animation &a : _animations)
        for (a.ticks -= ticks; a.ticks < 1;) {
            if (a.front) {
                a.tile += tile(a.tile).next;
                a.ticks += tile(a.tile).ticks;
            } else {
                const std::vector<BackTile> &tiles = _program.backTiles();
                a.tile += tiles[size_t(a.tile)].next;
                a.ticks += tiles[size_t(a.tile)].ticks;
            }
        }
    for (const Moving &m : _moving)
        set(m.front ? Plane::kFront : Plane::kBack, m.x, m.y, _animations[m.animation].tile);
}

void Level::scrollTo(int x, int y) {
    x = std::clamp(x, kLeastView, _mostX);
    y = std::clamp(y, kLeastView, _mostY);
    // Off a block on the side that's nearer.
    constexpr int kHalfWidth = 10;
    constexpr int kHalfHeight = 6;
    const int left = x >> 8;
    const int top = y >> 8;
    for (const int column : _blockedColumns)
        if (column >= left && column <= left + kViewWidth) {
            x = (column <= left + kHalfWidth ? column + 1 : column - kViewWidth) * 256;
            break;
        }
    for (const int row : _blockedRows)
        if (row >= top && row <= top + kViewHeight) {
            y = (row <= top + kHalfHeight ? row + 1 : row - kViewHeight) * 256;
            break;
        }
    _viewX = x;
    _viewY = y;
    _moving.clear();
    for (int row = viewTop(); row <= viewBottom(); ++row)
        for (int column = viewLeft(); column <= viewRight(); ++column)
            watch(column, row);
}

void Level::scrollBy(int x, int y) {
    const int left = viewLeft();
    const int top = viewTop();
    _viewX += x;
    _viewY += y;
    const auto blocked = [](const std::vector<int> &all, int one) { return std::ranges::find(all, one) != all.end(); };
    if (x > 0 && blocked(_blockedColumns, viewRight()))
        _viewX &= ~0xff;
    else if (x < 0 && blocked(_blockedColumns, viewLeft()))
        _viewX = (_viewX & ~0xff) + 0x100;
    if (y > 0 && blocked(_blockedRows, viewBottom()))
        _viewY &= ~0xff;
    else if (y < 0 && blocked(_blockedRows, viewTop()))
        _viewY = (_viewY & ~0xff) + 0x100;
    const int columns = viewLeft() - left;
    const int rows = viewTop() - top;
    if (std::abs(columns) > 1 || std::abs(rows) > 1) {
        scrollTo(_viewX, _viewY);
        return;
    }
    std::erase_if(_moving, [this](const Moving &m) {
        return m.x < viewLeft() || m.x > viewRight() || m.y < viewTop() || m.y > viewBottom();
    });
    // A corner that comes into view both ways is watched twice, which is the same.
    if (columns != 0)
        for (int row = viewTop(); row <= viewBottom(); ++row)
            watch(columns > 0 ? viewRight() : viewLeft(), row);
    if (rows != 0)
        for (int column = viewLeft(); column <= viewRight(); ++column)
            watch(column, rows > 0 ? viewBottom() : viewTop());
}

} // namespace reluva::keen::galaxy
