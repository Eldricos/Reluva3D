// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/game/tiles.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** The fewest and the most cells a level has each way. */
///@{
constexpr int kMinLevelSize = 3;
constexpr int kMaxLevelSize = 128;
///@}

/** The most gems a gem gate can take. */
constexpr int kMostGateGems = 999;
/** The last turn a lever can have. */
constexpr int kLastTurn = 9;

/** A place in a level: its column and row, from 0. */
struct Cell {
    int x = 0;
    int y = 0;
    /** Equal when both are. */
    bool operator==(const Cell &) const = default;
};

/** The most moves a win can take for each medal; all 0 to go by the level's solution (game/medals.h). */
struct MedalMoves {
    int gold = 0;
    int silver = 0;
    int bronze = 0;
    /** Equal when all three are. */
    bool operator==(const MedalMoves &) const = default;
};
/** Reads three numbers, gold's first and each at least the one before; false if it isn't that. */
bool parseMedals(std::string_view text, MedalMoves &out);
/** The three as text, "30 36 45". */
std::string medalText(const MedalMoves &medals);

/**
 * A level as it's designed: its size, two layers of cells, the thin walls
 * between them, and its texts.
 * World (game/world.h) plays it. A piece of one, to be put into others, is
 * a Level as well. Their files are described in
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
    void setGround(int x, int y, Ground ground,
                   int linkColor = 0); // over the same, what has a text keeps it
    Thing thing(int x, int y) const { return _things[index(x, y)]; }
    void setThing(int x, int y, Thing thing);
    ///@}
    /** The link colour (0 to kLinkColors - 1) of a cell's ground; 0 if it isn't a linked one. A thing has its own. */
    int linkColor(int x, int y) const { return _colors[index(x, y)]; }
    /**
     * Whether there's a thin wall on that side of a cell: it takes no room, and nothing passes it. Two cells share
     * it, so each has it. All of a cell's are a bit for each Direction.
     */
    ///@{
    bool hasThinWall(int x, int y, Direction side) const { return (thinWalls(x, y) >> int(side) & 1) != 0; }
    void setThinWall(int x, int y, Direction side, bool there);
    uint8_t thinWalls(int x, int y) const { return _thinWalls[index(x, y)]; }
    void setThinWalls(int x, int y, uint8_t sides);
    ///@}
    /** A sign's own message, empty if it has none; and what it says, which is then the hint. */
    ///@{
    std::string message(int x, int y) const { return ground(x, y) == Ground::kSign ? text(x, y) : std::string(); }
    void setMessage(int x, int y, const std::string &message) { setText(x, y, Ground::kSign, message); }
    std::string signText(int x, int y) const;
    ///@}
    /** The file of the level behind a level door, as the game's list has it; empty if it has none. */
    ///@{
    std::string door(int x, int y) const { return ground(x, y) == Ground::kLevelDoor ? text(x, y) : std::string(); }
    void setDoor(int x, int y, const std::string &file) { setText(x, y, Ground::kLevelDoor, file); }
    ///@}
    /** How many gems a gem gate takes: its own number (0 if it has none), and what it goes by, which is then the exit's. */
    ///@{
    int ownGateGems(int x, int y) const;
    int gateGems(int x, int y) const;
    void setGateGems(int x, int y, int gems) {
        setText(x, y, Ground::kGemGate, gems > 0 ? std::to_string(gems) : std::string());
    }
    ///@}
    /** When a lever is to be pulled, among those of its colour: 1 to kLastTurn, 1 for one that was given no turn. */
    ///@{
    int leverTurn(int x, int y) const;
    void setLeverTurn(int x, int y, int turn) {
        setText(x, y, Ground::kLever, turn > 1 ? std::to_string(turn) : std::string());
    }
    ///@}
    /** Where a teleporter leads: the next of its colour, line by line, the last to the first; false if it's alone. */
    bool leadsTo(int x, int y, int &toX, int &toY) const;
    /** Copies a cell of a level (this one, too) to a cell of this one, all that's in it. */
    void copyCell(int x, int y, const Level &from, int fromX, int fromY);
    /** The same cells moved by (dx, dy) onto a level of another size, with floor where there were none. */
    void rearrange(int newWidth, int newHeight, int dx, int dy);
    /** How many of a thing it has. */
    int count(ThingKind kind) const;
    /** The gems the exit asks for: gemsNeeded, or every one there is. */
    int gemsToOpen() const { return gemsNeeded < 0 ? count(ThingKind::kGem) : gemsNeeded; }
    /** Equal when the files they'd be written to are. */
    bool operator==(const Level &) const = default;

    std::string title = "Untitled";
    std::string hint;    // what a sign without a message of its own says
    int gemsNeeded = -1; // -1: all of them
    int timeLimit = 0;   // seconds; 0 for none
    MedalMoves medals;
    bool dark = false;    // only what's near the player or a light is seen
    std::string solution; // the moves that beat it (game/solution.h), empty if nobody has

private:
    size_t index(int x, int y) const { return size_t(y) * size_t(_width) + size_t(x); }
    std::string text(int x, int y) const;
    // Does nothing in a cell with other ground than `of`.
    void setText(int x, int y, Ground of, const std::string &text);

    int _width;
    int _height;
    std::vector<Ground> _ground;
    std::vector<uint8_t> _colors; // 0 but for linked ground, so that levels that look the same are equal
    std::vector<Thing> _things;
    std::vector<uint8_t> _thinWalls;
    std::map<size_t, std::string> _texts; // by cell, of what has one (hasText)
};

/** Reads a level file's text; an error gives the line it's on. */
Error parseLevel(std::string_view text, Level &out);
/** The level as its file's text. */
std::string writeLevel(const Level &level);
/** The same for a piece of a level, of any size from one cell: a file with its cells, their signs and creatures alone. */
///@{
Error parsePiece(std::string_view text, Level &out);
std::string writePiece(const Level &piece);
///@}

} // namespace reluva::tilepuzzle
