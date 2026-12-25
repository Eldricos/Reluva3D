// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace reluva::paganitzu {

/** A room's size in cells, and a cell's in pixels. */
///@{
constexpr int kRoomColumns = 16;
constexpr int kRoomRows = 12;
constexpr int kCellSize = 16;
///@}
/** Where the room's top left corner is on the screen of 320x200, right of the panel. */
constexpr int kRoomLeft = 53;

/** One room as the game starts it: the kind of thing in each cell, row by row. */
using Room = std::array<uint16_t, size_t(kRoomColumns) * kRoomRows>;

/**
 * A part's rooms (docs/engines/paganitzu/formats/rooms.md), by their number
 * in the file, which holds three tables for drawing them too.
 */
class Rooms {
public:
    /** Fails when the file is cut short, or its tables aren't as every part's are. */
    Error read(std::span<const uint8_t> file);
    /** How many the file has place for, the tables' and the empty ones' included. */
    size_t size() const { return _rooms.size(); }
    /** The room, or null for a number that's a table's, an empty room's or none's. */
    const Room *room(size_t number) const;
    /** The cells (0-191) in the order a room appears in as it starts. */
    const Room &drawOrder() const { return _drawOrder; }

private:
    std::vector<Room> _rooms;
    Room _drawOrder{};
};

/**
 * The tile that `kind` of thing starts as in Part `part` (1-3), of its room
 * tiles; none for a kind the part doesn't draw.
 */
std::optional<int> tileOf(int part, int kind);

/** The room as it looks when it starts, 256x192, from the part's room tiles. */
Surface drawRoom(int part, const Room &room, const std::vector<Surface> &tiles);

} // namespace reluva::paganitzu
