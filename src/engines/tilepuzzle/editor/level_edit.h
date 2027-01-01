// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "graphics/draw.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

/** What the editor paints with: a ground, or a thing (kNone clears cells of theirs). */
struct Brush {
    bool isThing = false;
    Ground ground = Ground::kWall;
    Thing thing;
    int linkColor = 0;       // of linked ground
    bool isThinWall = false; // neither then: LevelEdit::divide and enclose are for it
    /** Equal when they paint the same. */
    bool operator==(const Brush &) const = default;
};

/**
 * A level being changed, with undo. Changes are made in strokes: begin(),
 * any number of changes, commit(). Cells outside the level are ignored.
 */
class LevelEdit {
public:
    /** Edits a copy of the level, and which tune it has (Pack::Entry::music). */
    explicit LevelEdit(const Level &level, std::string music = {}) : _now{level, std::move(music)} {}

    /** The level and its tune as they are now. */
    ///@{
    const Level &level() const { return _now.level; }
    const std::string &music() const { return _now.music; }
    ///@}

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
    /** Puts up, or takes down, a thin wall on that side of each cell from one to another, in the line it goes along. */
    void divide(Point from, Point to, Direction side, bool there);
    /** Puts up thin walls around a rectangle. */
    void enclose(Point from, Point to);
    /** Paints a cell and all those joined to it, side by side with no thin wall between them, that are the same. */
    void fill(int x, int y, const Brush &brush);
    /** Turns the creature in a cell to face the next way. */
    void turn(int x, int y);
    /** Says how many gems a gem gate takes; 0 for as many as the exit. */
    void setGateGems(int x, int y, int gems);
    void setLeverTurn(int x, int y, int turn);
    /** Writes a sign's own message. */
    void setMessage(int x, int y, const std::string &message);
    /** The level behind a level door, by its file. */
    void setDoor(int x, int y, const std::string &file);
    /** The cells of a rectangle, if any are inside; and putting such a piece down with its top left at a cell. */
    ///@{
    std::optional<Level> copy(Point from, Point to) const;
    void paste(int x, int y, const Level &piece);
    ///@}
    /** Makes it another size, cells added or cut off at the right and the bottom. */
    void resize(int width, int height);
    /** Moves everything by one cell; what goes over the edge comes back on the other side. */
    void shift(Direction d);
    /** Changes its title, hint and the rest; and its tune. */
    ///@{
    void setDetails(const std::string &title, const std::string &hint, int gemsNeeded, int timeLimit, bool dark,
                    const MedalMoves &medals);
    void setMusic(const std::string &file) { _now.music = file; }
    ///@}
    /** Keeps the moves that beat it: not a stroke, so undoing a change leaves them. */
    void setSolution(const std::string &solution) { _now.level.solution = solution; }

private:
    struct State {
        Level level;
        std::string music;
        bool operator==(const State &) const = default;
    };
    State _now;
    State _before; // the stroke's start
    std::vector<State> _undo;
    std::vector<State> _redo;
};

} // namespace reluva::tilepuzzle
