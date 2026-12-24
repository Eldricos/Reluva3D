// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/game/tiles.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** The fewest and the most cells a level has each way. */
///@{
constexpr int kMinLevelSize = 3;
constexpr int kMaxLevelSize = 128;
///@}

/**
 * A level as it's designed: its size, two layers of cells, and its texts.
 * World (game/world.h) plays it. Its file is described in
 * docs/engines/tilepuzzle/formats/level.md.
 */
class Level {
public:
    /** An empty floor of that size, inside a stone wall. */
    Level(int width, int height);
    /** The size of a level the editor starts. */
    Level() : Level(32, 24) {}

    /** The number of cells each way. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** Whether there's a cell there. */
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < _width && y < _height; }
    /** A cell's two layers; the cell has to be inside. */
    ///@{
    Ground ground(int x, int y) const { return _ground[index(x, y)]; }
    void setGround(int x, int y, Ground ground) { _ground[index(x, y)] = ground; }
    Thing thing(int x, int y) const { return _things[index(x, y)]; }
    void setThing(int x, int y, Thing thing) { _things[index(x, y)] = thing; }
    ///@}
    /** The same cells moved by (dx, dy) onto a level of another size, with floor where there were none. */
    void rearrange(int newWidth, int newHeight, int dx, int dy);
    /** How many of a thing it has. */
    int count(ThingKind kind) const;
    /** The gems the exit asks for: gemsNeeded, or every one there is. */
    int gemsToOpen() const { return gemsNeeded < 0 ? count(ThingKind::kGem) : gemsNeeded; }
    /** Equal when the files they'd be written to are. */
    bool operator==(const Level &) const = default;

    std::string title = "Untitled";
    std::string hint;     // what a sign says
    int gemsNeeded = -1;  // -1: all of them
    int timeLimit = 0;    // seconds; 0 for none
    std::string solution; // the moves that beat it (game/solution.h), empty if nobody has

private:
    size_t index(int x, int y) const { return size_t(y) * size_t(_width) + size_t(x); }

    int _width;
    int _height;
    std::vector<Ground> _ground;
    std::vector<Thing> _things;
};

/** Reads a level file's text; an error gives the line it's on. */
Error parseLevel(std::string_view text, Level &out);
/** The level as its file's text. */
std::string writeLevel(const Level &level);

} // namespace reluva::tilepuzzle
