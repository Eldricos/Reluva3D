// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A level of episodes 4 and 5 as it's played: its tiles, which change, and
// the part of it on the monitor. See
// docs/engines/keen/systems/galaxy-steps.md.

#include "engines/keen/galaxy/maps.h"
#include "engines/keen/galaxy/program.h"

#include <array>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace reluva::keen::galaxy {

/** A level's three layers. */
enum class Plane : uint8_t { kBack, kFront, kInfo };

/** Some of a level's tiles. */
struct TileArea {
    int x = 0;
    int y = 0;
    int width = 1;
    int height = 1;
};

/** The view's size in tiles; one more each way is kept up to date for scrolling. */
constexpr int kViewWidth = 20;
constexpr int kViewHeight = 13;

/** A level's tiles and the view of them. */
class Level {
public:
    /** Begins as the map has it; the program has to outlive it. */
    Level(const Program &program, const Map &map);

    /** In tiles, with the border. */
    int width() const { return _map.width; }
    /** In tiles, with the border. */
    int height() const { return _map.height; }
    /** The level's number, 0 for the map. */
    int number() const { return _map.number; }

    // Tiles.

    /** What's at a place. Outside the level it's what the program would read there, which is another row's. */
    ///@{
    int back(int x, int y) const { return _map.back[at(x, y)]; }
    int front(int x, int y) const { return _map.front[at(x, y)]; }
    int info(int x, int y) const { return _map.info[at(x, y)]; }
    const FrontTile &frontTile(int x, int y) const { return tile(front(x, y)); }
    ///@}
    /** What a front tile does, by its number. */
    const FrontTile &tile(int number) const;
    /** What a tile is to who touches it, without whether it hides things. */
    static int behaviour(const FrontTile &tile) { return tile.behaviour & 0x7f; }

    /** Changes one number and nothing else. */
    void set(Plane plane, int x, int y, int value);
    /** Changes some tiles, row by row, as they're seen from then on. */
    void change(Plane plane, const TileArea &area, std::span<const uint16_t> tiles);
    /** The same for one tile. */
    void change(Plane plane, int x, int y, int tile);
    /** Copies all three layers of some tiles to another place, to the area's size there. */
    void copy(int fromX, int fromY, const TileArea &to);

    /** Gets the tiles that move ready, once everything else in the level is. */
    void startAnimation();
    /** Moves them on by a step. */
    void animate(int ticks);

    // The view, in 16ths of a pixel like all places.

    /** The view's left edge. */
    int viewX() const { return _viewX; }
    /** The view's top. */
    int viewY() const { return _viewY; }
    /** The first tile seen, and the last that's kept up to date. */
    ///@{
    int viewLeft() const { return _viewX >> 8; }
    int viewTop() const { return _viewY >> 8; }
    int viewRight() const { return viewLeft() + kViewWidth; }
    int viewBottom() const { return viewTop() + kViewHeight; }
    ///@}
    /** How far the view can go: the border stays out of it. */
    ///@{
    int leastViewX() const { return kLeastView; }
    int mostViewX() const { return _mostX; }
    int mostViewY() const { return _mostY; }
    ///@}
    /** Keeps the view from going past a row or a column. */
    ///@{
    void blockRow(int row) { _blockedRows.push_back(row); }
    void blockColumn(int column) { _blockedColumns.push_back(column); }
    ///@}
    /** Shows another part. */
    void scrollTo(int x, int y);
    /** Moves the view a little: at most a tile. */
    void scrollBy(int x, int y);

    /** Has other numbers in a layer, as many. */
    void setPlane(Plane plane, std::vector<uint16_t> numbers) { planeOf(plane) = std::move(numbers); }
    /** The numbers in a layer, row by row. */
    const std::vector<uint16_t> &plane(Plane plane) const;

private:
    // The view keeps a tile from the level's edge.
    static constexpr int kLeastView = 0x200;

    // A tile that moves: all of its kind in the level move together.
    struct Animation {
        bool front = false;
        int tile = 0;
        int ticks = 0;
    };
    // A place in the view that has one.
    struct Moving {
        int x = 0;
        int y = 0;
        bool front = false;
        size_t animation = 0;
    };

    size_t at(int x, int y) const { return size_t(y * _map.width + x) % _map.back.size(); }
    std::vector<uint16_t> &planeOf(Plane plane);
    void findAnimations(bool front);
    // Those in view move; the others stay as they were last seen.
    void watch(int x, int y);
    void forget(const TileArea &area);

    const Program &_program;
    Map _map;
    std::vector<Animation> _animations;
    std::vector<Moving> _moving;
    std::vector<int> _blockedRows;
    std::vector<int> _blockedColumns;
    int _mostX = kLeastView;
    int _mostY = kLeastView;
    int _viewX = 0;
    int _viewY = 0;
};

} // namespace reluva::keen::galaxy
