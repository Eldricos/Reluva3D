// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "graphics/draw.h"

#include <vector>

namespace reluva::tilepuzzle {

/** What the editor paints with: a ground, or a thing (kNone clears cells of theirs). */
struct Brush {
    bool isThing = false;
    Ground ground = Ground::kWall;
    Thing thing;
    int linkColor = 0; // of linked ground
    /** Equal when they paint the same. */
    bool operator==(const Brush &) const = default;
};

/** A piece of a level, to be put down again elsewhere. */
struct Clip {
    int width = 0;
    int height = 0;
    Level cells{kMinLevelSize, kMinLevelSize}; // of the clip's size at least: a level has a smallest one
};

/**
 * A level being changed, with undo. Changes are made in strokes: begin(),
 * any number of changes, commit(). Cells outside the level are ignored.
 */
class LevelEdit {
public:
    /** Edits a copy of the level. */
    explicit LevelEdit(const Level &level) : _level(level) {}

    /** The level as it is now. */
    const Level &level() const { return _level; }

    /** Starts a stroke; goes back to its start, for a shape still being dragged out; and ends it. */
    ///@{
    void begin();
    void restart();
    void commit();
    ///@}
    /** Takes back the last stroke, or makes it again; false if there's none. */
    ///@{
    bool undo();
    bool redo();
    ///@}

    /**
     * Paints one cell. A wall takes away what's in the cell and a thing
     * clears a wall, so that nothing ends up inside one; a second player
     * takes away the first.
     */
    void paint(int x, int y, const Brush &brush);
    /** Paints a line, a filled rectangle or its outline between two cells. */
    ///@{
    void line(Point from, Point to, const Brush &brush);
    void rectangle(Point from, Point to, const Brush &brush);
    void outline(Point from, Point to, const Brush &brush);
    ///@}
    /** Paints a cell and all those joined to it, side by side, that are the same. */
    void fill(int x, int y, const Brush &brush);
    /** Turns the creature in a cell to face the next way. */
    void turn(int x, int y);
    /** Writes a sign's own message. */
    void setMessage(int x, int y, const std::string &message);
    /** The cells of a rectangle, and putting them down with the top left at a cell. */
    ///@{
    Clip copy(Point from, Point to) const;
    void paste(int x, int y, const Clip &clip);
    ///@}
    /** Makes it another size, cells added or cut off at the right and the bottom. */
    void resize(int width, int height);
    /** Moves everything by one cell; what goes over the edge comes back on the other side. */
    void shift(Direction d);
    /** Changes its title, hint and the rest. */
    void setDetails(const std::string &title, const std::string &hint, int gemsNeeded, int timeLimit,
                    const MedalMoves &medals);
    /** Keeps the moves that beat it: not a stroke, so undoing a change leaves them. */
    void setSolution(const std::string &solution) { _level.solution = solution; }

private:
    Level _level;
    Level _before; // the stroke's start
    std::vector<Level> _undo;
    std::vector<Level> _redo;
};

} // namespace reluva::tilepuzzle
