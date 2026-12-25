// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/rooms.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::paganitzu {

/** What a cell holds that every part numbers alike; the rest is each part's own. */
namespace thing {
constexpr int kFloor = 0;
constexpr int kAlStands = 67; ///< Al, as the creatures move.
constexpr int kOpenDoor = 100;
} // namespace thing

/** The cells are numbered from 1 at the top left, 16 to a row, as in the original and its pages. */
///@{
constexpr int kCells = kRoomColumns * kRoomRows;
constexpr int columnOf(int cell) {
    return (cell - 1) % kRoomColumns;
}
constexpr int rowOf(int cell) {
    return (cell - 1) / kRoomColumns;
}
constexpr bool isCell(int number) {
    return number >= 1 && number <= kCells;
}
///@}

/** The steps Al takes, as the difference between two cells. */
///@{
constexpr int kStepUp = -kRoomColumns;
constexpr int kStepDown = kRoomColumns;
constexpr int kStepLeft = -1;
constexpr int kStepRight = 1;
///@}

/**
 * What every part's game keeps as it stands: its room, Al, and the numbers
 * beside them. Lists keep what an earlier room left in them past their
 * counts, as the original's do.
 */
struct PartState {
    PartState() = default;
    PartState(const PartState &) = default;
    PartState &operator=(const PartState &) = default;
    virtual ~PartState() = default;

    /** As before any game. */
    virtual void clear() = 0;
    /**
     * The whole of it as the original saves it, every variable known
     * (docs/engines/paganitzu/formats/saves.md): each loads the other's.
     */
    ///@{
    virtual std::vector<uint8_t> save() const = 0;
    /** Fails unless the file is a saved game of the part's with Al in its room; the state is then as it was. */
    virtual Error load(std::span<const uint8_t> file) = 0;
    ///@}

    int roomNumber = 1;
    int al = 1;
    int exit = 1;
    int score = 0;
    int lives = 4;   ///< Those after the one being played.
    int bonus = 500; ///< Left of the room's.
    int keys = 0;    ///< Still to find.

    int gemCount = 0;
    std::array<int, kCells> gems{}; ///< Their cells, taken ones too.
    int flowCount = 0;
    std::array<int, kCells> flows{};    ///< The cells of what flows: water or lava.
    std::array<int, 2> flowShown{1, 0}; ///< Places in `flows`, from 1, that were drawn last.

    bool moved = false; ///< By a pad, which then doesn't work until he tries to move.
    bool dead = false;
    bool looksRight = true;
    int step = 0;      ///< The last one Al took.
    int hintStage = 0; ///< How far the room's hints have come.
    int passes = 0;    ///< Since the bonus last fell.

    /** What a cell holds; a wall for one outside the room. */
    int cell(int number) const { return isCell(number) ? _cells.at(size_t(number - 1)) : 1; }
    void setCell(int number, int what) {
        if (isCell(number))
            _cells.at(size_t(number - 1)) = uint16_t(what);
    }
    const Room &room() const { return _cells; }
    void setRoom(const Room &room) { _cells = room; }

private:
    Room _cells{};
};

} // namespace reluva::paganitzu
